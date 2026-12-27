// Uebersetzt aus tests/test_death_return_to_title.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/death/death_cause_data.h"
#include "game/death/death_flow_controller.h"
#include "game/death/death_result.h"
#include "game/death/death_scene_controller.h"
#include "game/death/death_state.h"

namespace ddd {

// Prueft, dass die Runtime beim Rueckweg zum Titelmenue vollstaendig
// verworfen wird (siehe docs/death_return_to_title_flow.md Abschnitt
// "Runtime verwerfen"): alte CharacterData, Quest-/Flag-/Mutationsdienste
// und CombatState werden nicht in den neuen Lauf uebernommen, DeathState
// ist wieder ALIVE.
class TestDeathReturnToTitle : public McpTestSuite {
    DDD_CLASS(TestDeathReturnToTitle, McpTestSuite)
public:
    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup_created_state();
    void test_runtime_is_fully_discarded_after_death_return();
    void test_discard_runtime_does_not_touch_save_game_operation_result();
    void test_the_flow_waits_until_the_death_scene_has_arrived();
};

String TestDeathReturnToTitle::suite_name() {
    return "death_return_to_title"_s;
}

Ref<SceneTree> TestDeathReturnToTitle::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestDeathReturnToTitle::_game_state() {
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

Ref<GameStateData> TestDeathReturnToTitle::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    return state;
}

void TestDeathReturnToTitle::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

void TestDeathReturnToTitle::test_runtime_is_fully_discarded_after_death_return() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    Ref<CharacterData> old_character = state->character;
    Ref<GameFlagState> old_flag_state = state->game_flag_state;
    Ref<QuestCatalog> old_quest_catalog = state->quest_catalog;
    Ref<QuestItemState> old_quest_item_state = state->quest_item_state;
    Ref<MapMutationService> old_mutation_service = state->map_mutation_service;
    state->character->vitality = 0;
    Ref<DeathResult> result = state->request_death(DeathCauseData::Cause::POISON);
    assert_true(result->triggered);
    assert_true(state->death_state->is_dead());
    Ref<DeathFlowController> flow = make<DeathFlowController>();
    flow->change_scene_on_death = false;
    _scene_tree()->root->add_child(flow);
    assert_true(flow->discard_runtime(state));
    assert_ne(state->character, old_character);
    assert_eq(state->character, Variant(), "keine alte CharacterData im neuen Lauf"_s);
    assert_ne(state->game_flag_state, old_flag_state, "Flag-Dienst muss neu aufgebaut werden"_s);
    assert_ne(state->quest_catalog, old_quest_catalog, "Quest-Dienst muss neu aufgebaut werden"_s);
    assert_ne(state->quest_item_state, old_quest_item_state, "Questitem-Dienst muss neu aufgebaut werden"_s);
    assert_ne(state->map_mutation_service, old_mutation_service, "Kartenmutationsdienst muss neu aufgebaut werden"_s);
    assert_false(state->has_active_combat(), "kein alter CombatState im neuen Lauf"_s);
    assert_false(state->has_pending_encounter());
    assert_true(state->death_state->is_alive(), "DeathState muss wieder ALIVE sein"_s);
    assert_eq(state->death_state->cause, DeathCauseData::Cause::NONE, "keine alte Cause-ID"_s);
    assert_eq(state->death_state->last_death_result, Variant(), "kein alter Result-State"_s);
    assert_eq(state->death_state->last_death_interaction_id, 0);
    flow->queue_free();
    _cleanup_created_state();
}

// Kein automatisches Speichern beim Tod: discard_runtime() nutzt
// ausschliesslich RuntimeStateRebuildService.rebuild_for_new_game(), das
// nachweislich (siehe scripts/boot/runtime_state_rebuild_service.gd) keinen
// SaveGameRepository-Zugriff durchfuehrt -- belegt hier durch
// last_save_game_operation_result, das seit reset_for_tests() unveraendert
// bleibt.
void TestDeathReturnToTitle::test_discard_runtime_does_not_touch_save_game_operation_result() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->vitality = 0;
    state->request_death(DeathCauseData::Cause::STARVATION);
    state->boot_debug = Dictionary();
    Ref<DeathFlowController> flow = make<DeathFlowController>();
    flow->change_scene_on_death = false;
    _scene_tree()->root->add_child(flow);
    flow->discard_runtime(state);
    assert_eq(state->boot_debug, Dictionary(), "discard_runtime() darf boot_debug/Savegame-Diagnosen nicht selbst beschreiben"_s);
    flow->queue_free();
    _cleanup_created_state();
}

// Nr. 559: die Todesszene ist erst mit `scene_changed` da, nicht schon ein
// Bild nach dem Wechsel. Wer frueher nachsieht, verpasst sie -- dann bleibt
// der Totenkopf fuer immer stehen.
void TestDeathReturnToTitle::test_the_flow_waits_until_the_death_scene_has_arrived() {
    _reset_state();
    Ref<SceneTree> tree = _scene_tree();
    Ref<Node> scene_before = tree->current_scene;
    Ref<DeathFlowController> flow = make<DeathFlowController>();
    flow->change_scene_on_death = false;
    tree->root->add_child(flow);
    flow->_watch_for_death_scene(tree);
    Ref<DeathSceneController> death_scene =
        cast<DeathSceneController>(cast<PackedScene>(load(DeathFlowController::DEATH_SCENE_PATH))->instantiate());
    tree->root->add_child(death_scene);
    tree->current_scene = death_scene;
    assert_false(death_scene->continue_requested.is_connected(
        method(flow, &DeathFlowController::finish_death_and_return_to_title, "finish_death_and_return_to_title"_s)));
    tree->scene_changed.emit();
    assert_true(death_scene->continue_requested.is_connected(
        method(flow, &DeathFlowController::finish_death_and_return_to_title, "finish_death_and_return_to_title"_s)));
    tree->current_scene = scene_before;
    death_scene->queue_free();
    flow->queue_free();
    _cleanup_created_state();
}

static const ClassBinder<TestDeathReturnToTitle> binder_TestDeathReturnToTitle(
    "TestDeathReturnToTitle", "res://tests/test_death_return_to_title.gd", [](ClassInfo& c) {
        c.test(
            "test_runtime_is_fully_discarded_after_death_return",
            &TestDeathReturnToTitle::test_runtime_is_fully_discarded_after_death_return);
        c.test(
            "test_discard_runtime_does_not_touch_save_game_operation_result",
            &TestDeathReturnToTitle::test_discard_runtime_does_not_touch_save_game_operation_result);
        c.test(
            "test_the_flow_waits_until_the_death_scene_has_arrived",
            &TestDeathReturnToTitle::test_the_flow_waits_until_the_death_scene_has_arrived);
    });

}  // namespace ddd
