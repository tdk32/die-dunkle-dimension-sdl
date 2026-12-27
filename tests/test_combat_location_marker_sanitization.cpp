// Uebersetzt aus tests/test_combat_location_marker_sanitization.gd
#include "tests/suite.h"

#include "game/combat/combat_map_data.h"
#include "game/combat/combat_map_loader.h"
#include "game/map/map_loader.h"
#include "game/map/world_tile_types.h"
#include "game/map/world_viewport_renderer.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Live-Sitzung 2026-08-04: ein echter, ueber Tastatureingabe ausgeloester
// Sumpf-Encounter (Moorleichen) bei Weltposition (61,94) zeigte im
// Kampfhintergrund einen sichtbaren Haus-Sprite -- die Druidenhuette
// (WorldTileTypes.Id.LOCATION_DRUID_HUT) liegt 8 Zellen oestlich, 5 Zellen
// noerdlich im sichtbaren 11x11-Ausschnitt (Zeile 0, Spalte 8) und wurde vom
// damaligen "world_viewport_reuse"-Pfad unveraendert als Kampf-Tile-ID
// uebernommen. Das Original zeigt im Kampfbildschirm ausschliesslich
// Gelaende, nie Orts-/Gebaeudegrafiken (siehe docs/combat_screen_analysis.md).
//
// Ueberholt durch einen groesseren Fund (siehe
// docs/combat_generic_terrain_pattern_analysis.md): das Kampffeld wird fuer
// JEDES Terrain vollstaendig prozedural erzeugt (DDD-Quellcode.bas Z. 63,
// live per VICE-MCP an einem echten Bruecken-Zufallskampf bestaetigt) -- es
// gibt seither KEINEN Codepfad mehr, der jemals die Weltkarte liest. Ein
// Ortsmarker-Leck ist damit architektonisch unmoeglich geworden, nicht nur
// per Sonderfall-Sanitisierung abgefangen. Diese Suite behaelt trotzdem
// einen generischen Regressionswaechter (Test 2) fuer den Fall, dass ein
// kuenftiger Umbau versehentlich wieder einen Weltkarten-Lesepfad einfuehrt.
class TestCombatLocationMarkerSanitization : public McpTestSuite {
    DDD_CLASS(TestCombatLocationMarkerSanitization, McpTestSuite)
public:
    static constexpr Vector2i DRUID_HUT_WORLD_POSITION = Vector2i(61, 94);

    String suite_name() override;
    void test_world_map_actually_contains_a_location_marker_in_view();
    void test_no_category_location_tile_survives_into_any_combat_variant();
};

String TestCombatLocationMarkerSanitization::suite_name() {
    return "combat_location_marker_sanitization"_s;
}

// Regressionsnachweis: die Weltkarte enthaelt an dieser Position tatsaechlich
// einen Ortsmarker im sichtbaren Ausschnitt -- reine Weltkarten-Datenprobe,
// unabhaengig vom Kampfsystem (belegt weiterhin die live beobachtete
// Ausgangslage von 2026-08-04).
void TestCombatLocationMarkerSanitization::test_world_map_actually_contains_a_location_marker_in_view() {
    Ref<MapLoader> loader = make<MapLoader>();
    Ref<MapData> world_map = loader->load_from_file("res://data/maps/world_map.json"_s);
    assert_true(world_map != nullptr, "Weltkarte muss ladbar sein"_s);
    Ref<WorldViewportRenderer> renderer = make<WorldViewportRenderer>();
    // Ohne Sichtlinie: geprueft wird die Kartendatenlage, nicht was der
    // Spieler von dort aus sehen kann (siehe docs/line_of_sight_analysis.md).
    TypedArray<PackedInt32Array> cells = renderer->build_cells(world_map, DRUID_HUT_WORLD_POSITION, false);
    assert_eq(cells[0][8], WorldTileTypes::Id::LOCATION_DRUID_HUT);
}

// Architektur-Invariante: KEIN Terrain-Variant darf jemals eine
// Category.LOCATION-Tile-ID in die Kampfkarte uebernehmen -- gilt jetzt
// fuer alle sieben Kampfvarianten (bridge/water/forest/bush/swamp/desert/
// hills/default), nicht mehr nur fuer den ehemaligen Sonderfall Sumpf.
void TestCombatLocationMarkerSanitization::test_no_category_location_tile_survives_into_any_combat_variant() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Array terrain_ids = array(
        {WorldTileTypes::Id::TERRAIN_BRIDGE, WorldTileTypes::Id::TERRAIN_GRASSLAND, WorldTileTypes::Id::TERRAIN_BUSHLAND,
         WorldTileTypes::Id::TERRAIN_FOREST, WorldTileTypes::Id::TERRAIN_SWAMP, WorldTileTypes::Id::TERRAIN_DESERT,
         WorldTileTypes::Id::TERRAIN_HILLS, WorldTileTypes::Id::TERRAIN_MOUNTAIN});
    for (Variant terrain_id : terrain_ids) {
        Ref<WorldEncounterData> encounter = make<WorldEncounterData>("location_marker_test"_s);
        encounter->enemy_name = "Moorleichen"_s;
        encounter->enemy_count = 2;
        encounter->terrain_id = terrain_id.to<Int>();
        encounter->world_position = DRUID_HUT_WORLD_POSITION;
        encounter->player_level = 1;
        encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
        Ref<CombatMapData> map_data =
            loader->build_for_encounter(encounter, WorldTileTypes::TravelMode::FOOT, make<RandomNumberGenerator>());
        assert_true(map_data != nullptr, "Terrain-ID %d"_s % terrain_id);
        for (PackedInt32Array row : map_data->tiles) {
            for (Int tile_id : row) {
                Int category = WorldTileTypes::get_info(tile_id)->category;
                assert_true(
                    category != WorldTileTypes::Category::LOCATION,
                    "Terrain-ID %d: Kampfkarte enthaelt Ortsmarker-Tile-ID %d, das darf nicht sein"_s % array({terrain_id, tile_id}));
            }
        }
    }
}

static const ClassBinder<TestCombatLocationMarkerSanitization> binder_TestCombatLocationMarkerSanitization(
    "TestCombatLocationMarkerSanitization", "res://tests/test_combat_location_marker_sanitization.gd", [](ClassInfo& c) {
        c.test(
            "test_world_map_actually_contains_a_location_marker_in_view",
            &TestCombatLocationMarkerSanitization::test_world_map_actually_contains_a_location_marker_in_view);
        c.test(
            "test_no_category_location_tile_survives_into_any_combat_variant",
            &TestCombatLocationMarkerSanitization::test_no_category_location_tile_survives_into_any_combat_variant);
    });

}  // namespace ddd
