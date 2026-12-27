#include "game/cities/city_npc_movement_service.h"

#include "game/cities/city_npc_move_request.h"
#include "game/cities/city_npc_move_result.h"
#include "game/cities/city_npc_movement_rules.h"
#include "game/cities/city_npc_movement_type.h"
#include "game/cities/city_npc_runtime_state.h"

namespace ddd {

const TypedArray<Vector2i>& CityNPCMovementService::DIRECTIONS() {
    static const TypedArray<Vector2i> value = array_of<Vector2i>({Vector2i::UP, Vector2i::RIGHT, Vector2i::DOWN, Vector2i::LEFT});
    return value;
}

void CityNPCMovementService::_init(Ref<RandomNumberGenerator> p_rng) {
    rng = p_rng != nullptr ? p_rng : make<RandomNumberGenerator>();
}

TypedArray<Ref<CityNPCMoveResult>> CityNPCMovementService::process_all_npcs(
    Ref<CityMapData> map_data, Vector2i player_position, TypedArray<Ref<CityNPCRuntimeState>> runtime_states, Int city_turn_index) {
    TypedArray<Ref<CityNPCMoveResult>> results;
    for (Ref<CityNPCRuntimeState> state : runtime_states) {
        if (state == nullptr) {
            continue;
        }
        Ref<CityNPCMoveResult> result = process_npc_turn(state, map_data, player_position, runtime_states, city_turn_index);
        results.append(result);
    }
    return results;
}

Ref<CityNPCMoveResult> CityNPCMovementService::process_npc_turn(
    Ref<CityNPCRuntimeState> state, Ref<CityMapData> map_data, Vector2i player_position,
    TypedArray<Ref<CityNPCRuntimeState>> runtime_states, Int city_turn_index) {
    state->moved_this_turn = false;
    state->blocked_last_turn = false;
    state->turn_index = city_turn_index;
    if (!state->enabled || state->active_interaction || state->movement_type == CityNPCMovementType::STATIC) {
        Ref<CityNPCMoveResult> idle = CityNPCMoveResult::not_attempted(state->npc_id, state->current_position);
        state->last_move_result = idle;
        return idle;
    }
    if (state->movement_type != CityNPCMovementType::RANDOM_WALK_CARDINAL_ONCE) {
        Ref<CityNPCMoveResult> unknown = CityNPCMoveResult::not_attempted(state->npc_id, state->current_position);
        unknown->errors.append("unknown_movement_type"_s);
        state->last_move_result = unknown;
        return unknown;
    }
    Int roll = rng->randi_range(0, 3);
    Vector2i direction = choose_direction(roll);
    Ref<CityNPCMoveRequest> request = _make_request(state, direction, city_turn_index);
    Ref<CityNPCMoveResult> result = CityNPCMovementRules::can_move(request, map_data, player_position, runtime_states);
    result->roll_values.append(roll);
    state->last_rolls = array_of<Int>({roll});
    state->current_direction = direction;
    if (result->moved) {
        state->previous_position = state->current_position;
        state->current_position = result->target_position;
        state->is_drawn = true;
        state->moved_this_turn = true;
    } else {
        state->previous_position = state->current_position;
        state->blocked_last_turn = result->blocked;
    }
    state->last_move_result = result;
    return result;
}

Vector2i CityNPCMovementService::choose_direction(Int roll) {
    if (roll < 0 || roll >= DIRECTIONS().size()) {
        return Vector2i::ZERO;
    }
    return DIRECTIONS()[roll];
}

Ref<CityNPCMoveRequest> CityNPCMovementService::_make_request(Ref<CityNPCRuntimeState> state, Vector2i direction, Int city_turn_index) {
    Ref<CityNPCMoveRequest> request = make<CityNPCMoveRequest>();
    request->npc_id = state->npc_id;
    request->city_id = state->city_id;
    request->source_position = state->current_position;
    request->requested_direction = direction;
    request->requested_target = state->current_position + direction;
    request->movement_type = state->movement_type;
    request->city_turn_index = city_turn_index;
    request->allowed_tile_values = _allowed_tiles(state);
    request->max_row_exclusive = to_int(state->movement_parameter.get("max_row_exclusive"_s, -1));
    request->max_cell_index_exclusive = to_int(state->movement_parameter.get("max_cell_index_exclusive"_s, -1));
    request->blocks_on_player_cell = truthy(state->movement_parameter.get("blocks_player_cell"_s, true));
    return request;
}

PackedInt32Array CityNPCMovementService::_allowed_tiles(Ref<CityNPCRuntimeState> state) {
    PackedInt32Array values;
    Variant raw = state->movement_parameter.get("allowed_tile_values"_s, Array());
    if (is<Array>(raw)) {
        for (Variant value : each<Variant>(raw)) {
            values.append(to_int(value));
        }
    }
    if (values.is_empty()) {
        values.append_array(PackedInt32Array::of({3, 8, 11}));
    }
    return values;
}

static const ClassBinder<CityNPCMovementService> binder_CityNPCMovementService(
    "CityNPCMovementService", "res://scripts/cities/city_npc_movement_service.gd",
    [](ClassInfo& c) { c.field("rng", &CityNPCMovementService::rng); });

}  // namespace ddd
