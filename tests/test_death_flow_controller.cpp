// Uebersetzt aus tests/test_death_flow_controller.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_field_controller.h"
#include "game/core/game_state.h"
#include "game/death/death_cause_data.h"
#include "game/death/death_flow_controller.h"
#include "game/death/death_state.h"

namespace ddd {

// Prueft DeathFlowController (siehe docs/death_return_to_title_flow.md):
// Szenenabbau/Todesszene starten, Runtime verwerfen, Doppelschutz. Nutzt
// change_scene_on_death=false, damit die Logik ohne echten
// SceneTree-Szenenwechsel getestet werden kann (der echte Wechsel wird per
// Live-MCP-Lauf validiert).
class TestDeathFlowController : public McpTestSuite {
    DDD_CLASS(TestDeathFlowController, McpTestSuite)
public:
    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup_created_state();
    Ref<DeathFlowController> _flow_controller();
    void test_begin_death_flow_marks_death_scene_active();
    void test_begin_death_flow_is_guarded_against_double_entry();
    void test_discard_runtime_rebuilds_fresh_alive_state();
    void test_discard_runtime_with_missing_state_returns_false();
    void test_finish_death_and_return_to_title_resets_handling_guard_for_next_run();
    void test_the_death_screen_waits_for_the_last_turn();
};

String TestDeathFlowController::suite_name() {
    return "death_flow_controller"_s;
}

Ref<SceneTree> TestDeathFlowController::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestDeathFlowController::_game_state() {
    Ref<SceneTree> tree = _scene_tree();
    if (tree == nullptr) {
        return nullptr;
    }
    Ref<GameStateData> existing = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        return existing;
    }
    _created_game_state = make<GameStateData>();
    _created_game_state->name = "GameState"_s;
    tree->root->add_child(_created_game_state);
    return _created_game_state;
}

Ref<GameStateData> TestDeathFlowController::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    return state;
}

void TestDeathFlowController::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<DeathFlowController> TestDeathFlowController::_flow_controller() {
    Ref<DeathFlowController> flow = make<DeathFlowController>();
    flow->change_scene_on_death = false;
    _scene_tree()->root->add_child(flow);
    return flow;
}

void TestDeathFlowController::test_begin_death_flow_marks_death_scene_active() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<DeathFlowController> flow = _flow_controller();
    flow->begin_death_flow();
    assert_eq(flow->transition_count, 1);
    assert_eq(flow->requested_death_scene_path, DeathFlowController::DEATH_SCENE_PATH);
    assert_true(state->death_state->death_scene_active);
    flow->queue_free();
    _cleanup_created_state();
}

void TestDeathFlowController::test_begin_death_flow_is_guarded_against_double_entry() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<DeathFlowController> flow = _flow_controller();
    flow->begin_death_flow();
    flow->begin_death_flow();
    assert_eq(flow->transition_count, 1, "ein zweiter Aufruf waehrend laufender Abwicklung darf nichts erneut ausloesen"_s);
    flow->queue_free();
    _cleanup_created_state();
}

void TestDeathFlowController::test_discard_runtime_rebuilds_fresh_alive_state() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    state->character->vitality = 0;
    state->request_death(DeathCauseData::Cause::MONSTER, "TROLL"_s);
    assert_true(state->death_state->is_dead());
    Ref<DeathFlowController> flow = _flow_controller();
    bool success = flow->discard_runtime(state);
    assert_true(success);
    assert_true(state->death_state->is_alive());
    assert_eq(state->death_state->cause, DeathCauseData::Cause::NONE);
    assert_eq(state->death_state->last_death_result, Variant());
    assert_eq(state->character, Variant());
    assert_false(state->has_active_combat());
    flow->queue_free();
    _cleanup_created_state();
}

void TestDeathFlowController::test_discard_runtime_with_missing_state_returns_false() {
    Ref<DeathFlowController> flow = _flow_controller();
    assert_false(flow->discard_runtime(nullptr));
    flow->queue_free();
}

void TestDeathFlowController::test_finish_death_and_return_to_title_resets_handling_guard_for_next_run() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->vitality = 0;
    state->request_death(DeathCauseData::Cause::BURNED);
    Ref<DeathFlowController> flow = _flow_controller();
    flow->begin_death_flow();
    flow->finish_death_and_return_to_title();
    assert_eq(flow->requested_boot_scene_path, DeathFlowController::BOOT_SCENE_PATH);
    assert_true(state->death_state->is_alive());
    // Doppelschutzguard ist wieder frei -- ein erneuter Tod im naechsten Lauf
    // muss wieder eine vollstaendige Abwicklung ausloesen koennen.
    state->begin_new_game();
    state->character->vitality = 0;
    state->request_death(DeathCauseData::Cause::POISON);
    flow->begin_death_flow();
    assert_eq(flow->transition_count, 2);
    flow->queue_free();
    _cleanup_created_state();
}

// Nr. 505: der Todesbildschirm kommt erst, wenn Bild, Klang und Text des
// letzten Zuges durch sind.
void TestDeathFlowController::test_the_death_screen_waits_for_the_last_turn() {
    Ref<DeathFlowController> flow = _flow_controller();
    Ref<CombatFieldController> combat = make<CombatFieldController>();
    assert_true(flow->has_method("seconds_until_the_last_turn_is_over"_s));
    combat->_hold_turn_for(30.0);
    assert_true(absf(flow->seconds_until_the_last_turn_is_over(combat) - 30.0) < 1.0);
    assert_true(DeathFlowController::STATUS_REDRAW_SECONDS > 0.6);
    combat->free();
    flow->queue_free();
}

static const ClassBinder<TestDeathFlowController> binder_TestDeathFlowController(
    "TestDeathFlowController", "res://tests/test_death_flow_controller.gd", [](ClassInfo& c) {
        c.test("test_begin_death_flow_marks_death_scene_active", &TestDeathFlowController::test_begin_death_flow_marks_death_scene_active);
        c.test(
            "test_begin_death_flow_is_guarded_against_double_entry",
            &TestDeathFlowController::test_begin_death_flow_is_guarded_against_double_entry);
        c.test(
            "test_discard_runtime_rebuilds_fresh_alive_state", &TestDeathFlowController::test_discard_runtime_rebuilds_fresh_alive_state);
        c.test(
            "test_discard_runtime_with_missing_state_returns_false",
            &TestDeathFlowController::test_discard_runtime_with_missing_state_returns_false);
        c.test(
            "test_finish_death_and_return_to_title_resets_handling_guard_for_next_run",
            &TestDeathFlowController::test_finish_death_and_return_to_title_resets_handling_guard_for_next_run);
        c.test("test_the_death_screen_waits_for_the_last_turn", &TestDeathFlowController::test_the_death_screen_waits_for_the_last_turn);
    });

}  // namespace ddd
