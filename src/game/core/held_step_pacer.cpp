#include "game/core/held_step_pacer.h"

namespace ddd {

HeldStepPacer::HeldStepPacer() {
    clock = Callable(&Time::get_ticks_msec);
}

const TypedArray<String>& HeldStepPacer::DIRECTION_ACTIONS() {
    static const TypedArray<String> value = array_of<String>({"ui_up"_s, "ui_down"_s, "ui_left"_s, "ui_right"_s});
    return value;
}

void HeldStepPacer::_init(String place_id) {
    if (!place_id.is_empty()) {
        load_place(place_id);
    }
}

void HeldStepPacer::load_place(String place_id) {
    Variant parsed = JSON::parse_string(FileAccess::get_file_as_string(STEP_TIMES_PATH));
    Dictionary places = is<Dictionary>(parsed) ? parsed.to<Dictionary>().get("places"_s, Dictionary()).to<Dictionary>() : Dictionary();
    _place = places.get(place_id, Dictionary()).to<Dictionary>();
    if (_place.is_empty()) {
        push_error("HeldStepPacer: kein Lauftempo fuer '%s'."_s % place_id);
    }
}

double HeldStepPacer::step_seconds(String action) {
    if (action != "ui_up"_s && _place.has("turn_seconds"_s)) {
        return to_float(_place["turn_seconds"_s]);
    }
    return to_float(_place.get("step_seconds"_s, 0.0));
}

// Das Ereignis, wie es die Eingabeschleife sehen soll: ein Druck unveraendert,
// eine faellige Wiederholung als Druck, jede andere Wiederholung als `null`.
Ref<InputEvent> HeldStepPacer::filter(Ref<InputEvent> event) {
    if (!event->is_echo()) {
        note_press(event);
        return event;
    }
    String action = _direction_action(event);
    if (action.is_empty() || action != _held_action || _step_msec <= 0) {
        return nullptr;
    }
    Int now = clock.call().to<Int>();
    if (now < _due_msec) {
        return nullptr;
    }
    _due_msec = (now - _due_msec <= ECHO_GRID_MSEC ? _due_msec : now) + _step_msec;
    Ref<InputEventKey> press = cast<InputEventKey>(event->duplicate());
    press->echo = false;
    return press;
}

// Merkt sich einen Tastendruck als Beginn eines Schrittes.
void HeldStepPacer::note_press(Ref<InputEvent> event) {
    if (!event->is_pressed()) {
        return;
    }
    _held_action = _direction_action(event);
    _step_msec = roundi(step_seconds(_held_action) * 1000.0);
    restart();
}

// Der naechste Schritt zaehlt ab jetzt -- nach einem Zug, der laenger dauert
// als ein einfacher Schritt (Galopp).
void HeldStepPacer::restart() {
    _due_msec = to_int(clock.call()) + _step_msec;
}

String HeldStepPacer::_direction_action(Ref<InputEvent> event) {
    for (String action : DIRECTION_ACTIONS()) {
        if (event->is_action(action)) {
            return action;
        }
    }
    return ""_s;
}

static const ClassBinder<HeldStepPacer> binder_HeldStepPacer("HeldStepPacer", "res://scripts/core/held_step_pacer.gd", [](ClassInfo& c) {
    c.field("clock", &HeldStepPacer::clock);
    c.method("step_seconds", &HeldStepPacer::step_seconds);
});

}  // namespace ddd
