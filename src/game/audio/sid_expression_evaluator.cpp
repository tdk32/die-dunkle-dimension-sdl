#include "game/audio/sid_expression_evaluator.h"

namespace ddd {

// Wertet `expression` aus. `variables` bildet Namen auf Zahlen ab (z.B.
// {"I": 12}). Bei einem Fehler wird `last_error` gesetzt und `NAN`
// zurueckgegeben -- Aufrufer muessen mit is_nan() pruefen.
double SidExpressionEvaluator::evaluate(String expression, Dictionary variables, Ref<RandomNumberGenerator> rng) {
    last_error = ""_s;
    _text = expression.strip_edges().to_upper();
    _pos = 0;
    _variables = variables;
    _rng = rng;
    _in_random_argument = false;
    if (_text.is_empty()) {
        last_error = "Leerer Ausdruck"_s;
        return NAN;
    }
    double value = _parse_sum();
    if (!last_error.is_empty()) {
        return NAN;
    }
    if (_pos < _text.length()) {
        last_error = "Unerwartetes Zeichen '%s' in '%s'"_s % array({_text[_pos], expression});
        return NAN;
    }
    return value;
}

// Bequemlichkeit fuer Registerwerte: auf 0-255 begrenzte Ganzzahl.
Int SidExpressionEvaluator::evaluate_register(String expression, Dictionary variables, Ref<RandomNumberGenerator> rng) {
    double value = evaluate(expression, variables, rng);
    if (is_nan(value)) {
        return -1;
    }
    return clampi(Int(value), 0, 255);
}

double SidExpressionEvaluator::_parse_sum() {
    double value = _parse_product();
    while (_pos < _text.length() && last_error.is_empty()) {
        String op = _text[_pos];
        if (op != "+"_s && op != "-"_s) {
            break;
        }
        _pos += 1;
        double right = _parse_product();
        if (!last_error.is_empty()) {
            return NAN;
        }
        value = op == "+"_s ? value + right : value - right;
    }
    return value;
}

double SidExpressionEvaluator::_parse_product() {
    double value = _parse_power();
    while (_pos < _text.length()) {
        String op = _text[_pos];
        if (op != "*"_s && op != "/"_s) {
            break;
        }
        _pos += 1;
        double right = _parse_power();
        if (!last_error.is_empty()) {
            return NAN;
        }
        if (op == "/"_s) {
            if (is_zero_approx(right)) {
                last_error = "Division durch 0 in '%s'"_s % _text;
                return NAN;
            }
            value /= right;
        } else {
            value *= right;
        }
    }
    return value;
}

double SidExpressionEvaluator::_parse_power() {
    double value = _parse_unary();
    if (_pos < _text.length() && _text[_pos] == "^"_s) {
        _pos += 1;
        double exponent = _parse_power();
        if (!last_error.is_empty()) {
            return NAN;
        }
        return powf(value, exponent);
    }
    return value;
}

double SidExpressionEvaluator::_parse_unary() {
    if (_pos < _text.length() && _text[_pos] == "-"_s) {
        _pos += 1;
        return -_parse_unary();
    }
    if (_pos < _text.length() && _text[_pos] == "+"_s) {
        _pos += 1;
        return _parse_unary();
    }
    return _parse_atom();
}

double SidExpressionEvaluator::_parse_atom() {
    if (_pos >= _text.length()) {
        last_error = "Ausdruck endet vorzeitig: '%s'"_s % _text;
        return NAN;
    }
    String character = _text[_pos];
    if (character == "("_s) {
        _pos += 1;
        double inner = _parse_sum();
        if (!last_error.is_empty()) {
            return NAN;
        }
        if (_pos >= _text.length() || _text[_pos] != ")"_s) {
            last_error = "Fehlende schliessende Klammer in '%s'"_s % _text;
            return NAN;
        }
        _pos += 1;
        return inner;
    }
    if (character.is_valid_int() || character == "."_s) {
        return _parse_number();
    }
    if (_is_letter(character)) {
        return _parse_name();
    }
    last_error = "Unbekanntes Zeichen '%s' in '%s'"_s % array({character, _text});
    return NAN;
}

double SidExpressionEvaluator::_parse_number() {
    Int start = _pos;
    while (_pos < _text.length() && (_text[_pos].is_valid_int() || _text[_pos] == "."_s)) {
        _pos += 1;
    }
    String literal = _text.substr(start, _pos - start);
    // `.` allein ist die C64-Kurzform fuer 0.
    if (literal == "."_s) {
        return 0.0;
    }
    if (!literal.is_valid_float()) {
        last_error = "Ungueltiges Zahlenliteral '%s'"_s % literal;
        return NAN;
    }
    return literal.to_float();
}

double SidExpressionEvaluator::_parse_name() {
    Int start = _pos;
    while (_pos < _text.length() && (_is_letter(_text[_pos]) || _text[_pos].is_valid_int())) {
        _pos += 1;
    }
    String name = _text.substr(start, _pos - start);
    if (_pos < _text.length() && _text[_pos] == "("_s) {
        _pos += 1;
        // `RND` verwirft sein Argument (siehe _call_function); erst dadurch
        // darf darin die Jiffy-Uhr stehen.
        bool outer = _in_random_argument;
        _in_random_argument = name == "RND"_s;
        double argument = _parse_sum();
        _in_random_argument = outer;
        if (!last_error.is_empty()) {
            return NAN;
        }
        if (_pos >= _text.length() || _text[_pos] != ")"_s) {
            last_error = "Fehlende schliessende Klammer nach %s("_s % name;
            return NAN;
        }
        _pos += 1;
        return _call_function(name, argument);
    }
    if (_variables.has(name)) {
        return to_float(_variables[name]);
    }
    // `TI` ist die Jiffy-Uhr. Im Spiel steht sie ausschliesslich als Argument
    // von `RND` (`130*RND(TI)`, `50+30*RND(TI)`, und in `DEFFNR`), und dort
    // heisst sie in C64-BASIC nur "wuerfle neu" -- der Zahlenwert geht nicht
    // in das Ergebnis ein.
    //
    // Das war lange ein stiller Ausfall: der Ausdruck als Ganzes wurde
    // unauswertbar, der Frequenzschritt entfiel, und der Klang lag bei 0 Hz --
    // hoerbar war er trotzdem, weil die Huellkurve stand. Zwei der acht
    // zuletzt als "Parserproblem" gefuehrten Ereignisse waren in Wahrheit
    // dieser eine fehlende Name (`fire_castle_lava_burns` twno Z. 6220,
    // `training_attack_or_parry` twnc Z. 1080).
    //
    // AUSSERHALB eines RND-Arguments bleibt sie ein Fehler: dort waere ihr
    // Wert eine echte Groesse, und die kennt dieser Auswerter nicht.
    if (name == "TI"_s && _in_random_argument) {
        return 0.0;
    }
    last_error = "Unbekannte Variable '%s' in '%s'"_s % array({name, _text});
    return NAN;
}

double SidExpressionEvaluator::_call_function(String name, double argument) {
    if (name == "FNR"_s) {
        // DEFFNR(X)=INT(X*RND(TI)+1) -> ganzzahlig 1..X
        Int upper = Int(argument);
        if (upper < 1) {
            return 1.0;
        }
        return double(_random_int(1, upper));
    } else if (name == "RND"_s) {
        return _random_float();
    } else if (name == "INT"_s) {
        return double(Int(argument));
    } else if (name == "ABS"_s) {
        return absf(argument);
    } else {
        last_error = "Unbekannte Funktion '%s'"_s % name;
        return NAN;
    }
}

double SidExpressionEvaluator::_random_float() {
    if (_rng != nullptr) {
        return _rng->randf();
    }
    return randf();
}

Int SidExpressionEvaluator::_random_int(Int from_value, Int to_value) {
    if (_rng != nullptr) {
        return _rng->randi_range(from_value, to_value);
    }
    return randi_range(from_value, to_value);
}

bool SidExpressionEvaluator::_is_letter(String character) {
    return character >= "A"_s && character <= "Z"_s;
}

static const ClassBinder<SidExpressionEvaluator> binder_SidExpressionEvaluator(
    "SidExpressionEvaluator", "res://scripts/audio/sid_expression_evaluator.gd",
    [](ClassInfo& c) { c.field("_rng", &SidExpressionEvaluator::_rng); });

}  // namespace ddd
