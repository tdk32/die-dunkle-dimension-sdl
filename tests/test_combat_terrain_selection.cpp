// Uebersetzt aus tests/test_combat_terrain_selection.gd
#include "tests/suite.h"

#include "game/combat/combat_map_data.h"
#include "game/combat/combat_map_loader.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_enemy_catalog.h"

namespace ddd {

// Prueft CombatMapLoader.resolve_template_variant() -- die zentrale,
// testbare Kampfkartenvorlagen-Auswahl aus dem Fuenf-Punkte-Folgeauftrag
// (Stufe 4, siehe docs/original_combat_terrain_selection_analysis.md).
// Original-Prioritaet (DDD-Quellcode.bas Z. 58-66): Spielerterrain (nur
// Bruecke hat eine eigene feste Vorlage) VOR Gegnertyp (Wasserkreatur-
// Fallback). Keine Kampfregeln, nur Vorlagenauswahl.
class TestCombatTerrainSelection : public McpTestSuite {
    DDD_CLASS(TestCombatTerrainSelection, McpTestSuite)
public:
    String suite_name() override;
    Ref<WorldEncounterData> _encounter(Int terrain_id, String enemy_name, Int original_id = -1);
    void test_player_land_enemy_land_resolves_to_default();
    void test_player_bridge_enemy_water_resolves_to_bridge();
    void test_player_bridge_pirate_ship_resolves_to_water();
    void test_player_water_enemy_water_resolves_to_water();
    void test_player_shoal_enemy_water_resolves_to_water();
    void test_player_land_enemy_water_creature_resolves_to_water();
    void test_water_creatures_bring_water_onto_every_terrain();
    void test_the_ground_below_the_water_keeps_the_terrain();
    void test_unknown_combination_never_returns_silent_empty_value();
    void test_the_open_sea_has_the_water_below_the_ship();
    void test_build_for_encounter_matches_resolved_variant();
};

String TestCombatTerrainSelection::suite_name() {
    return "combat_terrain_selection"_s;
}

Ref<WorldEncounterData> TestCombatTerrainSelection::_encounter(Int terrain_id, String enemy_name, Int original_id) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("terrain_selection_test"_s);
    encounter->enemy_name = enemy_name;
    encounter->enemy_original_id = original_id;
    encounter->enemy_count = 1;
    encounter->terrain_id = terrain_id;
    encounter->world_position = Vector2i(58, 84);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

// Spieler Land, Gegner Land -> generischer Standardgrundflaechen-Pfad
// (kein eigenes Terrain belegt, siehe DDD-Quellcode.bas Z. 63).
void TestCombatTerrainSelection::test_player_land_enemy_land_resolves_to_default() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<WorldEncounterData> encounter = _encounter(WorldTileTypes::Id::TERRAIN_GRASSLAND, "Brueckentrolle"_s);
    assert_eq(loader->resolve_template_variant(encounter), "default"_s);
}

// Spieler Bruecke, Gegner Wasser -> Bruecke gewinnt (Original-Prioritaet,
// Z. 64 "IFL=11GOTO483" wird VOR Z. 66 "IFK<5GOTO482" geprueft).
void TestCombatTerrainSelection::test_player_bridge_enemy_water_resolves_to_bridge() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<WorldEncounterData> encounter = _encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "WASSERMANN"_s, 1);
    assert_eq(loader->resolve_template_variant(encounter), "bridge"_s);
}

// Nur das Piratenschiff verlaesst den Brueckenzweig wieder
// (Z. 605 "IFK=2THENL=3:GOTO63", Nr. 405).
void TestCombatTerrainSelection::test_player_bridge_pirate_ship_resolves_to_water() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<WorldEncounterData> encounter =
        _encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Piratenschiff"_s, WorldEnemyCatalog::ORIGINAL_ID_PIRATE_SHIP);
    assert_eq(loader->resolve_template_variant(encounter), "water"_s);
}

// Spieler Wasser, Gegner Wasser -> Wasser-Vorlage (kein eigener L-Zweig
// fuer reines Wasserterrain im Original, Wasserkreatur-Fallback greift).
void TestCombatTerrainSelection::test_player_water_enemy_water_resolves_to_water() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<WorldEncounterData> encounter =
        _encounter(WorldTileTypes::Id::TERRAIN_WATER_SHALLOW, "Piratenschiff"_s, WorldEnemyCatalog::ORIGINAL_ID_PIRATE_SHIP);
    assert_eq(loader->resolve_template_variant(encounter), "water"_s);
}

// Spieler Untiefe (TERRAIN_WATER_SHOAL), Gegner Wasser -> ebenfalls Wasser-Vorlage.
void TestCombatTerrainSelection::test_player_shoal_enemy_water_resolves_to_water() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<WorldEncounterData> encounter =
        _encounter(WorldTileTypes::Id::TERRAIN_WATER_SHOAL, "Piratenschiff"_s, WorldEnemyCatalog::ORIGINAL_ID_PIRATE_SHIP);
    assert_eq(loader->resolve_template_variant(encounter), "water"_s);
}

// Spieler Land (Wiese), Gegner Wasserkreatur -> Wasser-Vorlage gewinnt
// trotz Landterrain unter dem Spieler (live-VICE-bestaetigter Kernfall,
// siehe docs/combat_visual_five_issue_reproduction.md Punkt E).
void TestCombatTerrainSelection::test_player_land_enemy_water_creature_resolves_to_water() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<WorldEncounterData> encounter = _encounter(WorldTileTypes::Id::TERRAIN_GRASSLAND, "Wassermann"_s);
    assert_eq(loader->resolve_template_variant(encounter), "water"_s);
}

// Nr. 398, am Original gemessen: die Gelaendezweige Z. 476-481 springen mit
// `GOTO64` zurueck, Z. 66 zeichnet das Wasser darueber. Ein Wassertier hat
// also auf jedem Gelaende Wasser; darunter bleibt das Gelaende stehen.
void TestCombatTerrainSelection::test_water_creatures_bring_water_onto_every_terrain() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(7);
    for (Int terrain : array_of<Int>(
             {WorldTileTypes::Id::TERRAIN_BUSHLAND, WorldTileTypes::Id::TERRAIN_FOREST, WorldTileTypes::Id::TERRAIN_SWAMP,
              WorldTileTypes::Id::TERRAIN_DESERT, WorldTileTypes::Id::TERRAIN_HILLS})) {
        Ref<CombatMapData> map_data =
            loader->build_for_encounter(_encounter(terrain, "Wassermann"_s), WorldTileTypes::TravelMode::FOOT, rng);
        assert_eq(map_data->map_variant_id, "water"_s);
        for (Int y = 0; y < 4; ++y) {
            for (Int x = 0; x < CombatMapData::WIDTH; ++x) {
                assert_eq(map_data->tiles[y][x], WorldTileTypes::Id::TERRAIN_WATER_SHALLOW);
            }
        }
        assert_false(map_data->enemy_spawn_candidates.is_empty());
    }
}

void TestCombatTerrainSelection::test_the_ground_below_the_water_keeps_the_terrain() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(7);
    Ref<CombatMapData> map_data = make<CombatMapLoader>()->build_for_encounter(
        _encounter(WorldTileTypes::Id::TERRAIN_HILLS, "Wassermann"_s), WorldTileTypes::TravelMode::FOOT, rng);
    Dictionary ground;
    for (Int y = 6; y < CombatMapData::HEIGHT; ++y) {
        for (Int x = 0; x < CombatMapData::WIDTH; ++x) {
            ground.set(map_data->tiles[y][x], true);
        }
    }
    assert_true(ground.has(WorldTileTypes::Id::TERRAIN_DESERT), "Sand kommt nur aus der Huegelfolge"_s);
}

// Unbekannte Kombination (kein Terrain-/Gegner-Beleg) -- kein stiller
// Fallback auf einen unbenannten/leeren Wert: resolve_template_variant()
// liefert IMMER einen der acht benannten, dokumentierten Werte.
void TestCombatTerrainSelection::test_unknown_combination_never_returns_silent_empty_value() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<WorldEncounterData> encounter = _encounter(WorldTileTypes::Id::TERRAIN_MOUNTAIN, "Voellig Unbekannter Gegner"_s);
    String variant = loader->resolve_template_variant(encounter);
    assert_true(
        one_of(variant, {"bridge"_s, "water"_s, "forest"_s, "bush"_s, "swamp"_s, "desert"_s, "hills"_s, "default"_s}),
        "unbekannte Kombination muss auf einen der acht definierten Werte fallen, nicht auf einen stillen/leeren Wert: %s"_s % variant);
    assert_eq(variant, "default"_s);
}

// Nr. 494: Z. 496 fuellt das Feld mit der Kachel unter dem Schiff.
void TestCombatTerrainSelection::test_the_open_sea_has_the_water_below_the_ship() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    for (Int enemy : array_of<Int>({2, 3})) {
        for (Int terrain : array_of<Int>({WorldTileTypes::Id::TERRAIN_WATER_DEEP, WorldTileTypes::Id::TERRAIN_WATER_SHALLOW})) {
            Ref<WorldEncounterData> encounter = _encounter(terrain, ""_s, enemy);
            encounter->world_monster_index = enemy;
            Ref<CombatMapData> map_data =
                loader->build_for_encounter(encounter, WorldTileTypes::TravelMode::SHIP, make<RandomNumberGenerator>());
            assert_eq(map_data->get_tile(Vector2i(0, 0)), terrain, "Gegner %d"_s % enemy);
        }
    }
}

// build_for_encounter() muss dieselbe Entscheidung wie resolve_template_variant()
// tatsaechlich umsetzen (map_variant_id auf dem Ergebnis).
void TestCombatTerrainSelection::test_build_for_encounter_matches_resolved_variant() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<WorldEncounterData> encounter = _encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Wassermann"_s);
    String expected_variant = loader->resolve_template_variant(encounter);
    Ref<CombatMapData> map_data = loader->build_for_encounter(encounter, WorldTileTypes::TravelMode::FOOT, make<RandomNumberGenerator>());
    assert_true(map_data != nullptr);
    assert_eq(map_data->map_variant_id, expected_variant);
    assert_eq(expected_variant, "bridge"_s);
}

static const ClassBinder<TestCombatTerrainSelection> binder_TestCombatTerrainSelection(
    "TestCombatTerrainSelection", "res://tests/test_combat_terrain_selection.gd", [](ClassInfo& c) {
        c.test(
            "test_player_land_enemy_land_resolves_to_default",
            &TestCombatTerrainSelection::test_player_land_enemy_land_resolves_to_default);
        c.test(
            "test_player_bridge_enemy_water_resolves_to_bridge",
            &TestCombatTerrainSelection::test_player_bridge_enemy_water_resolves_to_bridge);
        c.test(
            "test_player_bridge_pirate_ship_resolves_to_water",
            &TestCombatTerrainSelection::test_player_bridge_pirate_ship_resolves_to_water);
        c.test(
            "test_player_water_enemy_water_resolves_to_water",
            &TestCombatTerrainSelection::test_player_water_enemy_water_resolves_to_water);
        c.test(
            "test_player_shoal_enemy_water_resolves_to_water",
            &TestCombatTerrainSelection::test_player_shoal_enemy_water_resolves_to_water);
        c.test(
            "test_player_land_enemy_water_creature_resolves_to_water",
            &TestCombatTerrainSelection::test_player_land_enemy_water_creature_resolves_to_water);
        c.test(
            "test_water_creatures_bring_water_onto_every_terrain",
            &TestCombatTerrainSelection::test_water_creatures_bring_water_onto_every_terrain);
        c.test(
            "test_the_ground_below_the_water_keeps_the_terrain",
            &TestCombatTerrainSelection::test_the_ground_below_the_water_keeps_the_terrain);
        c.test(
            "test_unknown_combination_never_returns_silent_empty_value",
            &TestCombatTerrainSelection::test_unknown_combination_never_returns_silent_empty_value);
        c.test(
            "test_the_open_sea_has_the_water_below_the_ship", &TestCombatTerrainSelection::test_the_open_sea_has_the_water_below_the_ship);
        c.test(
            "test_build_for_encounter_matches_resolved_variant",
            &TestCombatTerrainSelection::test_build_for_encounter_matches_resolved_variant);
    });

}  // namespace ddd
