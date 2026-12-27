// Uebersetzt aus tests/test_location_registry.gd
#include "tests/suite.h"

#include "game/core/game_state.h"
#include "game/locations/location_registry.h"
#include "game/map/world_tile_types.h"

namespace ddd {

// Deckt LocationRegistry.lookup() ab: Tile 14 bei (64,89) muss auf die
// implementierte Druidenhuette fuehren. Schloss, Staedte, Tempel des
// Weissen Zirkels (Tile 16) und Turm des Schwarzen Zirkels (Tile 15) sind
// implementiert, uebrige Ortstiles bleiben vorbereitet, und normales
// Terrain ist kein Ort.
class TestLocationRegistry : public McpTestSuite {
    DDD_CLASS(TestLocationRegistry, McpTestSuite)
public:
    String suite_name() override;
    void test_druid_cottage_tile_resolves_to_implemented_area_one();
    void test_druid_cottage_tile_resolves_regardless_of_coordinate();
    void test_normal_terrain_tile_is_not_a_location();
    void test_castle_tile_resolves_to_implemented_scene();
    void test_town_tile_resolves_known_coordinate_to_implemented_city();
    void test_trisdic_coordinate_resolves_to_implemented_scene();
    void test_original_literal_coordinate_no_longer_matches_any_known_town();
    void test_town_tile_with_unknown_coordinate_is_still_a_location();
    void test_white_circle_temple_tile_resolves_to_implemented_scene();
    void test_black_tower_tile_resolves_to_implemented_scene();
    void test_white_circle_temple_tile_resolves_regardless_of_coordinate();
    void test_cave_tile_at_x_31_resolves_to_schatzhoehle();
    void test_cave_tile_elsewhere_resolves_to_implemented_dragon_lair();
    void test_skull_keep_tile_resolves_to_implemented_scene();
    void test_skull_keep_tile_resolves_regardless_of_coordinate();
};

String TestLocationRegistry::suite_name() {
    return "location_registry"_s;
}

void TestLocationRegistry::test_druid_cottage_tile_resolves_to_implemented_area_one() {
    Ref<LocationRegistry::LookupResult> result = LocationRegistry::lookup(WorldTileTypes::Id::LOCATION_DRUID_HUT, Vector2i(64, 89));
    assert_true(result->is_location_tile);
    assert_true(result->is_implemented);
    assert_eq(result->area_id, GameStateData::AREA_DRUID_COTTAGE);
    assert_eq(result->scene_path, "res://scenes/locations/druid_cottage.tscn"_s);
    assert_eq(result->local_start_position, Vector2i(5, 9));
}

void TestLocationRegistry::test_druid_cottage_tile_resolves_regardless_of_coordinate() {
    // Original prueft bei Tile 14 nur PEEK(2), keine Koordinate
    // (docs/location_entry_analysis.md Abschnitt 6).
    Ref<LocationRegistry::LookupResult> result = LocationRegistry::lookup(WorldTileTypes::Id::LOCATION_DRUID_HUT, Vector2i(0, 0));
    assert_true(result->is_implemented);
    assert_eq(result->area_id, GameStateData::AREA_DRUID_COTTAGE);
}

void TestLocationRegistry::test_normal_terrain_tile_is_not_a_location() {
    Ref<LocationRegistry::LookupResult> result = LocationRegistry::lookup(WorldTileTypes::Id::TERRAIN_GRASSLAND, Vector2i(65, 89));
    assert_false(result->is_location_tile);
    assert_false(result->is_implemented);
    assert_eq(result->scene_path, ""_s);
}

void TestLocationRegistry::test_castle_tile_resolves_to_implemented_scene() {
    Ref<LocationRegistry::LookupResult> result = LocationRegistry::lookup(13, Vector2i(1, 1));
    assert_true(result->is_location_tile);
    assert_true(result->is_implemented);
    assert_eq(result->area_id, 2);
    assert_eq(result->scene_path, "res://scenes/cities/castle.tscn"_s);
    assert_eq(result->local_start_position, Vector2i(17, 36));
}

// Trisdic ist seit Merchant-Stufe 3 implementiert (siehe
// docs/merchant_system_analysis.md) -- eigener Test unten
// (test_trisdic_coordinate_resolves_to_implemented_scene).
//
// Koordinate x=45 (nicht 48): siehe docs/world_coordinate_offset_investigation.md
// -- die Original-BASIC-Literale (Z. 411 "PEEK(49154)=48") liegen bei
// allen sieben Staedten x-3 oestlich der tatsaechlich begehbaren Position
// in data/maps/world_map.json (byte-genau verifiziert).
void TestLocationRegistry::test_town_tile_resolves_known_coordinate_to_implemented_city() {
    Ref<LocationRegistry::LookupResult> result = LocationRegistry::lookup(12, Vector2i(45, 36));  // Worthal
    assert_true(result->is_location_tile);
    assert_true(result->is_implemented);
    assert_eq(result->area_id, 4);
    assert_eq(result->scene_path, "res://scenes/cities/worthal.tscn"_s);
    assert_eq(result->local_start_position, Vector2i(17, 36));
    assert_eq(result->display_name, "Worthal"_s);
}

// Koordinate x=79 (nicht 82, das Original-BASIC-Literal aus
// DDD-Quellcode.bas Z. 410) -- siehe LocationRegistry-Klassendoku und
// docs/world_coordinate_offset_investigation.md fuer die vollstaendige
// Herleitung der x-3-Korrektur.
void TestLocationRegistry::test_trisdic_coordinate_resolves_to_implemented_scene() {
    Ref<LocationRegistry::LookupResult> result = LocationRegistry::lookup(12, Vector2i(79, 49));
    assert_true(result->is_location_tile);
    assert_true(result->is_implemented);
    assert_eq(result->area_id, GameStateData::AREA_TRISDIC);
    assert_eq(result->scene_path, "res://scenes/cities/trisdic.tscn"_s);
    assert_eq(result->local_start_position, Vector2i(17, 36));
    assert_eq(result->display_name, "Trisdic"_s);
}

// Original-Literal (x=82) fuehrt jetzt korrekt NICHT mehr zu Trisdic --
// dort steht in der tatsaechlichen Karte kein Stadt-Tile (siehe
// docs/world_coordinate_offset_investigation.md).
void TestLocationRegistry::test_original_literal_coordinate_no_longer_matches_any_known_town() {
    Ref<LocationRegistry::LookupResult> result = LocationRegistry::lookup(12, Vector2i(82, 49));
    assert_true(result->is_location_tile);
    assert_false(result->is_implemented);
    assert_eq(result->display_name, "Stadt"_s);
}

void TestLocationRegistry::test_town_tile_with_unknown_coordinate_is_still_a_location() {
    Ref<LocationRegistry::LookupResult> result = LocationRegistry::lookup(12, Vector2i(999, 999));
    assert_true(result->is_location_tile);
    assert_false(result->is_implemented);
}

// Tile 16 kommt genau einmal auf der Weltkarte vor (docs/magic_orders_and_spell_learning_analysis.md
// Abschnitt 2) -- keine Koordinaten-Disambiguierung noetig, anders als bei
// Stadt/Burg. Originalname ist "Tempel des Weissen Zirkels", nicht die
// Kurzbezeichnung "Weisser Zirkel" (siehe Analyse Abschnitt 0/13).
//
// Dieselbe Belegkette wie beim Turm unten: twna Z. 404 POKE2,10 ->
// konj CHR$(75) = "K" -> DDD.TWNK -> twnk Z. 401/864 "WEISSER ZIRKEL" /
// "DES WEISSEN ZIRKELS". Die area_id 10 unten ist dieses POKE2,10.
void TestLocationRegistry::test_white_circle_temple_tile_resolves_to_implemented_scene() {
    Ref<LocationRegistry::LookupResult> result = LocationRegistry::lookup(16, Vector2i(87, 12));
    assert_true(result->is_location_tile);
    assert_true(result->is_implemented);
    assert_eq(result->area_id, 10);
    assert_eq(result->scene_path, "res://scenes/magic_orders/white_circle_temple.tscn"_s);
    assert_eq(result->local_start_position, Vector2i(17, 36));
    assert_eq(result->display_name, "Tempel des Weissen Zirkels"_s);
}

// Tile 15 kommt ebenfalls genau einmal vor, bei (37,63). Originalname ist
// "Turm des Schwarzen Zirkels", nicht "Schwarzer Turm".
//
// Dass es der SCHWARZE Zirkel ist, ist seit 2026-08-14 belegt (vorher nur
// ein Etikett, siehe docs/world_tile_catalog.md Abschnitt "15"):
//   twna Z. 405  PRINT"TURM":POKE2,11              -> Ortsindex 11
//   konj Z. 40   A$=CHR$(N+65)  -> CHR$(76) = "L"  -> laedt DDD.TWNL
//   twnl Z. 863/864  "ICH BIN EIN ZAUBERER DES SCHWARZEN ZIRKELS"
// Die area_id 11 unten ist genau dieses POKE2,11.
void TestLocationRegistry::test_black_tower_tile_resolves_to_implemented_scene() {
    Ref<LocationRegistry::LookupResult> result = LocationRegistry::lookup(15, Vector2i(37, 63));
    assert_true(result->is_location_tile);
    assert_true(result->is_implemented);
    assert_eq(result->area_id, 11);
    assert_eq(result->scene_path, "res://scenes/magic_orders/black_circle_tower.tscn"_s);
    assert_eq(result->local_start_position, Vector2i(17, 36));
    assert_eq(result->display_name, "Turm des Schwarzen Zirkels"_s);
}

void TestLocationRegistry::test_white_circle_temple_tile_resolves_regardless_of_coordinate() {
    // Original prueft bei Tile 16 nur PEEK(2) (docs/magic_orders_and_spell_learning_analysis.md
    // Abschnitt 2/9), keine Koordinatenpruefung wie bei Stadt/Burg.
    Ref<LocationRegistry::LookupResult> result = LocationRegistry::lookup(16, Vector2i(0, 0));
    assert_true(result->is_implemented);
    assert_eq(result->area_id, 10);
}

void TestLocationRegistry::test_cave_tile_at_x_31_resolves_to_schatzhoehle() {
    Ref<LocationRegistry::LookupResult> result = LocationRegistry::lookup(19, Vector2i(31, 137));
    assert_true(result->is_location_tile);
    assert_true(result->is_implemented);
    assert_eq(result->area_id, GameStateData::AREA_SCHATZHOEHLE);
    assert_eq(result->scene_path, "res://scenes/dungeon3d/schatzhoehle.tscn"_s);
    assert_eq(result->display_name, "Schatzhöhle"_s);
}

// Zweites Tile-19-Vorkommen (Area 13/N "Dragon lair" laut AREAS.md) --
// Drachenhort, siehe docs/crystal_shard_bonus_room_original_analysis.md
// Abschnitt 2.1/8.
void TestLocationRegistry::test_cave_tile_elsewhere_resolves_to_implemented_dragon_lair() {
    Ref<LocationRegistry::LookupResult> result = LocationRegistry::lookup(19, Vector2i(130, 99));
    assert_true(result->is_location_tile);
    assert_true(result->is_implemented);
    assert_eq(result->area_id, GameStateData::AREA_DRAGON_LAIR);
    assert_eq(result->scene_path, "res://scenes/dragon_lair/dragon_lair.tscn"_s);
    assert_eq(result->display_name, "Drachenhort"_s);
}

// Kachel 17 ist laut reverse-engineering-dschwen/TILES.md Z. 11 woertlich
// "skull keep (schaedelfeste)" und kommt auf der Weltkarte genau einmal
// vor, bei (118|138). Der fruehere Displayname "Hafen" war falsch.
void TestLocationRegistry::test_skull_keep_tile_resolves_to_implemented_scene() {
    Ref<LocationRegistry::LookupResult> result = LocationRegistry::lookup(17, Vector2i(118, 138));
    assert_true(result->is_location_tile);
    assert_true(result->is_implemented);
    assert_eq(result->area_id, 16);
    assert_eq(result->scene_path, "res://scenes/locations/skull_keep.tscn"_s);
    assert_eq(result->local_start_position, Vector2i(17, 36));
    assert_eq(result->display_name, "Schädelfeste"_s);
}

// Wie bei den Magierorden braucht Kachel 17 keine Koordinatenpruefung.
void TestLocationRegistry::test_skull_keep_tile_resolves_regardless_of_coordinate() {
    Ref<LocationRegistry::LookupResult> result = LocationRegistry::lookup(17, Vector2i(0, 0));
    assert_true(result->is_implemented);
    assert_eq(result->area_id, 16);
}

static const ClassBinder<TestLocationRegistry> binder_TestLocationRegistry(
    "TestLocationRegistry", "res://tests/test_location_registry.gd", [](ClassInfo& c) {
        c.test(
            "test_druid_cottage_tile_resolves_to_implemented_area_one",
            &TestLocationRegistry::test_druid_cottage_tile_resolves_to_implemented_area_one);
        c.test(
            "test_druid_cottage_tile_resolves_regardless_of_coordinate",
            &TestLocationRegistry::test_druid_cottage_tile_resolves_regardless_of_coordinate);
        c.test("test_normal_terrain_tile_is_not_a_location", &TestLocationRegistry::test_normal_terrain_tile_is_not_a_location);
        c.test("test_castle_tile_resolves_to_implemented_scene", &TestLocationRegistry::test_castle_tile_resolves_to_implemented_scene);
        c.test(
            "test_town_tile_resolves_known_coordinate_to_implemented_city",
            &TestLocationRegistry::test_town_tile_resolves_known_coordinate_to_implemented_city);
        c.test(
            "test_trisdic_coordinate_resolves_to_implemented_scene",
            &TestLocationRegistry::test_trisdic_coordinate_resolves_to_implemented_scene);
        c.test(
            "test_original_literal_coordinate_no_longer_matches_any_known_town",
            &TestLocationRegistry::test_original_literal_coordinate_no_longer_matches_any_known_town);
        c.test(
            "test_town_tile_with_unknown_coordinate_is_still_a_location",
            &TestLocationRegistry::test_town_tile_with_unknown_coordinate_is_still_a_location);
        c.test(
            "test_white_circle_temple_tile_resolves_to_implemented_scene",
            &TestLocationRegistry::test_white_circle_temple_tile_resolves_to_implemented_scene);
        c.test(
            "test_black_tower_tile_resolves_to_implemented_scene",
            &TestLocationRegistry::test_black_tower_tile_resolves_to_implemented_scene);
        c.test(
            "test_white_circle_temple_tile_resolves_regardless_of_coordinate",
            &TestLocationRegistry::test_white_circle_temple_tile_resolves_regardless_of_coordinate);
        c.test("test_cave_tile_at_x_31_resolves_to_schatzhoehle", &TestLocationRegistry::test_cave_tile_at_x_31_resolves_to_schatzhoehle);
        c.test(
            "test_cave_tile_elsewhere_resolves_to_implemented_dragon_lair",
            &TestLocationRegistry::test_cave_tile_elsewhere_resolves_to_implemented_dragon_lair);
        c.test(
            "test_skull_keep_tile_resolves_to_implemented_scene",
            &TestLocationRegistry::test_skull_keep_tile_resolves_to_implemented_scene);
        c.test(
            "test_skull_keep_tile_resolves_regardless_of_coordinate",
            &TestLocationRegistry::test_skull_keep_tile_resolves_regardless_of_coordinate);
    });

}  // namespace ddd
