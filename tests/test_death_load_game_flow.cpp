// Uebersetzt aus tests/test_death_load_game_flow.gd
#include "tests/suite.h"

#include "game/boot/start_menu_state.h"
#include "game/character/character_data.h"
#include "game/core/boot.h"
#include "game/core/game_state.h"
#include "game/death/death_cause_data.h"
#include "game/death/death_state.h"
#include "game/savegame/save_game_operation_result.h"
#include "game/savegame/save_game_repository.h"
#include "game/savegame/save_load_controller.h"

namespace ddd {

// Prueft "L" (Spiel laden) nach Tod (siehe docs/death_return_to_title_flow.md
// Abschnitt "Laden nach Tod"): gespeicherter Zustand wird geladen, der
// Todeszustand wird NICHT uebernommen, Intro/Charaktererstellung werden
// uebersprungen, "KEIN SPIELSTAND." bleibt unveraendert erhalten.
class TestDeathLoadGameFlow : public McpTestSuite {
    DDD_CLASS(TestDeathLoadGameFlow, McpTestSuite)
public:
    inline static const String BASE_DIR = "user://death_load_flow_test"_s;

    String suite_name() override;
    void _remove(String path);
    void _clean();
    Ref<GameStateData> _saved_state(String name = "GERETTET"_s);
    Ref<BootController> _boot();
    void _press_slot_digit(Ref<BootController> boot, Int key);
    Ref<BootController> _boot_with_intro_already_shown();
    void test_load_after_death_restores_save_and_resets_death_state();
    void test_load_without_save_after_death_keeps_start_menu_active();
};

String TestDeathLoadGameFlow::suite_name() {
    return "death_load_game_flow"_s;
}

void TestDeathLoadGameFlow::_remove(String path) {
    if (FileAccess::file_exists(path)) {
        DirAccess::remove_absolute(ProjectSettings::globalize_path(path));
    }
}

void TestDeathLoadGameFlow::_clean() {
    _remove("%s/slot_1.json"_s % BASE_DIR);
    _remove("%s/slot_1.json.bak"_s % BASE_DIR);
    _remove("%s/slot_1.json.tmp"_s % BASE_DIR);
}

Ref<GameStateData> TestDeathLoadGameFlow::_saved_state(String name) {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = name;
    state->character->vitality = 77;
    state->character->vitality_max = 99;
    state->character->gold = 500;
    state->player_map_position = Vector2i(79, 49);
    return state;
}

Ref<BootController> TestDeathLoadGameFlow::_boot() {
    Ref<PackedScene> packed =
        cast<PackedScene>(ResourceLoader::load("res://scenes/boot/boot.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    Ref<BootController> boot = cast<BootController>(packed->instantiate());
    boot->change_scene_on_start = false;
    boot->save_load_controller->repository = make<SaveGameRepository>(BASE_DIR);
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(boot);
    return boot;
}

// Die Ziffer, die seit dem 2026-08-20 vor jedem Laden kommen muss
// (prep Z. 134, siehe BootController._prompt_load_slot()). Ohne sie bleibt
// der Ladevorgang in der Abfrage stehen.
void TestDeathLoadGameFlow::_press_slot_digit(Ref<BootController> boot, Int key) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = key;
    event->physical_keycode = key;
    event->pressed = true;
    boot->_unhandled_input(event);
}

// Markiert das Intro als bereits gezeigt, BEVOR boot.tscn instanziiert wird
// (siehe docs/boot_state_order_correction.md) -- entspricht dem realen
// Ablauf: das Intro lief beim allerersten Programmstart, ein Tod passiert
// immer erst danach.
Ref<BootController> TestDeathLoadGameFlow::_boot_with_intro_already_shown() {
    Ref<SceneTree> tree = cast<SceneTree>(Engine::get_main_loop());
    Ref<GameStateData> existing = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        existing->has_shown_boot_intro = true;
    }
    return _boot();
}

void TestDeathLoadGameFlow::test_load_after_death_restores_save_and_resets_death_state() {
    _clean();
    Ref<SaveLoadController> save_controller = make<SaveLoadController>();
    save_controller->repository = make<SaveGameRepository>(BASE_DIR);
    assert_true(save_controller->save_game(_saved_state())->success);
    Ref<BootController> boot = _boot_with_intro_already_shown();
    Ref<GameStateData> state = boot->_get_game_state();
    state->reset_for_tests();
    state->begin_new_game();
    state->character->character_name = "STIRBT"_s;
    state->character->vitality = 0;
    state->request_death(DeathCauseData::Cause::MONSTER, "TROLL"_s);
    assert_true(state->death_state->is_dead());
    boot->_on_start_action_selected(StartMenuState::Action::LOAD_GAME);
    assert_true(boot->awaiting_load_slot, "erst kommt die Speicherplatzfrage"_s);
    // Der Spielstand oben liegt auf dem Vorgabeplatz 1.
    _press_slot_digit(boot, KEY_1);
    assert_true(boot->restore_success);
    assert_eq(state->character->character_name, "GERETTET"_s, "gespeicherter Zustand muss geladen werden"_s);
    assert_eq(state->player_map_position, Vector2i(79, 49), "gespeicherte Position muss wiederhergestellt werden"_s);
    assert_true(state->death_state->is_alive(), "Todeszustand darf nicht in den geladenen Lauf uebernommen werden"_s);
    assert_eq(state->death_state->cause, DeathCauseData::Cause::NONE);
    assert_eq(state->death_state->last_death_result, Variant());
    // Direkter Szenenwechsel zur Weltkarte -- Intro/Charaktererstellung
    // werden beim Laden uebersprungen (siehe
    // docs/load_game_boot_flow.md).
    assert_eq(boot->requested_target_scene_path, BootController::WORLD_MAP_SCENE_PATH);
    boot->queue_free();
    _clean();
}

void TestDeathLoadGameFlow::test_load_without_save_after_death_keeps_start_menu_active() {
    _clean();
    Ref<BootController> boot = _boot_with_intro_already_shown();
    Ref<GameStateData> state = boot->_get_game_state();
    state->reset_for_tests();
    boot->_on_start_action_selected(StartMenuState::Action::LOAD_GAME);
    _press_slot_digit(boot, KEY_1);
    assert_false(boot->restore_success);
    assert_eq(boot->blocked_reason, "slot_missing"_s);
    assert_eq(boot->_message_for_failure(boot->blocked_reason), "KEIN SPIELSTAND."_s);
    assert_eq(boot->boot_state, BootController::BootState::START_MENU, "Startmenue muss aktiv bleiben"_s);
    // "N" bleibt weiterhin moeglich, obwohl "L" gerade fehlgeschlagen ist.
    // Fuehrt originalgetreu direkt zur Charaktererstellung (Intro lief
    // bereits, siehe _boot_with_intro_already_shown()).
    boot->_on_start_action_selected(StartMenuState::Action::NEW_GAME);
    assert_eq(boot->requested_target_scene_path, BootController::CHARACTER_CREATION_SCENE_PATH);
    boot->queue_free();
    _clean();
}

static const ClassBinder<TestDeathLoadGameFlow> binder_TestDeathLoadGameFlow(
    "TestDeathLoadGameFlow", "res://tests/test_death_load_game_flow.gd", [](ClassInfo& c) {
        c.test(
            "test_load_after_death_restores_save_and_resets_death_state",
            &TestDeathLoadGameFlow::test_load_after_death_restores_save_and_resets_death_state);
        c.test(
            "test_load_without_save_after_death_keeps_start_menu_active",
            &TestDeathLoadGameFlow::test_load_without_save_after_death_keeps_start_menu_active);
    });

}  // namespace ddd
