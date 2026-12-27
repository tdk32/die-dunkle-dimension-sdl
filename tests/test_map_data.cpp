// Uebersetzt aus tests/test_map_data.gd
#include "tests/suite.h"

#include "game/map/map_data.h"

namespace ddd {

class TestMapData : public McpTestSuite {
    DDD_CLASS(TestMapData, McpTestSuite)
public:
    String suite_name() override;
    Ref<MapData> _make_data();
    void test_get_width_and_height();
    void test_is_in_bounds_detects_corners();
    void test_get_tile_id_returns_expected_value();
    void test_get_tile_id_out_of_bounds_reports_error();
    void test_count_distinct_tile_values();
    void test_get_min_max_tile_value();
};

String TestMapData::suite_name() {
    return "map_data"_s;
}

Ref<MapData> TestMapData::_make_data() {
    TypedArray<PackedInt32Array> tiles =
        array_of<PackedInt32Array>({PackedInt32Array::of({0, 1, 2}), PackedInt32Array::of({3, 4, 5}), PackedInt32Array::of({6, 7, 8})});
    return make<MapData>(3, 3, tiles);
}

void TestMapData::test_get_width_and_height() {
    Ref<MapData> data = _make_data();
    assert_eq(data->get_width(), 3);
    assert_eq(data->get_height(), 3);
}

void TestMapData::test_is_in_bounds_detects_corners() {
    Ref<MapData> data = _make_data();
    assert_true(data->is_in_bounds(Vector2i(0, 0)));
    assert_true(data->is_in_bounds(Vector2i(2, 2)));
    assert_false(data->is_in_bounds(Vector2i(3, 0)));
    assert_false(data->is_in_bounds(Vector2i(0, 3)));
    assert_false(data->is_in_bounds(Vector2i(-1, 0)));
}

void TestMapData::test_get_tile_id_returns_expected_value() {
    Ref<MapData> data = _make_data();
    assert_eq(data->get_tile_id(Vector2i(1, 1)), 4);
    assert_eq(data->get_tile_id(Vector2i(2, 0)), 2);
}

void TestMapData::test_get_tile_id_out_of_bounds_reports_error() {
    Ref<MapData> data = _make_data();
    expect_script_error_containing("liegt ausserhalb der Karte"_s);
    Int value = data->get_tile_id(Vector2i(99, 99));
    assert_eq(value, -1);
}

void TestMapData::test_count_distinct_tile_values() {
    Ref<MapData> data = _make_data();
    assert_eq(data->count_distinct_tile_values(), 9);
}

void TestMapData::test_get_min_max_tile_value() {
    Ref<MapData> data = _make_data();
    Vector2i min_max = data->get_min_max_tile_value();
    assert_eq(min_max.x, 0);
    assert_eq(min_max.y, 8);
}

static const ClassBinder<TestMapData> binder_TestMapData("TestMapData", "res://tests/test_map_data.gd", [](ClassInfo& c) {
    c.test("test_get_width_and_height", &TestMapData::test_get_width_and_height);
    c.test("test_is_in_bounds_detects_corners", &TestMapData::test_is_in_bounds_detects_corners);
    c.test("test_get_tile_id_returns_expected_value", &TestMapData::test_get_tile_id_returns_expected_value);
    c.test("test_get_tile_id_out_of_bounds_reports_error", &TestMapData::test_get_tile_id_out_of_bounds_reports_error);
    c.test("test_count_distinct_tile_values", &TestMapData::test_count_distinct_tile_values);
    c.test("test_get_min_max_tile_value", &TestMapData::test_get_min_max_tile_value);
});

}  // namespace ddd
