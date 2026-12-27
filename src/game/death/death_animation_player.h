// Uebersetzt aus scripts/death/death_animation_player.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Die Animation des Todesbildschirms (`ddd.twnr.prg`, Abweichung Nr. 338).
//
//     40   Sprite 1 steht unten, "DU BIST TOT!" im Fenster
//     3021 der Totenkopf blendet ein (vier Farben)
//     3028 Sprite 2 an
//     3040 Sprite 1 steigt, eine Zeile je Schritt der Schlusspassage
//     3046 alle Sprites aus
//     50   der Totenkopf blendet aus, nach jeder Farbe ein Fenstervorschub
//     60   drei Vorschuebe, `FORI=0TO2E3` -- danach geht es zurueck ins Menue
//
// Die Zeitpunkte haengen an den Teilen der Trauermusik
// (`DeathScreenMusicRenderer.section_start_seconds()`), damit Bild und Ton
// zusammenbleiben; die gemessenen Abstaende dazu stehen in
// `data/death/death_animation.json` (tools/extract_death_animation.py).
//
// Ein Zeitplan aus Ereignissen, abgearbeitet von EINEM `Timer`-Kindknoten
// (ein `create_timer()` liefe nach dem Freigeben weiter, Lehre der 95.
// Sitzung). Tests rufen `advance_to()` und brauchen keine Wartezeit.
class DeathAnimationPlayer : public Node {
    DDD_CLASS(DeathAnimationPlayer, Node)
public:
    inline static const String DATA_PATH = "res://data/death/death_animation.json"_s;
    // Eine Fensterzeile (`SYS5681` schiebt um 8 Pixel).
    static constexpr double LINE_HEIGHT = 8.0;
    // Oberste Fensterzeile (Bildschirmzeile 12) im Meldungsbereich, Nr. 499.
    static constexpr double FIRST_LINE_Y = 8.0;

    Signal finished{this, "finished"_s};

    TypedArray<Dictionary> _events;
    Int _next_event = 0;
    double _elapsed = 0.0;
    Ref<Timer> _timer;
    Ref<CanvasItem> _skull;
    Ref<Node2D> _soul;
    Ref<CanvasItem> _bar;
    Ref<Control> _message;
    Dictionary _data;

    static Dictionary load_data(String path = DATA_PATH);
    bool configure(
        Dictionary data, TypedArray<double> section_starts, TypedArray<double> rise_times, Ref<CanvasItem> skull, Ref<Node2D> soul,
        Ref<CanvasItem> bar, Ref<Control> message);
    double total_seconds();
    void start();
    void advance_to(double seconds);
    bool is_finished();
    void _on_timer();
    void _arm_timer();
    void _add(double time, Callable action);
    void _show_start();
    void _schedule_fade_in(double verse_two_start);
    void _schedule_ending(double music_end);
    void _colour_skull(Int colour_index);
    void _show_bar();
    void _raise_soul();
    void _hide_sprites();
    void _scroll_window();
    void _finish();
};

}  // namespace ddd
