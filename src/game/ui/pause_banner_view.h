// Uebersetzt aus scripts/ui/pause_banner_view.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class DddBitmapFont;

// Die blinkende "P A U S E"-Anzeige der Pausetaste (`ddd.twna.prg`
// Z. 457-459). Analyse: docs/world_pause_key_analysis.md.
//
// Der Kniff des Originals steckt in zwei Zeilen:
//
//     457 ... PRINT"{90}    P A U S E{13}" ...
//     458 FORI=0TO4:POKE56044+I+I,FNR(15):NEXT:GETU$:IFU$=""GOTO458
//
// `{90}` ist **Schwarz** -- der Text wird auf schwarzem Grund unsichtbar
// gedruckt. Sichtbar wird er erst dadurch, dass Z. 458 den FARBSPEICHER der
// fuenf Buchstabenzellen mit `FNR(15)` beschreibt, also mit 1..15: nie
// Schwarz, aber jedes Mal anders. Die vier Leerzeichen dazwischen bleiben
// schwarz und faerben sich nie mit.
//
// Diese Klasse zeichnet deshalb nur die **fuenf Buchstaben**, jeden in
// seiner eigenen Farbe; der Text selbst steht schwarz im Meldungsfenster,
// genau wie im Original.
//
// Wie die Kartenfaecher des Kasinos ist die Anzeige Inhalt des
// Textfensters und wandert mit jedem `SYS5681` nach oben -- Z. 459 schiebt
// sie mit sieben davon hinaus.
class PauseBannerView : public Control {
    DDD_CLASS(PauseBannerView, Control)
public:
    // Z. 457: die Buchstaben stehen im gedruckten "    P A U S E" auf jeder
    // zweiten Spalte.
    static const TypedArray<String>& LETTERS();
    // Farbspeicherzellen aus Z. 458: `56044+I+I` fuer I=0..4, also 56044 bis
    // 56052. 56044 - 55296 = 748 = 18*40 + 28 -- Bildschirmzeile 18, Spalte 28.
    // Das Meldungsfenster beginnt bei Spalte 24 und Zeile 12: Spalte 4, Zeile 6.
    static constexpr Int FIRST_COLUMN = 4;
    static constexpr Int COLUMN_STEP = 2;
    static constexpr Int LOG_ROW = 6;
    // Senkrechter Versatz des Meldungslogs im Meldungsbereich (wie
    // GamblingTableView): die oberste Logzeile liegt eine Zeichenzeile unter
    // dessen Oberkante.
    static constexpr Int LOG_TOP_ROW = 1;
    // `FNR(15)` = `INT(15*RND(TI)+1)` (Z. 473) -- 1 bis 15, niemals 0.
    static constexpr Int MIN_COLOR_INDEX = 1;
    static constexpr Int MAX_COLOR_INDEX = 15;
    // Ein Durchlauf von Z. 458, am Original gemessen: 7,8 Jiffies bei 60 Hz
    // (3949 gegen 51 Jiffies Grundlinie ueber 500 Durchlaeufe). Siehe
    // docs/world_pause_key_analysis.md Abschnitt 3.
    static constexpr double BLINK_SECONDS = 0.130;

    // Bei `0.0` steht die Anzeige still -- fuer Tests, die den Takt selbst
    // setzen (Muster wie `search_dot_delay_scale`).
    double blink_seconds = BLINK_SECONDS;
    Ref<RandomNumberGenerator> rng;
    TypedArray<Int> _color_indices;
    double _elapsed = 0.0;
    Int _scrolled_rows = 0;
    Ref<DddBitmapFont> _font;

    PauseBannerView();
    void _init();
    void _process(double delta) override;
    void advance(double delta);
    void _roll_colors();
    TypedArray<Int> color_indices();
    Int scrolled_rows();
    void _on_message_log_scrolled();
    void _draw() override;
};

}  // namespace ddd
