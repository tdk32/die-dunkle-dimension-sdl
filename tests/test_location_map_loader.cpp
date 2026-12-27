// Uebersetzt aus tests/test_location_map_loader.gd
#include "tests/suite.h"

#include "game/core/game_state.h"
#include "game/locations/location_map_data.h"
#include "game/locations/location_map_loader.h"

namespace ddd {

// Prueft, dass die extrahierte Druidenhuetten-Karte
// (data/locations/druid_cottage_map.json) exakt der in
// docs/location_entry_analysis.md Abschnitt 9.4 dokumentierten Rohkarte
// entspricht (mit Spieler-/Cerfax-/Katzenmarkern durch Fussboden ersetzt),
// und dass Begehbarkeit, Spielerstart, Ausgang und Cerfax korrekt geladen
// werden.
class TestLocationMapLoader : public McpTestSuite {
    DDD_CLASS(TestLocationMapLoader, McpTestSuite)
public:
    inline static const String MAP_PATH = "res://data/locations/druid_cottage_map.json"_s;
    // Original-Rohkarte (docs/location_entry_analysis.md Abschnitt 9.4), aber mit
    // 27 (Spielerstart) und 71 (Cerfax) durch den Fussbodenwert 11 ersetzt --
    // so wird die Karte zur Laufzeit als reines Terrain geladen (Akteure liegen
    // getrennt in "npcs").
    static const TypedArray<TypedArray<Int>>& EXPECTED_TERRAIN();

    String suite_name() override;
    Ref<LocationMapData> _load();
    void test_map_size_and_area_id();
    void test_terrain_grid_matches_original_with_actors_replaced_by_floor();
    void test_player_start_and_exit();
    void test_cerfax_npc_present_and_fixed();
    void test_cats_are_present_and_movable();
    void test_walkability_matches_original_collision_rule();
    void test_cerfax_position_is_blocked_despite_walkable_floor_underneath();
    void test_atlas_tile_count_matches_manifest();
};

const TypedArray<TypedArray<Int>>& TestLocationMapLoader::EXPECTED_TERRAIN() {
    static const TypedArray<TypedArray<Int>> value = array_of<TypedArray<Int>>(
        {array_of<Int>({3, 3, 3, 3, 3, 3, 4, 4, 4, 5, 5}), array_of<Int>({3, 9, 9, 9, 9, 9, 9, 9, 9, 9, 4}),
         array_of<Int>({3, 9, 76, 77, 78, 79, 80, 81, 82, 9, 4}), array_of<Int>({3, 9, 11, 11, 11, 11, 11, 11, 11, 9, 4}),
         array_of<Int>({3, 9, 11, 11, 11, 11, 11, 11, 11, 9, 3}), array_of<Int>({3, 9, 11, 72, 11, 11, 11, 73, 11, 9, 3}),
         array_of<Int>({3, 9, 11, 11, 11, 75, 11, 11, 11, 9, 3}), array_of<Int>({3, 9, 11, 11, 11, 11, 11, 11, 11, 9, 3}),
         array_of<Int>({3, 9, 83, 84, 11, 11, 11, 11, 11, 9, 3}), array_of<Int>({3, 9, 9, 9, 9, 11, 9, 9, 9, 9, 3}),
         array_of<Int>({3, 3, 4, 4, 3, 8, 3, 4, 4, 3, 3})});
    return value;
}

String TestLocationMapLoader::suite_name() {
    return "location_map_loader"_s;
}

Ref<LocationMapData> TestLocationMapLoader::_load() {
    Ref<LocationMapLoader> loader = make<LocationMapLoader>();
    Ref<LocationMapData> data = loader->load_from_file(MAP_PATH);
    assert_true(data != nullptr, "druid_cottage_map.json konnte nicht geladen werden: %s"_s % loader->last_error);
    return data;
}

void TestLocationMapLoader::test_map_size_and_area_id() {
    Ref<LocationMapData> data = _load();
    assert_eq(data->area_id, GameStateData::AREA_DRUID_COTTAGE);
    assert_eq(data->width, 11);
    assert_eq(data->height, 11);
}

void TestLocationMapLoader::test_terrain_grid_matches_original_with_actors_replaced_by_floor() {
    Ref<LocationMapData> data = _load();
    for (Int y = 0; y < 11; ++y) {
        for (Int x = 0; x < 11; ++x) {
            Int expected = EXPECTED_TERRAIN()[y][x];
            Int actual = data->get_tile_id(Vector2i(x, y));
            assert_eq(actual, expected, "Abweichung bei (%d,%d): erwartet %d, erhalten %d"_s % array({x, y, expected, actual}));
        }
    }
}

void TestLocationMapLoader::test_player_start_and_exit() {
    Ref<LocationMapData> data = _load();
    assert_eq(data->player_start, Vector2i(5, 9));
    assert_eq(data->exit_position, Vector2i(5, 10));
    assert_eq(data->player_marker_raw_value, 27);
}

// Cerfax steht im Original auf (5,4) -- Rohwert 71 in ddd.mapb.prg, live am
// C64-Kartenpuffer $0340 gegengeprueft (2026-08-06). Die beiden Katzen
// (Rohwert 74) starten auf (2,7) und (7,8) und wandern (ddd.twnb.prg Z. 25).
void TestLocationMapLoader::test_cerfax_npc_present_and_fixed() {
    Ref<LocationMapData> data = _load();
    Dictionary cerfax = data->get_npc_at(Vector2i(5, 4));
    assert_false(cerfax.is_empty(), "Cerfax fehlt bei (5,4)"_s);
    assert_eq(to_string(cerfax.get("name"_s, ""_s)), "Cerfax"_s);
    assert_eq(to_int(cerfax.get("raw_tile"_s, -1)), 71);
    assert_false(truthy(cerfax.get("movable"_s, true)));
}

void TestLocationMapLoader::test_cats_are_present_and_movable() {
    Ref<LocationMapData> data = _load();
    for (Vector2i position : array_of<Vector2i>({Vector2i(2, 7), Vector2i(7, 8)})) {
        Dictionary cat = data->get_npc_at(position);
        assert_false(cat.is_empty(), "Katze fehlt bei %s"_s % position);
        assert_eq(to_int(cat.get("raw_tile"_s, -1)), 74);
        assert_true(truthy(cat.get("movable"_s, false)));
    }
}

void TestLocationMapLoader::test_walkability_matches_original_collision_rule() {
    // Original (ddd.twnb.prg Bewegungscode): blockiert wenn Wert>8 UND Wert<>11.
    Ref<LocationMapData> data = _load();
    assert_true(data->is_walkable(3));
    assert_true(data->is_walkable(4));
    assert_true(data->is_walkable(5));
    assert_true(data->is_walkable(8));
    assert_true(data->is_walkable(11));
    assert_false(data->is_walkable(9));
    assert_false(data->is_walkable(71));
    assert_false(data->is_walkable(72));
    assert_false(data->is_walkable(76));
}

void TestLocationMapLoader::test_cerfax_position_is_blocked_despite_walkable_floor_underneath() {
    Ref<LocationMapData> data = _load();
    assert_eq(data->get_tile_id(Vector2i(5, 4)), 11);
    assert_true(data->is_walkable(11));
    assert_true(data->is_position_blocked(Vector2i(5, 4)), "Cerfax-Feld muss trotz Fussboden blockiert sein"_s);
}

void TestLocationMapLoader::test_atlas_tile_count_matches_manifest() {
    Ref<LocationMapData> data = _load();
    assert_eq(data->get_atlas_tile_count(), 21);
    assert_eq(data->tileset_path, "res://assets/locations/druid_cottage/druid_cottage_tiles.png"_s);
}

static const ClassBinder<TestLocationMapLoader> binder_TestLocationMapLoader(
    "TestLocationMapLoader", "res://tests/test_location_map_loader.gd", [](ClassInfo& c) {
        c.test("test_map_size_and_area_id", &TestLocationMapLoader::test_map_size_and_area_id);
        c.test(
            "test_terrain_grid_matches_original_with_actors_replaced_by_floor",
            &TestLocationMapLoader::test_terrain_grid_matches_original_with_actors_replaced_by_floor);
        c.test("test_player_start_and_exit", &TestLocationMapLoader::test_player_start_and_exit);
        c.test("test_cerfax_npc_present_and_fixed", &TestLocationMapLoader::test_cerfax_npc_present_and_fixed);
        c.test("test_cats_are_present_and_movable", &TestLocationMapLoader::test_cats_are_present_and_movable);
        c.test(
            "test_walkability_matches_original_collision_rule", &TestLocationMapLoader::test_walkability_matches_original_collision_rule);
        c.test(
            "test_cerfax_position_is_blocked_despite_walkable_floor_underneath",
            &TestLocationMapLoader::test_cerfax_position_is_blocked_despite_walkable_floor_underneath);
        c.test("test_atlas_tile_count_matches_manifest", &TestLocationMapLoader::test_atlas_tile_count_matches_manifest);
    });

}  // namespace ddd
