#include "game/boot/start_menu_state.h"

namespace ddd {

bool StartMenuState::begin_action(Int action) {
    if (action_in_progress || action == Action::NONE) {
        return false;
    }
    selected_action = action;
    action_in_progress = true;
    message = ""_s;
    return true;
}

void StartMenuState::finish_action(String result_message) {
    action_in_progress = false;
    awaiting_load_slot = false;
    load_slot_screen_visible = false;
    message = result_message;
}

// Z. 132: die Frage steht, bis eine Ziffer kommt. `action_in_progress`
// bleibt dabei gesetzt -- die Ladeaktion laeuft ja bereits.
void StartMenuState::begin_load_slot_prompt() {
    awaiting_load_slot = true;
    load_slot_screen_visible = true;
    message = LOAD_SLOT_PROMPT_MESSAGE;
}

void StartMenuState::finish_load_slot_prompt(String result_message) {
    awaiting_load_slot = false;
    message = result_message;
}

void StartMenuState::reset() {
    selected_action = Action::NONE;
    action_in_progress = false;
    awaiting_load_slot = false;
    load_slot_screen_visible = false;
    message = ""_s;
}

static const ClassBinder<StartMenuState> binder_StartMenuState(
    "StartMenuState", "res://scripts/boot/start_menu_state.gd", [](ClassInfo& c) {
        c.field("awaiting_load_slot", &StartMenuState::awaiting_load_slot);
        c.method("reset", &StartMenuState::reset);
    });

}  // namespace ddd
