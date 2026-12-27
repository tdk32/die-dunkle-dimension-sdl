// Uebersetzt aus tests/test_world_viewport_renderer.gd
#include "tests/suite.h"

#include "game/map/map_data.h"
#include "game/map/world_viewport_renderer.h"

namespace ddd {

class TestWorldViewportRenderer : public McpTestSuite {
    DDD_CLASS(TestWorldViewportRenderer, McpTestSuite)
public:
    String suite_name() override;
    Ref<MapData> _make_map(Int width = 20, Int height = 20);
    void test_viewport_size_and_center_match_original_screen();
    void test_world_position_64_89_is_local_center();
    void test_viewport_corner_world_coordinates();
    void test_build_cells_returns_11_by_11_cells();
    void test_map_content_shifts_after_center_moves_one_step();
    void test_a_parked_vehicle_opens_the_view();
    void test_the_view_runs_across_the_west_and_east_edge();
    void test_out_of_bounds_cells_are_marked_without_map_access_error();
};

String TestWorldViewportRenderer::suite_name() {
    return "world_viewport_renderer"_s;
}

Ref<MapData> TestWorldViewportRenderer::_make_map(Int width, Int height) {
    TypedArray<PackedInt32Array> rows;
    for (Int y = 0, y_end = height; y < y_end; ++y) {
        PackedInt32Array row;
        row.resize(width);
        for (Int x = 0, x_end = width; x < x_end; ++x) {
            row.set(x, y * width + x);
        }
        rows.append(row);
    }
    return make<MapData>(width, height, rows);
}

void TestWorldViewportRenderer::test_viewport_size_and_center_match_original_screen() {
    Ref<WorldViewportRenderer> renderer = make<WorldViewportRenderer>();
    assert_eq(renderer->get_viewport_size(), Vector2i(11, 11));
    assert_eq(renderer->get_center(), Vector2i(5, 5));
    assert_eq(renderer->get_screen_origin(), Vector2i(8, 8));
}

void TestWorldViewportRenderer::test_world_position_64_89_is_local_center() {
    Ref<WorldViewportRenderer> renderer = make<WorldViewportRenderer>();
    Vector2i center = Vector2i(64, 89);
    assert_eq(renderer->world_to_viewport(center, center), Vector2i(5, 5));
    assert_eq(renderer->viewport_to_world(Vector2i(5, 5), center), center);
}

void TestWorldViewportRenderer::test_viewport_corner_world_coordinates() {
    Ref<WorldViewportRenderer> renderer = make<WorldViewportRenderer>();
    Vector2i center = Vector2i(64, 89);
    assert_eq(renderer->viewport_to_world(Vector2i(0, 0), center), Vector2i(59, 84));
    assert_eq(renderer->viewport_to_world(Vector2i(10, 0), center), Vector2i(69, 84));
    assert_eq(renderer->viewport_to_world(Vector2i(0, 10), center), Vector2i(59, 94));
    assert_eq(renderer->viewport_to_world(Vector2i(10, 10), center), Vector2i(69, 94));
}

void TestWorldViewportRenderer::test_build_cells_returns_11_by_11_cells() {
    Ref<WorldViewportRenderer> renderer = make<WorldViewportRenderer>();
    Ref<MapData> map_data = _make_map();
    TypedArray<PackedInt32Array> cells = renderer->build_cells(map_data, Vector2i(10, 10));
    assert_eq(cells.size(), 11);
    for (PackedInt32Array row : cells) {
        assert_eq(row.size(), 11);
    }
    assert_eq(cells[5][5], map_data->get_tile_id(Vector2i(10, 10)));
}

void TestWorldViewportRenderer::test_map_content_shifts_after_center_moves_one_step() {
    Ref<WorldViewportRenderer> renderer = make<WorldViewportRenderer>();
    Ref<MapData> map_data = _make_map();
    TypedArray<PackedInt32Array> before = renderer->build_cells(map_data, Vector2i(10, 10));
    TypedArray<PackedInt32Array> after = renderer->build_cells(map_data, Vector2i(11, 10));
    assert_eq(before[5][5], map_data->get_tile_id(Vector2i(10, 10)));
    assert_eq(after[5][5], map_data->get_tile_id(Vector2i(11, 10)));
    assert_eq(after[5][4], before[5][5]);
}

// Nr. 491: ein Pferd im Wald verdeckt den Baum, der sonst die Sicht nimmt.
void TestWorldViewportRenderer::test_a_parked_vehicle_opens_the_view() {
    Ref<WorldViewportRenderer> renderer = make<WorldViewportRenderer>();
    TypedArray<PackedInt32Array> rows;
    for (Int y = 0; y < 20; ++y) {
        PackedInt32Array row;
        row.resize(20);
        row.fill(3);
        rows.append(row);
    }
    rows[9].set(10, 5);
    Ref<MapData> map_data = make<MapData>(20, 20, rows);
    Vector2i center = Vector2i(10, 10);
    assert_eq(renderer->build_cells(map_data, center)[3][5], WorldViewportRenderer::SHADOWED_TILE_ID);
    TypedArray<Vector2i> vehicles = array_of<Vector2i>({Vector2i(10, 9)});
    assert_eq(renderer->build_cells(map_data, center, true, vehicles)[3][5], 3);
}

// Nr. 489: die Karte ist in Ost-West-Richtung ein Ring, auch im Bild.
void TestWorldViewportRenderer::test_the_view_runs_across_the_west_and_east_edge() {
    Ref<WorldViewportRenderer> renderer = make<WorldViewportRenderer>();
    Ref<MapData> map_data = _make_map();
    TypedArray<PackedInt32Array> west = renderer->build_cells(map_data, Vector2i(0, 10), false);
    assert_eq(west[5][4], map_data->get_tile_id(Vector2i(19, 10)));
    assert_eq(west[5][0], map_data->get_tile_id(Vector2i(15, 10)));
    TypedArray<PackedInt32Array> east = renderer->build_cells(map_data, Vector2i(19, 10), false);
    assert_eq(east[5][6], map_data->get_tile_id(Vector2i(0, 10)));
    assert_eq(renderer->last_out_of_bounds_count, 0);
}

void TestWorldViewportRenderer::test_out_of_bounds_cells_are_marked_without_map_access_error() {
    Ref<WorldViewportRenderer> renderer = make<WorldViewportRenderer>();
    Ref<MapData> map_data = _make_map();
    TypedArray<PackedInt32Array> cells = renderer->build_cells(map_data, Vector2i(0, 0));
    assert_true(renderer->last_out_of_bounds_count > 0);
    assert_eq(cells[0][0], WorldViewportRenderer::OUT_OF_BOUNDS_TILE_ID);
    assert_eq(cells[5][5], map_data->get_tile_id(Vector2i(0, 0)));
}

static const ClassBinder<TestWorldViewportRenderer> binder_TestWorldViewportRenderer(
    "TestWorldViewportRenderer", "res://tests/test_world_viewport_renderer.gd", [](ClassInfo& c) {
        c.test(
            "test_viewport_size_and_center_match_original_screen",
            &TestWorldViewportRenderer::test_viewport_size_and_center_match_original_screen);
        c.test("test_world_position_64_89_is_local_center", &TestWorldViewportRenderer::test_world_position_64_89_is_local_center);
        c.test("test_viewport_corner_world_coordinates", &TestWorldViewportRenderer::test_viewport_corner_world_coordinates);
        c.test("test_build_cells_returns_11_by_11_cells", &TestWorldViewportRenderer::test_build_cells_returns_11_by_11_cells);
        c.test(
            "test_map_content_shifts_after_center_moves_one_step",
            &TestWorldViewportRenderer::test_map_content_shifts_after_center_moves_one_step);
        c.test("test_a_parked_vehicle_opens_the_view", &TestWorldViewportRenderer::test_a_parked_vehicle_opens_the_view);
        c.test(
            "test_the_view_runs_across_the_west_and_east_edge",
            &TestWorldViewportRenderer::test_the_view_runs_across_the_west_and_east_edge);
        c.test(
            "test_out_of_bounds_cells_are_marked_without_map_access_error",
            &TestWorldViewportRenderer::test_out_of_bounds_cells_are_marked_without_map_access_error);
    });

}  // namespace ddd
