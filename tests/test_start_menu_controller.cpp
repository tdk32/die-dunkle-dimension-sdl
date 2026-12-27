// Uebersetzt aus tests/test_start_menu_controller.gd
#include "tests/suite.h"

#include "game/boot/start_menu_controller.h"
#include "game/boot/start_menu_state.h"
#include "game/ui/c64_palette.h"
#include "game/ui/ddd_bitmap_label.h"

namespace ddd {

class TestStartMenuController : public McpTestSuite {
    DDD_CLASS(TestStartMenuController, McpTestSuite)
public:
    String suite_name() override;
    Ref<StartMenuController> _load_menu();
    Ref<InputEventKey> _event(Int key, bool echo = false);
    void test_new_and_load_keys_select_actions();
    void test_invalid_key_and_echo_are_ignored();
    void test_only_one_action_can_run();
    void test_load_slot_prompt_replaces_the_menu();
    void test_failed_load_brings_the_menu_back();
};

String TestStartMenuController::suite_name() {
    return "start_menu_controller"_s;
}

Ref<StartMenuController> TestStartMenuController::_load_menu() {
    Ref<PackedScene> packed = cast<PackedScene>(load("res://scenes/boot/start_menu.tscn"_s));
    Ref<StartMenuController> menu = cast<StartMenuController>(packed->instantiate());
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(menu);
    return menu;
}

Ref<InputEventKey> TestStartMenuController::_event(Int key, bool echo) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = key;
    event->physical_keycode = key;
    event->pressed = true;
    event->echo = echo;
    return event;
}

void TestStartMenuController::test_new_and_load_keys_select_actions() {
    Ref<StartMenuController> menu = _load_menu();
    menu->_unhandled_input(_event(KEY_N));
    assert_eq(menu->state->selected_action, StartMenuState::Action::NEW_GAME);
    menu->state->reset();
    menu->_unhandled_input(_event(KEY_L));
    assert_eq(menu->state->selected_action, StartMenuState::Action::LOAD_GAME);
    menu->queue_free();
}

void TestStartMenuController::test_invalid_key_and_echo_are_ignored() {
    Ref<StartMenuController> menu = _load_menu();
    menu->_unhandled_input(_event(KEY_SPACE));
    menu->_unhandled_input(_event(KEY_N, true));
    assert_eq(menu->state->selected_action, StartMenuState::Action::NONE);
    menu->queue_free();
}

void TestStartMenuController::test_only_one_action_can_run() {
    Ref<StartMenuController> menu = _load_menu();
    TypedArray<Int> actions;
    menu->action_selected.connect(lambda(this, [=, this](Int action) mutable -> void { actions.append(action); }));
    menu->_unhandled_input(_event(KEY_L));
    menu->_unhandled_input(_event(KEY_L));
    assert_eq(actions.size(), 1);
    menu->queue_free();
}

// prep Z. 130-136 (G64, am Emulator gemessen): das Menue verschwindet bis auf
// die Titelleiste, die Frage steht zwischen zwei Kriegern auf Zeile 12, die
// Lademeldung auf Zeile 16.
void TestStartMenuController::test_load_slot_prompt_replaces_the_menu() {
    Ref<StartMenuController> menu = _load_menu();
    Ref<Control> screen = cast<Control>(menu->get_node("LoadSlotScreen"_s));
    Ref<DddBitmapLabel> question = cast<DddBitmapLabel>(menu->get_node("LoadSlotScreen/Question"_s));
    Ref<DddBitmapLabel> progress = cast<DddBitmapLabel>(menu->get_node("LoadSlotScreen/Progress"_s));
    Ref<DddBitmapLabel> message = cast<DddBitmapLabel>(menu->get_node("MessageLabel"_s));
    assert_false(screen->visible);
    menu->_unhandled_input(_event(KEY_L));
    menu->show_load_slot_prompt();
    assert_true(screen->visible);
    assert_eq(cast<Control>(menu->get_node("LoadSlotScreen/Cover"_s))->position.y, 16.0);
    assert_eq(question->text, StartMenuState::LOAD_SLOT_PROMPT_MESSAGE);
    assert_eq(question->position.y, 96.0);
    assert_eq(question->font_color, C64Palette::COLORS()[7]);
    assert_eq(progress->text, ""_s);
    assert_eq(message->text, ""_s);
    menu->show_load_slot_message("LADE SPIELSTAND 5"_s);
    assert_true(screen->visible);
    assert_eq(progress->text, "LADE SPIELSTAND 5"_s);
    assert_eq(progress->position, Vector2(80.0, 128.0));
    assert_eq(progress->font_color, C64Palette::COLORS()[10]);
    assert_eq(message->text, ""_s);
    menu->queue_free();
}

void TestStartMenuController::test_failed_load_brings_the_menu_back() {
    Ref<StartMenuController> menu = _load_menu();
    menu->_unhandled_input(_event(KEY_L));
    menu->show_load_slot_prompt();
    menu->show_load_slot_message("LADE SPIELSTAND 5"_s);
    menu->show_result("KEIN SPIELSTAND."_s);
    assert_false(cast<Control>(menu->get_node("LoadSlotScreen"_s))->visible);
    assert_eq(cast<DddBitmapLabel>(menu->get_node("MessageLabel"_s))->text, "KEIN SPIELSTAND."_s);
    menu->queue_free();
}

static const ClassBinder<TestStartMenuController> binder_TestStartMenuController(
    "TestStartMenuController", "res://tests/test_start_menu_controller.gd", [](ClassInfo& c) {
        c.test("test_new_and_load_keys_select_actions", &TestStartMenuController::test_new_and_load_keys_select_actions);
        c.test("test_invalid_key_and_echo_are_ignored", &TestStartMenuController::test_invalid_key_and_echo_are_ignored);
        c.test("test_only_one_action_can_run", &TestStartMenuController::test_only_one_action_can_run);
        c.test("test_load_slot_prompt_replaces_the_menu", &TestStartMenuController::test_load_slot_prompt_replaces_the_menu);
        c.test("test_failed_load_brings_the_menu_back", &TestStartMenuController::test_failed_load_brings_the_menu_back);
    });

}  // namespace ddd
