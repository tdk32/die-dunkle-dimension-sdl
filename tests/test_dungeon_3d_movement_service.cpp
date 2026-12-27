// Uebersetzt aus tests/test_dungeon_3d_movement_service.gd
#include "tests/suite.h"

#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_move_result.h"
#include "game/dungeon3d/dungeon_movement_service.h"
#include "game/dungeon3d/dungeon_runtime_state.h"

namespace ddd {

// Stufe 16: Tests fuer DungeonMovementService (Original Zeile 120-230,
// siehe docs/original_3d_dungeon_movement_and_turn_order.md).
class TestDungeon3dMovementService : public McpTestSuite {
    DDD_CLASS(TestDungeon3dMovementService, McpTestSuite)
public:
    String suite_name() override;
    Ref<DungeonLevelData> _make_level();
    Ref<DungeonRuntimeState> _make_state(Int row, Int col, Int facing);
    void test_move_into_wall_is_blocked();
    void test_move_into_free_cell_succeeds();
    void test_move_into_door_without_pass_flag_is_blocked();
    void test_move_into_door_with_pass_flag_succeeds_and_consumes_flag();
    void test_move_into_locked_cell_without_pass_flag_is_blocked_locked();
    void test_move_into_locked_cell_with_pass_flag_succeeds();
    void test_move_out_of_bounds_treated_as_wall();
    void test_turn_updates_facing_and_clears_pass_flag();
    void test_all_four_facings_produce_distinct_offsets();
    void test_leaving_the_treasure_room_turns_the_player_east();
    void test_the_step_back_still_uses_the_old_facing();
};

String TestDungeon3dMovementService::suite_name() {
    return "dungeon_3d_movement_service"_s;
}

// Layout (3x3):
// Reihe 0: WALL WALL WALL
// Reihe 1: WALL FREE DOOR
// Reihe 2: WALL LOCKED WALL
Ref<DungeonLevelData> TestDungeon3dMovementService::_make_level() {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 1, 3, 3);
    Array codes = array(
        {DungeonCellData::WALL, DungeonCellData::WALL, DungeonCellData::WALL, DungeonCellData::WALL, DungeonCellData::FREE,
         DungeonCellData::DOOR, DungeonCellData::WALL, DungeonCellData::LOCKED, DungeonCellData::WALL});
    TypedArray<Ref<DungeonCellData>> cells;
    for (Int i = 0, i_end = codes.size(); i < i_end; ++i) {
        cells.append(make<DungeonCellData>(codes[i].to<Int>(), i / 3, i % 3));
    }
    level->cells = cells;
    return level;
}

Ref<DungeonRuntimeState> TestDungeon3dMovementService::_make_state(Int row, Int col, Int facing) {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = row;
    state->col = col;
    state->facing = facing;
    return state;
}

void TestDungeon3dMovementService::test_move_into_wall_is_blocked() {
    Ref<DungeonLevelData> level = _make_level();
    Ref<DungeonRuntimeState> state = _make_state(1, 1, DungeonRuntimeState::Facing::WEST);
    Ref<DungeonMoveResult> result = DungeonMovementService::try_move_forward(level, state);
    assert_eq(result->outcome, DungeonMoveResult::BLOCKED_WALL);
    assert_eq(state->col, 1);  // unveraendert
}

void TestDungeon3dMovementService::test_move_into_free_cell_succeeds() {
    Ref<DungeonLevelData> level = _make_level();
    Ref<DungeonRuntimeState> state = _make_state(2, 1, DungeonRuntimeState::Facing::NORTH);
    Ref<DungeonMoveResult> result = DungeonMovementService::try_move_forward(level, state);
    assert_eq(result->outcome, DungeonMoveResult::MOVED);
    assert_eq(state->row, 1);
    assert_eq(state->col, 1);
}

void TestDungeon3dMovementService::test_move_into_door_without_pass_flag_is_blocked() {
    Ref<DungeonLevelData> level = _make_level();
    Ref<DungeonRuntimeState> state = _make_state(1, 1, DungeonRuntimeState::Facing::EAST);
    Ref<DungeonMoveResult> result = DungeonMovementService::try_move_forward(level, state);
    assert_eq(result->outcome, DungeonMoveResult::BLOCKED_WALL);
    assert_eq(state->col, 1);
}

void TestDungeon3dMovementService::test_move_into_door_with_pass_flag_succeeds_and_consumes_flag() {
    Ref<DungeonLevelData> level = _make_level();
    Ref<DungeonRuntimeState> state = _make_state(1, 1, DungeonRuntimeState::Facing::EAST);
    state->door_pass_flag = true;
    Ref<DungeonMoveResult> result = DungeonMovementService::try_move_forward(level, state);
    assert_eq(result->outcome, DungeonMoveResult::MOVED);
    assert_eq(state->col, 2);
    assert_false(state->door_pass_flag);
}

void TestDungeon3dMovementService::test_move_into_locked_cell_without_pass_flag_is_blocked_locked() {
    Ref<DungeonLevelData> level = _make_level();
    Ref<DungeonRuntimeState> state = _make_state(1, 1, DungeonRuntimeState::Facing::SOUTH);
    Ref<DungeonMoveResult> result = DungeonMovementService::try_move_forward(level, state);
    assert_eq(result->outcome, DungeonMoveResult::BLOCKED_LOCKED);
    assert_eq(state->row, 1);
}

void TestDungeon3dMovementService::test_move_into_locked_cell_with_pass_flag_succeeds() {
    Ref<DungeonLevelData> level = _make_level();
    Ref<DungeonRuntimeState> state = _make_state(1, 1, DungeonRuntimeState::Facing::SOUTH);
    state->door_pass_flag = true;
    Ref<DungeonMoveResult> result = DungeonMovementService::try_move_forward(level, state);
    assert_eq(result->outcome, DungeonMoveResult::MOVED);
    assert_eq(state->row, 2);
}

void TestDungeon3dMovementService::test_move_out_of_bounds_treated_as_wall() {
    Ref<DungeonLevelData> level = _make_level();
    Ref<DungeonRuntimeState> state = _make_state(0, 0, DungeonRuntimeState::Facing::NORTH);
    Ref<DungeonMoveResult> result = DungeonMovementService::try_move_forward(level, state);
    assert_eq(result->outcome, DungeonMoveResult::BLOCKED_WALL);
}

void TestDungeon3dMovementService::test_turn_updates_facing_and_clears_pass_flag() {
    Ref<DungeonRuntimeState> state = _make_state(1, 1, DungeonRuntimeState::Facing::NORTH);
    state->door_pass_flag = true;
    DungeonMovementService::turn(state, DungeonRuntimeState::Facing::EAST);
    assert_eq(state->facing, DungeonRuntimeState::Facing::EAST);
    assert_false(state->door_pass_flag);
}

void TestDungeon3dMovementService::test_all_four_facings_produce_distinct_offsets() {
    Dictionary offsets;
    for (Int facing : array_of<Int>(
             {DungeonRuntimeState::Facing::NORTH, DungeonRuntimeState::Facing::EAST, DungeonRuntimeState::Facing::SOUTH,
              DungeonRuntimeState::Facing::WEST})) {
        String key = "%d,%d"_s % array({DungeonRuntimeState::row_offset(facing), DungeonRuntimeState::col_offset(facing)});
        assert_false(offsets.has(key));
        offsets.set(key, true);
    }
    assert_eq(offsets.size(), 4);
}

// Abweichung Nr. 173. `twnm` Z. 5700 der G64 haengt ein `A=1` an: wer das
// Schatzlager verlaesst, schaut danach nach OSTEN und nicht mehr auf die
// Tuer. `A(1)=1` ist der Ostversatz (Z. 10). Die Referenzauflage laesst die
// Blickrichtung stehen.
void TestDungeon3dMovementService::test_leaving_the_treasure_room_turns_the_player_east() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 1;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::WEST;
    DungeonMovementService::leave_special_room(state);
    assert_eq(state->facing, DungeonRuntimeState::Facing::EAST, "G64 Z. 5700 `A=1`"_s);
}

// Der Schritt zurueck benutzt weiterhin die ALTE Blickrichtung -- `A=1`
// steht in Z. 5700 hinter `P=P-A(A)`. Ohne diesen Gegenfall waere der Test
// darueber auch dann gruen, wenn die Richtung schon vor dem Schritt
// umgesetzt wuerde und der Spieler in der falschen Zelle landete.
void TestDungeon3dMovementService::test_the_step_back_still_uses_the_old_facing() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 1;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::WEST;
    DungeonMovementService::leave_special_room(state);
    assert_eq(state->col, 1, "P=P-A(A) mit A=3 (West) fuehrt eine Spalte nach Osten"_s);
    assert_eq(state->row, 1);
}

static const ClassBinder<TestDungeon3dMovementService> binder_TestDungeon3dMovementService(
    "TestDungeon3dMovementService", "res://tests/test_dungeon_3d_movement_service.gd", [](ClassInfo& c) {
        c.test("test_move_into_wall_is_blocked", &TestDungeon3dMovementService::test_move_into_wall_is_blocked);
        c.test("test_move_into_free_cell_succeeds", &TestDungeon3dMovementService::test_move_into_free_cell_succeeds);
        c.test(
            "test_move_into_door_without_pass_flag_is_blocked",
            &TestDungeon3dMovementService::test_move_into_door_without_pass_flag_is_blocked);
        c.test(
            "test_move_into_door_with_pass_flag_succeeds_and_consumes_flag",
            &TestDungeon3dMovementService::test_move_into_door_with_pass_flag_succeeds_and_consumes_flag);
        c.test(
            "test_move_into_locked_cell_without_pass_flag_is_blocked_locked",
            &TestDungeon3dMovementService::test_move_into_locked_cell_without_pass_flag_is_blocked_locked);
        c.test(
            "test_move_into_locked_cell_with_pass_flag_succeeds",
            &TestDungeon3dMovementService::test_move_into_locked_cell_with_pass_flag_succeeds);
        c.test("test_move_out_of_bounds_treated_as_wall", &TestDungeon3dMovementService::test_move_out_of_bounds_treated_as_wall);
        c.test(
            "test_turn_updates_facing_and_clears_pass_flag", &TestDungeon3dMovementService::test_turn_updates_facing_and_clears_pass_flag);
        c.test(
            "test_all_four_facings_produce_distinct_offsets",
            &TestDungeon3dMovementService::test_all_four_facings_produce_distinct_offsets);
        c.test(
            "test_leaving_the_treasure_room_turns_the_player_east",
            &TestDungeon3dMovementService::test_leaving_the_treasure_room_turns_the_player_east);
        c.test("test_the_step_back_still_uses_the_old_facing", &TestDungeon3dMovementService::test_the_step_back_still_uses_the_old_facing);
    });

}  // namespace ddd
