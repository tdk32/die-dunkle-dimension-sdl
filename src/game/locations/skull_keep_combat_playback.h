// Uebersetzt aus scripts/locations/skull_keep_combat_playback.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class SkullKeepCombatBeat;

// Spielt die Bilder eines Kampfzuges nacheinander ab (Abweichung Nr. 508).
// Der Zug ist da laengst gerechnet; hier vergeht nur Zeit.
//
// Z. 1000 leert den Tastaturpuffer vor dem Zug der Waechter, danach sammelt er
// wieder: eine Taste waehrend ihres Zuges gilt gleich nach dem Zug. Laufen nur
// noch Schritte, wartet sie nicht darauf.
class SkullKeepCombatPlayback : public Node {
    DDD_CLASS(SkullKeepCombatPlayback, Node)
public:
    // `0.0` laesst alles ohne `await` durchlaufen.
    double delay_scale = 1.0;
    bool is_running = false;
    double _clock = 0.0;
    Ref<InputEvent> _held_key;

    void _process(double delta) override;
    Task<bool> play(TypedArray<Ref<SkullKeepCombatBeat>> beats, Callable show_beat);
    void hold_key(Ref<InputEvent> event);
    Ref<InputEvent> take_held_key();
    bool _only_steps_from(TypedArray<Ref<SkullKeepCombatBeat>> beats, Int first);
};

}  // namespace ddd
