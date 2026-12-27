#include "game/locations/location_player.h"

#include "game/locations/location_map_data.h"

namespace ddd {

LocationPlayer::LocationPlayer() {
    last_move_result = RESULT_NONE;
}

Vector2 LocationPlayer::map_to_pixel_position(Vector2i pos, Int p_tile_size) {
    double half_tile = double(p_tile_size) * 0.5;
    return Vector2(double(pos.x * p_tile_size) + half_tile, double(pos.y * p_tile_size) + half_tile);
}

void LocationPlayer::configure(Ref<LocationMapData> p_map_data, Int p_tile_size, Vector2i start_position) {
    _map_data = p_map_data;
    tile_size = p_tile_size;
    map_position = start_position;
    last_attempted_position = start_position;
    last_move_direction = Vector2i::ZERO;
    last_move_result = RESULT_NONE;
}

String LocationPlayer::try_move(Vector2i direction) {
    if (direction == Vector2i::ZERO) {
        return last_move_result;
    }
    last_move_direction = direction;
    Vector2i target = map_position + direction;
    last_attempted_position = target;
    if (_map_data == nullptr) {
        last_move_result = RESULT_BLOCKED;
        push_warning("LocationPlayer: Keine Kartendaten gesetzt. Bewegung blockiert."_s);
        return last_move_result;
    }
    if (!_map_data->is_in_bounds(target)) {
        last_move_result = RESULT_OUT_OF_BOUNDS;
        return last_move_result;
    }
    if (_map_data->is_position_blocked(target)) {
        last_move_result = RESULT_BLOCKED;
        return last_move_result;
    }
    map_position = target;
    // exit_position (0,0) ist der LocationMapData-Leerwert (kein Ausgang
    // konfiguriert, z.B. in reinen Bewegungstests) -- keine echte Karte
    // legt ihren Ausgang in die obere linke Randecke, die dort immer eine
    // Wand ist (siehe druid_cottage_map.json/trisdic_map.json).
    if (_map_data->exit_position != Vector2i::ZERO && target.y >= _map_data->exit_position.y) {
        last_move_result = RESULT_LEFT_LOCATION;
        return last_move_result;
    }
    last_move_result = RESULT_MOVED;
    return last_move_result;
}

Vector2 LocationPlayer::get_pixel_position() {
    return map_to_pixel_position(map_position, tile_size);
}

static const ClassBinder<LocationPlayer> binder_LocationPlayer(
    "LocationPlayer", "res://scripts/locations/location_player.gd", [](ClassInfo& c) {
        c.field("map_position", &LocationPlayer::map_position);
        c.field("tile_size", &LocationPlayer::tile_size);
        c.field("_map_data", &LocationPlayer::_map_data);
    });

}  // namespace ddd
