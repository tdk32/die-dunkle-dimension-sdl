// Uebersetzt aus tests/test_combat_water_pixel_regression.gd
#include "tests/suite.h"

#include "game/combat/combat_map_data.h"
#include "game/combat/combat_map_loader.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_enemy_catalog.h"

namespace ddd {

// Regressionsschutz fuer die Wasser-Vorlage: stellt sicher, dass eine
// kuenftige Aenderung nicht stillschweigend zur alten, fehlerhaften
// Blindfuellung (TERRAIN_GRASSLAND fuer alle Randzellen ausserhalb der
// Wasserflaeche) zurueckfaellt UND dass jede der 121 Zellen einen
// gueltigen, im Kampf-Tileset darstellbaren Wert traegt. Seit
// docs/combat_generic_terrain_pattern_analysis.md ist die Vorlage
// vollstaendig prozedural (kein Weltkarten-Ausschnitt mehr, siehe
// combat_map_loader.gd Klassendoku) -- world_position hat daher keinen
// Einfluss mehr auf das Ergebnis. Ergaenzt test_combat_water_template_edges.gd
// (dort: Detailwerte).
class TestCombatWaterPixelRegression : public McpTestSuite {
    DDD_CLASS(TestCombatWaterPixelRegression, McpTestSuite)
public:
    String suite_name() override;
    Ref<WorldEncounterData> _encounter(Vector2i world_position, String enemy_name = "Wassermann"_s);
    void test_all_cells_have_valid_or_known_decoration_tile_ids();
    void test_bottom_rows_are_not_uniformly_grassland();
    void test_template_is_independent_of_world_position();
    void test_wassermann_and_piratenschiff_produce_same_deterministic_core();
};

String TestCombatWaterPixelRegression::suite_name() {
    return "combat_water_pixel_regression"_s;
}

Ref<WorldEncounterData> TestCombatWaterPixelRegression::_encounter(Vector2i world_position, String enemy_name) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("water_regression_test"_s);
    encounter->enemy_name = enemy_name;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_GRASSLAND;
    encounter->world_position = world_position;
    encounter->player_level = 1;
    return encounter;
}

// Jede der 121 Zellen hat entweder einen gueltigen WorldTileTypes-Id-Wert
// oder eine der bekannten Kampf-Dekor-Kachel-IDs (24/25/70).
void TestCombatWaterPixelRegression::test_all_cells_have_valid_or_known_decoration_tile_ids() {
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

// Regression: die unteren Zeilen (6-10) sind NICHT mehr uniform
// TERRAIN_GRASSLAND (der alte Blindfuellwert) -- feste Seeds, bei denen
// mindestens eine der bis zu 5 Standardgrundflaechen-Dekorationen
// (Z. 63) in diesem Bereich landet und die alte Blindfuellungs-Annahme
// damit garantiert widerlegt (unseeded RNG waere hier ~3% flaky, da
// Dekorationen auch zufaellig komplett in die ueberschriebene
// Wasserflaeche fallen koennen, siehe combat_map_loader.gd Klassendoku).
void TestCombatWaterPixelRegression::test_bottom_rows_are_not_uniformly_grassland() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(5);
    Ref<CombatMapData> map_data = loader->build_for_encounter(_encounter(Vector2i(58, 84)), WorldTileTypes::TravelMode::FOOT, rng);
    assert_true(map_data != nullptr);
    bool all_grassland = true;
    for (Int row = 6; row < 11; ++row) {
        for (Int col = 0; col < 11; ++col) {
            if (map_data->tiles[row][col] != WorldTileTypes::Id::TERRAIN_GRASSLAND) {
                all_grassland = false;
            }
        }
    }
    assert_false(all_grassland, "untere Zeilen duerfen nicht mehr blind auf Grasland zurueckfallen (Regression zur alten Fuellung)"_s);
}

// Die Vorlage haengt nicht an world_position (reine POKE-Sequenz, kein
// Umgebungsbezug). Bei gleichem Wurf muss deshalb das GANZE Feld gleich
// sein -- vorher verglich dieser Test die Zeilen 0-4 zweier ungeseedeter
// Laeufe, was nur funktionierte, solange diese Zeilen gar keinen Zufall
// enthielten. Seit Z. 482 vollstaendig umgesetzt ist (acht Untiefen in
// Zeile 4), traegt auch dort ein Wurf hinein.
void TestCombatWaterPixelRegression::test_template_is_independent_of_world_position() {
    Ref<CombatMapLoader> loader_a = make<CombatMapLoader>();
    Ref<CombatMapLoader> loader_b = make<CombatMapLoader>();
    Ref<RandomNumberGenerator> rng_a = make<RandomNumberGenerator>();
    rng_a->set_seed(4242);
    Ref<RandomNumberGenerator> rng_b = make<RandomNumberGenerator>();
    rng_b->set_seed(4242);
    Ref<CombatMapData> map_a = loader_a->build_for_encounter(_encounter(Vector2i(58, 84)), WorldTileTypes::TravelMode::FOOT, rng_a);
    Ref<CombatMapData> map_b = loader_b->build_for_encounter(_encounter(Vector2i(20, 20)), WorldTileTypes::TravelMode::FOOT, rng_b);
    assert_true(map_a != nullptr && map_b != nullptr);
    for (Int row = 0; row < CombatMapData::HEIGHT; ++row) {
        assert_eq(map_a->tiles[row], map_b->tiles[row], "Zeile %d muss unabhaengig von world_position identisch sein"_s % row);
    }
}

// WASSERMANN loest dieselbe deterministische Kernvorlage aus wie die
// bereits bekannten Wasserkreaturen (Piratenschiff) -- keine
// unterschiedliche Behandlung je Gegnername.
void TestCombatWaterPixelRegression::test_wassermann_and_piratenschiff_produce_same_deterministic_core() {
    Ref<CombatMapLoader> loader_a = make<CombatMapLoader>();
    Ref<CombatMapLoader> loader_b = make<CombatMapLoader>();
    Ref<WorldEncounterData> wassermann_encounter = _encounter(Vector2i(58, 84), "Wassermann"_s);
    Ref<WorldEncounterData> pirate_encounter = _encounter(Vector2i(58, 84), "Piratenschiff"_s);
    pirate_encounter->enemy_original_id = WorldEnemyCatalog::ORIGINAL_ID_PIRATE_SHIP;
    Ref<CombatMapData> map_a =
        loader_a->build_for_encounter(wassermann_encounter, WorldTileTypes::TravelMode::FOOT, make<RandomNumberGenerator>());
    Ref<CombatMapData> map_b =
        loader_b->build_for_encounter(pirate_encounter, WorldTileTypes::TravelMode::FOOT, make<RandomNumberGenerator>());
    assert_true(map_a != nullptr && map_b != nullptr);
    assert_eq(map_a->map_variant_id, "water"_s);
    // Seit 2026-08-20 NICHT mehr dasselbe: Z. 67 gibt dem Piratenschiff ein
    // eigenes Deck (`IFK=2THENY=2:GOSUB503`). Gemeinsam bleibt die
    // Wasserflaeche der Zeilen 0-3, unterschiedlich ist alles, was das
    // Schiff belegt.
    assert_eq(map_b->map_variant_id, "water_pirate"_s);
    // Nur Zeile 0 bleibt gemeinsam: der Rumpf liegt mit Y=2 auf den Zeilen
    // 1-3, die vier Verlaengerungszellen aus GOSUB503 auf 4 und 5.
    assert_eq(map_a->tiles[0], map_b->tiles[0], "die oberste Wasserzeile ist bei beiden gleich"_s);
    for (Int col = 0; col < CombatMapData::WIDTH; ++col) {
        assert_eq(map_a->tiles[2][col], WorldTileTypes::Id::TERRAIN_WATER_SHALLOW, "ohne Piratenschiff bleibt Zeile 2 offenes Wasser"_s);
    }
    Int deck_cells = 0;
    for (Int row = 0; row < CombatMapData::HEIGHT; ++row) {
        for (Int col = 0; col < CombatMapData::WIDTH; ++col) {
            if (map_b->tiles[row][col] == WorldTileTypes::Id::TERRAIN_BRIDGE) {
                deck_cells += 1;
            }
        }
    }
    assert_true(deck_cells > 0, "das Piratenschiff muss ein Deck auf dem Feld haben"_s);
}

static const ClassBinder<TestCombatWaterPixelRegression> binder_TestCombatWaterPixelRegression(
    "TestCombatWaterPixelRegression", "res://tests/test_combat_water_pixel_regression.gd", [](ClassInfo& c) {
        c.test(
            "test_all_cells_have_valid_or_known_decoration_tile_ids",
            &TestCombatWaterPixelRegression::test_all_cells_have_valid_or_known_decoration_tile_ids);
        c.test(
            "test_bottom_rows_are_not_uniformly_grassland", &TestCombatWaterPixelRegression::test_bottom_rows_are_not_uniformly_grassland);
        c.test(
            "test_template_is_independent_of_world_position",
            &TestCombatWaterPixelRegression::test_template_is_independent_of_world_position);
        c.test(
            "test_wassermann_and_piratenschiff_produce_same_deterministic_core",
            &TestCombatWaterPixelRegression::test_wassermann_and_piratenschiff_produce_same_deterministic_core);
    });

}  // namespace ddd
