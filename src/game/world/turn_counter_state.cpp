#include "game/world/turn_counter_state.h"

namespace ddd {

void TurnCounterState::set_turns(Int value) {
    turns = clampi(value, 0, MAX_TURNS);
}

// Der Wert, den `PEEK(49208)` waehrend des gerade laufenden Zuges liefert.
// `SYS5440` steht im Rundenkopf VOR jeder Pruefung (twna Z. 4, twnm/twnp
// Z. 100), der laufende Zug ist dort also schon mitgezaehlt -- siehe
// [[reference_turn_counter_phase]] und Abweichung Nr. 68.
Int TurnCounterState::current_turn_number() {
    return mini(turns + 1, MAX_TURNS);
}

void TurnCounterState::advance() {
    set_turns(turns + 1);
}

void TurnCounterState::reset() {
    set_turns(0);
}

Dictionary TurnCounterState::to_dictionary() {
    return dict({{"turns"_s, turns}});
}

Ref<TurnCounterState> TurnCounterState::from_dictionary(Dictionary data) {
    Ref<TurnCounterState> state = make<TurnCounterState>();
    if (true) {
        state->set_turns(to_int(data.get("turns"_s, 0)));
    }
    return state;
}

static const ClassBinder<TurnCounterState> binder_TurnCounterState(
    "TurnCounterState", "res://scripts/world/turn_counter_state.gd", [](ClassInfo& c) {
        c.property(
            "turns", [](Object* o) { return Variant(static_cast<TurnCounterState*>(o)->turns); },
            [](Object* o, const Variant& v) { static_cast<TurnCounterState*>(o)->set_turns(v.to<Int>()); });
        c.method("reset", &TurnCounterState::reset);
    });

}  // namespace ddd
