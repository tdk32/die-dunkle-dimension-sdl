// Uebersetzt aus tests/test_kroloc_castle_catalog.gd
#include "tests/suite.h"

#include "game/dungeon3d/dungeon_catalog.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_encounter_service.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/dungeon_trap_data.h"

namespace ddd {

// Katalogtests fuer Burg Kroloc (siehe
// docs/kroloc_castle_original_inventory.md, docs/kroloc_castle_map_format_and_extraction.md).
class TestKrolocCastleCatalog : public McpTestSuite {
    DDD_CLASS(TestKrolocCastleCatalog, McpTestSuite)
public:
    String suite_name() override;
    void test_list_available_ids_contains_kroloc_castle();
    void test_load_by_id_returns_valid_map();
    void test_load_by_id_rule_parameters_match_original();
    void test_load_by_id_start_position_matches_verified_original();
    void test_schatzhoehle_keeps_default_rule_parameters();
};

String TestKrolocCastleCatalog::suite_name() {
    return "kroloc_castle_catalog"_s;
}

void TestKrolocCastleCatalog::test_list_available_ids_contains_kroloc_castle() {
    TypedArray<String> ids = DungeonCatalog::list_available_ids();
    assert_true(ids.has("kroloc_castle"_s), "data/dungeons/kroloc_castle.json sollte gelistet werden"_s);
}

void TestKrolocCastleCatalog::test_load_by_id_returns_valid_map() {
    Ref<DungeonCatalog> catalog = make<DungeonCatalog>();
    Ref<DungeonMapData> map_data = catalog->load_by_id("kroloc_castle"_s);
    assert_true(map_data != nullptr, catalog->last_error);
    assert_eq(map_data->id, "kroloc_castle"_s);
    assert_eq(map_data->width, 20);
    assert_eq(map_data->level_count(), 4);
}

void TestKrolocCastleCatalog::test_load_by_id_rule_parameters_match_original() {
    // Siehe docs/kroloc_castle_original_inventory.md Abschnitt 9.
    Ref<DungeonCatalog> catalog = make<DungeonCatalog>();
    Ref<DungeonMapData> map_data = catalog->load_by_id("kroloc_castle"_s);
    assert_true(map_data != nullptr, catalog->last_error);
    assert_eq(map_data->trap_chance_denominator, 7);
    assert_eq(map_data->encounter_chance_denominator, 5);
    assert_eq(map_data->encounter_level_divisor, 11);
    assert_false(map_data->supports_use_command_in_exploration);
}

void TestKrolocCastleCatalog::test_load_by_id_start_position_matches_verified_original() {
    // Verifiziert gegen docs/kroloc_castle_map_format_and_extraction.md
    // Abschnitt 2: Ebene 0, Zeile 11, Spalte 8, auf Tile **4**.
    //
    // Nr. 235: hier stand `LADDER_UP`, weil die Extraktion 3<->4
    // vertauschte. Das Rohbyte des Originals an Adresse 6551
    // (`ddd.mapp.prg`, Startzelle laut twnp Z. 10 `P=6551`) ist 4 -- und in
    // Burg Kroloc fuehrt genau diese Kachel ins Freie, weil Z. 920 dort die
    // Ebenenschrittweite abzieht statt sie zu addieren.
    Ref<DungeonCatalog> catalog = make<DungeonCatalog>();
    Ref<DungeonMapData> map_data = catalog->load_by_id("kroloc_castle"_s);
    assert_true(map_data != nullptr, catalog->last_error);
    assert_eq(map_data->start_level_index, 0);
    assert_eq(map_data->start_row, 11);
    assert_eq(map_data->start_col, 8);
    assert_eq(map_data->start_facing, DungeonRuntimeState::Facing::NORTH);
    Ref<DungeonLevelData> start_level = map_data->get_level(map_data->start_level_index);
    assert_true(start_level != nullptr);
    assert_eq(
        start_level->get_tile_code(map_data->start_row, map_data->start_col), DungeonCellData::LADDER_DOWN,
        "Rohbyte 6551 in ddd.mapp.prg ist 4"_s);
}

// Schatzhoehle bleibt bei ihren bisherigen Default-Regelparametern --
// Parametrisierung darf bestehendes Verhalten nicht veraendern.
void TestKrolocCastleCatalog::test_schatzhoehle_keeps_default_rule_parameters() {
    Ref<DungeonCatalog> catalog = make<DungeonCatalog>();
    Ref<DungeonMapData> map_data = catalog->load_by_id("schatzhoehle"_s);
    assert_true(map_data != nullptr, catalog->last_error);
    assert_eq(map_data->trap_chance_denominator, DungeonTrapData::TRAP_CHANCE_DENOMINATOR);
    assert_eq(map_data->encounter_chance_denominator, DungeonEncounterService::ENCOUNTER_CHANCE_DENOMINATOR);
    assert_eq(map_data->encounter_level_divisor, DungeonEncounterService::ENCOUNTER_LEVEL_DIVISOR);
    assert_true(map_data->supports_use_command_in_exploration);
}

static const ClassBinder<TestKrolocCastleCatalog> binder_TestKrolocCastleCatalog(
    "TestKrolocCastleCatalog", "res://tests/test_kroloc_castle_catalog.gd", [](ClassInfo& c) {
        c.test("test_list_available_ids_contains_kroloc_castle", &TestKrolocCastleCatalog::test_list_available_ids_contains_kroloc_castle);
        c.test("test_load_by_id_returns_valid_map", &TestKrolocCastleCatalog::test_load_by_id_returns_valid_map);
        c.test("test_load_by_id_rule_parameters_match_original", &TestKrolocCastleCatalog::test_load_by_id_rule_parameters_match_original);
        c.test(
            "test_load_by_id_start_position_matches_verified_original",
            &TestKrolocCastleCatalog::test_load_by_id_start_position_matches_verified_original);
        c.test(
            "test_schatzhoehle_keeps_default_rule_parameters", &TestKrolocCastleCatalog::test_schatzhoehle_keeps_default_rule_parameters);
    });

}  // namespace ddd
