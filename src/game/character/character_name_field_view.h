// Uebersetzt aus scripts/character/character_name_field_view.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class DddBitmapFont;

// Pixelgenauer Nachbau des Namenseingabefelds (siehe
// docs/character_creation_analysis.md Abschnitt 2.1 und
// docs/assets/character_creation/character_creation_screen_state.json).
// Original (ddd.prep.prg Zeile 1050/1100/1110): ">>> " (hellrot) + 13
// Zeichenplaetze + " <<<" (hellrot); unbenutzte Plaetze zeigen einen gelben
// Bindestrich, die aktuelle Eingabeposition blinkt zwischen Cursorzeichen und
// gelbem Bindestrich.
//
// Das Cursorzeichen ist eine bewusste Uebernahme aus der G64-Auflage
// (Nutzerentscheidung 2026-08-19, siehe docs/original_edition_comparison.md):
// dort blinkt an der Eingabestelle ein cyanfarbener Stern
// (ddd.prep Z. 4010: `PRINTMID$("{97}-{9F}*",K+K+1,2)`), waehrend unsere
// Auflage dort das animierte Zeichen $C7 zeigt. Uebernommen ist **nur** der
// Stern; Feldbreite (13 statt 12), Bindestrichfarbe (gelb statt dunkelgrau)
// und die gemessene Blinkdauer bleiben die unserer Auflage.
class CharacterNameFieldView : public Control {
    DDD_CLASS(CharacterNameFieldView, Control)
public:
    static constexpr Int MAX_LENGTH = 13;
    // Live per Echtzeit-Sampling gemessen (siehe
    // docs/assets/character_creation/character_creation_screen_state.json,
    // Abschnitt "name_field_animation") -- keine feste Hardware-Taktkonstante,
    // sondern die tatsaechliche Geschwindigkeit der Original-BASIC-GETU$-
    // Schleife (ddd.prep.prg Zeile 1100/1110, Variable K zaehlt 1..13).
    static constexpr double CURSOR_ON_SECONDS = 0.489;
    static constexpr double CURSOR_OFF_SECONDS = 0.402;
    static constexpr Color COLOR_WHITE = Color(1.0, 1.0, 1.0);
    static constexpr Color COLOR_YELLOW = Color(184.0 / 255.0, 199.0 / 255.0, 111.0 / 255.0);
    static constexpr Color COLOR_LIGHT_RED = Color(154.0 / 255.0, 103.0 / 255.0, 89.0 / 255.0);
    static constexpr Color COLOR_CYAN = Color(112.0 / 255.0, 164.0 / 255.0, 178.0 / 255.0);
    // Das Cursorzeichen der G64-Auflage (ddd.prep Z. 4010, `{9F}*`).
    inline static const String CURSOR_CHARACTER = "*"_s;
    static constexpr Color CURSOR_COLOR = COLOR_CYAN;
    // Der Ruheplatz ohne Cursor (ddd.prep Z. 1050/1110, `{9E}-`).
    inline static const String IDLE_CHARACTER = "-"_s;
    static constexpr Color IDLE_COLOR = COLOR_YELLOW;
    // Spaltenversatz von ">>> " (siehe Layout-Analyse): 3x '>' + 1 Leerzeichen.
    static constexpr Int FIELD_START_COLUMN = 4;

    String typed_text;
    // `false` sobald die Eingabe abgeschlossen ist (Original zeigt das Feld
    // danach nur noch statisch, ohne blinkenden Cursor, an).
    bool input_active = true;
    Ref<DddBitmapFont> _font;
    bool _blink_on = true;
    double _blink_elapsed = 0.0;

    void set_typed_text(String value);
    void set_input_active(bool value);
    void _ready() override;
    Vector2i get_glyph_size();
    bool is_cursor_on();
    Int get_cursor_column();
    bool is_cursor_visible();
    void advance_blink();
    void _process(double delta) override;
    void _ensure_font();
    void _draw() override;
    void _draw_char(Int column, String character, Color color);
};

}  // namespace ddd
