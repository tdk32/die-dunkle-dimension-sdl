// Uebersetzt aus tests/test_combat_bridge_pixel_regression.gd
#include "tests/suite.h"

#include "game/combat/combat_map_data.h"
#include "game/combat/combat_map_loader.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Regressionsschutz fuer die Bruecken-Vorlage: stellt sicher, dass eine
// kuenftige Aenderung nicht stillschweigend zur alten, fehlerhaften
// Blindfuellung (TERRAIN_WATER_DEEP fuer alle Randzellen) zurueckfaellt
// UND dass jede der 121 Zellen einen gueltigen, im Kampf-Tileset
// darstellbaren Wert traegt. Seit docs/combat_generic_terrain_pattern_analysis.md
// ist die Vorlage vollstaendig prozedural (kein Weltkarten-Ausschnitt mehr,
// siehe combat_map_loader.gd Klassendoku) -- world_position hat daher
// keinen Einfluss mehr auf das Ergebnis (siehe
// test_deck_and_water_strip_are_independent_of_world_position, hier auf
// ALLE Zellen erweitert). Ergaenzt test_combat_bridge_template_edges.gd
// (dort: Detailwerte) und test_combat_bridge_color_mapping.gd (Farbe statt
// Terrain-ID).
class TestCombatBridgePixelRegression : public McpTestSuite {
    DDD_CLASS(TestCombatBridgePixelRegression, McpTestSuite)
public:
    String suite_name() override;
    Ref<WorldEncounterData> _encounter(Vector2i world_position);
    void test_all_cells_have_valid_or_known_decoration_tile_ids();
    void test_corner_blocks_are_not_uniformly_deep_water();
    void test_deck_and_water_strip_are_independent_of_world_position();
};

String TestCombatBridgePixelRegression::suite_name() {
    return "combat_bridge_pixel_regression"_s;
}

Ref<WorldEncounterData> TestCombatBridgePixelRegression::_encounter(Vector2i world_position) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("bridge_regression_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = 2;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = world_position;
    encounter->player_level = 1;
    return encounter;
}

// Jede der 121 Zellen hat entweder einen gueltigen WorldTileTypes-Id-Wert
// oder eine der bekannten Kampf-Dekor-Kachel-IDs (24/25/70, siehe
// CombatMapLoader.TILE_DECOR_A/_B/_TREE) -- kein Out-of-Bounds-Sentinelwert
// (-1) und kein unbekannter Wert darf durchsickern.
void TestCombatBridgePixelRegression::test_all_cells_have_valid_or_known_decoration_tile_ids() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = [&] {
        const Ref<WorldEncounterData> part1 = _encounter(Vector2i(2, 2));
        const Int part2 = WorldTileTypes::TravelMode::FOOT;
        const Ref<RandomNumberGenerator> part3 = make<RandomNumberGenerator>();
        return loader->build_for_encounter(part1, part2, part3);
    }();
    assert_true(map_data != nullptr);
    Array known_decoration_ids = array({CombatMapLoader::TILE_DECOR_A, CombatMapLoader::TILE_DECOR_B, CombatMapLoader::TILE_DECOR_TREE});
    for (PackedInt32Array row : map_data->tiles) {
        for (Int value : row) {
            assert_true(
                WorldTileTypes::is_valid_id(value) || known_decoration_ids.has(value),
                "Zelle mit ungueltigem Tile-Wert %d gefunden"_s % value);
        }
    }
}

// Regression: NICHT mehr alle vier Eckbloecke identisch TERRAIN_WATER_DEEP
// (der alte, garantiert falsche Blindfuellwert) -- an einer Position mit
// bekanntem, nicht-Wasser-Umgebungsterrain (siehe world_map.json an
// (58,84), bereits in test_combat_bridge_template_edges.gd verifiziert).
void TestCombatBridgePixelRegression::test_corner_blocks_are_not_uniformly_deep_water() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = [&] {
        const Ref<WorldEncounterData> part1 = _encounter(Vector2i(58, 84));
        const Int part2 = WorldTileTypes::TravelMode::FOOT;
        const Ref<RandomNumberGenerator> part3 = make<RandomNumberGenerator>();
        return loader->build_for_encounter(part1, part2, part3);
    }();
    assert_true(map_data != nullptr);
    bool top_left_corner_all_deep_water = true;
    for (Int row = 0; row < 3; ++row) {
        for (Int col = 0; col < 3; ++col) {
            if (map_data->tiles[row][col] != WorldTileTypes::Id::TERRAIN_WATER_DEEP) {
                top_left_corner_all_deep_water = false;
            }
        }
    }
    assert_false(
        top_left_corner_all_deep_water,
        "obere linke Ecke darf nicht mehr blind auf Tiefwasser zurueckfallen (Regression zur alten Fuellung)"_s);
}

// Deck-/Wasserstreifen-Zellwerte bleiben unabhaengig von world_position
// deterministisch (reine POKE-Sequenz, kein Umgebungsbezug) --
// Regressionsschutz fuer den quellcodebelegten Kernanteil der Vorlage.
void TestCombatBridgePixelRegression::test_deck_and_water_strip_are_independent_of_world_position() {
    Ref<CombatMapLoader> loader_a = make<CombatMapLoader>();
    Ref<CombatMapLoader> loader_b = make<CombatMapLoader>();
    Ref<CombatMapData> map_a = [&] {
        const Ref<WorldEncounterData> part1 = _encounter(Vector2i(58, 84));
        const Int part2 = WorldTileTypes::TravelMode::FOOT;
        const Ref<RandomNumberGenerator> part3 = make<RandomNumberGenerator>();
        return loader_a->build_for_encounter(part1, part2, part3);
    }();
    Ref<CombatMapData> map_b = [&] {
        const Ref<WorldEncounterData> part1 = _encounter(Vector2i(20, 20));
        const Int part2 = WorldTileTypes::TravelMode::FOOT;
        const Ref<RandomNumberGenerator> part3 = make<RandomNumberGenerator>();
        return loader_b->build_for_encounter(part1, part2, part3);
    }();
    assert_true(map_a != nullptr && map_b != nullptr);
    for (Int row = 3; row < 8; ++row) {
        for (Int col = 2; col < 9; ++col) {
            assert_eq(
                map_a->tiles[row][col], map_b->tiles[row][col],
                "Deckzelle (%d,%d) muss unabhaengig von world_position identisch sein"_s % array({col, row}));
        }
    }
    for (Int row : array_of<Int>({0, 1, 2, 8, 9, 10})) {
        for (Int col = 3; col < 8; ++col) {
            assert_eq(
                map_a->tiles[row][col], map_b->tiles[row][col],
                "Wasserstreifenzelle (%d,%d) muss unabhaengig von world_position identisch sein"_s % array({col, row}));
        }
    }
}

static const ClassBinder<TestCombatBridgePixelRegression> binder_TestCombatBridgePixelRegression(
    "TestCombatBridgePixelRegression", "res://tests/test_combat_bridge_pixel_regression.gd", [](ClassInfo& c) {
        c.test(
            "test_all_cells_have_valid_or_known_decoration_tile_ids",
            &TestCombatBridgePixelRegression::test_all_cells_have_valid_or_known_decoration_tile_ids);
        c.test(
            "test_corner_blocks_are_not_uniformly_deep_water",
            &TestCombatBridgePixelRegression::test_corner_blocks_are_not_uniformly_deep_water);
        c.test(
            "test_deck_and_water_strip_are_independent_of_world_position",
            &TestCombatBridgePixelRegression::test_deck_and_water_strip_are_independent_of_world_position);
    });

}  // namespace ddd
