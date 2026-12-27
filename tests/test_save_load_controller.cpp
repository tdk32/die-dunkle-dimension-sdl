// Uebersetzt aus tests/test_save_load_controller.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/savegame/save_game_operation_result.h"
#include "game/savegame/save_game_repository.h"
#include "game/savegame/save_load_controller.h"

namespace ddd {

class TestSaveLoadController : public McpTestSuite {
    DDD_CLASS(TestSaveLoadController, McpTestSuite)
public:
    String suite_name() override;
    Ref<GameStateData> _state();
    void test_save_and_load_controller_roundtrip();
    void test_combat_context_blocks_save();
};

String TestSaveLoadController::suite_name() {
    return "save_load_controller"_s;
}

Ref<GameStateData> TestSaveLoadController::_state() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "CTRL"_s;
    state->character->vitality = 60;
    state->character->vitality_max = 99;
    state->character->gold = 10;
    return state;
}

void TestSaveLoadController::test_save_and_load_controller_roundtrip() {
    Ref<SaveLoadController> controller = make<SaveLoadController>();
    controller->repository = make<SaveGameRepository>("user://savegames_controller_test"_s);
    Ref<GameStateData> state = _state();
    assert_true(controller->save_game(state, "world"_s)->success);
    state->character->gold = 999;
    assert_true(controller->load_game_into(state)->success);
    assert_eq(state->character->gold, 10);
    assert_eq(state->character->character_name, "CTRL"_s);
}

void TestSaveLoadController::test_combat_context_blocks_save() {
    Ref<SaveLoadController> controller = make<SaveLoadController>();
    Ref<GameStateData> state = _state();
    Ref<SaveGameOperationResult> result = controller->save_game(state, "combat"_s);
    assert_false(result->success);
    assert_eq(result->blocked_reason, "combat_active"_s);
}

static const ClassBinder<TestSaveLoadController> binder_TestSaveLoadController(
    "TestSaveLoadController", "res://tests/test_save_load_controller.gd", [](ClassInfo& c) {
        c.test("test_save_and_load_controller_roundtrip", &TestSaveLoadController::test_save_and_load_controller_roundtrip);
        c.test("test_combat_context_blocks_save", &TestSaveLoadController::test_combat_context_blocks_save);
    });

}  // namespace ddd
