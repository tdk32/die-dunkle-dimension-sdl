// Uebersetzt aus scripts/boot/original_intro_scroller.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class DddBitmapFont;

// Horizontale Laufschrift fuer die Intro-Phase GDG_LOGO_PRESENTS (siehe
// docs/original_intro_gdg_logo_presents_screen_analysis.md,
// data/intro/gdg_logo_presents_scroll_text.json -- vollstaendig aus
// `ddd.dtxt.prg` dekodierter Original-Werbetext, kein erfundener Inhalt).
//
// Technik: Original scrollt pixelweise per Zeichensatz-Neudefinition mit
// Bit-Shift+Carry-Uebertrag zwischen benachbarten Zeichen (Routine $3810,
// siehe Analyse-Dokument Abschnitt 13) -- kein Sprung um ganze Zeichen.
// Diese Klasse bildet denselben visuellen Effekt (kontinuierlicher
// Pixel-Versatz einer Zeichenkette) ohne Zeichensatz-Neudefinition nach,
// das ist optisch aequivalent fuer nicht ueberlappende Monospace-Glyphen.
// Zeichensatz: DIESES Bildschirms eigene Schrift aus dem live
// ausgelesenen Zeichensatz-ROM ($3000, siehe
// assets/intro/font/gdg_logo_presents_scroll_font.png/.json) -- NICHT der
// allgemeine Ingame-Dialogfont (`ddd_ingame_font`), der hier zunaechst
// faelschlich wiederverwendet wurde. Codepunkt-Mapping A-Z/Ä/Ö/Ü nutzt die
// bereits an "PRÄSENTIERT:" verifizierten Zeichencodes (1-26/27-29),
// Ziffern/Interpunktion direkte ASCII-Codes (verifiziert am Doppelpunkt
// in "PRÄSENTIERT:").
//
// Farbwechsel per Disassemblat verifiziert (Routine $38DC): das Original
// haelt eine 41 Byte lange Farbtabelle im Speicher ($5000-$5028) und
// schiebt die Farb-RAM-Zeile JEDEN Tick um eine Bildschirmspalte weiter.
// Der Zeichen-Pixel-Scroll ($3810) laeuft ebenfalls jeden Tick, aber nur um
// **ein Pixel** ($60 ist dort der Pixelzeilenindex 8..1); der Sub-Tick-Zaehler
// `AND #$07` bei $3880 taktet nicht den Scroll, sondern das Nachladen der
// naechsten Text-SPALTE in den Zeichengenerator. Ergebnis wie bisher
// beschrieben -- die Farbe wandert 8x schneller durch die Bildschirmspalten
// als der Text --, der Mechanismus dahinter war aber verdreht (korrigiert
// 2026-08-09, siehe docs/original_intro_animation_tick_measurement.md
// Abschnitt 6/8). Live von einem Nutzer gegen VICE bestaetigt:
// jeder einzelne Buchstabe durchlaeuft waehrend seines langsamen Durchlaufs
// mehrere Farben ("Regenbogen-/LED-Tastatur-Effekt"), die Farbe haengt
// also an der BILDSCHIRMSPALTE + Zeit, NICHT an der Zeichenposition im
// Text (fruehere Fehlannahme in dieser Datei korrigiert). `COLOR_TABLE`
// ist die live ausgelesene Originaltabelle. Die Aufruf-Taktik ist inzwischen
// geklaert: es gibt tatsaechlich keinen IRQ-Hook, weil der ganze Bildschirm
// in einer Polling-Hauptschleife laeuft ($3C2D, per `SYS15391` aus BASIC).
// Deren Durchlaufdauer ist gemessen (20.542 Zyklen = 20,85 ms), damit ist
// `pixels_per_second` = 47,96 kein Schaetzwert mehr -- siehe
// OriginalTiming.INTRO_LOOP_SECONDS.
class OriginalIntroScroller : public Control {
    DDD_CLASS(OriginalIntroScroller, Control)
public:
    inline static const String FONT_ATLAS_PATH = "res://assets/intro/font/gdg_logo_presents_scroll_font.png"_s;
    inline static const String FONT_JSON_PATH = "res://assets/intro/font/gdg_logo_presents_scroll_font.json"_s;
    // Die G64-Laufschrift unter dem Drachenbild (siehe
    // docs/original_edition_comparison.md Abschnitt 12/32) benutzt einen
    // ANDEREN Zeichensatz -- `ddd.dchr`, den Font ihrer eigenen Introengine --
    // und zeichnet ihn in die Multicolor-Bitmap, also mit doppelt breiten
    // Pixeln. Am Live-Screenshot `g64_intro_07.png` nachgemessen und
    // bitgenau gegen den Zeichensatz geprueft: Glyphe 8x8, auf dem Schirm
    // 16x8, Zeichenraster 18 Pixel (16 + 2 Luecke), Farbe weiss, kein
    // Farbwechsel.
    inline static const String G64_FONT_ATLAS_PATH = "res://assets/intro/font/g64_intro_scroll_font.png"_s;
    inline static const String G64_FONT_JSON_PATH = "res://assets/intro/font/g64_intro_scroll_font.json"_s;
    static constexpr Int G64_GLYPH_HORIZONTAL_SCALE = 2;
    static constexpr Int G64_GLYPH_SPACING = 2;
    // Live aus $5000-$5028 ausgelesen (siehe Analyse-Dokument Abschnitt 7):
    // 8 Farbbloecke zu je 5 Zeichen (letzter Block 6), C64-Farbindizes.
    static const TypedArray<Int>& COLOR_TABLE();
    // Farbwerte zu den Indizes aus COLOR_TABLE. Seit 2026-08-15 (Nr. 65) das
    // projektweite dschwen-Profil statt der frueher hier stehenden freihaendigen
    // Naeherung (Index 2 war `0.53, 0, 0` -- reines Rot ohne Gruen-/Blauanteil,
    // ohne Quellenangabe). Die INDIZES bleiben unveraendert: sie sind live aus
    // $5000-$5028 ausgelesen und belegt, nur ihre RGB-Werte waren geraten.
    static const TypedArray<Color>& C64_PALETTE();
    // Der Farbzeiger `$4FFC` beginnt bei 16 (`$3901`) und zaehlt abwaerts; der neue
    // Wert kommt in Spalte 39 dazu.
    static constexpr Int COLOR_START_INDEX = 16;
    static constexpr Int COLOR_LAST_COLUMN = 39;

    String text;
    double pixels_per_second = 40.0;
    bool color_cycle = true;
    Color base_color = Color::WHITE;
    // Zeichensatz dieser Laufschrift. Leer = der oben genannte Font unserer
    // Auflage; die G64-Phase setzt hier ihren eigenen (G64_FONT_*).
    String font_atlas_path;
    String font_json_path;
    // Horizontale Streckung der Glyphe (G64: 2 -- Multicolor-Doppelpixel) und
    // Abstand zwischen zwei Zeichen in Bildschirmpixeln.
    Int glyph_horizontal_scale = 1;
    Int glyph_spacing = 0;
    // Angehalten durch SHIFT (nur G64, `$132B`).
    bool frozen = false;
    // Die Schrift laeuft von rechts in die leere Zeile ein. So weit rechts vom
    // Bildrand beginnt das erste Zeichen.
    Int lead_in_pixels = 0;
    Ref<DddBitmapFont> _font;
    // Zurueckgelegter Weg seit dem Start der Laufschrift.
    double _scrolled_pixels = 0.0;

    OriginalIntroScroller();
    void set_text(String value);
    void set_font_atlas_path(String value);
    void set_font_json_path(String value);
    void _ready() override;
    void _ensure_font();
    Int _advance_width();
    void _process(double delta) override;
    void advance_pixels(double pixels);
    Int text_start_x();
    Int color_index_at(Int column);
    void _draw() override;
    void _draw_glyph(Int codepoint, Int x, Vector2 draw_size, Vector2 glyph_size);
    void _draw_slice(double x, double offset, double width, Rect2 source, Int column);
};

}  // namespace ddd
