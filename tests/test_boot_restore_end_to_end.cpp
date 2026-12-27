// Uebersetzt aus tests/test_boot_restore_end_to_end.gd
#include "tests/suite.h"

#include "game/boot/original_intro_controller.h"
#include "game/boot/start_menu_controller.h"
#include "game/boot/start_menu_state.h"
#include "game/character/character_data.h"
#include "game/core/boot.h"
#include "game/core/game_state.h"
#include "game/savegame/save_game_operation_result.h"
#include "game/savegame/save_game_repository.h"
#include "game/savegame/save_load_controller.h"

namespace ddd {

class TestBootRestoreEndToEnd : public McpTestSuite {
    DDD_CLASS(TestBootRestoreEndToEnd, McpTestSuite)
public:
    inline static const String BASE_DIR = "user://boot_restore_e2e_test"_s;

    String suite_name() override;
    void _clean();
    Ref<GameStateData> _autoload_state();
    void _mark_intro_already_shown();
    Ref<BootController> _boot();
    void _press(Ref<BootController> boot, Int key);
    void test_fresh_boot_requests_intro_before_any_menu();
    void test_intro_finish_returns_to_boot_scene_which_then_shows_start_menu();
    void test_new_game_at_start_menu_goes_directly_to_character_creation();
    void test_loaded_game_skips_intro_and_character_creation();
    void _clean_slot(Int slot);
    void _save_to_slot(Int slot, Vector2i position);
    void test_load_key_asks_for_the_slot_instead_of_loading();
    void test_slot_prompt_ignores_every_key_but_a_digit();
    void test_chosen_digit_loads_exactly_that_slot();
    void test_empty_slot_reports_the_original_failure_message();
};

String TestBootRestoreEndToEnd::suite_name() {
    return "boot_restore_end_to_end"_s;
}

void TestBootRestoreEndToEnd::_clean() {
    for (String suffix : array_of<String>({""_s, ".bak"_s, ".tmp"_s})) {
        String path = "%s/slot_1.json%s"_s % array({BASE_DIR, suffix});
        if (FileAccess::file_exists(path)) {
            DirAccess::remove_absolute(ProjectSettings::globalize_path(path));
        }
    }
}

Ref<GameStateData> TestBootRestoreEndToEnd::_autoload_state() {
    return cast<GameStateData>(cast<SceneTree>(Engine::get_main_loop())->root->get_node_or_null("GameState"_s));
}

// Originalgetreue Reihenfolge (siehe docs/boot_state_order_correction.md):
// die Introsequenz laeuft nur einmal, VOR dem ersten Startmenue. Tests, die
// gezielt das Startmenue selbst pruefen wollen (N/L-Tastenverhalten), duerfen
// sich nicht auf den Intro-Umweg verlassen -- dieses Flag simuliert "Intro
// wurde in dieser Anwendungslaufzeit bereits gezeigt".
void TestBootRestoreEndToEnd::_mark_intro_already_shown() {
    Ref<GameStateData> state = _autoload_state();
    if (state != nullptr) {
        state->has_shown_boot_intro = true;
    }
}

Ref<BootController> TestBootRestoreEndToEnd::_boot() {
    Ref<PackedScene> packed =
        cast<PackedScene>(ResourceLoader::load("res://scenes/boot/boot.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    Ref<BootController> boot = cast<BootController>(packed->instantiate());
    boot->change_scene_on_start = false;
    boot->save_load_controller->repository = make<SaveGameRepository>(BASE_DIR);
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(boot);
    return boot;
}

void TestBootRestoreEndToEnd::_press(Ref<BootController> boot, Int key) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = key;
    event->physical_keycode = key;
    event->pressed = true;
    boot->_unhandled_input(event);
}

// Erste Anwendungslaufzeit (has_shown_boot_intro noch nicht gesetzt): das
// Startmenue darf noch gar nicht erscheinen, boot.tscn muss stattdessen
// sofort die Introszene anfordern (siehe BootController._ready()).
void TestBootRestoreEndToEnd::test_fresh_boot_requests_intro_before_any_menu() {
    Ref<GameStateData> state = _autoload_state();
    assert_true(state != nullptr, "GameState-Autoload ist nicht verfuegbar"_s);
    state->has_shown_boot_intro = false;
    Ref<BootController> boot = _boot();
    assert_eq(boot->boot_state, BootController::BootState::INTRO);
    assert_eq(boot->requested_target_scene_path, BootController::INTRO_SCENE_PATH);
    assert_true(state->has_shown_boot_intro, "Flag muss beim Anfordern der Introszene gesetzt werden"_s);
    boot->queue_free();
}

// Die Introszene kehrt nach Abschluss zu boot.tscn zurueck (nicht direkt
// zur Charaktererstellung) -- boot.tscn zeigt dank has_shown_boot_intro=true
// dann sofort das Startmenue, ohne die Introszene erneut zu laden.
void TestBootRestoreEndToEnd::test_intro_finish_returns_to_boot_scene_which_then_shows_start_menu() {
    Ref<GameStateData> state = _autoload_state();
    state->has_shown_boot_intro = false;
    Ref<BootController> boot = _boot();
    assert_eq(boot->requested_target_scene_path, BootController::INTRO_SCENE_PATH);
    Ref<PackedScene> intro_packed = cast<PackedScene>(load(BootController::INTRO_SCENE_PATH));
    Ref<OriginalIntroController> intro = cast<OriginalIntroController>(intro_packed->instantiate());
    intro->change_scene_on_finish = false;
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(intro);
    intro->finish_intro(OriginalIntroController::RESULT_SKIPPED);
    assert_eq(intro->requested_target_scene_path, OriginalIntroController::BOOT_SCENE_PATH);
    intro->queue_free();
    boot->queue_free();
    // Simuliert den tatsaechlichen Szenenwechsel zurueck zu boot.tscn: eine
    // neue BootController-Instanz mit demselben (jetzt true) Flag.
    Ref<BootController> boot_again = _boot();
    assert_eq(boot_again->boot_state, BootController::BootState::START_MENU);
    boot_again->queue_free();
}

// "N" am Startmenue fuehrt originalgetreu direkt in die Charaktererstellung
// -- die Introszene wurde bereits vorher gezeigt (siehe oben), nicht ein
// zweites Mal.
void TestBootRestoreEndToEnd::test_new_game_at_start_menu_goes_directly_to_character_creation() {
    _mark_intro_already_shown();
    Ref<BootController> boot = _boot();
    assert_eq(boot->boot_state, BootController::BootState::START_MENU);
    _press(boot, KEY_N);
    assert_eq(boot->requested_target_scene_path, BootController::CHARACTER_CREATION_SCENE_PATH);
    assert_eq(boot->boot_state, BootController::BootState::CHARACTER_CREATION);
    boot->queue_free();
}

void TestBootRestoreEndToEnd::test_loaded_game_skips_intro_and_character_creation() {
    _clean();
    _mark_intro_already_shown();
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "RESTORE"_s;
    state->player_map_position = Vector2i(70, 80);
    Ref<SaveLoadController> controller = make<SaveLoadController>();
    controller->repository = make<SaveGameRepository>(BASE_DIR);
    assert_true(controller->save_game(state)->success);
    Ref<BootController> boot = _boot();
    _press(boot, KEY_L);
    // prep Z. 134: erst die Ziffer bringt den Ladevorgang in Gang --
    // `controller.save_game()` oben schrieb auf den Vorgabeplatz 1.
    _press(boot, KEY_1);
    assert_eq(boot->requested_target_scene_path, BootController::WORLD_MAP_SCENE_PATH);
    assert_eq(boot->transition_count, 1);
    assert_true(boot->restore_success);
    assert_eq(boot->loaded_position, Vector2i(70, 80));
    boot->queue_free();
    _clean();
}

// --- Die Speicherplatzabfrage vor dem Laden (prep Z. 130-136) ---

void TestBootRestoreEndToEnd::_clean_slot(Int slot) {
    for (String suffix : array_of<String>({""_s, ".bak"_s, ".tmp"_s})) {
        String path = "%s/slot_%d.json%s"_s % array({BASE_DIR, slot, suffix});
        if (FileAccess::file_exists(path)) {
            DirAccess::remove_absolute(ProjectSettings::globalize_path(path));
        }
    }
}

void TestBootRestoreEndToEnd::_save_to_slot(Int slot, Vector2i position) {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "SLOT%d"_s % slot;
    state->player_map_position = position;
    Ref<SaveLoadController> controller = make<SaveLoadController>();
    controller->repository = make<SaveGameRepository>(BASE_DIR);
    controller->current_slot_id = slot;
    assert_true(controller->save_game(state)->success);
}

void TestBootRestoreEndToEnd::test_load_key_asks_for_the_slot_instead_of_loading() {
    _clean();
    _mark_intro_already_shown();
    Ref<BootController> boot = _boot();
    _press(boot, KEY_L);
    assert_true(boot->awaiting_load_slot, "prep Z. 134 wartet auf eine Ziffer"_s);
    assert_eq(boot->requested_target_scene_path, ""_s, "vor der Ziffer wird nichts geladen"_s);
    assert_eq(boot->start_menu->state->message, StartMenuState::LOAD_SLOT_PROMPT_MESSAGE);
    boot->queue_free();
}

void TestBootRestoreEndToEnd::test_slot_prompt_ignores_every_key_but_a_digit() {
    _clean();
    _mark_intro_already_shown();
    Ref<BootController> boot = _boot();
    _press(boot, KEY_L);
    _press(boot, KEY_SPACE);
    _press(boot, KEY_N);
    _press(boot, KEY_L);
    assert_true(boot->awaiting_load_slot, "das Original kennt hier keinen Abbruch"_s);
    assert_eq(boot->requested_target_scene_path, ""_s, "auch N startet kein neues Spiel"_s);
    boot->queue_free();
}

void TestBootRestoreEndToEnd::test_chosen_digit_loads_exactly_that_slot() {
    _clean();
    _clean_slot(7);
    _mark_intro_already_shown();
    _save_to_slot(7, Vector2i(31, 42));
    Ref<BootController> boot = _boot();
    _press(boot, KEY_L);
    _press(boot, KEY_7);
    assert_false(boot->awaiting_load_slot);
    assert_eq(boot->save_load_controller->current_slot_id, 7);
    assert_true(boot->restore_success, "Platz 7 muss geladen werden, nicht der Vorgabeplatz 1"_s);
    assert_eq(boot->loaded_position, Vector2i(31, 42));
    assert_eq(boot->start_menu->state->message, "%s7"_s % BootController::LOAD_SLOT_MESSAGE_PREFIX);
    boot->queue_free();
    _clean_slot(7);
}

void TestBootRestoreEndToEnd::test_empty_slot_reports_the_original_failure_message() {
    _clean();
    _clean_slot(5);
    _mark_intro_already_shown();
    Ref<BootController> boot = _boot();
    _press(boot, KEY_L);
    _press(boot, KEY_5);
    assert_false(boot->restore_success);
    assert_eq(boot->blocked_reason, "slot_missing"_s);
    assert_eq(boot->start_menu->state->message, "KEIN SPIELSTAND."_s);
    assert_false(boot->awaiting_load_slot, "nach dem Fehlschlag steht wieder das Startmenue"_s);
    boot->queue_free();
}

static const ClassBinder<TestBootRestoreEndToEnd> binder_TestBootRestoreEndToEnd(
    "TestBootRestoreEndToEnd", "res://tests/test_boot_restore_end_to_end.gd", [](ClassInfo& c) {
        c.test("test_fresh_boot_requests_intro_before_any_menu", &TestBootRestoreEndToEnd::test_fresh_boot_requests_intro_before_any_menu);
        c.test(
            "test_intro_finish_returns_to_boot_scene_which_then_shows_start_menu",
            &TestBootRestoreEndToEnd::test_intro_finish_returns_to_boot_scene_which_then_shows_start_menu);
        c.test(
            "test_new_game_at_start_menu_goes_directly_to_character_creation",
            &TestBootRestoreEndToEnd::test_new_game_at_start_menu_goes_directly_to_character_creation);
        c.test(
            "test_loaded_game_skips_intro_and_character_creation",
            &TestBootRestoreEndToEnd::test_loaded_game_skips_intro_and_character_creation);
        c.test(
            "test_load_key_asks_for_the_slot_instead_of_loading",
            &TestBootRestoreEndToEnd::test_load_key_asks_for_the_slot_instead_of_loading);
        c.test("test_slot_prompt_ignores_every_key_but_a_digit", &TestBootRestoreEndToEnd::test_slot_prompt_ignores_every_key_but_a_digit);
        c.test("test_chosen_digit_loads_exactly_that_slot", &TestBootRestoreEndToEnd::test_chosen_digit_loads_exactly_that_slot);
        c.test(
            "test_empty_slot_reports_the_original_failure_message",
            &TestBootRestoreEndToEnd::test_empty_slot_reports_the_original_failure_message);
    });

}  // namespace ddd
