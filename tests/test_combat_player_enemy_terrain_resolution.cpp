// Uebersetzt aus tests/test_combat_player_enemy_terrain_resolution.gd
#include "tests/suite.h"

#include "game/combat/combat_actor_catalog.h"
#include "game/combat/combat_enemy_stats.h"
#include "game/combat/combat_map_loader.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_enemy_catalog.h"
#include "game/world/world_enemy_data.h"

namespace ddd {

// Prueft CombatMapLoader._is_water_creature() -- die datengetriebene,
// ID-basierte Wasserkreatur-Erkennung (Stufe 9, siehe
// docs/combat_visual_five_issue_reproduction.md Punkt E). Zwei stabile
// Quellen, keine Namenssuche im Sinne einer String-Heuristik: (1)
// WorldEnemyData.movement_type ueber encounter.enemy_original_id (fuer
// Aussenwelt-Roamer mit eigenem Eintrag, auch wenn deren Kampfgrafik eine
// andere Tabellenzeile "ausleiht"), (2) die eigene (nicht geliehene)
// combat_enemy_stats.json-Zeile ueber
// CombatActorCatalog.project_encounter_mapping.monster_index.
class TestCombatPlayerEnemyTerrainResolution : public McpTestSuite {
    DDD_CLASS(TestCombatPlayerEnemyTerrainResolution, McpTestSuite)
public:
    String suite_name() override;
    Ref<WorldEncounterData> _encounter(String enemy_name, Int original_id = -1);
    void test_piratenschiff_is_water_creature_via_world_enemy_data();
    void test_water_group_members_are_not_water_creatures();
    void test_wassermann_is_water_creature_via_own_combat_stats_row();
    void test_bruecken_troll_is_not_water_creature();
    void test_moorleichen_is_not_water_creature();
    void test_unknown_enemy_name_is_not_water_creature();
};

String TestCombatPlayerEnemyTerrainResolution::suite_name() {
    return "combat_player_enemy_terrain_resolution"_s;
}

Ref<WorldEncounterData> TestCombatPlayerEnemyTerrainResolution::_encounter(String enemy_name, Int original_id) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("water_creature_test"_s);
    encounter->enemy_name = enemy_name;
    encounter->enemy_original_id = original_id;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_GRASSLAND;
    encounter->world_position = Vector2i(58, 84);
    encounter->player_level = 1;
    return encounter;
}

// Piratenschiff (Leittyp K=2, movement_type=SWIM), obwohl die Kampfgrafik/
// -werte RAEUBER (Index 34, Land) ausleihen -- der Leittyp selbst kaempft im
// Original nie mit (Z. 511). Katalog 1 (WorldEnemyData) muss hier den
// Ausschlag geben, nicht die geliehene Kampfwerttabellenzeile.
void TestCombatPlayerEnemyTerrainResolution::test_piratenschiff_is_water_creature_via_world_enemy_data() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<WorldEncounterData> encounter = _encounter("Piratenschiff"_s, WorldEnemyCatalog::ORIGINAL_ID_PIRATE_SHIP);
    assert_true(loader->_is_water_creature(encounter));
    // Gegenprobe: die geliehene combat_enemy_stats-Zeile (RAEUBER, Index 34)
    // ist selbst KEIN Wassertyp -- bestaetigt, dass Pfad 1 (WorldEnemyData)
    // tatsaechlich noetig ist, nicht nur zufaellig mit Pfad 2 uebereinstimmt.
    Dictionary mapping = CombatActorCatalog::get_project_encounter_mapping("Piratenschiff"_s);
    Dictionary stats = CombatEnemyStats::get_stats_by_index(to_int(mapping["monster_index"_s]));
    assert_eq(to_int(stats["movement_type"_s]), WorldEnemyData::MovementType::WALK);
}

// RAEUBER (Index 34) und ZAUBERER (Index 36) sind Landgegner -- Tabelle 50938
// fuehrt beide mit movement_type=0. Sie sind Mitglieder der Wasserbegegnung
// (Z. 506), aber selbst keine Wasserkreaturen: ein auf der Weltkarte
// erwanderter RAEUBER darf keine Wasser-Kampfvorlage ziehen. Bis 2026-08-09
// hiess Index 34 in world_enemies.json "Piratenschiff" mit movement_type=swim
// und tat genau das (siehe docs/mixed_enemy_groups_analysis.md Abschnitt 3.2).
void TestCombatPlayerEnemyTerrainResolution::test_water_group_members_are_not_water_creatures() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<WorldEncounterData> robber = _encounter("Raeuber"_s, WorldEnemyCatalog::ORIGINAL_ID_ROBBER);
    assert_false(loader->_is_water_creature(robber));
    Ref<WorldEncounterData> wizard = _encounter("Zauberer"_s, WorldEnemyCatalog::ORIGINAL_ID_WIZARD);
    assert_false(loader->_is_water_creature(wizard));
}

// WASSERMANN: kein WorldEnemyData-Eintrag (original_id bleibt -1), aber
// eine EIGENE (nicht geliehene) combat_enemy_stats-Zeile (Index 1,
// movement_type=SWIM) ueber project_encounter_mapping.monster_index --
// Pfad 2 muss hier greifen.
void TestCombatPlayerEnemyTerrainResolution::test_wassermann_is_water_creature_via_own_combat_stats_row() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<WorldEncounterData> encounter = _encounter("Wassermann"_s);
    assert_eq(encounter->enemy_original_id, -1, "Wassermann hat bewusst keinen WorldEnemyData-Eintrag"_s);
    assert_true(loader->_is_water_creature(encounter));
}

// Landgegner (Brueckentrolle) ist keine Wasserkreatur.
void TestCombatPlayerEnemyTerrainResolution::test_bruecken_troll_is_not_water_creature() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<WorldEncounterData> encounter = _encounter("Brueckentrolle"_s);
    assert_false(loader->_is_water_creature(encounter));
}

// Landgegner (Moorleichen, eigene Kampfwertzeile ZOMBIE) ist keine
// Wasserkreatur.
void TestCombatPlayerEnemyTerrainResolution::test_moorleichen_is_not_water_creature() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<WorldEncounterData> encounter = _encounter("Moorleichen"_s);
    assert_false(loader->_is_water_creature(encounter));
}

// Unbekannter Gegnername (kein Mapping, kein original_id) -- sicherer
// Fehlerfall, kein Absturz, kein stiller Wasser-Fallback.
void TestCombatPlayerEnemyTerrainResolution::test_unknown_enemy_name_is_not_water_creature() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<WorldEncounterData> encounter = _encounter("Voellig Unbekannter Gegner"_s);
    assert_false(loader->_is_water_creature(encounter));
}

static const ClassBinder<TestCombatPlayerEnemyTerrainResolution> binder_TestCombatPlayerEnemyTerrainResolution(
    "TestCombatPlayerEnemyTerrainResolution", "res://tests/test_combat_player_enemy_terrain_resolution.gd", [](ClassInfo& c) {
        c.test(
            "test_piratenschiff_is_water_creature_via_world_enemy_data",
            &TestCombatPlayerEnemyTerrainResolution::test_piratenschiff_is_water_creature_via_world_enemy_data);
        c.test(
            "test_water_group_members_are_not_water_creatures",
            &TestCombatPlayerEnemyTerrainResolution::test_water_group_members_are_not_water_creatures);
        c.test(
            "test_wassermann_is_water_creature_via_own_combat_stats_row",
            &TestCombatPlayerEnemyTerrainResolution::test_wassermann_is_water_creature_via_own_combat_stats_row);
        c.test(
            "test_bruecken_troll_is_not_water_creature",
            &TestCombatPlayerEnemyTerrainResolution::test_bruecken_troll_is_not_water_creature);
        c.test("test_moorleichen_is_not_water_creature", &TestCombatPlayerEnemyTerrainResolution::test_moorleichen_is_not_water_creature);
        c.test(
            "test_unknown_enemy_name_is_not_water_creature",
            &TestCombatPlayerEnemyTerrainResolution::test_unknown_enemy_name_is_not_water_creature);
    });

}  // namespace ddd
