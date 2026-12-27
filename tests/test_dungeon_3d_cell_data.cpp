// Uebersetzt aus tests/test_dungeon_3d_cell_data.gd
#include "tests/suite.h"

#include "game/dungeon3d/dungeon_cell_data.h"

namespace ddd {

// Stufe 16: Basistests fuer DungeonCellData (Tile-Code-Klassifizierung,
// siehe docs/original_3d_dungeon_map_format.md Abschnitt 2).
class TestDungeon3dCellData : public McpTestSuite {
    DDD_CLASS(TestDungeon3dCellData, McpTestSuite)
public:
    String suite_name() override;
    void test_constructor_sets_fields();
    void test_default_tile_code_is_free();
    void test_blocks_line_of_sight_for_wall_door_and_locked();
    void test_does_not_block_line_of_sight_for_free_and_ladders();
    void test_is_ladder();
    void test_is_known_tile_code_range();
};

String TestDungeon3dCellData::suite_name() {
    return "dungeon_3d_cell_data"_s;
}

void TestDungeon3dCellData::test_constructor_sets_fields() {
    Ref<DungeonCellData> cell = make<DungeonCellData>(DungeonCellData::WALL, 3, 5);
    assert_eq(cell->tile_code, DungeonCellData::WALL);
    assert_eq(cell->row, 3);
    assert_eq(cell->col, 5);
}

void TestDungeon3dCellData::test_default_tile_code_is_free() {
    Ref<DungeonCellData> cell = make<DungeonCellData>();
    assert_eq(cell->tile_code, DungeonCellData::FREE);
}

void TestDungeon3dCellData::test_blocks_line_of_sight_for_wall_door_and_locked() {
    assert_true(DungeonCellData::blocks_line_of_sight(DungeonCellData::WALL));
    assert_true(DungeonCellData::blocks_line_of_sight(DungeonCellData::DOOR));
    assert_true(DungeonCellData::blocks_line_of_sight(DungeonCellData::LOCKED));
}

void TestDungeon3dCellData::test_does_not_block_line_of_sight_for_free_and_ladders() {
    assert_false(DungeonCellData::blocks_line_of_sight(DungeonCellData::FREE));
    assert_false(DungeonCellData::blocks_line_of_sight(DungeonCellData::LADDER_UP));
    assert_false(DungeonCellData::blocks_line_of_sight(DungeonCellData::LADDER_DOWN));
}

void TestDungeon3dCellData::test_is_ladder() {
    assert_true(DungeonCellData::is_ladder(DungeonCellData::LADDER_UP));
    assert_true(DungeonCellData::is_ladder(DungeonCellData::LADDER_DOWN));
    assert_false(DungeonCellData::is_ladder(DungeonCellData::FREE));
    assert_false(DungeonCellData::is_ladder(DungeonCellData::WALL));
}

void TestDungeon3dCellData::test_is_known_tile_code_range() {
    assert_true(DungeonCellData::is_known_tile_code(0));
    assert_true(DungeonCellData::is_known_tile_code(5));
    assert_false(DungeonCellData::is_known_tile_code(-1));
    assert_false(DungeonCellData::is_known_tile_code(6));
}

static const ClassBinder<TestDungeon3dCellData> binder_TestDungeon3dCellData(
    "TestDungeon3dCellData", "res://tests/test_dungeon_3d_cell_data.gd", [](ClassInfo& c) {
        c.test("test_constructor_sets_fields", &TestDungeon3dCellData::test_constructor_sets_fields);
        c.test("test_default_tile_code_is_free", &TestDungeon3dCellData::test_default_tile_code_is_free);
        c.test(
            "test_blocks_line_of_sight_for_wall_door_and_locked",
            &TestDungeon3dCellData::test_blocks_line_of_sight_for_wall_door_and_locked);
        c.test(
            "test_does_not_block_line_of_sight_for_free_and_ladders",
            &TestDungeon3dCellData::test_does_not_block_line_of_sight_for_free_and_ladders);
        c.test("test_is_ladder", &TestDungeon3dCellData::test_is_ladder);
        c.test("test_is_known_tile_code_range", &TestDungeon3dCellData::test_is_known_tile_code_range);
    });

}  // namespace ddd
