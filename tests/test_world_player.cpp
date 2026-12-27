// Uebersetzt aus tests/test_world_player.gd
#include "tests/suite.h"

#include "game/core/game_state.h"
#include "game/map/map_data.h"
#include "game/map/map_loader.h"
#include "game/map/world_player.h"
#include "game/map/world_tile_types.h"

namespace ddd {

class TestWorldPlayer : public McpTestSuite {
    DDD_CLASS(TestWorldPlayer, McpTestSuite)
public:
    String suite_name() override;
    Ref<MapData> _make_map(Array rows);
    Ref<WorldPlayer> _make_player(Ref<MapData> map_data, Vector2i start_position = Vector2i(1, 1), Int p_tile_size = 16);
    void test_tile_64_89_is_the_druid_hut_not_the_start_position();
    void test_default_start_position_is_the_lake_tile_three_columns_west_of_the_hut();
    void test_allowed_movement_updates_position();
    void test_blocked_movement_is_rejected();
    void test_mounted_player_may_enter_swamp_and_hills();
    void test_no_tile_can_still_produce_an_unknown_move();
    void test_map_edge_rejects_out_of_bounds_movement();
    void test_map_coordinate_to_pixel_position_uses_tile_center();
    void test_rejected_movement_does_not_change_pixel_position();
};

String TestWorldPlayer::suite_name() {
    return "world_player"_s;
}

Ref<MapData> TestWorldPlayer::_make_map(Array rows) {
    TypedArray<PackedInt32Array> typed_rows;
    for (Variant row : rows) {
        typed_rows.append(row.to<PackedInt32Array>());
    }
    Int height = typed_rows.size();
    Int width = height > 0 ? typed_rows[0].size() : 0;
    return make<MapData>(width, height, typed_rows);
}

Ref<WorldPlayer> TestWorldPlayer::_make_player(Ref<MapData> map_data, Vector2i start_position, Int p_tile_size) {
    Ref<WorldPlayer> player = make<WorldPlayer>();
    player->configure(map_data, p_tile_size, start_position);
    return player;
}

// UMBENANNT 2026-08-14: hiess "test_start_position_64_89_matches_world_map".
// Der Name trug die alte Fehlannahme weiter, (64,89) sei die Startposition
// -- der Test selbst pruefte schon immer das Gegenteil, naemlich dass dort
// die Druidenhuette steht. 64 ist das $C002-Literal, die Kartenspalte ist
// 61 (x-3-Regel, docs/new_game_start_analysis.md Abschnitt 2).
void TestWorldPlayer::test_tile_64_89_is_the_druid_hut_not_the_start_position() {
    Ref<MapLoader> loader = make<MapLoader>();
    Ref<MapData> data = loader->load_from_file("res://data/maps/world_map.json"_s);
    assert_true(data != nullptr, loader->last_error);
    Ref<WorldPlayer> player = _make_player(data, Vector2i(64, 89));
    assert_eq(player->map_position, Vector2i(64, 89));
    assert_eq(player->get_current_tile_id(), WorldTileTypes::Id::LOCATION_DRUID_HUT);
    assert_eq(player->get_current_tile_name(), "Druidenhuette"_s);
}

// Die Gegenprobe zur Umbenennung oben: das tatsaechliche Startfeld liegt
// drei Spalten weiter westlich und ist Wasser. Als Regel formuliert (nicht
// als eingefrorenes Zahlenpaar), damit eine erneute Verschiebung der
// Startposition hier auffaellt statt stillschweigend durchzugehen.
void TestWorldPlayer::test_default_start_position_is_the_lake_tile_three_columns_west_of_the_hut() {
    Ref<MapLoader> loader = make<MapLoader>();
    Ref<MapData> data = loader->load_from_file("res://data/maps/world_map.json"_s);
    assert_true(data != nullptr, loader->last_error);
    assert_eq(WorldPlayer::START_POSITION, GameStateData::NEW_GAME_START_POSITION);
    assert_eq(WorldPlayer::START_POSITION + Vector2i(3, 0), Vector2i(64, 89));
    Ref<WorldPlayer> player = _make_player(data, WorldPlayer::START_POSITION);
    assert_eq(player->get_current_tile_id(), WorldTileTypes::Id::TERRAIN_WATER_SHALLOW);
}

void TestWorldPlayer::test_allowed_movement_updates_position() {
    Ref<MapData> data =
        _make_map(array({PackedInt32Array::of({3, 3, 3}), PackedInt32Array::of({3, 3, 3}), PackedInt32Array::of({3, 3, 3})}));
    Ref<WorldPlayer> player = _make_player(data);
    String result = player->try_move(Vector2i::RIGHT);
    assert_eq(result, "moved"_s);
    assert_eq(player->map_position, Vector2i(2, 1));
    assert_eq(player->last_move_result, "moved"_s);
}

void TestWorldPlayer::test_blocked_movement_is_rejected() {
    Ref<MapData> data =
        _make_map(array({PackedInt32Array::of({3, 3, 3}), PackedInt32Array::of({3, 3, 0}), PackedInt32Array::of({3, 3, 3})}));
    Ref<WorldPlayer> player = _make_player(data);
    String result = player->try_move(Vector2i::RIGHT);
    assert_eq(result, "blocked"_s);
    assert_eq(player->map_position, Vector2i(1, 1));
}

// Welcher Reisemodus ueberhaupt noch ein UNKNOWN liefern kann, hat sich
// dreimal verschoben -- und ist jetzt beantwortet mit: keiner.
//
// - 2026-08-04: Fuss/Pferd liefern fuer keine Tile-ID mehr UNKNOWN (Seichtes
//   Wasser wurde von UNKNOWN auf BLOCKED korrigiert), der Test lief seither
//   ueber FLIGHT + Seichtes Wasser.
// - 2026-08-10: FLIGHT ist mit FOOT identisch (siehe
//   docs/world_flight_analysis.md Abschnitt 8.2) und damit ebenfalls
//   UNKNOWN-frei.
// - 2026-08-14: auch MOUNTED ist UNKNOWN-frei. Sumpf (6) und Huegel (8)
//   standen dort auf "ungeklaert", was den Zug real verhinderte -- ein
//   Verhaltensfehler, siehe docs/port_vs_original_deviations.md Nr. 61.
//
// Dieser Test hatte den Fehler eingefroren: er verlangte ausdruecklich, dass
// ein berittener Spieler am Sumpf scheitert. Er prueft jetzt die Regel des
// Originals -- $12DA unterscheidet Fuss und Pferd nicht, der Zug geht durch.
void TestWorldPlayer::test_mounted_player_may_enter_swamp_and_hills() {
    for (Int tile_id : array_of<Int>({WorldTileTypes::Id::TERRAIN_SWAMP, WorldTileTypes::Id::TERRAIN_HILLS})) {
        Ref<MapData> data =
            _make_map(array({PackedInt32Array::of({3, 3, 3}), PackedInt32Array::of({3, 3, tile_id}), PackedInt32Array::of({3, 3, 3})}));
        Ref<WorldPlayer> player = _make_player(data);
        player->travel_mode = WorldTileTypes::TravelMode::MOUNTED;
        String result = player->try_move(Vector2i::RIGHT);
        assert_eq(result, "moved"_s, "Kachel %d beritten: Zug muss durchgehen"_s % tile_id);
        assert_eq(player->map_position, Vector2i(2, 1));
    }
}

// Gegenprobe zum vorigen Test: der UNKNOWN-Pfad ist nicht etwa umgangen
// worden, sondern unerreichbar -- keine der 20 Kacheln liefert in
// irgendeinem Modus noch UNKNOWN. Faellt dieser Test, ist irgendwo eine
// unbelegte Zelle zurueckgekommen und WorldPlayer wuerde dort wieder
// Zuege verschlucken.
void TestWorldPlayer::test_no_tile_can_still_produce_an_unknown_move() {
    Array modes = array(
        {WorldTileTypes::TravelMode::FOOT, WorldTileTypes::TravelMode::MOUNTED, WorldTileTypes::TravelMode::SHIP,
         WorldTileTypes::TravelMode::FLIGHT});
    for (Int tile_id : WorldTileTypes::get_all_ids()) {
        for (Variant mode : modes) {
            assert_true(
                WorldTileTypes::is_access_known(tile_id, mode.to<Int>()), "Kachel %d, Modus %d liefert UNKNOWN"_s % array({tile_id, mode}));
        }
    }
}

void TestWorldPlayer::test_map_edge_rejects_out_of_bounds_movement() {
    Ref<MapData> data = _make_map(array({PackedInt32Array::of({3, 3}), PackedInt32Array::of({3, 3})}));
    Ref<WorldPlayer> player = _make_player(data, Vector2i(0, 0));
    String result = player->try_move(Vector2i::LEFT);
    assert_eq(result, "out_of_bounds"_s);
    assert_eq(player->map_position, Vector2i(0, 0));
}

void TestWorldPlayer::test_map_coordinate_to_pixel_position_uses_tile_center() {
    assert_eq(WorldPlayer::map_to_pixel_position(Vector2i(64, 89), 16), Vector2(1032.0, 1432.0));
    assert_eq(WorldPlayer::map_to_pixel_position(Vector2i(0, 0), 24), Vector2(12.0, 12.0));
}

void TestWorldPlayer::test_rejected_movement_does_not_change_pixel_position() {
    Ref<MapData> data =
        _make_map(array({PackedInt32Array::of({3, 3, 3}), PackedInt32Array::of({3, 3, 9}), PackedInt32Array::of({3, 3, 3})}));
    Ref<WorldPlayer> player = _make_player(data, Vector2i(1, 1), 16);
    Vector2i original_map_position = player->map_position;
    Vector2 original_pixel_position = player->get_pixel_position();
    String result = player->try_move(Vector2i::RIGHT);
    assert_eq(result, "blocked"_s);
    assert_eq(player->map_position, original_map_position);
    assert_eq(player->get_pixel_position(), original_pixel_position);
}

static const ClassBinder<TestWorldPlayer> binder_TestWorldPlayer("TestWorldPlayer", "res://tests/test_world_player.gd", [](ClassInfo& c) {
    c.test(
        "test_tile_64_89_is_the_druid_hut_not_the_start_position",
        &TestWorldPlayer::test_tile_64_89_is_the_druid_hut_not_the_start_position);
    c.test(
        "test_default_start_position_is_the_lake_tile_three_columns_west_of_the_hut",
        &TestWorldPlayer::test_default_start_position_is_the_lake_tile_three_columns_west_of_the_hut);
    c.test("test_allowed_movement_updates_position", &TestWorldPlayer::test_allowed_movement_updates_position);
    c.test("test_blocked_movement_is_rejected", &TestWorldPlayer::test_blocked_movement_is_rejected);
    c.test("test_mounted_player_may_enter_swamp_and_hills", &TestWorldPlayer::test_mounted_player_may_enter_swamp_and_hills);
    c.test("test_no_tile_can_still_produce_an_unknown_move", &TestWorldPlayer::test_no_tile_can_still_produce_an_unknown_move);
    c.test("test_map_edge_rejects_out_of_bounds_movement", &TestWorldPlayer::test_map_edge_rejects_out_of_bounds_movement);
    c.test(
        "test_map_coordinate_to_pixel_position_uses_tile_center", &TestWorldPlayer::test_map_coordinate_to_pixel_position_uses_tile_center);
    c.test(
        "test_rejected_movement_does_not_change_pixel_position", &TestWorldPlayer::test_rejected_movement_does_not_change_pixel_position);
});

}  // namespace ddd
