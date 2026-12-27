// Uebersetzt aus scripts/boot/original_intro_twinkle_star.gd
#pragma once

#include "engine/engine.h"
#include "game/core/original_timing.h"

namespace ddd {

// Wandernder Einzelstern der Phase GDG_LOGO_PRESENTS (siehe
// docs/original_intro_gdg_logo_presents_screen_analysis.md Abschnitt 6 --
// per Disassemblat verifiziert, Routine $3A25, Dispatcher-Zaehler $4FF8).
// Original-Algorithmus: EIN Stern gleichzeitig, alle 12 Ticks einen Schritt
// weiter durch 4 Symbol-Frames ($3C -> $3E -> $25 -> $2F), danach geloescht
// ($20) und an neuer Zufallsposition neu begonnen. Positionswahl im Original
// nutzt Rasterzeile ($D012) + System-Jiffy-Clock ($A2) als Zufallsquelle --
// hardwaretiming-abhaengig und in Godot nicht bit-identisch reproduzierbar;
// hier durch Godot-eigenen RNG ersetzt (Verhalten, nicht exakte Bytefolge,
// nachgebildet).
//
// Ein "Tick" ist KEIN Jiffy, sondern ein Durchlauf der Polling-Hauptschleife
// $3C2D (siehe OriginalTiming.INTRO_LOOP_SECONDS und
// docs/original_intro_animation_tick_measurement.md). 12 x 20,85 ms =
// 0,250 s; der volle Zwinkerzyklus (5 Schritte) dauert 1,251 s. Stand bis
// 2026-08-09 auf 0,24 s aus der falschen Annahme "12 Jiffies bei 50 Hz".
class OriginalIntroTwinkleStar : public Control {
    DDD_CLASS(OriginalIntroTwinkleStar, Control)
public:
    static constexpr double TICK_INTERVAL_SEC = 12.0 * OriginalTiming::INTRO_LOOP_SECONDS;
    static constexpr Int CELL_SIZE = 8;
    static const TypedArray<String>& FRAME_PATHS();
    // Nur leere Zellen kommen in Frage (`$3A3F` fragt $20 und $60 ab). Trifft der
    // Wurf Text, Kugeln oder Kasten, bleibt es bis zum naechsten Schritt dunkel.
    inline static const String FREE_CELLS_JSON_PATH = "res://data/intro/gdg_logo_presents_free_cells.json"_s;
    // `$3A34`: Zeiger $0400-$07FF, also auch die 24 Byte hinter dem Schirm.
    static constexpr Int SCREEN_BYTES = 1024;
    static constexpr Int COLUMNS = 40;

    TypedArray<Ref<Texture2D>> _frames;
    Ref<Timer> _timer;
    Int _frame_index = 0;
    Vector2i _cell = Vector2i::ZERO;
    Ref<RandomNumberGenerator> _rng;
    Array _free_rows;

    OriginalIntroTwinkleStar();
    void _ready() override;
    void start();
    void stop();
    void _on_tick();
    bool try_cell(Int offset);
    static Array load_free_rows();
    void _draw() override;
};

}  // namespace ddd
