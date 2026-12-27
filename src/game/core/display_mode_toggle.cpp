#include "game/core/display_mode_toggle.h"

namespace ddd {

void DisplayModeToggle::_input(Ref<InputEvent> event) {
    if (is_toggle_event(event)) {
        toggle();
        get_viewport()->set_input_as_handled();
    }
}

bool DisplayModeToggle::is_toggle_event(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    Int keycode = key_event->keycode != KEY_NONE ? key_event->keycode : key_event->physical_keycode;
    if (keycode == TOGGLE_KEY) {
        return true;
    }
    return key_event->alt_pressed && (keycode == KEY_ENTER || keycode == KEY_KP_ENTER);
}

Int DisplayModeToggle::next_mode(Int current) {
    if (current == DisplayServer::WINDOW_MODE_FULLSCREEN || current == DisplayServer::WINDOW_MODE_EXCLUSIVE_FULLSCREEN) {
        return DisplayServer::WINDOW_MODE_WINDOWED;
    }
    return DisplayServer::WINDOW_MODE_FULLSCREEN;
}

void DisplayModeToggle::toggle() {
    DisplayServer::window_set_mode(next_mode(DisplayServer::window_get_mode()));
}

static const ClassBinder<DisplayModeToggle> binder_DisplayModeToggle(
    "DisplayModeToggle", "res://scripts/core/display_mode_toggle.gd", [](ClassInfo&) {

    });

}  // namespace ddd
