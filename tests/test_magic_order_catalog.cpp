// Uebersetzt aus tests/test_magic_order_catalog.gd
#include "tests/suite.h"

#include "game/magic_orders/magic_order_catalog.h"
#include "game/magic_orders/magic_order_data.h"

namespace ddd {

class TestMagicOrderCatalog : public McpTestSuite {
    DDD_CLASS(TestMagicOrderCatalog, McpTestSuite)
public:
    String suite_name() override;
    void test_get_all_magic_orders_returns_both_locations_with_original_displaynames();
    void test_scene_paths_use_stable_technical_names();
    void test_entry_position_matches_original_pattern();
    void test_teacher_and_master_counts();
    void test_get_magic_order_for_area();
    void test_get_magic_order_for_teacher();
    void test_validate_data_reports_no_errors();
    void test_catalog_reports_missing_manifest_safely();
    void test_get_magic_order_unknown_id_returns_null();
};

String TestMagicOrderCatalog::suite_name() {
    return "magic_order_catalog"_s;
}

void TestMagicOrderCatalog::test_get_all_magic_orders_returns_both_locations_with_original_displaynames() {
    TypedArray<Ref<MagicOrderData>> orders = MagicOrderCatalog::get_all_magic_orders();
    assert_eq(orders.size(), 2);
    Dictionary by_id;
    for (Ref<MagicOrderData> order : orders) {
        by_id.set(order->id, order);
    }
    assert_true(by_id.has("white_circle"_s));
    assert_true(by_id.has("black_tower"_s));
    Ref<MagicOrderData> white = by_id["white_circle"_s].to<MagicOrderData>();
    Ref<MagicOrderData> black = by_id["black_tower"_s].to<MagicOrderData>();
    assert_eq(white->display_name, "Tempel des Weissen Zirkels"_s);
    assert_eq(black->display_name, "Turm des Schwarzen Zirkels"_s);
    assert_eq(white->area_id, 10);
    assert_eq(black->area_id, 11);
    assert_eq(white->order, "weisse_magie"_s);
    assert_eq(black->order, "schwarze_magie"_s);
}

void TestMagicOrderCatalog::test_scene_paths_use_stable_technical_names() {
    Ref<MagicOrderData> white = MagicOrderCatalog::get_magic_order("white_circle"_s);
    Ref<MagicOrderData> black = MagicOrderCatalog::get_magic_order("black_tower"_s);
    assert_eq(white->scene_path, "res://scenes/magic_orders/white_circle_temple.tscn"_s);
    assert_eq(black->scene_path, "res://scenes/magic_orders/black_circle_tower.tscn"_s);
    assert_true(ResourceLoader::exists(white->scene_path));
    assert_true(ResourceLoader::exists(black->scene_path));
}

void TestMagicOrderCatalog::test_entry_position_matches_original_pattern() {
    for (Ref<MagicOrderData> order : MagicOrderCatalog::get_all_magic_orders()) {
        assert_eq(order->entry_local_position, Vector2i(17, 36));
        assert_eq(order->access_type, "world_map_tile"_s);
    }
}

void TestMagicOrderCatalog::test_teacher_and_master_counts() {
    Ref<MagicOrderData> white = MagicOrderCatalog::get_magic_order("white_circle"_s);
    Ref<MagicOrderData> black = MagicOrderCatalog::get_magic_order("black_tower"_s);
    assert_eq(white->spell_teacher_ids.size(), 8);
    assert_eq(white->spell_master_ids.size(), 1);
    assert_eq(black->spell_teacher_ids.size(), 8);
    assert_eq(black->spell_master_ids.size(), 0);
}

void TestMagicOrderCatalog::test_get_magic_order_for_area() {
    assert_eq(MagicOrderCatalog::get_magic_order_for_area(10)->id, "white_circle"_s);
    assert_eq(MagicOrderCatalog::get_magic_order_for_area(11)->id, "black_tower"_s);
    assert_true(MagicOrderCatalog::get_magic_order_for_area(999) == nullptr);
}

void TestMagicOrderCatalog::test_get_magic_order_for_teacher() {
    Ref<MagicOrderData> order = MagicOrderCatalog::get_magic_order_for_teacher("white_circle_ralph"_s);
    assert_true(order != nullptr);
    assert_eq(order->id, "white_circle"_s);
    Ref<MagicOrderData> master_order = MagicOrderCatalog::get_magic_order_for_teacher("white_circle_garthim"_s);
    assert_true(master_order != nullptr);
    assert_eq(master_order->id, "white_circle"_s);
    assert_true(MagicOrderCatalog::get_magic_order_for_teacher("does_not_exist"_s) == nullptr);
}

void TestMagicOrderCatalog::test_validate_data_reports_no_errors() {
    TypedArray<String> errors = MagicOrderCatalog::validate_data();
    assert_eq(errors.size(), 0, "\n"_s.join(PackedStringArray(errors)));
}

void TestMagicOrderCatalog::test_catalog_reports_missing_manifest_safely() {
    TypedArray<Ref<MagicOrderData>> orders = MagicOrderCatalog::get_all_magic_orders("res://data/magic_orders/does_not_exist.json"_s);
    assert_eq(orders.size(), 0);
}

void TestMagicOrderCatalog::test_get_magic_order_unknown_id_returns_null() {
    assert_true(MagicOrderCatalog::get_magic_order("does_not_exist"_s) == nullptr);
}

static const ClassBinder<TestMagicOrderCatalog> binder_TestMagicOrderCatalog(
    "TestMagicOrderCatalog", "res://tests/test_magic_order_catalog.gd", [](ClassInfo& c) {
        c.test(
            "test_get_all_magic_orders_returns_both_locations_with_original_displaynames",
            &TestMagicOrderCatalog::test_get_all_magic_orders_returns_both_locations_with_original_displaynames);
        c.test("test_scene_paths_use_stable_technical_names", &TestMagicOrderCatalog::test_scene_paths_use_stable_technical_names);
        c.test("test_entry_position_matches_original_pattern", &TestMagicOrderCatalog::test_entry_position_matches_original_pattern);
        c.test("test_teacher_and_master_counts", &TestMagicOrderCatalog::test_teacher_and_master_counts);
        c.test("test_get_magic_order_for_area", &TestMagicOrderCatalog::test_get_magic_order_for_area);
        c.test("test_get_magic_order_for_teacher", &TestMagicOrderCatalog::test_get_magic_order_for_teacher);
        c.test("test_validate_data_reports_no_errors", &TestMagicOrderCatalog::test_validate_data_reports_no_errors);
        c.test("test_catalog_reports_missing_manifest_safely", &TestMagicOrderCatalog::test_catalog_reports_missing_manifest_safely);
        c.test("test_get_magic_order_unknown_id_returns_null", &TestMagicOrderCatalog::test_get_magic_order_unknown_id_returns_null);
    });

}  // namespace ddd
