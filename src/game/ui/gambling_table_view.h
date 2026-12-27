// Uebersetzt aus scripts/ui/gambling_table_view.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Der Spieltisch des Kasinos von Mubrak: die Kartenfaecher von Spieler und
// Croupier, gezeichnet ueber das Meldungsfenster (ddd.twnj.prg Z. 5000-5020,
// Analyse: docs/gambling_card_game_analysis.md Abschnitt 4).
//
// Die Karten sind im Original **Inhalt des Textfensters** -- mit absoluten
// Cursorpositionen hineingeschrieben, aber von jedem `SYS5681` mit
// hochgescrollt. Genau das macht `_on_message_log_scrolled()` nach: die
// Zeichnung wandert je hochgeschobener Zeile um eine Zeichenzeile nach oben
// und verschwindet oben aus dem (clippenden) Meldungsbereich.
//
// Ein zweiter Punkt aus derselben Zeile: `SPC(n)` versetzt auf dem C64 nur
// den Cursor und druckt KEINE Leerzeichen (am Original gemessen, siehe
// Analyse Abschnitt 0). Der Tisch loescht deshalb nichts -- er zeichnet nur
// dort, wo Karten liegen, und laesst alles andere stehen.
class GamblingTableView : public Control {
    DDD_CLASS(GamblingTableView, Control)
public:
    // Zeilen im zwoelfzeiligen Meldungsfenster (Bildschirmzeilen 14 und 16;
    // Z. 5000 `LEFT$(D$,15+Z+Z)`).
    static constexpr Int PLAYER_CARD_ROW = 2;
    static constexpr Int DEALER_CARD_ROW = 4;
    // Erste Spalte je Seite und Abstand (Z. 5000 `SPC(25-Z+K+K)`, das
    // Meldungsfenster beginnt bei Bildschirmspalte 24).
    static constexpr Int PLAYER_FIRST_COLUMN = 1;
    static constexpr Int DEALER_FIRST_COLUMN = 0;
    static constexpr Int COLUMN_STEP = 2;
    // Senkrechter Versatz des Meldungslogs im Meldungsbereich: die oberste
    // Logzeile liegt eine Zeichenzeile unter dessen Oberkante (PromptLabel).
    static constexpr Int LOG_TOP_ROW = 1;
    // Seiten, wie GamblingConversation.Side sie zaehlt.
    static constexpr Int SIDE_PLAYER = 0;
    static constexpr Int SIDE_DEALER = 1;

    // Gezeichnete Karten in Ausgabereihenfolge: spaetere liegen ueber frueheren,
    // genau wie im Original, wo der Croupier nach dem Spieler zeichnet.
    // Eintraege: {"side": int, "index": int, "value": int, "pip_color": int,
    //             "face_up": bool}
    TypedArray<Dictionary> _cards;
    // Wie viele Zeilen das Meldungsfenster gescrollt hat, seit der Tisch steht.
    Int _scrolled_rows = 0;

    void _init();
    void reset_table();
    void place_card(Int side, Int index, Int value, Int pip_color, bool face_up);
    TypedArray<Dictionary> drawn_cards();
    Int scrolled_rows();
    void _on_message_log_scrolled();
    void _draw() override;
    static Rect2 opaque_area(Vector2 origin);
    static TypedArray<Rect2> join_areas(Vector2 origin, Int index, Int cell);
    void _draw_card(Dictionary card, Int cell);
    Vector2 _card_origin(Int side, Int index, Int cell);
};

}  // namespace ddd
