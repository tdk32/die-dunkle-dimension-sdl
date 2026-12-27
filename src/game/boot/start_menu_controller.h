// Uebersetzt aus scripts/boot/start_menu_controller.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class DddBitmapLabel;
class StartMenuState;

class StartMenuController : public Control {
    DDD_CLASS(StartMenuController, Control)
public:
    // prep Z. 132 druckt die Frage in {9E} (Gelb), Z. 136 die Meldung in {96}
    // (Hellrot).
    static const Color& LOAD_SLOT_QUESTION_COLOR();
    static const Color& LOAD_SLOT_PROGRESS_COLOR();

    Signal action_selected{this, "action_selected"_s};  // action

    Ref<StartMenuState> state;
    Ref<DddBitmapLabel> _message_label;
    Ref<Control> _load_slot_screen;
    Ref<DddBitmapLabel> _load_slot_question;
    Ref<DddBitmapLabel> _load_slot_progress;

    StartMenuController();
    void _onready() override;
    void _ready() override;
    void _unhandled_input(Ref<InputEvent> event) override;
    bool select_action(Int action);
    void show_result(String message);
    void show_load_slot_prompt();
    void show_load_slot_message(String message);
    void set_input_enabled(bool enabled);
    void _update_display();
    void _consume_input();
};

}  // namespace ddd
