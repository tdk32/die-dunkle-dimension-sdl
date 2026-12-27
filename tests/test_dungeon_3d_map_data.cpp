// Uebersetzt aus tests/test_dungeon_3d_map_data.gd
#include "tests/suite.h"

#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"

namespace ddd {

// Stufe 16: Basistests fuer DungeonLevelData/DungeonMapData (reine
// Datenklassen, siehe docs/dungeon3d_architecture.md).
class TestDungeon3dMapData : public McpTestSuite {
    DDD_CLASS(TestDungeon3dMapData, McpTestSuite)
public:
    String suite_name() override;
    Ref<DungeonLevelData> _make_level(Int level_index, Int gewoelbe_nr, Int width, Int height);
    void test_level_in_bounds();
    void test_level_get_tile_code_out_of_bounds_returns_wall();
    void test_level_get_tile_code_in_bounds();
    void test_level_cell_count();
    void test_map_data_get_level_and_has_level();
    void test_make_start_runtime_state();
    void test_runtime_state_round_trips_through_dictionary();
    void test_facing_rotation_helpers();
    void test_facing_offsets_match_original_convention();
};

String TestDungeon3dMapData::suite_name() {
    return "dungeon_3d_map_data"_s;
}

Ref<DungeonLevelData> TestDungeon3dMapData::_make_level(Int level_index, Int gewoelbe_nr, Int width, Int height) {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(level_index, gewoelbe_nr, width, height);
    TypedArray<Ref<DungeonCellData>> cells;
    for (Int row = 0, row_end = height; row < row_end; ++row) {
        for (Int col = 0, col_end = width; col < col_end; ++col) {
            Int tile_code = row == 0 || col == 0 ? DungeonCellData::WALL : DungeonCellData::FREE;
            cells.append(make<DungeonCellData>(tile_code, row, col));
        }
    }
    level->cells = cells;
    return level;
}

void TestDungeon3dMapData::test_level_in_bounds() {
    Ref<DungeonLevelData> level = _make_level(0, 1, 3, 3);
    assert_true(level->is_in_bounds(0, 0));
    assert_true(level->is_in_bounds(2, 2));
    assert_false(level->is_in_bounds(-1, 0));
    assert_false(level->is_in_bounds(0, 3));
    assert_false(level->is_in_bounds(3, 0));
}

void TestDungeon3dMapData::test_level_get_tile_code_out_of_bounds_returns_wall() {
    Ref<DungeonLevelData> level = _make_level(0, 1, 3, 3);
    assert_eq(level->get_tile_code(-1, 0), DungeonCellData::WALL);
    assert_eq(level->get_tile_code(0, 5), DungeonCellData::WALL);
}

void TestDungeon3dMapData::test_level_get_tile_code_in_bounds() {
    Ref<DungeonLevelData> level = _make_level(0, 1, 3, 3);
    assert_eq(level->get_tile_code(0, 0), DungeonCellData::WALL);
    assert_eq(level->get_tile_code(1, 1), DungeonCellData::FREE);
}

void TestDungeon3dMapData::test_level_cell_count() {
    Ref<DungeonLevelData> level = _make_level(0, 1, 3, 3);
    assert_eq(level->cell_count(), 9);
}

void TestDungeon3dMapData::test_map_data_get_level_and_has_level() {
    Ref<DungeonMapData> map_data = make<DungeonMapData>();
    map_data->levels = array_of<Ref<DungeonLevelData>>({_make_level(0, 1, 3, 3), _make_level(1, 2, 3, 3)});
    assert_true(map_data->has_level(0));
    assert_true(map_data->has_level(1));
    assert_false(map_data->has_level(2));
    assert_eq(map_data->get_level(1)->gewoelbe_nr, 2);
    assert_eq(map_data->level_count(), 2);
}

void TestDungeon3dMapData::test_make_start_runtime_state() {
    Ref<DungeonMapData> map_data = make<DungeonMapData>();
    map_data->id = "schatzhoehle"_s;
    map_data->start_level_index = 0;
    map_data->start_row = 3;
    map_data->start_col = 2;
    map_data->start_facing = DungeonRuntimeState::Facing::NORTH;
    Ref<DungeonRuntimeState> state = map_data->make_start_runtime_state();
    assert_eq(state->dungeon_id, "schatzhoehle"_s);
    assert_eq(state->level_index, 0);
    assert_eq(state->row, 3);
    assert_eq(state->col, 2);
    assert_eq(state->facing, DungeonRuntimeState::Facing::NORTH);
    assert_true(state->is_active);
}

void TestDungeon3dMapData::test_runtime_state_round_trips_through_dictionary() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->dungeon_id = "schatzhoehle"_s;
    state->level_index = 2;
    state->row = 4;
    state->col = 7;
    state->facing = DungeonRuntimeState::Facing::EAST;
    state->light_source = DungeonRuntimeState::LightSource::TORCH;
    state->light_remaining = 42;
    state->door_pass_flag = true;
    state->is_active = true;
    Ref<DungeonRuntimeState> restored = DungeonRuntimeState::from_dictionary(state->to_dictionary());
    assert_eq(restored->dungeon_id, "schatzhoehle"_s);
    assert_eq(restored->level_index, 2);
    assert_eq(restored->row, 4);
    assert_eq(restored->col, 7);
    assert_eq(restored->facing, DungeonRuntimeState::Facing::EAST);
    assert_eq(restored->light_source, DungeonRuntimeState::LightSource::TORCH);
    assert_eq(restored->light_remaining, 42);
    assert_true(restored->door_pass_flag);
    assert_true(restored->is_active);
}

void TestDungeon3dMapData::test_facing_rotation_helpers() {
    assert_eq(DungeonRuntimeState::turn_right(DungeonRuntimeState::Facing::NORTH), DungeonRuntimeState::Facing::EAST);
    assert_eq(DungeonRuntimeState::turn_left(DungeonRuntimeState::Facing::NORTH), DungeonRuntimeState::Facing::WEST);
    assert_eq(DungeonRuntimeState::turn_about(DungeonRuntimeState::Facing::NORTH), DungeonRuntimeState::Facing::SOUTH);
    assert_eq(DungeonRuntimeState::turn_right(DungeonRuntimeState::Facing::WEST), DungeonRuntimeState::Facing::NORTH);
}

void TestDungeon3dMapData::test_facing_offsets_match_original_convention() {
    // Original: Norden = -Zeile, Osten = +Spalte (siehe
    // docs/original_3d_dungeon_map_format.md Abschnitt 4).
    assert_eq(DungeonRuntimeState::row_offset(DungeonRuntimeState::Facing::NORTH), -1);
    assert_eq(DungeonRuntimeState::row_offset(DungeonRuntimeState::Facing::SOUTH), 1);
    assert_eq(DungeonRuntimeState::col_offset(DungeonRuntimeState::Facing::EAST), 1);
    assert_eq(DungeonRuntimeState::col_offset(DungeonRuntimeState::Facing::WEST), -1);
}

static const ClassBinder<TestDungeon3dMapData> binder_TestDungeon3dMapData(
    "TestDungeon3dMapData", "res://tests/test_dungeon_3d_map_data.gd", [](ClassInfo& c) {
        c.test("test_level_in_bounds", &TestDungeon3dMapData::test_level_in_bounds);
        c.test(
            "test_level_get_tile_code_out_of_bounds_returns_wall",
            &TestDungeon3dMapData::test_level_get_tile_code_out_of_bounds_returns_wall);
        c.test("test_level_get_tile_code_in_bounds", &TestDungeon3dMapData::test_level_get_tile_code_in_bounds);
        c.test("test_level_cell_count", &TestDungeon3dMapData::test_level_cell_count);
        c.test("test_map_data_get_level_and_has_level", &TestDungeon3dMapData::test_map_data_get_level_and_has_level);
        c.test("test_make_start_runtime_state", &TestDungeon3dMapData::test_make_start_runtime_state);
        c.test(
            "test_runtime_state_round_trips_through_dictionary", &TestDungeon3dMapData::test_runtime_state_round_trips_through_dictionary);
        c.test("test_facing_rotation_helpers", &TestDungeon3dMapData::test_facing_rotation_helpers);
        c.test("test_facing_offsets_match_original_convention", &TestDungeon3dMapData::test_facing_offsets_match_original_convention);
    });

}  // namespace ddd
