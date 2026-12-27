#include "game/dialogue/location_dialogue_step.h"

#include "game/ui/c64_palette.h"

namespace ddd {

// Oeffnet die Rede. Mit dem Anfuehrungszeichen kann eine volle Zeile
// 17 Stellen haben (`twni` Z. 1040 `UNSERE SPEZIALI-`): die letzte faellt
// aus dem Fenster (Nr. 366).
String LocationDialogueStep::opening_speech(String line_text) {
    return (QUOTE_GLYPH + line_text).left(maxi(WINDOW_WIDTH, line_text.length()));
}

// Schliesst die Rede: Satzpunkt, falls keiner steht (geprueft ohne die
// Leerzeichen am Ende, Nr. 214.1), dann das Anfuehrungszeichen -- beides
// nur, soweit es noch in die Zeile passt.
String LocationDialogueStep::closing_speech(String line_text) {
    String tail = line_text.rstrip(" "_s);
    String closed = line_text;
    if (!tail.ends_with("."_s) && !tail.ends_with("?"_s) && !tail.ends_with("!"_s)) {
        closed += "."_s;
    }
    closed += QUOTE_GLYPH;
    return closed.left(maxi(WINDOW_WIDTH, line_text.length()));
}

// Die maximale Zeichenzahl einer freien Texteingabe.
Int LocationDialogueStep::text_input_length() {
    return text.is_valid_int() ? to_int(text) : TEXT_INPUT_DEFAULT_LENGTH;
}

// Die Dauer eines `DELAY`-Schritts in Sekunden. Unlesbares oder negatives
// `text` bedeutet "keine Pause" -- ein falsch gesetzter Schritt haelt das
// Gespraech dadurch nicht an.
double LocationDialogueStep::delay_seconds() {
    if (!text.is_valid_float()) {
        return 0.0;
    }
    return maxf(to_float(text), 0.0);
}

Ref<LocationDialogueStep> LocationDialogueStep::delay(double seconds) {
    return make(Kind::DELAY, str(seconds));
}

Ref<LocationDialogueStep> LocationDialogueStep::wait_for_sound_loop() {
    return make(Kind::DELAY, UNTIL_LOOP_ENDS);
}

Ref<LocationDialogueStep> LocationDialogueStep::make(Int step_kind, String step_text, Int step_role) {
    Ref<LocationDialogueStep> step = ddd::make<LocationDialogueStep>();
    step->kind = step_kind;
    step->text = step_text;
    step->role = step_role;
    return step;
}

// Ein `ASK`, dessen Cursor inline im PRINT-Literal steht (siehe
// `cursor_inline`). `keys` sind die erlaubten Tasten wie bei make().
Ref<LocationDialogueStep> LocationDialogueStep::ask_inline(String keys) {
    Ref<LocationDialogueStep> step = make(Kind::ASK, keys);
    step->cursor_inline = true;
    return step;
}

Ref<LocationDialogueStep> LocationDialogueStep::line(String text_value, Int role_value) {
    return make(Kind::LINE, text_value, role_value);
}

// Eine Zeile in der Farbe des Original-Steuerbytes (siehe `color_index`).
// `petscii_code` ist das Byte selbst, damit die Zeile gegen die `.prg`
// lesbar bleibt:
//
//     2130 SYS5681:PRINT"{9F}DU HEBST DEN{13}"
//     -> LocationDialogueStep.coloured_line("DU HEBST DEN", 0x9F)
Ref<LocationDialogueStep> LocationDialogueStep::coloured_line(String text_value, Int petscii_code) {
    Ref<LocationDialogueStep> step = make(Kind::LINE);
    step->text = text_value;
    step->color_index = C64Palette::color_index_for_petscii(petscii_code);
    return step;
}

// Ein ganzer Abschnitt in einer Farbe -- die Einheit, in der das Original
// seine Farben fuehrt: **ein** Steuerbyte am Anfang, danach tragen die
// Folgezeilen keines mehr und erben es.
TypedArray<Ref<LocationDialogueStep>> LocationDialogueStep::coloured_lines(Array lines, Int petscii_code) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (Variant line_text : lines) {
        steps.append(coloured_line(to_string(line_text), petscii_code));
    }
    return steps;
}

// Eine Zeile, deren erste `length` Zeichen weiss hervorgehoben sind
// (siehe `emphasis_length`).
Ref<LocationDialogueStep> LocationDialogueStep::emphasised_line(String text_value, Int length, Int role_value) {
    Ref<LocationDialogueStep> step = line(text_value, role_value);
    step->emphasis_length = length;
    return step;
}

// Eine Wortergaenzung, die `count` bereits gedruckte Zeichen ueberschreibt
// (siehe `backspace_count`).
Ref<LocationDialogueStep> LocationDialogueStep::correcting_append(String text_value, Int count) {
    Ref<LocationDialogueStep> step = make(Kind::APPEND, text_value);
    step->backspace_count = count;
    return step;
}

// Eine Sprungzeile ohne Wortergaenzung, die den Eingabecursor stehen laesst
// (siehe `keeps_cursor`).
Ref<LocationDialogueStep> LocationDialogueStep::cursor_keeping_append() {
    Ref<LocationDialogueStep> step = make(Kind::APPEND);
    step->keeps_cursor = true;
    return step;
}

// Eine Eingabemaske (siehe `MASK`).
Ref<LocationDialogueStep> LocationDialogueStep::mask(String text_value, TypedArray<Int> filled, Int cursor_at, bool new_line) {
    Ref<LocationDialogueStep> step = make(Kind::MASK, text_value, Role::NARRATOR);
    step->filled_columns = filled;
    step->cursor_column = cursor_at;
    step->opens_line = new_line;
    return step;
}

Ref<LocationDialogueStep> LocationDialogueStep::blank() {
    return make(Kind::BLANK);
}

// Eine Wortergaenzung in einer eigenen Farbe -- das Original schaltet
// mitten in der Zeile um (Schaedelfeste Z. 2000
// `PRINT"BENUTZE {9E}- WAS?"`, Abweichung Nr. 183).
Ref<LocationDialogueStep> LocationDialogueStep::coloured_append(String text_value, Int role_value) {
    return make(Kind::APPEND, text_value, role_value);
}

// Dasselbe mit dem **Steuerbyte** statt der Rolle (Abweichung Nr. 283: das
// Byte der Originalzeile schlaegt die Sprecherrolle).
//
//     1154 …:PRINT"ICH...% {9E}(WEINT){13}"
//     -> coloured_append_petscii("(WEINT)", 0x9E)
//
// Damit laesst sich ein Farbwechsel MITTEN in einer Zeile abbilden: die
// Zeile davor traegt ihre eigene Farbe, dieser Anhang seine.
Ref<LocationDialogueStep> LocationDialogueStep::coloured_append_petscii(String text_value, Int petscii_code) {
    Ref<LocationDialogueStep> step = make(Kind::APPEND, text_value);
    step->color_index = C64Palette::color_index_for_petscii(petscii_code);
    return step;
}

// Eine frische Eingabezeile, die nur den Cursor traegt (siehe `CURSOR`).
Ref<LocationDialogueStep> LocationDialogueStep::cursor() {
    return make(Kind::CURSOR);
}

// Die zugelassenen Tasten einer Einzeltastenabfrage, immer in Grossschrift.
String LocationDialogueStep::allowed_keys() {
    return text.is_empty() ? ASK_YES_NO : text.to_upper();
}

static const ClassBinder<LocationDialogueStep> binder_LocationDialogueStep(
    "LocationDialogueStep", "res://scripts/dialogue/location_dialogue_step.gd", [](ClassInfo& c) {
        c.field("kind", &LocationDialogueStep::kind);
        c.field("text", &LocationDialogueStep::text);
        c.field("role", &LocationDialogueStep::role);
        c.field("color_index", &LocationDialogueStep::color_index);
        c.field("digit_placeholder", &LocationDialogueStep::digit_placeholder);
        c.field("keeps_cursor", &LocationDialogueStep::keeps_cursor);
        c.method("line", &LocationDialogueStep::line, [] { return array({LocationDialogueStep::Role::SPEECH}); });
        c.method("blank", &LocationDialogueStep::blank);
        c.method("cursor", &LocationDialogueStep::cursor);
    });

}  // namespace ddd
