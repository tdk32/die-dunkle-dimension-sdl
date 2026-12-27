// Uebersetzt aus tests/test_city_tile_catalog.gd
#include "tests/suite.h"

#include "game/cities/city_map_renderer.h"
#include "game/cities/city_tile_catalog.h"
#include "game/map/map_tileset_builder.h"

namespace ddd {

class TestCityTileCatalog : public McpTestSuite {
    DDD_CLASS(TestCityTileCatalog, McpTestSuite)
public:
    String suite_name() override;
    void test_catalog_loads_all_city_rows();
    void test_city_atlas_resource_exists();
    void test_city_tileset_configures_water_lava_animation();
};

String TestCityTileCatalog::suite_name() {
    return "city_tile_catalog"_s;
}

// Atlas-Zeilen seit tools/extract_city_water_lava_animation.py (siehe
// docs/water_lava_animation_implementation.md Abschnitt 5): jede Stadt
// belegt 16 Zeilen (Basiszeile + Animationsframes) statt vorher 1 --
// atlas_row = Stadt-Index * ROWS_PER_CITY_BLOCK.
void TestCityTileCatalog::test_catalog_loads_all_city_rows() {
    Ref<CityTileCatalog> catalog = make<CityTileCatalog>();
    assert_true(catalog->load_default(), catalog->last_error);
    assert_true(catalog->has_city("trisdic"_s));
    assert_true(catalog->has_city("worthal"_s));
    assert_true(catalog->has_city("mubrak"_s));
    assert_true(catalog->has_city("castle"_s));
    assert_eq(catalog->get_atlas_coords("trisdic"_s, 16), Vector2i(16, 0));
    assert_eq(catalog->get_atlas_coords("mubrak"_s, 16), Vector2i(16, 6 * CityTileCatalog::ROWS_PER_CITY_BLOCK));
    assert_eq(catalog->get_atlas_coords("castle"_s, 51), Vector2i(51, 7 * CityTileCatalog::ROWS_PER_CITY_BLOCK));
}

void TestCityTileCatalog::test_city_atlas_resource_exists() {
    assert_true(ResourceLoader::exists(CityTileCatalog::ATLAS_PATH));
}

// Wasser-/Lava-Animation (siehe docs/water_animation_original_analysis.md,
// live per vice-mcp aus dem Original disassembliert): dieselbe Zuordnung
// wie die Weltkarte (Tile 0=16 Frames, Tile 1/2/10=8 Frames), fuer alle 8
// Staedte/Schloss identisch gemessen.
void TestCityTileCatalog::test_city_tileset_configures_water_lava_animation() {
    Ref<CityMapRenderer> renderer = make<CityMapRenderer>();
    Ref<TileSet> tile_set = renderer->build_tileset(
        CityTileCatalog::TILE_SIZE, CityTileCatalog::ATLAS_PATH, CityTileCatalog::TILE_COUNT, CityTileCatalog::ROWS_PER_CITY_BLOCK,
        MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS());
    assert_true(tile_set != nullptr, renderer->last_error);
    Ref<TileSetAtlasSource> source = cast<TileSetAtlasSource>(tile_set->get_source(CityMapRenderer::SOURCE_ID));
    assert_true(source != nullptr);
    // trisdic liegt an Basiszeile 0 -- die animierten Spalten dort pruefen.
    for (Int tile_id : each<Int>(MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS().keys())) {
        Vector2i coords = Vector2i(tile_id, 0);
        Int expected_frames = MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS()[tile_id].to<Int>();
        assert_eq(source->get_tile_animation_frames_count(coords), expected_frames, "Tile %d"_s % tile_id);
    }
    // mubrak liegt an Basiszeile 6*16=96 -- dieselbe Konfiguration muss dort
    // ebenfalls greifen (nicht nur an der ersten Stadt).
    Int mubrak_base_row = 6 * CityTileCatalog::ROWS_PER_CITY_BLOCK;
    assert_eq(
        source->get_tile_animation_frames_count(Vector2i(0, mubrak_base_row)),
        MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS()[0].to<Int>());
    // Nicht-animierte Kachel (Spalte 4) darf an keiner Stadt-Basiszeile
    // eine Animation haben.
    assert_eq(source->get_tile_animation_frames_count(Vector2i(4, 0)), 1);
    assert_eq(source->get_tile_animation_frames_count(Vector2i(4, mubrak_base_row)), 1);
}

static const ClassBinder<TestCityTileCatalog> binder_TestCityTileCatalog(
    "TestCityTileCatalog", "res://tests/test_city_tile_catalog.gd", [](ClassInfo& c) {
        c.test("test_catalog_loads_all_city_rows", &TestCityTileCatalog::test_catalog_loads_all_city_rows);
        c.test("test_city_atlas_resource_exists", &TestCityTileCatalog::test_city_atlas_resource_exists);
        c.test(
            "test_city_tileset_configures_water_lava_animation", &TestCityTileCatalog::test_city_tileset_configures_water_lava_animation);
    });

}  // namespace ddd
