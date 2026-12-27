// Uebersetzt aus tests/test_combat_water_creature_catalog.gd
#include "tests/suite.h"

#include "game/combat/combat_actor_catalog.h"
#include "game/combat/combat_enemy_stats.h"
#include "game/combat/combat_map_loader.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_enemy_data.h"

namespace ddd {

// Prueft den Wasserkreatur-Katalog (Stufe 9, siehe
// docs/combat_visual_five_issue_reproduction.md Punkt E): alle fuenf
// Original-Wasserkreaturen (combat_enemy_stats.json Index 0-4,
// movement_type=1/Schwimmen) sowie speziell die WASSERMANN-Ergaenzung.
// Keine Namenssuche im Produktionscode -- alle Pruefungen hier nutzen
// stabile numerische IDs (index/monster_index/graphic_id).
class TestCombatWaterCreatureCatalog : public McpTestSuite {
    DDD_CLASS(TestCombatWaterCreatureCatalog, McpTestSuite)
public:
    static const TypedArray<Int>& WATER_CREATURE_INDICES();

    String suite_name() override;
    void test_indices_zero_to_four_are_all_swim_movement_type();
    void test_index_five_is_not_swim();
    void test_wassermann_has_project_encounter_mapping();
    void test_wassermann_mapping_points_to_swim_stats_row();
    void test_combat_map_loader_recognizes_wassermann();
};

const TypedArray<Int>& TestCombatWaterCreatureCatalog::WATER_CREATURE_INDICES() {
    static const TypedArray<Int> value = array_of<Int>({
        0, 1, 2, 3, 4  // SEEPFERDCHEN..RIESENKRAKE
    });
    return value;
}

String TestCombatWaterCreatureCatalog::suite_name() {
    return "combat_water_creature_catalog"_s;
}

// combat_enemy_stats.json Index 0-4 sind ausnahmslos movement_type=SWIM --
// Grundlage der "K<5"-Originalregel (siehe
// docs/original_combat_terrain_selection_analysis.md Abschnitt 2).
void TestCombatWaterCreatureCatalog::test_indices_zero_to_four_are_all_swim_movement_type() {
    for (Int index : WATER_CREATURE_INDICES()) {
        Dictionary stats = CombatEnemyStats::get_stats_by_index(index);
        assert_false(stats.is_empty(), "Index %d muss eine Kampfwertzeile besitzen"_s % index);
        assert_eq(to_int(stats["movement_type"_s]), WorldEnemyData::MovementType::SWIM, "Index %d muss movement_type=SWIM haben"_s % index);
    }
}

// Index 5 (JUNGDRACHE, movement_type=FLY) ist die erste NICHT-Wasserzeile
// -- bestaetigt die Grenze "K<5" exakt.
void TestCombatWaterCreatureCatalog::test_index_five_is_not_swim() {
    Dictionary stats = CombatEnemyStats::get_stats_by_index(5);
    assert_false(stats.is_empty());
    assert_true(to_int(stats["movement_type"_s]) != WorldEnemyData::MovementType::SWIM);
}

// WASSERMANN (Index 1) besitzt jetzt einen project_encounter_mapping-
// Eintrag, der auf seine EIGENE Kampfwertzeile zeigt (nicht geliehen).
void TestCombatWaterCreatureCatalog::test_wassermann_has_project_encounter_mapping() {
    Dictionary mapping = CombatActorCatalog::get_project_encounter_mapping("Wassermann"_s);
    assert_false(mapping.is_empty(), "Wassermann muss einen project_encounter_mapping-Eintrag besitzen"_s);
    assert_eq(to_int(mapping["monster_index"_s]), 1);
    assert_eq(to_int(mapping["graphic_id"_s]), 33);
    assert_eq(to_string(mapping["confidence"_s]), "confirmed"_s);
}

// Der WASSERMANN-Eintrag zeigt auf eine eigene, movement_type=SWIM Zeile.
void TestCombatWaterCreatureCatalog::test_wassermann_mapping_points_to_swim_stats_row() {
    Dictionary mapping = CombatActorCatalog::get_project_encounter_mapping("Wassermann"_s);
    Dictionary stats = CombatEnemyStats::get_stats_by_index(to_int(mapping["monster_index"_s]));
    assert_false(stats.is_empty());
    assert_eq(to_int(stats["movement_type"_s]), WorldEnemyData::MovementType::SWIM);
    assert_eq(to_string(stats["name"_s]), "WASSERMANN"_s);
}

// CombatMapLoader erkennt Wassermann jetzt als Wasserkreatur (End-zu-End-
// Verdrahtung, ergaenzt test_combat_player_enemy_terrain_resolution.gd).
void TestCombatWaterCreatureCatalog::test_combat_map_loader_recognizes_wassermann() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("catalog_wassermann_test"_s);
    encounter->enemy_name = "Wassermann"_s;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_GRASSLAND;
    encounter->world_position = Vector2i(58, 84);
    assert_true(loader->_is_water_creature(encounter));
}

static const ClassBinder<TestCombatWaterCreatureCatalog> binder_TestCombatWaterCreatureCatalog(
    "TestCombatWaterCreatureCatalog", "res://tests/test_combat_water_creature_catalog.gd", [](ClassInfo& c) {
        c.test(
            "test_indices_zero_to_four_are_all_swim_movement_type",
            &TestCombatWaterCreatureCatalog::test_indices_zero_to_four_are_all_swim_movement_type);
        c.test("test_index_five_is_not_swim", &TestCombatWaterCreatureCatalog::test_index_five_is_not_swim);
        c.test(
            "test_wassermann_has_project_encounter_mapping",
            &TestCombatWaterCreatureCatalog::test_wassermann_has_project_encounter_mapping);
        c.test(
            "test_wassermann_mapping_points_to_swim_stats_row",
            &TestCombatWaterCreatureCatalog::test_wassermann_mapping_points_to_swim_stats_row);
        c.test(
            "test_combat_map_loader_recognizes_wassermann", &TestCombatWaterCreatureCatalog::test_combat_map_loader_recognizes_wassermann);
    });

}  // namespace ddd
