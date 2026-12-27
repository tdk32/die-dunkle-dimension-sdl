#include "game/locations/location_npc_movement_service.h"

#include "game/locations/location_map_data.h"

namespace ddd {

const TypedArray<Vector2i>& LocationNPCMovementService::DIRECTIONS() {
    static const TypedArray<Vector2i> value = array_of<Vector2i>({Vector2i::LEFT, Vector2i::RIGHT, Vector2i::UP, Vector2i::DOWN});
    return value;
}

void LocationNPCMovementService::_init(Ref<RandomNumberGenerator> p_rng) {
    rng = p_rng != nullptr ? p_rng : make<RandomNumberGenerator>();
}

// Ein kompletter Zyklus (Original `GOSUB300`). Liefert die Indizes der NPCs,
// die sich tatsaechlich bewegt haben -- der Aufrufer weiss dadurch, ob neu
// gezeichnet werden muss.
TypedArray<Int> LocationNPCMovementService::process_turn(Ref<LocationMapData> map_data, Vector2i player_position) {
    TypedArray<Int> moved;
    if (map_data == nullptr) {
        return moved;
    }
    for (Int index = 0, index_end = map_data->npc_count(); index < index_end; ++index) {
        if (!map_data->is_npc_movable(index)) {
            continue;
        }
        Vector2i origin = map_data->get_npc_position(index);
        Vector2i target = origin + direction_for_roll(rng->randi_range(0, DIRECTIONS().size() - 1));
        if (is_blocked(map_data, target, player_position, index)) {
            continue;
        }
        map_data->set_npc_position(index, target);
        moved.append(index);
    }
    return moved;
}

Vector2i LocationNPCMovementService::direction_for_roll(Int roll) {
    if (roll < 0 || roll >= DIRECTIONS().size()) {
        return Vector2i::ZERO;
    }
    return DIRECTIONS()[roll];
}

// `moving_npc_index` wird von der Belegungspruefung ausgenommen, damit ein
// NPC nicht an sich selbst haengen bleibt.
bool LocationNPCMovementService::is_blocked(
    Ref<LocationMapData> map_data, Vector2i target, Vector2i player_position, Int moving_npc_index) {
    if (map_data == nullptr || !map_data->is_in_bounds(target)) {
        return true;
    }
    Int value = map_data->get_tile_id(target);
    if (value == WALL_TILE_VALUE || value > BLOCKING_TILE_THRESHOLD) {
        return true;
    }
    if (target == player_position) {
        return true;
    }
    for (Int index = 0, index_end = map_data->npc_count(); index < index_end; ++index) {
        if (index != moving_npc_index && map_data->get_npc_position(index) == target) {
            return true;
        }
    }
    return false;
}

static const ClassBinder<LocationNPCMovementService> binder_LocationNPCMovementService(
    "LocationNPCMovementService", "res://scripts/locations/location_npc_movement_service.gd",
    [](ClassInfo& c) { c.field("rng", &LocationNPCMovementService::rng); });

}  // namespace ddd
