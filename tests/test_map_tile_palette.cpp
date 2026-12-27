// Uebersetzt aus tests/test_map_tile_palette.gd
#include "tests/suite.h"

#include "game/map/map_tile_palette.h"

namespace ddd {

class TestMapTilePalette : public McpTestSuite {
    DDD_CLASS(TestMapTilePalette, McpTestSuite)
public:
    String suite_name() override;
    void test_returns_distinct_colors_for_all_tile_values();
    void test_fallback_color_differs_from_known_tiles();
    void test_atlas_index_matches_tile_id_in_range();
};

String TestMapTilePalette::suite_name() {
    return "map_tile_palette"_s;
}

void TestMapTilePalette::test_returns_distinct_colors_for_all_tile_values() {
    Dictionary seen;
    for (Int tile_id = 0; tile_id < MapTilePalette::TILE_COUNT; ++tile_id) {
        Color color = MapTilePalette::get_color_for_tile(tile_id);
        assert_false(seen.has(color), "Farbe fuer Tile %d ist nicht eindeutig: %s"_s % array({tile_id, color}));
        seen.set(color, true);
    }
    assert_eq(seen.size(), MapTilePalette::TILE_COUNT);
}

void TestMapTilePalette::test_fallback_color_differs_from_known_tiles() {
    Color fallback = MapTilePalette::get_color_for_tile(999);
    for (Int tile_id = 0; tile_id < MapTilePalette::TILE_COUNT; ++tile_id) {
        assert_ne(fallback, MapTilePalette::get_color_for_tile(tile_id));
    }
}

void TestMapTilePalette::test_atlas_index_matches_tile_id_in_range() {
    assert_eq(MapTilePalette::get_atlas_index_for_tile(0), 0);
    assert_eq(MapTilePalette::get_atlas_index_for_tile(19), 19);
    assert_eq(MapTilePalette::get_atlas_index_for_tile(20), MapTilePalette::FALLBACK_ATLAS_INDEX);
    assert_eq(MapTilePalette::get_atlas_index_for_tile(-1), MapTilePalette::FALLBACK_ATLAS_INDEX);
}

static const ClassBinder<TestMapTilePalette> binder_TestMapTilePalette(
    "TestMapTilePalette", "res://tests/test_map_tile_palette.gd", [](ClassInfo& c) {
        c.test("test_returns_distinct_colors_for_all_tile_values", &TestMapTilePalette::test_returns_distinct_colors_for_all_tile_values);
        c.test("test_fallback_color_differs_from_known_tiles", &TestMapTilePalette::test_fallback_color_differs_from_known_tiles);
        c.test("test_atlas_index_matches_tile_id_in_range", &TestMapTilePalette::test_atlas_index_matches_tile_id_in_range);
    });

}  // namespace ddd
