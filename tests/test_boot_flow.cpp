// Uebersetzt aus tests/test_boot_flow.gd
#include "tests/suite.h"

#include "game/boot/boot_debug_formatter.h"
#include "game/boot/start_menu_state.h"
#include "game/core/boot.h"
#include "game/core/game_state.h"

namespace ddd {

class TestBootFlow : public McpTestSuite {
    DDD_CLASS(TestBootFlow, McpTestSuite)
public:
    String suite_name() override;
    Ref<GameStateData> _autoload_state();
    void _mark_intro_already_shown();
    Ref<BootController> _boot();
    void _press(Ref<BootController> boot, Int key, bool echo = false);
    void test_fresh_boot_requests_intro_scene_exactly_once();
    void test_new_game_after_intro_already_shown_requests_character_creation_once();
    void test_f3_overlay_contains_boot_diagnostics();
    void test_echo_and_invalid_keys_do_not_transition();
};

String TestBootFlow::suite_name() {
    return "boot_flow"_s;
}

Ref<GameStateData> TestBootFlow::_autoload_state() {
    return cast<GameStateData>(cast<SceneTree>(Engine::get_main_loop())->root->get_node_or_null("GameState"_s));
}

// Originalgetreue Reihenfolge (siehe docs/boot_state_order_correction.md):
// das Intro laeuft nur einmal pro Anwendungslaufzeit, VOR dem Startmenue.
// Tests, die gezielt das Startmenue selbst pruefen, setzen dieses Flag
// vorab, um den Intro-Umweg zu simulieren-bereits-gezeigt.
void TestBootFlow::_mark_intro_already_shown() {
    Ref<GameStateData> state = _autoload_state();
    if (state != nullptr) {
        state->has_shown_boot_intro = true;
    }
}

Ref<BootController> TestBootFlow::_boot() {
    Ref<PackedScene> packed =
        cast<PackedScene>(ResourceLoader::load("res://scenes/boot/boot.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    Ref<BootController> boot = cast<BootController>(packed->instantiate());
    boot->change_scene_on_start = false;
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(boot);
    return boot;
}

void TestBootFlow::_press(Ref<BootController> boot, Int key, bool echo) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = key;
    event->physical_keycode = key;
    event->pressed = true;
    event->echo = echo;
    boot->_unhandled_input(event);
}

void TestBootFlow::test_fresh_boot_requests_intro_scene_exactly_once() {
    Ref<GameStateData> state = _autoload_state();
    assert_true(state != nullptr, "GameState-Autoload ist nicht verfuegbar"_s);
    state->has_shown_boot_intro = false;
    Ref<BootController> boot = _boot();
    assert_eq(boot->boot_state, BootController::BootState::INTRO);
    assert_eq(boot->requested_target_scene_path, BootController::INTRO_SCENE_PATH);
    assert_eq(boot->transition_count, 1);
    boot->queue_free();
}

void TestBootFlow::test_new_game_after_intro_already_shown_requests_character_creation_once() {
    _mark_intro_already_shown();
    Ref<BootController> boot = _boot();
    assert_eq(boot->boot_state, BootController::BootState::START_MENU);
    _press(boot, KEY_N);
    _press(boot, KEY_N);
    assert_eq(boot->requested_target_scene_path, BootController::CHARACTER_CREATION_SCENE_PATH);
    assert_eq(boot->transition_count, 1);
    assert_eq(boot->selected_start_action, StartMenuState::Action::NEW_GAME);
    boot->queue_free();
}

void TestBootFlow::test_f3_overlay_contains_boot_diagnostics() {
    _mark_intro_already_shown();
    Ref<BootController> boot = _boot();
    _press(boot, KEY_F3);
    assert_true(boot->debug_overlay->visible);
    assert_contains(boot->get_debug_text(), "boot_state"_s);
    assert_contains(boot->get_debug_text(), "save_exists"_s);
    assert_contains(boot->get_debug_text(), "letzter SaveGameOperationResult"_s);
    Ref<GameStateData> game_state = cast<GameStateData>(cast<SceneTree>(Engine::get_main_loop())->root->get_node("GameState"_s));
    game_state->boot_debug = dict({{"boot_state"_s, "RUNNING"_s}, {"restore_success"_s, true}, {"used_backup"_s, true}});
    String runtime_debug = BootDebugFormatter::format_block(game_state);
    assert_contains(runtime_debug, "boot_state: RUNNING"_s);
    assert_contains(runtime_debug, "restore_success: true"_s);
    assert_contains(runtime_debug, "used_backup: true"_s);
    boot->queue_free();
}

void TestBootFlow::test_echo_and_invalid_keys_do_not_transition() {
    _mark_intro_already_shown();
    Ref<BootController> boot = _boot();
    assert_eq(boot->transition_count, 0);
    _press(boot, KEY_N, true);
    _press(boot, KEY_SPACE);
    assert_eq(boot->transition_count, 0);
    boot->queue_free();
}

static const ClassBinder<TestBootFlow> binder_TestBootFlow("TestBootFlow", "res://tests/test_boot_flow.gd", [](ClassInfo& c) {
    c.test("test_fresh_boot_requests_intro_scene_exactly_once", &TestBootFlow::test_fresh_boot_requests_intro_scene_exactly_once);
    c.test(
        "test_new_game_after_intro_already_shown_requests_character_creation_once",
        &TestBootFlow::test_new_game_after_intro_already_shown_requests_character_creation_once);
    c.test("test_f3_overlay_contains_boot_diagnostics", &TestBootFlow::test_f3_overlay_contains_boot_diagnostics);
    c.test("test_echo_and_invalid_keys_do_not_transition", &TestBootFlow::test_echo_and_invalid_keys_do_not_transition);
});

}  // namespace ddd
