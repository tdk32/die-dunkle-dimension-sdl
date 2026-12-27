#include "game/boot/start_menu_controller.h"

#include "game/boot/start_menu_state.h"
#include "game/core/keyboard_layout.h"
#include "game/ui/c64_palette.h"
#include "game/ui/ddd_bitmap_label.h"

namespace ddd {

StartMenuController::StartMenuController() {
    state = make<StartMenuState>();
}

void StartMenuController::_onready() {
    Control::_onready();
    _message_label = cast<DddBitmapLabel>(get_node_or_null("MessageLabel"_s));
    _load_slot_screen = cast<Control>(get_node_or_null("LoadSlotScreen"_s));
    _load_slot_question = cast<DddBitmapLabel>(get_node_or_null("LoadSlotScreen/Question"_s));
    _load_slot_progress = cast<DddBitmapLabel>(get_node_or_null("LoadSlotScreen/Progress"_s));
}

const Color& StartMenuController::LOAD_SLOT_QUESTION_COLOR() {
    static const Color value = C64Palette::COLORS()[7];
    return value;
}

const Color& StartMenuController::LOAD_SLOT_PROGRESS_COLOR() {
    static const Color value = C64Palette::COLORS()[10];
    return value;
}

void StartMenuController::_ready() {
    mouse_filter = Control::MOUSE_FILTER_IGNORE;
    _update_display();
}

void StartMenuController::_unhandled_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    // Waehrend der Ziffernabfrage (prep Z. 134) fuehrt keine andere Taste
    // weiter -- auch N und L nicht, das Original kennt dort keinen Abbruch.
    if (state->awaiting_load_slot) {
        return;
    }
    if (KeyboardLayout::matches(key_event, KEY_N)) {
        select_action(StartMenuState::Action::NEW_GAME);
    } else if (KeyboardLayout::matches(key_event, KEY_L)) {
        select_action(StartMenuState::Action::LOAD_GAME);
    }
}

bool StartMenuController::select_action(Int action) {
    if (!state->begin_action(action)) {
        return false;
    }
    _update_display();
    action_selected.emit(action);
    _consume_input();
    return true;
}

void StartMenuController::show_result(String message) {
    state->finish_action(message);
    _update_display();
}

// Stellt die Speicherplatzfrage aus prep Z. 132; die Ziffer nimmt
// BootController entgegen (siehe BootController._unhandled_input()).
void StartMenuController::show_load_slot_prompt() {
    state->begin_load_slot_prompt();
    _update_display();
}

// prep Z. 136 "LADE SPIELSTAND <n>" -- die Meldung kommt vier Zeilen unter
// die Frage, die dabei stehen bleibt.
void StartMenuController::show_load_slot_message(String message) {
    state->finish_load_slot_prompt(message);
    _update_display();
}

void StartMenuController::set_input_enabled(bool enabled) {
    if (enabled) {
        state->action_in_progress = false;
    } else {
        state->action_in_progress = true;
    }
    _update_display();
}

void StartMenuController::_update_display() {
    bool slot_screen = state->load_slot_screen_visible;
    if (_message_label != nullptr) {
        _message_label->set_text(slot_screen ? ""_s : state->message);
    }
    if (_load_slot_screen != nullptr) {
        _load_slot_screen->visible = slot_screen;
    }
    if (_load_slot_question != nullptr) {
        _load_slot_question->set_font_color(LOAD_SLOT_QUESTION_COLOR());
        _load_slot_question->set_text(StartMenuState::LOAD_SLOT_PROMPT_MESSAGE);
    }
    if (_load_slot_progress != nullptr) {
        _load_slot_progress->set_font_color(LOAD_SLOT_PROGRESS_COLOR());
        _load_slot_progress->set_text(state->awaiting_load_slot ? ""_s : state->message);
    }
}

void StartMenuController::_consume_input() {
    Ref<Viewport> viewport = get_viewport();
    if (viewport != nullptr) {
        viewport->set_input_as_handled();
    }
}

static const ClassBinder<StartMenuController> binder_StartMenuController(
    "StartMenuController", "res://scripts/boot/start_menu_controller.gd",
    [](ClassInfo& c) { c.field("state", &StartMenuController::state); });

}  // namespace ddd
