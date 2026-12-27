#include "game/cities/city_npc_movement_rules.h"

#include "game/cities/city_map_data.h"
#include "game/cities/city_npc_move_request.h"
#include "game/cities/city_npc_move_result.h"
#include "game/cities/city_npc_runtime_state.h"

namespace ddd {

Vector2i CityNPCMovementRules::get_target_position(Vector2i source_position, Vector2i direction) {
    return source_position + direction;
}

bool CityNPCMovementRules::is_cardinal_direction(Vector2i direction) {
    return direction == Vector2i::UP || direction == Vector2i::RIGHT || direction == Vector2i::DOWN || direction == Vector2i::LEFT;
}

Ref<CityNPCMoveResult> CityNPCMovementRules::can_move(
    Ref<CityNPCMoveRequest> request, Ref<CityMapData> map_data, Vector2i player_position,
    TypedArray<Ref<CityNPCRuntimeState>> runtime_states) {
    Ref<CityNPCMoveResult> result = make<CityNPCMoveResult>();
    result->npc_id = request->npc_id;
    result->attempted = true;
    result->source_position = request->source_position;
    result->target_position = request->requested_target;
    result->direction = request->requested_direction;
    if (!is_cardinal_direction(request->requested_direction)) {
        return _blocked(result, BLOCK_INVALID_DIRECTION);
    }
    if (map_data == nullptr || !map_data->is_inside(request->requested_target)) {
        return _blocked(result, BLOCK_MAP_BOUNDS);
    }
    if (request->max_row_exclusive >= 0 && request->requested_target.y >= request->max_row_exclusive) {
        return _blocked(result, BLOCK_ROW_LIMIT);
    }
    // `IFK<7400`: das Original rechnet in ADRESSEN, nicht in Zeilen -- die
    // Schranke endet mitten in Zeile 35 (Nr. 214.8).
    if (request->max_cell_index_exclusive >= 0) {
        Int cell = map_data->width * request->requested_target.y + request->requested_target.x;
        if (cell >= request->max_cell_index_exclusive) {
            return _blocked(result, BLOCK_CELL_LIMIT);
        }
    }
    if (!_is_tile_allowed(map_data->get_tile(request->requested_target), request->allowed_tile_values)) {
        return _blocked(result, BLOCK_TERRAIN);
    }
    if (request->blocks_on_player_cell && request->requested_target == player_position) {
        result->blocked_by_player = true;
        return _blocked(result, BLOCK_PLAYER);
    }
    Ref<CityNPCRuntimeState> blocker = get_npc_at(request->requested_target, runtime_states, request->npc_id);
    if (blocker != nullptr) {
        result->blocked_by_npc_id = blocker->npc_id;
        return _blocked(result, BLOCK_NPC);
    }
    result->moved = true;
    return result;
}

Ref<CityNPCRuntimeState> CityNPCMovementRules::get_npc_at(
    Vector2i position, TypedArray<Ref<CityNPCRuntimeState>> runtime_states, String excluded_npc_id) {
    for (Ref<CityNPCRuntimeState> state : runtime_states) {
        if (state == nullptr || !state->enabled || !state->is_drawn) {
            continue;
        }
        if (!excluded_npc_id.is_empty() && state->npc_id == excluded_npc_id) {
            continue;
        }
        if (state->current_position == position) {
            return state;
        }
    }
    return nullptr;
}

bool CityNPCMovementRules::is_position_occupied(
    Vector2i position, TypedArray<Ref<CityNPCRuntimeState>> runtime_states, String excluded_npc_id) {
    return get_npc_at(position, runtime_states, excluded_npc_id) != nullptr;
}

bool CityNPCMovementRules::is_reserved_position(Vector2i _position) {
    return false;
}

bool CityNPCMovementRules::_is_tile_allowed(Int tile_id, PackedInt32Array allowed_tile_values) {
    for (Int value : allowed_tile_values) {
        if (value == tile_id) {
            return true;
        }
    }
    return false;
}

Ref<CityNPCMoveResult> CityNPCMovementRules::_blocked(Ref<CityNPCMoveResult> result, String reason) {
    result->blocked = true;
    result->blocked_reason = reason;
    return result;
}

static const ClassBinder<CityNPCMovementRules> binder_CityNPCMovementRules(
    "CityNPCMovementRules", "res://scripts/cities/city_npc_movement_rules.gd",
    [](ClassInfo& c) { c.method("get_npc_at", &CityNPCMovementRules::get_npc_at, [] { return array({""_s}); }); });

}  // namespace ddd
