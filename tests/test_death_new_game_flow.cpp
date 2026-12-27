// Uebersetzt aus tests/test_death_new_game_flow.gd
#include "tests/suite.h"

#include "game/boot/start_menu_state.h"
#include "game/character/character_data.h"
#include "game/core/boot.h"
#include "game/core/game_state.h"
#include "game/death/death_cause_data.h"
#include "game/death/death_state.h"

namespace ddd {

// Prueft "N" (Neues Spiel) nach Tod (siehe docs/death_return_to_title_flow.md
// Abschnitt "Neues Spiel nach Tod"): vollstaendig frischer Zustand, keine
// alten Todes-/Quest-/Mutationsflags, Startposition (61,89).
//
// KORREKTUR 2026-08-14: hier stand "(64,89)". Das ist das $C002-Literal;
// die Kartenspalte ist 61 (x-3-Regel). Der Test selbst war immer richtig --
// er prueft gegen GameStateData.NEW_GAME_START_POSITION, nicht gegen ein
// eingefrorenes Zahlenpaar. Nur der Kommentar trug den alten Wert weiter.
//
// Originalgetreue Reihenfolge (siehe docs/boot_state_order_correction.md):
// nach einem Tod kehrt DeathFlowController zu boot.tscn zurueck, das die
// Introsequenz NICHT erneut zeigt (sie lief bereits einmal beim allerersten
// Programmstart) -- "N" fuehrt am Startmenue direkt in die
// Charaktererstellung.
class TestDeathNewGameFlow : public McpTestSuite {
    DDD_CLASS(TestDeathNewGameFlow, McpTestSuite)
public:
    String suite_name() override;
    Ref<BootController> _boot();
    Ref<BootController> _boot_with_intro_already_shown();
    void test_new_game_after_death_yields_fresh_alive_state();
    void test_new_game_after_death_goes_directly_to_character_creation();
};

String TestDeathNewGameFlow::suite_name() {
    return "death_new_game_flow"_s;
}

Ref<BootController> TestDeathNewGameFlow::_boot() {
    Ref<PackedScene> packed =
        cast<PackedScene>(ResourceLoader::load("res://scenes/boot/boot.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    Ref<BootController> boot = cast<BootController>(packed->instantiate());
    boot->change_scene_on_start = false;
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(boot);
    return boot;
}

// Markiert das Intro als bereits gezeigt, BEVOR boot.tscn instanziiert
// wird -- entspricht dem realen Ablauf (Intro lief beim Programmstart,
// der Tod passiert erst viel spaeter).
Ref<BootController> TestDeathNewGameFlow::_boot_with_intro_already_shown() {
    Ref<SceneTree> tree = cast<SceneTree>(Engine::get_main_loop());
    Ref<GameStateData> existing = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        existing->has_shown_boot_intro = true;
    }
    return _boot();
}

void TestDeathNewGameFlow::test_new_game_after_death_yields_fresh_alive_state() {
    Ref<BootController> boot = _boot_with_intro_already_shown();
    Ref<GameStateData> state = boot->_get_game_state();
    state->reset_for_tests();
    state->begin_new_game();
    state->character->character_name = "ALTHELD"_s;
    state->character->vitality = 0;
    state->request_death(DeathCauseData::Cause::MONSTER, "TROLL"_s);
    assert_true(state->death_state->is_dead());
    boot->_on_start_action_selected(StartMenuState::Action::NEW_GAME);
    assert_eq(boot->requested_target_scene_path, BootController::CHARACTER_CREATION_SCENE_PATH);
    assert_eq(boot->transition_count, 1);
    assert_eq(state->player_map_position, GameStateData::NEW_GAME_START_POSITION);
    assert_true(state->death_state->is_alive(), "DeathState muss nach N wieder ALIVE sein"_s);
    assert_eq(state->death_state->cause, DeathCauseData::Cause::NONE, "keine alten Todesflags"_s);
    assert_eq(state->character, Variant(), "keine alte CharacterData nach N -- Charaktererstellung folgt erst in der naechsten Szene"_s);
    assert_false(state->has_active_combat());
    assert_false(state->has_pending_encounter());
    boot->queue_free();
}

void TestDeathNewGameFlow::test_new_game_after_death_goes_directly_to_character_creation() {
    // BootController._start_new_game() fuehrt originalgetreu direkt zur
    // Charaktererstellung (siehe scripts/core/boot.gd _start_new_game()) --
    // unabhaengig davon, ob zuvor gestorben wurde. Kein gesonderter
    // "Death"-Sonderpfad noetig, und keine erneute Introszene (die lief
    // bereits beim allerersten Programmstart, siehe Klassendoku).
    Ref<BootController> boot = _boot_with_intro_already_shown();
    Ref<GameStateData> state = boot->_get_game_state();
    state->reset_for_tests();
    state->begin_new_game();
    state->character->vitality = 0;
    state->request_death(DeathCauseData::Cause::BURNED);
    boot->_on_start_action_selected(StartMenuState::Action::NEW_GAME);
    assert_eq(boot->boot_state, BootController::BootState::CHARACTER_CREATION);
    assert_eq(boot->requested_target_scene_path, BootController::CHARACTER_CREATION_SCENE_PATH);
    boot->queue_free();
}

static const ClassBinder<TestDeathNewGameFlow> binder_TestDeathNewGameFlow(
    "TestDeathNewGameFlow", "res://tests/test_death_new_game_flow.gd", [](ClassInfo& c) {
        c.test(
            "test_new_game_after_death_yields_fresh_alive_state",
            &TestDeathNewGameFlow::test_new_game_after_death_yields_fresh_alive_state);
        c.test(
            "test_new_game_after_death_goes_directly_to_character_creation",
            &TestDeathNewGameFlow::test_new_game_after_death_goes_directly_to_character_creation);
    });

}  // namespace ddd
