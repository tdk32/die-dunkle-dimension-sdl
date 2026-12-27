// Uebersetzt aus tests/test_map_loader.gd
#include "tests/suite.h"

#include "game/map/map_data.h"
#include "game/map/map_loader.h"

namespace ddd {

class TestMapLoader : public McpTestSuite {
    DDD_CLASS(TestMapLoader, McpTestSuite)
public:
    inline static const String FIXTURE_VALID = "res://tests/fixtures/map_fixture_valid.json"_s;
    inline static const String FIXTURE_RAGGED = "res://tests/fixtures/map_fixture_invalid_ragged.json"_s;
    inline static const String FIXTURE_BROKEN_JSON = "res://tests/fixtures/map_fixture_invalid_json.json"_s;
    inline static const String FIXTURE_OBJECT_SCHEMA = "res://tests/fixtures/map_fixture_object_schema.json"_s;
    inline static const String MISSING_PATH = "res://tests/fixtures/does_not_exist.json"_s;
    inline static const String WORLD_MAP_PATH = "res://data/maps/world_map.json"_s;

    String suite_name() override;
    void test_loads_valid_array_schema();
    void test_loads_object_schema();
    void test_missing_file_reports_error();
    void test_invalid_json_reports_error();
    void test_ragged_rows_are_rejected();
    void test_real_world_map_loads_and_matches_expected_shape();
};

String TestMapLoader::suite_name() {
    return "map_loader"_s;
}

void TestMapLoader::test_loads_valid_array_schema() {
    Ref<MapLoader> loader = make<MapLoader>();
    Ref<MapData> data = loader->load_from_file(FIXTURE_VALID);
    assert_true(data != nullptr, loader->last_error);
    assert_eq(data->get_width(), 3);
    assert_eq(data->get_height(), 3);
    assert_eq(data->get_tile_id(Vector2i(2, 2)), 8);
}

void TestMapLoader::test_loads_object_schema() {
    Ref<MapLoader> loader = make<MapLoader>();
    Ref<MapData> data = loader->load_from_file(FIXTURE_OBJECT_SCHEMA);
    assert_true(data != nullptr, loader->last_error);
    assert_eq(data->get_width(), 2);
    assert_eq(data->get_height(), 2);
}

void TestMapLoader::test_missing_file_reports_error() {
    Ref<MapLoader> loader = make<MapLoader>();
    Ref<MapData> data = loader->load_from_file(MISSING_PATH);
    assert_true(data == nullptr);
    assert_contains(loader->last_error, "nicht gefunden"_s);
}

void TestMapLoader::test_invalid_json_reports_error() {
    Ref<MapLoader> loader = make<MapLoader>();
    Ref<MapData> data = loader->load_from_file(FIXTURE_BROKEN_JSON);
    assert_true(data == nullptr);
    assert_contains(loader->last_error, "JSON"_s);
}

void TestMapLoader::test_ragged_rows_are_rejected() {
    Ref<MapLoader> loader = make<MapLoader>();
    Ref<MapData> data = loader->load_from_file(FIXTURE_RAGGED);
    assert_true(data == nullptr);
    assert_contains(loader->last_error, "Breite"_s);
}

void TestMapLoader::test_real_world_map_loads_and_matches_expected_shape() {
    Ref<MapLoader> loader = make<MapLoader>();
    Ref<MapData> data = loader->load_from_file(WORLD_MAP_PATH);
    assert_true(data != nullptr, loader->last_error);
    assert_eq(data->get_width(), 156);
    assert_eq(data->get_height(), 156);
    Vector2i min_max = data->get_min_max_tile_value();
    assert_eq(min_max.x, 0);
    assert_eq(min_max.y, 19);
}

static const ClassBinder<TestMapLoader> binder_TestMapLoader("TestMapLoader", "res://tests/test_map_loader.gd", [](ClassInfo& c) {
    c.test("test_loads_valid_array_schema", &TestMapLoader::test_loads_valid_array_schema);
    c.test("test_loads_object_schema", &TestMapLoader::test_loads_object_schema);
    c.test("test_missing_file_reports_error", &TestMapLoader::test_missing_file_reports_error);
    c.test("test_invalid_json_reports_error", &TestMapLoader::test_invalid_json_reports_error);
    c.test("test_ragged_rows_are_rejected", &TestMapLoader::test_ragged_rows_are_rejected);
    c.test("test_real_world_map_loads_and_matches_expected_shape", &TestMapLoader::test_real_world_map_loads_and_matches_expected_shape);
});

}  // namespace ddd
