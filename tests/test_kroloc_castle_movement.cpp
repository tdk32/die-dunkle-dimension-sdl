// Uebersetzt aus tests/test_kroloc_castle_movement.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_movement_service.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/dungeon_turn_processor.h"
#include "game/dungeon3d/dungeon_turn_result.h"

namespace ddd {

// Bewegungstests fuer Burg Kroloc ueber DungeonTurnProcessor/
// DungeonMovementService (Original Zeile 100-230, wortgleich zur
// Schatzhoehle -- siehe docs/kroloc_castle_original_inventory.md
// Abschnitt 9: keine Abweichung bei Wand-/Tuertexten).
class TestKrolocCastleMovement : public McpTestSuite {
    DDD_CLASS(TestKrolocCastleMovement, McpTestSuite)
public:
    String suite_name() override;
    Ref<DungeonLevelData> _make_level(Array tiles);
    Ref<DungeonMapData> _make_kroloc_map(Ref<DungeonLevelData> level);
    void test_forward_step_into_wall_is_blocked_with_original_text();
    void test_forward_step_onto_unlocked_door_without_pass_flag_is_blocked();
    void test_free_forward_step_moves_and_consumes_light();
    void test_turning_does_not_move_position();
};

String TestKrolocCastleMovement::suite_name() {
    return "kroloc_castle_movement"_s;
}

Ref<DungeonLevelData> TestKrolocCastleMovement::_make_level(Array tiles) {
    Int height = tiles.size();
    Int width = invoke(tiles[0], "size"_s).to<Int>();
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 1, width, height);
    TypedArray<Ref<DungeonCellData>> cells;
    for (Int row = 0, row_end = height; row < row_end; ++row) {
        for (Int col = 0, col_end = width; col < col_end; ++col) {
            cells.append(make<DungeonCellData>(tiles[row][col].to<Int>(), row, col));
        }
    }
    level->cells = cells;
    return level;
}

Ref<DungeonMapData> TestKrolocCastleMovement::_make_kroloc_map(Ref<DungeonLevelData> level) {
    Ref<DungeonMapData> map_data = make<DungeonMapData>();
    map_data->id = "kroloc_castle"_s;
    map_data->width = level->width;
    map_data->levels = array_of<Ref<DungeonLevelData>>({level});
    map_data->trap_chance_denominator = 7;
    map_data->encounter_chance_denominator = 5;
    map_data->encounter_level_divisor = 11;
    map_data->supports_use_command_in_exploration = false;
    return map_data;
}

void TestKrolocCastleMovement::test_forward_step_into_wall_is_blocked_with_original_text() {
    Ref<DungeonLevelData> level = _make_level(array({array({0, 1}), array({0, 0})}));
    Ref<DungeonMapData> map_data = _make_kroloc_map(level);
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::EAST;
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<CharacterData> character = make<CharacterData>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<DungeonTurnResult> result = processor->process_action(map_data, state, character, DungeonTurnProcessor::Action::MOVE_FORWARD, rng);
    assert_true(result->blocked);
    assert_true(result->messages.has(DungeonMovementService::MSG_WALL));
    assert_eq(state->col, 0);
}

void TestKrolocCastleMovement::test_forward_step_onto_unlocked_door_without_pass_flag_is_blocked() {
    Ref<DungeonLevelData> level = _make_level(array({array({0, 2})}));
    Ref<DungeonMapData> map_data = _make_kroloc_map(level);
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::EAST;
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<CharacterData> character = make<CharacterData>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<DungeonTurnResult> result = processor->process_action(map_data, state, character, DungeonTurnProcessor::Action::MOVE_FORWARD, rng);
    assert_true(result->blocked);
    // Original Zeile 212: Tuer(2) ohne Passierschein blockt wie eine Wand.
    assert_true(result->messages.has(DungeonMovementService::MSG_WALL));
    assert_eq(state->col, 0);
}

void TestKrolocCastleMovement::test_free_forward_step_moves_and_consumes_light() {
    Ref<DungeonLevelData> level = _make_level(array({array({0, 0})}));
    Ref<DungeonMapData> map_data = _make_kroloc_map(level);
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::EAST;
    state->light_source = DungeonRuntimeState::LightSource::TORCH;
    state->light_remaining = 5;
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<CharacterData> character = make<CharacterData>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<DungeonTurnResult> result = processor->process_action(map_data, state, character, DungeonTurnProcessor::Action::MOVE_FORWARD, rng);
    assert_true(result->moved);
    assert_eq(state->col, 1);
    assert_eq(state->light_remaining, 4);
}

void TestKrolocCastleMovement::test_turning_does_not_move_position() {
    Ref<DungeonLevelData> level = _make_level(array({array({0, 0}), array({0, 0})}));
    Ref<DungeonMapData> map_data = _make_kroloc_map(level);
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::NORTH;
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<CharacterData> character = make<CharacterData>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<DungeonTurnResult> result = processor->process_action(map_data, state, character, DungeonTurnProcessor::Action::TURN_RIGHT, rng);
    assert_true(result->turned);
    assert_eq(state->facing, DungeonRuntimeState::Facing::EAST);
    assert_eq(state->row, 0);
    assert_eq(state->col, 0);
}

static const ClassBinder<TestKrolocCastleMovement> binder_TestKrolocCastleMovement(
    "TestKrolocCastleMovement", "res://tests/test_kroloc_castle_movement.gd", [](ClassInfo& c) {
        c.test(
            "test_forward_step_into_wall_is_blocked_with_original_text",
            &TestKrolocCastleMovement::test_forward_step_into_wall_is_blocked_with_original_text);
        c.test(
            "test_forward_step_onto_unlocked_door_without_pass_flag_is_blocked",
            &TestKrolocCastleMovement::test_forward_step_onto_unlocked_door_without_pass_flag_is_blocked);
        c.test(
            "test_free_forward_step_moves_and_consumes_light", &TestKrolocCastleMovement::test_free_forward_step_moves_and_consumes_light);
        c.test("test_turning_does_not_move_position", &TestKrolocCastleMovement::test_turning_does_not_move_position);
    });

}  // namespace ddd
