// Uebersetzt aus tests/test_dungeon_geometry_builder.gd
#include "tests/suite.h"

#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_geometry_builder.h"
#include "game/dungeon3d/dungeon_level_data.h"

namespace ddd {

// Stufe 16: Tests fuer DungeonGeometryBuilder (siehe
// docs/dungeon3d_geometry_generation.md). Prueft nur Struktur/Anzahl der
// erzeugten MeshInstance3D-Knoten, keine Pixelvergleiche.
class TestDungeonGeometryBuilder : public McpTestSuite {
    DDD_CLASS(TestDungeonGeometryBuilder, McpTestSuite)
public:
    String suite_name() override;
    void test_null_level_returns_empty_root();
    void test_single_free_cell_surrounded_by_out_of_bounds_gets_four_walls();
    void test_two_open_free_cells_share_no_wall_between_them();
    void test_wall_cell_itself_produces_no_floor_or_ceiling();
    void test_door_and_locked_neighbors_produce_separate_mesh_groups();
    void test_ladder_cell_uses_dedicated_ladder_floor_group();
};

String TestDungeonGeometryBuilder::suite_name() {
    return "dungeon_geometry_builder"_s;
}

void TestDungeonGeometryBuilder::test_null_level_returns_empty_root() {
    Ref<Node3D> root = DungeonGeometryBuilder::build_level_geometry(nullptr);
    assert_true(root != nullptr);
    assert_eq(root->get_child_count(), 0);
}

void TestDungeonGeometryBuilder::test_single_free_cell_surrounded_by_out_of_bounds_gets_four_walls() {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 1, 1, 1);
    level->cells = array_of<Ref<DungeonCellData>>({make<DungeonCellData>(DungeonCellData::FREE, 0, 0)});
    Ref<Node3D> root = DungeonGeometryBuilder::build_level_geometry(level);
    Ref<Node> walls = root->get_node_or_null("Walls"_s);
    Ref<Node> floor_node = root->get_node_or_null("Floor"_s);
    Ref<Node> ceiling = root->get_node_or_null("Ceiling"_s);
    assert_true(floor_node != nullptr);
    assert_true(ceiling != nullptr);
    assert_true(walls != nullptr);
    // 4 Wandflaechen x 4 Eckvertices (SurfaceTool.index() dedupliziert die
    // geteilte Kante der beiden Dreiecke pro Quad von 6 auf 4 Vertices).
    assert_eq(invoke(cast<MeshInstance3D>(walls)->mesh, "surface_get_array_len"_s, 0), 16);
}

void TestDungeonGeometryBuilder::test_two_open_free_cells_share_no_wall_between_them() {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 1, 2, 1);
    level->cells = array_of<Ref<DungeonCellData>>(
        {make<DungeonCellData>(DungeonCellData::FREE, 0, 0), make<DungeonCellData>(DungeonCellData::FREE, 0, 1)});
    Ref<Node3D> root = DungeonGeometryBuilder::build_level_geometry(level);
    Ref<MeshInstance3D> walls = cast<MeshInstance3D>(root->get_node_or_null("Walls"_s));
    assert_true(walls != nullptr);
    // Jede Zelle hat 3 blockierte Seiten (aussen) + 1 offene Seite
    // zueinander = 6 Wandflaechen gesamt (statt 8 bei zwei isolierten Zellen).
    assert_eq(invoke(walls->mesh, "surface_get_array_len"_s, 0), Int(6) * 4);  // 6 quads * 4 dedupl. Eckvertices
}

void TestDungeonGeometryBuilder::test_wall_cell_itself_produces_no_floor_or_ceiling() {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 1, 1, 1);
    level->cells = array_of<Ref<DungeonCellData>>({make<DungeonCellData>(DungeonCellData::WALL, 0, 0)});
    Ref<Node3D> root = DungeonGeometryBuilder::build_level_geometry(level);
    assert_true(root->get_node_or_null("Floor"_s) == nullptr);
    assert_true(root->get_node_or_null("Ceiling"_s) == nullptr);
    assert_true(root->get_node_or_null("Walls"_s) == nullptr);
}

void TestDungeonGeometryBuilder::test_door_and_locked_neighbors_produce_separate_mesh_groups() {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 1, 3, 1);
    level->cells = array_of<Ref<DungeonCellData>>(
        {make<DungeonCellData>(DungeonCellData::DOOR, 0, 0), make<DungeonCellData>(DungeonCellData::FREE, 0, 1),
         make<DungeonCellData>(DungeonCellData::LOCKED, 0, 2)});
    Ref<Node3D> root = DungeonGeometryBuilder::build_level_geometry(level);
    assert_true(root->get_node_or_null("Doors"_s) != nullptr);
    assert_true(root->get_node_or_null("Locked"_s) != nullptr);
    assert_true(root->get_node_or_null("Floor"_s) != nullptr);
}

void TestDungeonGeometryBuilder::test_ladder_cell_uses_dedicated_ladder_floor_group() {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 1, 1, 1);
    level->cells = array_of<Ref<DungeonCellData>>({make<DungeonCellData>(DungeonCellData::LADDER_DOWN, 0, 0)});
    Ref<Node3D> root = DungeonGeometryBuilder::build_level_geometry(level);
    assert_true(root->get_node_or_null("LadderFloor"_s) != nullptr);
    assert_true(root->get_node_or_null("Floor"_s) == nullptr);
}

static const ClassBinder<TestDungeonGeometryBuilder> binder_TestDungeonGeometryBuilder(
    "TestDungeonGeometryBuilder", "res://tests/test_dungeon_geometry_builder.gd", [](ClassInfo& c) {
        c.test("test_null_level_returns_empty_root", &TestDungeonGeometryBuilder::test_null_level_returns_empty_root);
        c.test(
            "test_single_free_cell_surrounded_by_out_of_bounds_gets_four_walls",
            &TestDungeonGeometryBuilder::test_single_free_cell_surrounded_by_out_of_bounds_gets_four_walls);
        c.test(
            "test_two_open_free_cells_share_no_wall_between_them",
            &TestDungeonGeometryBuilder::test_two_open_free_cells_share_no_wall_between_them);
        c.test(
            "test_wall_cell_itself_produces_no_floor_or_ceiling",
            &TestDungeonGeometryBuilder::test_wall_cell_itself_produces_no_floor_or_ceiling);
        c.test(
            "test_door_and_locked_neighbors_produce_separate_mesh_groups",
            &TestDungeonGeometryBuilder::test_door_and_locked_neighbors_produce_separate_mesh_groups);
        c.test(
            "test_ladder_cell_uses_dedicated_ladder_floor_group",
            &TestDungeonGeometryBuilder::test_ladder_cell_uses_dedicated_ladder_floor_group);
    });

}  // namespace ddd
