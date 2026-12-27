// Uebersetzt aus tests/test_world_location_tiles_resolve.gd
#include "tests/suite.h"

#include "game/core/game_state.h"
#include "game/locations/location_registry.h"
#include "game/map/map_data.h"
#include "game/map/map_loader.h"

namespace ddd {

// Koppelt die Weltkarte an LocationRegistry: JEDE Ortskachel, die in
// data/maps/world_map.json tatsaechlich vorkommt, muss von der Registry
// zu einem implementierten Ort aufgeloest werden -- und die sieben
// Original-BASIC-Stadtliterale duerfen es NICHT.
//
// Hintergrund: Die Literale in ddd.twna.prg Z. 410-416 liegen ausnahmslos
// drei Felder oestlich der tatsaechlichen Stadtkachel (7/7 nachgerechnet,
// 0/7 ohne Versatz -- siehe docs/world_coordinate_offset_investigation.md
// und docs/location_entry_analysis.md Abschnitt 17.1). Dieselbe Abweichung
// trennt in Z. 396 die beiden Hoehlen: das Literal x=34 meint die
// Kartenkachel (31,137).
//
// Die bestehende Suite location_registry prueft Einzelfaelle gegen feste
// Koordinaten. Diese hier prueft die REGEL gegen die echten Kartendaten --
// sie bricht, sobald eine Registry-Koordinate oder die Karte auseinander
// laufen, statt nur einen eingefrorenen Wert zu bestaetigen.
class TestWorldLocationTilesResolve : public McpTestSuite {
    DDD_CLASS(TestWorldLocationTilesResolve, McpTestSuite)
public:
    inline static const String WORLD_MAP_PATH = "res://data/maps/world_map.json"_s;
    // Ortskacheln laut ddd.twna.prg Z. 391-399 (PEEK(2)-Vergleiche).
    static const TypedArray<Int>& LOCATION_TILES();
    // Original-Literale ($C002/$C003) aus ddd.twna.prg Z. 410-416.
    static const TypedArray<Vector2i>& TOWN_LITERALS();
    static constexpr Int TOWN_TILE = 12;
    static constexpr Int OFFSET_X = -3;

    String suite_name() override;
    Ref<MapData> _load_world();
    TypedArray<Vector2i> _find_tiles(Ref<MapData> data, Int tile_id);
    void test_every_location_tile_on_the_map_resolves_to_an_implemented_place();
    void test_map_contains_exactly_seven_town_tiles();
    void test_each_town_literal_hits_a_town_tile_only_after_the_offset();
    void test_cave_literal_x34_selects_the_dungeon_cave();
};

const TypedArray<Int>& TestWorldLocationTilesResolve::LOCATION_TILES() {
    static const TypedArray<Int> value = array_of<Int>({12, 13, 14, 15, 16, 17, 18, 19});
    return value;
}

const TypedArray<Vector2i>& TestWorldLocationTilesResolve::TOWN_LITERALS() {
    static const TypedArray<Vector2i> value = array_of<Vector2i>({
        Vector2i(82, 49),  // TRISDIC

        Vector2i(48, 36),  // WORTHAL

        Vector2i(25, 46),  // GAHT

        Vector2i(31, 113),  // ACKBAH

        Vector2i(12, 61),  // MUBRAK

        Vector2i(104, 58),  // MADRASKAN

        Vector2i(108, 25)  // MUSPEL
    });
    return value;
}

String TestWorldLocationTilesResolve::suite_name() {
    return "world_location_tiles_resolve"_s;
}

Ref<MapData> TestWorldLocationTilesResolve::_load_world() {
    Ref<MapLoader> loader = make<MapLoader>();
    Ref<MapData> data = loader->load_from_file(WORLD_MAP_PATH);
    assert_true(data != nullptr, loader->last_error);
    return data;
}

TypedArray<Vector2i> TestWorldLocationTilesResolve::_find_tiles(Ref<MapData> data, Int tile_id) {
    TypedArray<Vector2i> found;
    for (Int y = 0, y_end = data->get_height(); y < y_end; ++y) {
        for (Int x = 0, x_end = data->get_width(); x < x_end; ++x) {
            if (data->get_tile_id(Vector2i(x, y)) == tile_id) {
                found.append(Vector2i(x, y));
            }
        }
    }
    return found;
}

// Kern der Kopplung: kein Ort auf der Karte darf ins Leere zeigen.
void TestWorldLocationTilesResolve::test_every_location_tile_on_the_map_resolves_to_an_implemented_place() {
    Ref<MapData> data = _load_world();
    Int checked = 0;
    for (Int tile_id : LOCATION_TILES()) {
        for (Vector2i pos : _find_tiles(data, tile_id)) {
            Ref<LocationRegistry::LookupResult> result = LocationRegistry::lookup(tile_id, pos);
            assert_true(result->is_location_tile, "Kachel %d bei %s gilt nicht als Ort"_s % array({tile_id, pos}));
            assert_true(result->is_implemented, "Kachel %d bei %s ist nicht implementiert"_s % array({tile_id, pos}));
            assert_true(result->scene_path != ""_s, "Kachel %d bei %s hat keine Szene"_s % array({tile_id, pos}));
            checked += 1;
        }
    }
    // 7 Staedte + Schloss + Huette + Turm + Tempel + Schaedelfeste
    // + 2 Burgen + 2 Hoehlen
    assert_eq(checked, 16);
}

// Die Stadtkachel kommt genau siebenmal vor -- eine je Stadt.
void TestWorldLocationTilesResolve::test_map_contains_exactly_seven_town_tiles() {
    Ref<MapData> data = _load_world();
    assert_eq(_find_tiles(data, TOWN_TILE).size(), TOWN_LITERALS().size());
}

// Die x-3-Regel, direkt gegen die Kartendaten: das versetzte Literal
// trifft die Stadtkachel, das Original-Literal trifft sie nicht.
void TestWorldLocationTilesResolve::test_each_town_literal_hits_a_town_tile_only_after_the_offset() {
    Ref<MapData> data = _load_world();
    for (Vector2i entry : TOWN_LITERALS()) {
        Vector2i literal = entry;
        Vector2i corrected = literal + Vector2i(OFFSET_X, 0);
        assert_eq(data->get_tile_id(corrected), TOWN_TILE, "Literal %s trifft mit x%d keine Stadtkachel"_s % array({literal, OFFSET_X}));
        assert_true(data->get_tile_id(literal) != TOWN_TILE, "Literal %s traegt wider Erwarten selbst eine Stadtkachel"_s % literal);
        Ref<LocationRegistry::LookupResult> result = LocationRegistry::lookup(TOWN_TILE, corrected);
        assert_true(result->is_implemented, "Korrigierte Position %s loest keine Stadt auf"_s % corrected);
    }
}

// Z. 396 unterscheidet die beiden Hoehlen ueber x=34 -- in Kartenkoordinaten
// ist das (31,137), die Schatzhoehle. Die andere Hoehle bleibt Drachenhort.
void TestWorldLocationTilesResolve::test_cave_literal_x34_selects_the_dungeon_cave() {
    Ref<MapData> data = _load_world();
    TypedArray<Vector2i> caves = _find_tiles(data, 19);
    assert_eq(caves.size(), 2);
    Int literal_x = 34;
    Vector2i dungeon_cave = Vector2i(literal_x + OFFSET_X, 137);
    assert_true(caves.has(dungeon_cave), "Korrigiertes Hoehlenliteral %s ist keine Hoehlenkachel"_s % dungeon_cave);
    assert_eq(LocationRegistry::lookup(19, dungeon_cave)->area_id, GameStateData::AREA_SCHATZHOEHLE);
    for (Vector2i cave : caves) {
        if (cave == dungeon_cave) {
            continue;
        }
        assert_eq(LocationRegistry::lookup(19, cave)->area_id, GameStateData::AREA_DRAGON_LAIR);
    }
}

static const ClassBinder<TestWorldLocationTilesResolve> binder_TestWorldLocationTilesResolve(
    "TestWorldLocationTilesResolve", "res://tests/test_world_location_tiles_resolve.gd", [](ClassInfo& c) {
        c.test(
            "test_every_location_tile_on_the_map_resolves_to_an_implemented_place",
            &TestWorldLocationTilesResolve::test_every_location_tile_on_the_map_resolves_to_an_implemented_place);
        c.test("test_map_contains_exactly_seven_town_tiles", &TestWorldLocationTilesResolve::test_map_contains_exactly_seven_town_tiles);
        c.test(
            "test_each_town_literal_hits_a_town_tile_only_after_the_offset",
            &TestWorldLocationTilesResolve::test_each_town_literal_hits_a_town_tile_only_after_the_offset);
        c.test(
            "test_cave_literal_x34_selects_the_dungeon_cave",
            &TestWorldLocationTilesResolve::test_cave_literal_x34_selects_the_dungeon_cave);
    });

}  // namespace ddd
