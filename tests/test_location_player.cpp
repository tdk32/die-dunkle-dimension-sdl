// Uebersetzt aus tests/test_location_player.gd
#include "tests/suite.h"

#include "game/locations/location_map_data.h"
#include "game/locations/location_player.h"

namespace ddd {

class TestLocationPlayer : public McpTestSuite {
    DDD_CLASS(TestLocationPlayer, McpTestSuite)
public:
    String suite_name() override;
    Ref<LocationMapData> _make_map(Array rows, Array walkable_values = array({0}), TypedArray<Dictionary> npcs = TypedArray<Dictionary>());
    Ref<LocationPlayer> _make_player(Ref<LocationMapData> map_data, Vector2i start_position, Int p_tile_size = 16);
    void test_allowed_movement_updates_position();
    void test_blocked_movement_is_rejected();
    void test_map_edge_rejects_out_of_bounds_movement();
    void test_npc_occupied_field_blocks_movement_despite_walkable_floor();
    void test_crossing_local_y_nine_triggers_left_location();
    void test_movement_within_bounds_does_not_trigger_left_location();
    void test_map_coordinate_to_pixel_position_uses_tile_center();
};

String TestLocationPlayer::suite_name() {
    return "location_player"_s;
}

Ref<LocationMapData> TestLocationPlayer::_make_map(Array rows, Array walkable_values, TypedArray<Dictionary> npcs) {
    TypedArray<PackedInt32Array> typed_rows;
    for (Variant row : rows) {
        typed_rows.append(row.to<PackedInt32Array>());
    }
    Ref<LocationMapData> data = make<LocationMapData>();
    data->width = typed_rows.size() > 0 ? typed_rows[0].size() : 0;
    data->height = typed_rows.size();
    data->tiles = typed_rows;
    data->npcs = npcs;
    Dictionary all_values;
    for (PackedInt32Array row : typed_rows) {
        for (Int value : row) {
            all_values.set(value, true);
        }
    }
    for (Variant value : all_values.keys()) {
        data->set_tile_info(value.to<Int>(), value.to<Int>(), walkable_values.has(value));
    }
    return data;
}

Ref<LocationPlayer> TestLocationPlayer::_make_player(Ref<LocationMapData> map_data, Vector2i start_position, Int p_tile_size) {
    Ref<LocationPlayer> player = make<LocationPlayer>();
    player->configure(map_data, p_tile_size, start_position);
    return player;
}

void TestLocationPlayer::test_allowed_movement_updates_position() {
    Ref<LocationMapData> data =
        _make_map(array({PackedInt32Array::of({0, 0, 0}), PackedInt32Array::of({0, 0, 0}), PackedInt32Array::of({0, 0, 0})}));
    Ref<LocationPlayer> player = _make_player(data, Vector2i(1, 1));
    String result = player->try_move(Vector2i::RIGHT);
    assert_eq(result, LocationPlayer::RESULT_MOVED);
    assert_eq(player->map_position, Vector2i(2, 1));
}

void TestLocationPlayer::test_blocked_movement_is_rejected() {
    Ref<LocationMapData> data =
        _make_map(array({PackedInt32Array::of({0, 0, 0}), PackedInt32Array::of({0, 0, 9}), PackedInt32Array::of({0, 0, 0})}), array({0}));
    Ref<LocationPlayer> player = _make_player(data, Vector2i(1, 1));
    String result = player->try_move(Vector2i::RIGHT);
    assert_eq(result, LocationPlayer::RESULT_BLOCKED);
    assert_eq(player->map_position, Vector2i(1, 1));
}

void TestLocationPlayer::test_map_edge_rejects_out_of_bounds_movement() {
    Ref<LocationMapData> data = _make_map(array({PackedInt32Array::of({0, 0}), PackedInt32Array::of({0, 0})}));
    Ref<LocationPlayer> player = _make_player(data, Vector2i(0, 0));
    String result = player->try_move(Vector2i::LEFT);
    assert_eq(result, LocationPlayer::RESULT_OUT_OF_BOUNDS);
    assert_eq(player->map_position, Vector2i(0, 0));
}

void TestLocationPlayer::test_npc_occupied_field_blocks_movement_despite_walkable_floor() {
    TypedArray<Dictionary> npcs = array_of<Dictionary>({dict({{"name"_s, "Cerfax"_s}, {"x"_s, 2}, {"y"_s, 1}})});
    Ref<LocationMapData> data = _make_map(
        array({PackedInt32Array::of({0, 0, 0}), PackedInt32Array::of({0, 0, 0}), PackedInt32Array::of({0, 0, 0})}), array({0}), npcs);
    Ref<LocationPlayer> player = _make_player(data, Vector2i(1, 1));
    String result = player->try_move(Vector2i::RIGHT);
    assert_eq(result, LocationPlayer::RESULT_BLOCKED);
    assert_eq(player->map_position, Vector2i(1, 1));
}

void TestLocationPlayer::test_crossing_local_y_nine_triggers_left_location() {
    // Original: ddd.twnb.prg Zeile 100, "IFY>9GOTO600" -- Verlassen ist
    // positionsbasiert, ausgeloest durch Erreichen von exit_position.y,
    // nicht durch eine eigene Taste (siehe location_player.gd fuer die
    // Verallgemeinerung: kartenspezifisch statt hartkodiert 9, damit z.B.
    // Trisdic eine andere Ausgangszeile haben kann).
    Array rows;
    for (Int y = 0; y < 11; ++y) {
        rows.append(PackedInt32Array::of({0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}));
    }
    Ref<LocationMapData> data = _make_map(rows, array({0}));
    data->exit_position = Vector2i(5, 10);
    Ref<LocationPlayer> player = _make_player(data, Vector2i(5, 9));
    String result = player->try_move(Vector2i::DOWN);
    assert_eq(result, LocationPlayer::RESULT_LEFT_LOCATION);
    assert_eq(player->map_position, Vector2i(5, 10));
}

void TestLocationPlayer::test_movement_within_bounds_does_not_trigger_left_location() {
    Array rows;
    for (Int y = 0; y < 11; ++y) {
        rows.append(PackedInt32Array::of({0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}));
    }
    Ref<LocationMapData> data = _make_map(rows, array({0}));
    Ref<LocationPlayer> player = _make_player(data, Vector2i(5, 8));
    String result = player->try_move(Vector2i::DOWN);
    assert_eq(result, LocationPlayer::RESULT_MOVED);
    assert_eq(player->map_position, Vector2i(5, 9));
}

void TestLocationPlayer::test_map_coordinate_to_pixel_position_uses_tile_center() {
    assert_eq(LocationPlayer::map_to_pixel_position(Vector2i(5, 9), 16), Vector2(88.0, 152.0));
}

static const ClassBinder<TestLocationPlayer> binder_TestLocationPlayer(
    "TestLocationPlayer", "res://tests/test_location_player.gd", [](ClassInfo& c) {
        c.test("test_allowed_movement_updates_position", &TestLocationPlayer::test_allowed_movement_updates_position);
        c.test("test_blocked_movement_is_rejected", &TestLocationPlayer::test_blocked_movement_is_rejected);
        c.test("test_map_edge_rejects_out_of_bounds_movement", &TestLocationPlayer::test_map_edge_rejects_out_of_bounds_movement);
        c.test(
            "test_npc_occupied_field_blocks_movement_despite_walkable_floor",
            &TestLocationPlayer::test_npc_occupied_field_blocks_movement_despite_walkable_floor);
        c.test("test_crossing_local_y_nine_triggers_left_location", &TestLocationPlayer::test_crossing_local_y_nine_triggers_left_location);
        c.test(
            "test_movement_within_bounds_does_not_trigger_left_location",
            &TestLocationPlayer::test_movement_within_bounds_does_not_trigger_left_location);
        c.test(
            "test_map_coordinate_to_pixel_position_uses_tile_center",
            &TestLocationPlayer::test_map_coordinate_to_pixel_position_uses_tile_center);
    });

}  // namespace ddd
