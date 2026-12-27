// Uebersetzt aus scripts/ui/ddd_bitmap_label.gd
#pragma once

#include "engine/engine.h"
#include "game/core/original_timing.h"

namespace ddd {

class DddBitmapFont;

// Kleine, wiederverwendbare Bitmap-Textkomponente fuer den originalgetreuen
// Ingame-Bildschirm (siehe docs/ingame_font_analysis.md,
// docs/ingame_font_implementation.md). Zeichnet Text zeichenweise aus dem
// DddBitmapFont-Atlas, feste Zeichenbreite, keine moderne Typografie,
// keine Glaettung. Der zeichenweise Aufbau des Meldungsfensters laeuft
// ueber `hidden_tail_characters` (siehe dort) -- gesteuert wird er von
// IngameScreen, das Label kennt nur die Grenze.
class DddBitmapLabel : public Control {
    DDD_CLASS(DddBitmapLabel, Control)
public:
    // Der Cursor-Bildstreifen (acht 8x8-Phasen untereinander). Bewusst
    // derselbe, den StartMenuCursor benutzt: es ist im Original dasselbe
    // Zeichen, nicht zwei aehnliche. Der Ablageort unter `boot/start_menu/`
    // ist historisch -- das Bild gilt spielweit.
    inline static const String CURSOR_FRAME_TEXTURE_PATH = "res://assets/boot/start_menu/start_menu_cursor.png"_s;
    static constexpr Int CURSOR_FRAME_COUNT = 8;
    // 12 PAL-Raster-IRQs je Phase, gemessen am Original (identisch zu
    // StartMenuCursor.frame_duration_seconds und zur Wasseranimation).
    static constexpr double CURSOR_FRAME_DURATION_SECONDS = OriginalTiming::ANIMATION_STEP_SECONDS;

    String text;
    Color font_color = Color::WHITE;
    // Original-Stil "invertierte Darstellung": ausgefuellter Hintergrundblock
    // in `font_color`, Glyphe in Schwarz (z.B. fuer eine Cursor-/Auswahlzelle).
    bool inverted = false;
    // `0` = kein Zeilenumbruch (nur explizite `\n` brechen Zeilen um).
    Int max_columns = 0;
    // Optionale Farbe je Zeile (Index = Zeilenindex NACH dem Umbruch, siehe
    // _wrap_text()) -- ueberschreibt `font_color` nur fuer diese Zeile. Leeres
    // Array (Standard) faerbt alles einheitlich mit `font_color`, ein zu kurzes
    // Array laesst die restlichen Zeilen ebenfalls bei `font_color` (kein
    // Fehler bei fehlendem Eintrag). Fuer einzelne farbig hervorgehobene
    // Meldungszeilen (z.B. "BLOCKIERT!" in Rot, siehe IngameScreen.show_message())
    // -- kein voller Rich-Text-Parser, nur ganze Zeilen einfaerbbar.
    TypedArray<Color> line_colors;
    // Optionaler Zeichenindex je Zeile, ab dem `line_colors_secondary` statt
    // `line_colors`/`font_color` gilt (z.B. IngameScreen "-RICHTUNG? OST": der
    // Aufforderungstext bleibt gelb, die angehaengte Antwort ist weiss). `-1`
    // (Standard fuer fehlende/zu kurze Eintraege) = keine Aufteilung, ganze
    // Zeile einfarbig wie bisher. Kein voller Rich-Text-Parser -- nur genau
    // EIN Farbwechsel pro Zeile, siehe IngameScreen._message_line_color_splits.
    TypedArray<Int> line_color_splits;
    // Farbe fuer Zeichen ab dem jeweiligen line_color_splits-Index (siehe dort).
    TypedArray<Color> line_colors_secondary;
    // ZWEITER Umschaltpunkt je Zeile, ab dem `line_colors_tertiary` gilt --
    // dieselbe Bauart wie `line_color_splits`, nur eine Stufe weiter rechts.
    //
    // Gebraucht von der **blauen Ziffernschablone** des Originals (Abweichung
    // Nr. 253): `twna` Z. 315 `PRINT"{1F}000{9D}{9D}{9D}"` druckt drei blaue
    // Nullen und setzt den Cursor davor zurueck; die getippten Ziffern laufen
    // dann in Weiss (`{05}`) darueber. Zwischenzustand nach der ersten Ziffer:
    // Aufforderung gelb, eine Ziffer weiss, zwei Nullen blau -- **drei**
    // Farbabschnitte in einer Zeile.
    //
    // `-1` = kein zweiter Wechsel, dann verhaelt sich alles wie zuvor. Ein
    // zweiter Wechsel VOR dem ersten ist sinnlos und wird ignoriert (die
    // Auswertung geht von links nach rechts).
    TypedArray<Int> line_color_splits_second;
    // Farbe fuer Zeichen ab dem jeweiligen line_color_splits_second-Index.
    TypedArray<Color> line_colors_tertiary;
    // Spalten je Zeile, die unabhaengig von den Umschaltpunkten in
    // `highlight_color` stehen: Zeichen, die in eine Eingabemaske
    // hineingeschrieben wurden (Abweichung Nr. 362).
    TypedArray<PackedInt32Array> line_highlight_columns;
    Color highlight_color = Color::WHITE;
    // Codepunkt, der nicht aus dem Font-Atlas, sondern als **animierter
    // Eingabecursor** gezeichnet wird. `0` (Standard) schaltet das ab.
    //
    // Das Original kennt genau einen solchen Cursor und benutzt ihn spielweit
    // (Startmenue, Charaktererstellung, Meldungsfenster -- siehe
    // docs/animated_input_cursor_reverse_engineering.md Abschnitt 3). Er blinkt
    // nicht, sondern ist ein Zeichen an fester Zeichensatzadresse ($47), dessen
    // acht Bitmapzeilen fortlaufend rotiert werden -- dieselbe Technik wie die
    // Wasser-/Lava-Animation. Die acht Phasen liegen vorgerendert im Atlas.
    Int animated_cursor_codepoint = 0;
    // Anzahl Zeichen am **Ende** des Textes, die nicht gezeichnet werden --
    // der zeichenweise Aufbau des Originals (siehe
    // OriginalTiming.TEXT_OUTPUT_*, live gemessen).
    //
    // Bewusst eine reine **Zeichen**-Eigenschaft: `text` bleibt immer
    // vollstaendig. Wer den logischen Fensterinhalt prueft (Spielcode wie
    // Tests), sieht ihn unveraendert; nur das Bild hinkt hinterher. Gezaehlt
    // wird auf dem bereits umgebrochenen Text (siehe _wrap_text()), Zeilen-
    // umbrueche selbst zaehlen nicht mit.
    //
    // `0` (Standard) = alles sichtbar.
    Int hidden_tail_characters = 0;
    Ref<DddBitmapFont> _font;
    Ref<Texture2D> _cursor_texture;
    Int _cursor_frame_override = -1;
    Int _last_drawn_cursor_frame = -1;

    void set_text(String value);
    void set_font_color(Color value);
    void set_inverted(bool value);
    void set_max_columns(Int value);
    void set_line_colors(TypedArray<Color> value);
    void set_line_color_splits(TypedArray<Int> value);
    void set_line_colors_secondary(TypedArray<Color> value);
    void set_line_color_splits_second(TypedArray<Int> value);
    void set_line_colors_tertiary(TypedArray<Color> value);
    void set_line_highlight_columns(TypedArray<PackedInt32Array> value);
    void set_animated_cursor_codepoint(Int value);
    void set_hidden_tail_characters(Int value);
    void _ready() override;
    void _ensure_font();
    void set_font(Ref<DddBitmapFont> font);
    Ref<DddBitmapFont> get_font();
    Vector2i get_glyph_size();
    Int get_cursor_frame();
    void set_cursor_frame_override(Int frame);
    Ref<Texture2D> _ensure_cursor_texture();
    bool _has_animated_cursor();
    void _process(double _delta) override;
    Vector2i get_rendered_size();
    TypedArray<String> _wrap_text(String value);
    Int get_total_character_count();
    void _draw() override;
};

}  // namespace ddd
