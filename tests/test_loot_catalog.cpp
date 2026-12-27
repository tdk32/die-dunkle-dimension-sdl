// Uebersetzt aus tests/test_loot_catalog.gd
#include "tests/suite.h"

#include "game/loot/loot_catalog.h"
#include "game/loot/loot_table_data.h"

namespace ddd {

// Prueft LootCatalog und die Produktionsdaten unter data/loot/
// (Aufgabenstufe 2, siehe docs/combat_loot_analysis.md). TROLL (Index 22,
// Kategorie Monster) und RIESENAFFE (Index 18, Kategorie Tier) dienen als
// bereits datengetrieben bestaetigte Referenzgegner (siehe
// data/enemies/combat_enemy_stats.json).
class TestLootCatalog : public McpTestSuite {
    DDD_CLASS(TestLootCatalog, McpTestSuite)
public:
    inline static const String TABLES_PATH = "res://data/loot/enemy_loot_tables.json"_s;
    inline static const String GOLD_TABLES_PATH = "res://data/loot/gold_tables.json"_s;
    inline static const String MANIFEST_PATH = "res://data/loot/loot_manifest.json"_s;
    static constexpr Int TROLL_INDEX = 22;
    static constexpr Int RIESENAFFE_INDEX = 18;

    String suite_name() override;
    void test_production_data_files_exist();
    void test_exactly_two_production_tables();
    void test_monster_table_is_gold_eligible();
    void test_animal_table_is_not_gold_eligible();
    void test_production_tables_have_no_item_drops();
    void test_get_loot_table_for_enemy_resolves_monster_via_combat_index();
    void test_get_loot_table_for_enemy_resolves_animal_via_combat_index();
    void test_get_loot_table_for_enemy_unknown_index_returns_null();
    void test_get_loot_tables_for_encounter_returns_one_table_per_enemy();
    void test_validate_loot_data_reports_no_errors_for_production_tables();
    void test_is_item_supported_matches_equipment_slots();
    void test_no_absolute_paths_in_loot_data();
    void test_manifest_has_source_hashes();
};

String TestLootCatalog::suite_name() {
    return "loot_catalog"_s;
}

void TestLootCatalog::test_production_data_files_exist() {
    assert_true(FileAccess::file_exists(TABLES_PATH));
    assert_true(FileAccess::file_exists(GOLD_TABLES_PATH));
    assert_true(FileAccess::file_exists(MANIFEST_PATH));
}

void TestLootCatalog::test_exactly_two_production_tables() {
    TypedArray<Ref<LootTableData>> tables = LootCatalog::get_all_tables();
    assert_eq(tables.size(), 2, "Gold ist kategorie-, nicht gegnerabhaengig -- keine 38 identischen Eintraege (Abschnitt 11)"_s);
}

void TestLootCatalog::test_monster_table_is_gold_eligible() {
    Ref<LootTableData> table = LootCatalog::get_loot_table_for_category(1);
    assert_true(table != nullptr);
    assert_true(table->is_gold_eligible());
}

void TestLootCatalog::test_animal_table_is_not_gold_eligible() {
    Ref<LootTableData> table = LootCatalog::get_loot_table_for_category(0);
    assert_true(table != nullptr);
    assert_false(table->is_gold_eligible(), "Tiere besitzen nichts (manuals/manual.md Z. 2981)"_s);
}

void TestLootCatalog::test_production_tables_have_no_item_drops() {
    // Kernbefund docs/combat_loot_analysis.md Abschnitt 0: kein
    // Original-Itemdrop nach Kampf belegt.
    for (Ref<LootTableData> table : LootCatalog::get_all_tables()) {
        assert_true(table->item_rolls.is_empty(), "%s darf keine Item-Eintraege enthalten"_s % table->id);
    }
}

void TestLootCatalog::test_get_loot_table_for_enemy_resolves_monster_via_combat_index() {
    Ref<LootTableData> table = LootCatalog::get_loot_table_for_enemy(TROLL_INDEX);
    assert_true(table != nullptr);
    assert_true(table->is_gold_eligible());
}

void TestLootCatalog::test_get_loot_table_for_enemy_resolves_animal_via_combat_index() {
    Ref<LootTableData> table = LootCatalog::get_loot_table_for_enemy(RIESENAFFE_INDEX);
    assert_true(table != nullptr);
    assert_false(table->is_gold_eligible());
}

void TestLootCatalog::test_get_loot_table_for_enemy_unknown_index_returns_null() {
    Ref<LootTableData> table = LootCatalog::get_loot_table_for_enemy(9999);
    assert_true(table == nullptr);
}

void TestLootCatalog::test_get_loot_tables_for_encounter_returns_one_table_per_enemy() {
    TypedArray<Int> ids = array_of<Int>({TROLL_INDEX, TROLL_INDEX, RIESENAFFE_INDEX});
    TypedArray<Ref<LootTableData>> tables = LootCatalog::get_loot_tables_for_encounter(ids);
    assert_eq(tables.size(), 3);
    assert_true(tables[0]->is_gold_eligible());
    assert_false(tables[2]->is_gold_eligible());
}

void TestLootCatalog::test_validate_loot_data_reports_no_errors_for_production_tables() {
    TypedArray<String> errors = LootCatalog::validate_loot_data();
    assert_true(errors.is_empty(), "Unerwartete Validierungsfehler: %s"_s % str(errors));
}

void TestLootCatalog::test_is_item_supported_matches_equipment_slots() {
    assert_true(LootCatalog::is_item_supported("weapon"_s));
    assert_true(LootCatalog::is_item_supported("armor"_s));
    assert_true(LootCatalog::is_item_supported("shield"_s));
    assert_false(LootCatalog::is_item_supported("consumable"_s));
}

void TestLootCatalog::test_no_absolute_paths_in_loot_data() {
    for (String path : array_of<String>({TABLES_PATH, GOLD_TABLES_PATH, MANIFEST_PATH})) {
        Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
        String text = file->get_as_text();
        file->close();
        assert_false(text.contains("C:\\"_s), "Absoluter Windows-Pfad in %s"_s % path);
        assert_false(text.contains("C:/Users"_s), "Absoluter Benutzerpfad in %s"_s % path);
    }
}

void TestLootCatalog::test_manifest_has_source_hashes() {
    Ref<FileAccess> file = FileAccess::open(MANIFEST_PATH, FileAccess::READ);
    Dictionary manifest = JSON::parse_string(file->get_as_text()).to<Dictionary>();
    file->close();
    Array sources = manifest["source_files"_s].to<Array>();
    assert_true(sources.size() >= 2);
    Dictionary bas_source = sources[0].to<Dictionary>();
    assert_eq(to_string(bas_source["sha256"_s]).length(), 64);
}

static const ClassBinder<TestLootCatalog> binder_TestLootCatalog("TestLootCatalog", "res://tests/test_loot_catalog.gd", [](ClassInfo& c) {
    c.test("test_production_data_files_exist", &TestLootCatalog::test_production_data_files_exist);
    c.test("test_exactly_two_production_tables", &TestLootCatalog::test_exactly_two_production_tables);
    c.test("test_monster_table_is_gold_eligible", &TestLootCatalog::test_monster_table_is_gold_eligible);
    c.test("test_animal_table_is_not_gold_eligible", &TestLootCatalog::test_animal_table_is_not_gold_eligible);
    c.test("test_production_tables_have_no_item_drops", &TestLootCatalog::test_production_tables_have_no_item_drops);
    c.test(
        "test_get_loot_table_for_enemy_resolves_monster_via_combat_index",
        &TestLootCatalog::test_get_loot_table_for_enemy_resolves_monster_via_combat_index);
    c.test(
        "test_get_loot_table_for_enemy_resolves_animal_via_combat_index",
        &TestLootCatalog::test_get_loot_table_for_enemy_resolves_animal_via_combat_index);
    c.test(
        "test_get_loot_table_for_enemy_unknown_index_returns_null",
        &TestLootCatalog::test_get_loot_table_for_enemy_unknown_index_returns_null);
    c.test(
        "test_get_loot_tables_for_encounter_returns_one_table_per_enemy",
        &TestLootCatalog::test_get_loot_tables_for_encounter_returns_one_table_per_enemy);
    c.test(
        "test_validate_loot_data_reports_no_errors_for_production_tables",
        &TestLootCatalog::test_validate_loot_data_reports_no_errors_for_production_tables);
    c.test("test_is_item_supported_matches_equipment_slots", &TestLootCatalog::test_is_item_supported_matches_equipment_slots);
    c.test("test_no_absolute_paths_in_loot_data", &TestLootCatalog::test_no_absolute_paths_in_loot_data);
    c.test("test_manifest_has_source_hashes", &TestLootCatalog::test_manifest_has_source_hashes);
});

}  // namespace ddd
