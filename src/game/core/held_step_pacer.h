// Uebersetzt aus scripts/core/held_step_pacer.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Gehaltene Richtungstaste: das Original laeuft weiter (Nr. 536).
//
// `ddd.prep` und fast jeder Ortstreiber setzen `POKE650,255`; damit wiederholt der KERNAL alle
// Tasten, und wer eine Richtung haelt, macht Schritt um Schritt. Wie schnell,
// bestimmt nicht die Wiederholrate (alle 4/60 s), sondern die Dauer eines
// Zuges -- sie ist je Ort gemessen und steht in STEP_TIMES_PATH.
//
// Der Pacer macht aus dem Wiederholereignis des Betriebssystems genau dann
// einen Tastendruck, wenn der vorige Schritt so lange her ist wie im
// Original. Alle uebrigen Wiederholungen verfallen: es gibt keinen Nachlauf
// nach dem Loslassen. Andere Tasten als die vier Richtungen wiederholen sich
// nicht.
class HeldStepPacer : public RefCounted {
    DDD_CLASS(HeldStepPacer, RefCounted)
public:
    inline static const String STEP_TIMES_PATH = "res://data/locations/held_key_step_times.json"_s;
    static const TypedArray<String>& DIRECTION_ACTIONS();
    // Kommt die Wiederholung hoechstens so spaet, zaehlt der naechste Schritt ab
    // dem Sollzeitpunkt -- sonst liefe die Figur um das Raster der Wiederholungen
    // langsamer als im Original.
    static constexpr Int ECHO_GRID_MSEC = 50;

    // Fuer Tests ersetzbar.
    Callable clock;
    Dictionary _place;
    String _held_action;
    Int _due_msec = 0;
    Int _step_msec = 0;

    HeldStepPacer();
    void _init(String place_id = ""_s);
    void load_place(String place_id);
    double step_seconds(String action);
    Ref<InputEvent> filter(Ref<InputEvent> event);
    void note_press(Ref<InputEvent> event);
    void restart();
    String _direction_action(Ref<InputEvent> event);
};

}  // namespace ddd
