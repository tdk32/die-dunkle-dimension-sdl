#include "game/locations/skull_keep_combat_playback.h"

#include "game/locations/skull_keep_combat_beat.h"

namespace ddd {

void SkullKeepCombatPlayback::_process(double delta) {
    _clock += delta;
}

// `show_beat`: Callable(SkullKeepCombatBeat). Rueckgabe `false`: der Ort wurde
// waehrenddessen verlassen.
Task<bool> SkullKeepCombatPlayback::play(TypedArray<Ref<SkullKeepCombatBeat>> beats, Callable show_beat) {
    is_running = true;
    _held_key = nullptr;
    _clock = 0.0;
    double due = 0.0;
    for (Int index = 0, index_end = beats.size(); index < index_end; ++index) {
        if (_held_key != nullptr && _only_steps_from(beats, index)) {
            break;
        }
        show_beat.call(beats[index]);
        due += beats[index]->seconds * delay_scale;
        while (_clock < due && !(_held_key != nullptr && _only_steps_from(beats, index))) {
            if (!is_inside_tree()) {
                co_return false;
            }
            co_await get_tree()->process_frame;
        }
    }
    is_running = false;
    co_return true;
}

void SkullKeepCombatPlayback::hold_key(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (is_running && key_event != nullptr && key_event->pressed && !key_event->echo) {
        _held_key = key_event;
    }
}

Ref<InputEvent> SkullKeepCombatPlayback::take_held_key() {
    Ref<InputEvent> event = _held_key;
    _held_key = nullptr;
    return event;
}

bool SkullKeepCombatPlayback::_only_steps_from(TypedArray<Ref<SkullKeepCombatBeat>> beats, Int first) {
    for (Int index = first, index_end = beats.size(); index < index_end; ++index) {
        if (!beats[index]->is_step) {
            return false;
        }
    }
    return true;
}

static const ClassBinder<SkullKeepCombatPlayback> binder_SkullKeepCombatPlayback(
    "SkullKeepCombatPlayback", "res://scripts/locations/skull_keep_combat_playback.gd", [](ClassInfo&) {

    });

}  // namespace ddd
