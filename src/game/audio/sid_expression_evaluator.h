// Uebersetzt aus scripts/audio/sid_expression_evaluator.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Wertet die Ausdruecke aus, die in den Klangzeilen als POKE-Argument stehen.
//
// Der Katalog (data/audio/original_sound_effects.json) speichert die
// Originalschreibweise, nicht nur eine Zahl -- und das aus gutem Grund: ein
// Drittel der Klangstellen wuerfelt die Tonhoehe (`40+FNR(50)`) oder leitet sie
// aus der Schleifenvariablen ab (`153-I`). Ein Generator, der nur `value`
// auswertet, klingt bei genau diesen Stellen falsch oder gar nicht.
//
// Umfang bewusst klein gehalten -- nur was in den 243 Klangstellen vorkommt:
//   Zahlenliterale, `.` (BASIC-Kurzform fuer 0)
//   Variablen (I, J, K, Z, ...) aus dem uebergebenen Woerterbuch
//   + - * / ^  mit BASIC-Vorrangregeln, Klammern, unaeres Minus
//   FNR(x) = INT(x*RND(TI)+1), also 1..x  (definiert in twna Z. 473,
//            twnm/twnp Z. 11004: `DEFFNR(X)=INT(X*RND(TI)+1)`)
//   RND(x) = Zufallszahl aus [0,1)
//   TI     = die Jiffy-Uhr, aber NUR als Argument von RND
//
// Unbekannte Namen sind ein FEHLER, kein 0-Ersatz: eine still zu Null
// ausgewertete Variable erzeugt einen lautlosen Effekt, den niemand als Fehler
// erkennt.
class SidExpressionEvaluator : public RefCounted {
    DDD_CLASS(SidExpressionEvaluator, RefCounted)
public:
    String last_error;
    String _text;
    Int _pos = 0;
    Dictionary _variables;
    Ref<RandomNumberGenerator> _rng;
    // Steht der Zeiger gerade IM Argument eines RND-Aufrufs? Nur dort ist `TI`
    // ein gueltiger Name (siehe _parse_name).
    bool _in_random_argument = false;

    double evaluate(String expression, Dictionary variables = Dictionary(), Ref<RandomNumberGenerator> rng = nullptr);
    Int evaluate_register(String expression, Dictionary variables = Dictionary(), Ref<RandomNumberGenerator> rng = nullptr);
    double _parse_sum();
    double _parse_product();
    double _parse_power();
    double _parse_unary();
    double _parse_atom();
    double _parse_number();
    double _parse_name();
    double _call_function(String name, double argument);
    double _random_float();
    Int _random_int(Int from_value, Int to_value);
    bool _is_letter(String character);
};

}  // namespace ddd
