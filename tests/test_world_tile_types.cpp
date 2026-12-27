// Uebersetzt aus tests/test_world_tile_types.gd
#include "tests/suite.h"

#include "game/map/world_tile_types.h"

namespace ddd {

class TestWorldTileTypes : public McpTestSuite {
    DDD_CLASS(TestWorldTileTypes, McpTestSuite)
public:
    String suite_name() override;
    void test_all_ids_0_to_19_are_defined();
    void test_no_duplicate_ids();
    void test_every_id_has_complete_metadata();
    void test_unknown_id_returns_safe_fallback();
    void test_water_tiles_match_catalog();
    void test_shoal_water_is_blocked_for_foot_and_mounted_like_other_water();
    void test_mountain_is_blocked_on_the_ground_for_every_mount();
    void test_lava_is_walkable_but_blocked_for_ships();
    void test_no_tile_distinguishes_foot_from_mounted();
    void test_location_tiles_are_marked_as_location_markers();
    void test_skull_keep_is_enterable_in_every_land_mode();
    void test_ship_can_only_enter_deep_and_shallow_water();
    void test_category_to_string_matches_required_values();
    void test_confidence_to_string_matches_required_values();
    void test_access_to_string_matches_required_values();
    void test_is_access_helpers_distinguish_all_three_states();
    void test_registry_has_no_unknown_access_left();
};

String TestWorldTileTypes::suite_name() {
    return "world_tile_types"_s;
}

void TestWorldTileTypes::test_all_ids_0_to_19_are_defined() {
    TypedArray<Int> ids = WorldTileTypes::get_all_ids();
    assert_eq(ids.size(), 20);
    for (Int expected_id = 0; expected_id < 20; ++expected_id) {
        assert_true(WorldTileTypes::is_valid_id(expected_id), "ID %d fehlt"_s % expected_id);
    }
}

void TestWorldTileTypes::test_no_duplicate_ids() {
    TypedArray<Int> ids = WorldTileTypes::get_all_ids();
    Dictionary seen;
    for (Int tile_id : ids) {
        assert_false(seen.has(tile_id), "ID %d ist doppelt vorhanden"_s % tile_id);
        seen.set(tile_id, true);
    }
    assert_eq(seen.size(), WorldTileTypes::TILE_COUNT);
}

void TestWorldTileTypes::test_every_id_has_complete_metadata() {
    for (Int tile_id : WorldTileTypes::get_all_ids()) {
        Ref<WorldTileTypes::TileInfo> info = WorldTileTypes::get_info(tile_id);
        assert_true(info != nullptr, "Keine Metadaten fuer ID %d"_s % tile_id);
        assert_false(info->display_name.is_empty(), "Kein Anzeigename fuer ID %d"_s % tile_id);
        assert_false(info->internal_name.is_empty(), "Keine interne Bezeichnung fuer ID %d"_s % tile_id);
    }
}

// Der Fallback fuer unbekannte IDs ist ein technischer Sicherheitsfallback
// (siehe Klassendoku), kein fachlicher Katalogbefund. Er muss dennoch jede
// Bewegungsart als BLOCKED fuehren, damit ein unbekannter Kartenwert nie
// versehentlich Bewegung erlaubt.
void TestWorldTileTypes::test_unknown_id_returns_safe_fallback() {
    Ref<WorldTileTypes::TileInfo> info = WorldTileTypes::get_info(999);
    assert_true(info != nullptr);
    assert_eq(info->access_on_foot, WorldTileTypes::Access::BLOCKED);
    assert_eq(info->access_mounted, WorldTileTypes::Access::BLOCKED);
    assert_eq(info->access_by_ship, WorldTileTypes::Access::BLOCKED);
    assert_eq(info->access_by_flight, WorldTileTypes::Access::BLOCKED);
    assert_true(WorldTileTypes::is_access_blocked(999, WorldTileTypes::TravelMode::FOOT));
    assert_false(info->is_location_marker);
    assert_eq(info->confidence, WorldTileTypes::Confidence::UNRESOLVED);
}

void TestWorldTileTypes::test_water_tiles_match_catalog() {
    Ref<WorldTileTypes::TileInfo> deep = WorldTileTypes::get_info(WorldTileTypes::Id::TERRAIN_WATER_DEEP);
    assert_eq(deep->category, WorldTileTypes::Category::WATER);
    assert_eq(deep->access_by_ship, WorldTileTypes::Access::ALLOWED);
    assert_eq(deep->access_on_foot, WorldTileTypes::Access::BLOCKED);
    assert_eq(deep->confidence, WorldTileTypes::Confidence::CONFIRMED);
    Ref<WorldTileTypes::TileInfo> shallow = WorldTileTypes::get_info(WorldTileTypes::Id::TERRAIN_WATER_SHALLOW);
    assert_eq(shallow->access_by_ship, WorldTileTypes::Access::ALLOWED);
    assert_eq(shallow->access_on_foot, WorldTileTypes::Access::BLOCKED);
}

// Seichtes Wasser: urspruenglich (Katalog "ungeklaert") als UNKNOWN
// modelliert -- per 6502-Disassemblierung der Original-Kollisionsroutine
// (reverse-engineering-dschwen/c64/DDD1/ddd.asmb.asm, Routine l12EC,
// "CMP #$03:BMI l12E5" blockiert jede Ziel-Tile-ID < 3 fuer Fuss/Pferd,
// keine Fuss/Pferd-Unterscheidung in dieser Routine) jetzt als CONFIRMED
// BLOCKED aufgeloest, wie Tiefes/Flaches Wasser. Live per VICE bestaetigt
// (Nutzerhinweis 2026-08-04): ein blockierter Versuch zeigt "BLOCKIERT!",
// niemals "NICHT HIER!" (das gehoert zu einer voellig anderen Routine,
// der Feuerechsen-Landepruefung).
void TestWorldTileTypes::test_shoal_water_is_blocked_for_foot_and_mounted_like_other_water() {
    Ref<WorldTileTypes::TileInfo> shoal = WorldTileTypes::get_info(WorldTileTypes::Id::TERRAIN_WATER_SHOAL);
    assert_eq(shoal->access_by_ship, WorldTileTypes::Access::BLOCKED);
    assert_eq(shoal->access_on_foot, WorldTileTypes::Access::BLOCKED);
    assert_eq(shoal->access_mounted, WorldTileTypes::Access::BLOCKED);
    assert_eq(shoal->confidence, WorldTileTypes::Confidence::CONFIRMED);
    assert_true(WorldTileTypes::is_access_blocked(shoal->id, WorldTileTypes::TravelMode::SHIP));
    assert_true(WorldTileTypes::is_access_blocked(shoal->id, WorldTileTypes::TravelMode::FOOT));
    assert_true(WorldTileTypes::is_access_blocked(shoal->id, WorldTileTypes::TravelMode::MOUNTED));
}

// KORREKTUR 2026-08-10 (siehe docs/world_flight_analysis.md Abschnitt 8.2):
// `TravelMode.FLIGHT` heisst im Port "sitzt auf der Feuerechse", und am
// Boden gelten dafuer die Fussgaengerregeln -- die Kollisionsroutine `$12DA`
// kennt nur einen Sonderzweig fuer das Schiff. Ueber das Gebirge kommt man
// im FLUG, und der ist eine eigene Programmschleife (twna Z. 45-54), die
// diese Tabelle gar nicht befragt.
void TestWorldTileTypes::test_mountain_is_blocked_on_the_ground_for_every_mount() {
    Ref<WorldTileTypes::TileInfo> mountain = WorldTileTypes::get_info(WorldTileTypes::Id::TERRAIN_MOUNTAIN);
    assert_eq(mountain->access_on_foot, WorldTileTypes::Access::BLOCKED);
    assert_eq(mountain->access_mounted, WorldTileTypes::Access::BLOCKED);
    assert_eq(mountain->access_by_flight, WorldTileTypes::Access::BLOCKED);
    assert_true(WorldTileTypes::is_access_blocked(mountain->id, WorldTileTypes::TravelMode::FOOT));
    assert_true(WorldTileTypes::is_access_blocked(mountain->id, WorldTileTypes::TravelMode::FLIGHT));
}

// Lava ist zu Fuss BETRETBAR (Korrektur 2026-08-07, live per VICE
// disassembliert): die Kollisionsroutine $12DA blockiert nur Kachel < 3,
// Kachel 9 und Kachel >= 28 -- die 10 faellt durch keine davon. Der
// Schaden steht in DDD-Quellcode.bas Z. 284-288, nicht in der Kollision.
// Per Schiff bleibt Lava gesperrt (>= 2 blockiert). Die Flugregel stand hier
// bis 2026-08-10 als UNKNOWN beschrieben -- sie ist seither ALLOWED, weil
// TravelMode.FLIGHT den Spieler meint, der auf der gelandeten Echse SITZT,
// und $12DA den wie einen Fussgaenger behandelt.
void TestWorldTileTypes::test_lava_is_walkable_but_blocked_for_ships() {
    Ref<WorldTileTypes::TileInfo> lava = WorldTileTypes::get_info(WorldTileTypes::Id::TERRAIN_LAVA);
    assert_eq(lava->category, WorldTileTypes::Category::HAZARD);
    assert_eq(lava->access_on_foot, WorldTileTypes::Access::ALLOWED);
    assert_eq(lava->access_mounted, WorldTileTypes::Access::ALLOWED);
    assert_eq(lava->access_by_ship, WorldTileTypes::Access::BLOCKED);
    // Seit 2026-08-10 wie zu Fuss (siehe
    // test_mountain_is_blocked_on_the_ground_for_every_mount()): dieselbe
    // Kollisionsroutine, dieselbe Kachel.
    assert_eq(lava->access_by_flight, WorldTileTypes::Access::ALLOWED);
    assert_eq(lava->confidence, WorldTileTypes::Confidence::CONFIRMED);
    assert_true(WorldTileTypes::is_access_allowed(lava->id, WorldTileTypes::TravelMode::FOOT));
    assert_true(WorldTileTypes::is_access_allowed(lava->id, WorldTileTypes::TravelMode::MOUNTED));
    assert_true(WorldTileTypes::is_access_blocked(lava->id, WorldTileTypes::TravelMode::SHIP));
    assert_true(WorldTileTypes::is_access_allowed(lava->id, WorldTileTypes::TravelMode::FLIGHT));
}

// Huegel und Sumpf standen fuer Pferd/Einhorn auf UNKNOWN, weil die
// Katalogzellen einen Unsicherheitsvermerk trugen ("evtl. unwegsam",
// "ungeklaert"). Seit 2026-08-14 ALLOWED: die Kollisionsroutine $12DA
// verzweigt einzig fuer $C005 == 4 (Schiff) gesondert -- Fuss, Pferd,
// Einhorn und die gelandete Feuerechse laufen durch denselben Zweig.
//
// Der Test prueft die REGEL, nicht die beiden Einzelwerte: keine Kachel
// darf zu Fuss und beritten unterschiedlich behandelt werden. Damit faellt
// er auch dann auf, wenn jemand irgendwo sonst eine Fuss/Pferd-Differenz
// einbaut, die das Original nicht kennt.
void TestWorldTileTypes::test_no_tile_distinguishes_foot_from_mounted() {
    for (Int tile_id : WorldTileTypes::get_all_ids()) {
        Ref<WorldTileTypes::TileInfo> info = WorldTileTypes::get_info(tile_id);
        assert_eq(
            info->access_mounted, info->access_on_foot,
            "Kachel %d (%s): $12DA unterscheidet Fuss und Pferd nicht"_s % array({tile_id, info->display_name}));
    }
}

void TestWorldTileTypes::test_location_tiles_are_marked_as_location_markers() {
    Array location_ids = array(
        {WorldTileTypes::Id::LOCATION_TOWN, WorldTileTypes::Id::LOCATION_CASTLE, WorldTileTypes::Id::LOCATION_DRUID_HUT,
         WorldTileTypes::Id::LOCATION_TOWER, WorldTileTypes::Id::LOCATION_TEMPLE, WorldTileTypes::Id::LOCATION_SKULL_KEEP,
         WorldTileTypes::Id::LOCATION_KEEP, WorldTileTypes::Id::LOCATION_CAVE});
    for (Variant tile_id : location_ids) {
        Ref<WorldTileTypes::TileInfo> info = WorldTileTypes::get_info(tile_id.to<Int>());
        assert_true(info->is_location_marker, "ID %d sollte Ortsmarker sein"_s % tile_id);
        assert_eq(info->category, WorldTileTypes::Category::LOCATION);
    }
}

// Schaedelfeste: bis 2026-08-14 stand Pferd/Einhorn hier auf BLOCKED, weil
// der Katalog "nein (Lava ringsum)" notierte -- eine Aussage ueber die
// NACHBARfelder, in die Eigenschaft dieser Kachel gepresst. Die Kachel
// selbst ist in jedem Landmodus betretbar, und der Lavaring ist seit der
// Lava-Korrektur (2026-08-07) auch beritten kein Riegel mehr.
void TestWorldTileTypes::test_skull_keep_is_enterable_in_every_land_mode() {
    Ref<WorldTileTypes::TileInfo> skull_keep = WorldTileTypes::get_info(WorldTileTypes::Id::LOCATION_SKULL_KEEP);
    assert_eq(skull_keep->access_on_foot, WorldTileTypes::Access::ALLOWED);
    assert_eq(skull_keep->access_mounted, WorldTileTypes::Access::ALLOWED);
    assert_eq(skull_keep->access_by_flight, WorldTileTypes::Access::ALLOWED);
    // Der Weg dorthin fuehrt zwingend ueber Lava -- waere die gesperrt,
    // bliebe das Endgebiet unerreichbar.
    Ref<WorldTileTypes::TileInfo> lava = WorldTileTypes::get_info(WorldTileTypes::Id::TERRAIN_LAVA);
    assert_eq(lava->access_mounted, WorldTileTypes::Access::ALLOWED);
}

// Ein Schiff kommt ausser auf Wasser 0/1 nirgends hin: der Schiffszweig von
// $12DA ist `LDA $60 : CMP #$02 : BPL <blockiert>`. Das betraf zuletzt die
// Stadt und den Tempel, die als "Kuestenlage/Haefen ungeklaert" auf UNKNOWN
// standen -- Haefen sind also keine befahrbaren Ortsfelder.
void TestWorldTileTypes::test_ship_can_only_enter_deep_and_shallow_water() {
    for (Int tile_id : WorldTileTypes::get_all_ids()) {
        Ref<WorldTileTypes::TileInfo> info = WorldTileTypes::get_info(tile_id);
        Int expected = tile_id < 2 ? WorldTileTypes::Access::ALLOWED : WorldTileTypes::Access::BLOCKED;
        assert_eq(info->access_by_ship, expected, "Kachel %d (%s): Schiff darf nur 0 und 1"_s % array({tile_id, info->display_name}));
    }
}

void TestWorldTileTypes::test_category_to_string_matches_required_values() {
    assert_eq(WorldTileTypes::category_to_string(WorldTileTypes::Category::WATER), "water"_s);
    assert_eq(WorldTileTypes::category_to_string(WorldTileTypes::Category::TERRAIN), "terrain"_s);
    assert_eq(WorldTileTypes::category_to_string(WorldTileTypes::Category::HAZARD), "hazard"_s);
    assert_eq(WorldTileTypes::category_to_string(WorldTileTypes::Category::CROSSING), "crossing"_s);
    assert_eq(WorldTileTypes::category_to_string(WorldTileTypes::Category::LOCATION), "location"_s);
}

void TestWorldTileTypes::test_confidence_to_string_matches_required_values() {
    assert_eq(WorldTileTypes::confidence_to_string(WorldTileTypes::Confidence::CONFIRMED), "confirmed"_s);
    assert_eq(WorldTileTypes::confidence_to_string(WorldTileTypes::Confidence::PROBABLE), "probable"_s);
    assert_eq(WorldTileTypes::confidence_to_string(WorldTileTypes::Confidence::UNRESOLVED), "unresolved"_s);
}

void TestWorldTileTypes::test_access_to_string_matches_required_values() {
    assert_eq(WorldTileTypes::access_to_string(WorldTileTypes::Access::ALLOWED), "allowed"_s);
    assert_eq(WorldTileTypes::access_to_string(WorldTileTypes::Access::BLOCKED), "blocked"_s);
    assert_eq(WorldTileTypes::access_to_string(WorldTileTypes::Access::UNKNOWN), "unknown"_s);
}

// Kernunterscheidung dieser Aufgabe: UNKNOWN, ALLOWED und BLOCKED muessen
// ueber die drei Hilfsmethoden klar auseinandergehalten werden koennen,
// exemplarisch an je einem eindeutigen Fall pro Zustand.
void TestWorldTileTypes::test_is_access_helpers_distinguish_all_three_states() {
    Int grassland_id = WorldTileTypes::Id::TERRAIN_GRASSLAND;
    assert_true(WorldTileTypes::is_access_allowed(grassland_id, WorldTileTypes::TravelMode::FOOT));
    assert_false(WorldTileTypes::is_access_blocked(grassland_id, WorldTileTypes::TravelMode::FOOT));
    assert_true(WorldTileTypes::is_access_known(grassland_id, WorldTileTypes::TravelMode::FOOT));
    Int mountain_id = WorldTileTypes::Id::TERRAIN_MOUNTAIN;
    assert_false(WorldTileTypes::is_access_allowed(mountain_id, WorldTileTypes::TravelMode::FOOT));
    assert_true(WorldTileTypes::is_access_blocked(mountain_id, WorldTileTypes::TravelMode::FOOT));
    assert_true(WorldTileTypes::is_access_known(mountain_id, WorldTileTypes::TravelMode::FOOT));
    // Seit 2026-08-14 traegt KEINE der 20 Kacheln mehr ein UNKNOWN (siehe
    // test_registry_has_no_unknown_access_left). Der dritte Zustand ist
    // deshalb nur noch am Fallback fuer unbekannte IDs zu zeigen -- und der
    // ist bewusst BLOCKED statt UNKNOWN, damit ein fehlerhafter Kartenwert
    // nie versehentlich Bewegung erlaubt.
    Ref<WorldTileTypes::TileInfo> fallback = WorldTileTypes::get_info(999);
    assert_eq(fallback->access_on_foot, WorldTileTypes::Access::BLOCKED);
    assert_eq(fallback->confidence, WorldTileTypes::Confidence::UNRESOLVED);
}

// Haelt den 2026-08-14 erreichten Stand fest: alle 20 Kacheln sind in allen
// vier Fortbewegungsarten entschieden und alle auf CONFIRMED. Faellt dieser
// Test, ist entweder eine Regel zurueckgenommen worden oder jemand hat eine
// neue Kachel ohne Beleg eingetragen -- beides gehoert begruendet.
void TestWorldTileTypes::test_registry_has_no_unknown_access_left() {
    Array modes = array(
        {WorldTileTypes::TravelMode::FOOT, WorldTileTypes::TravelMode::MOUNTED, WorldTileTypes::TravelMode::SHIP,
         WorldTileTypes::TravelMode::FLIGHT});
    for (Int tile_id : WorldTileTypes::get_all_ids()) {
        Ref<WorldTileTypes::TileInfo> info = WorldTileTypes::get_info(tile_id);
        assert_eq(
            info->confidence, WorldTileTypes::Confidence::CONFIRMED,
            "Kachel %d (%s) ist nicht CONFIRMED"_s % array({tile_id, info->display_name}));
        for (Variant mode : modes) {
            assert_true(
                WorldTileTypes::is_access_known(tile_id, mode.to<Int>()),
                "Kachel %d (%s), Modus %d ist UNKNOWN"_s % array({tile_id, info->display_name, mode}));
        }
    }
}

static const ClassBinder<TestWorldTileTypes> binder_TestWorldTileTypes(
    "TestWorldTileTypes", "res://tests/test_world_tile_types.gd", [](ClassInfo& c) {
        c.test("test_all_ids_0_to_19_are_defined", &TestWorldTileTypes::test_all_ids_0_to_19_are_defined);
        c.test("test_no_duplicate_ids", &TestWorldTileTypes::test_no_duplicate_ids);
        c.test("test_every_id_has_complete_metadata", &TestWorldTileTypes::test_every_id_has_complete_metadata);
        c.test("test_unknown_id_returns_safe_fallback", &TestWorldTileTypes::test_unknown_id_returns_safe_fallback);
        c.test("test_water_tiles_match_catalog", &TestWorldTileTypes::test_water_tiles_match_catalog);
        c.test(
            "test_shoal_water_is_blocked_for_foot_and_mounted_like_other_water",
            &TestWorldTileTypes::test_shoal_water_is_blocked_for_foot_and_mounted_like_other_water);
        c.test(
            "test_mountain_is_blocked_on_the_ground_for_every_mount",
            &TestWorldTileTypes::test_mountain_is_blocked_on_the_ground_for_every_mount);
        c.test("test_lava_is_walkable_but_blocked_for_ships", &TestWorldTileTypes::test_lava_is_walkable_but_blocked_for_ships);
        c.test("test_no_tile_distinguishes_foot_from_mounted", &TestWorldTileTypes::test_no_tile_distinguishes_foot_from_mounted);
        c.test(
            "test_location_tiles_are_marked_as_location_markers", &TestWorldTileTypes::test_location_tiles_are_marked_as_location_markers);
        c.test("test_skull_keep_is_enterable_in_every_land_mode", &TestWorldTileTypes::test_skull_keep_is_enterable_in_every_land_mode);
        c.test("test_ship_can_only_enter_deep_and_shallow_water", &TestWorldTileTypes::test_ship_can_only_enter_deep_and_shallow_water);
        c.test("test_category_to_string_matches_required_values", &TestWorldTileTypes::test_category_to_string_matches_required_values);
        c.test("test_confidence_to_string_matches_required_values", &TestWorldTileTypes::test_confidence_to_string_matches_required_values);
        c.test("test_access_to_string_matches_required_values", &TestWorldTileTypes::test_access_to_string_matches_required_values);
        c.test(
            "test_is_access_helpers_distinguish_all_three_states",
            &TestWorldTileTypes::test_is_access_helpers_distinguish_all_three_states);
        c.test("test_registry_has_no_unknown_access_left", &TestWorldTileTypes::test_registry_has_no_unknown_access_left);
    });

}  // namespace ddd
