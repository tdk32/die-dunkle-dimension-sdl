#include "game/cities/city_npc_runtime_state.h"

#include "game/cities/city_npc_movement_type.h"

namespace ddd {

CityNPCRuntimeState::CityNPCRuntimeState() {
    movement_type = CityNPCMovementType::STATIC;
}

Ref<CityNPCRuntimeState> CityNPCRuntimeState::from_spawn(String city_id_value, Dictionary spawn) {
    Ref<CityNPCRuntimeState> state = make<CityNPCRuntimeState>();
    state->configure_from_spawn(city_id_value, spawn);
    return state;
}

void CityNPCRuntimeState::configure_from_spawn(String city_id_value, Dictionary spawn) {
    city_id = city_id_value;
    npc_id = to_string(spawn.get("npc_id"_s, ""_s));
    Dictionary pos = spawn.get("local_position"_s, Dictionary()).to<Dictionary>();
    current_position = Vector2i(to_int(pos.get("x"_s, 0)), to_int(pos.get("y"_s, 0)));
    previous_position = current_position;
    start_position = current_position;
    current_direction = _direction_from_string(to_string(spawn.get("initial_direction"_s, "none"_s)));
    movement_type = _movement_type_from_string(to_string(spawn.get("movement_type"_s, CityNPCMovementType::STATIC_NAME)));
    is_drawn = movement_type != CityNPCMovementType::RANDOM_WALK_CARDINAL_ONCE;
    movement_parameter = spawn.get("movement_parameter"_s, Dictionary()).to<Dictionary>();
    movement_area = spawn.get("movement_area"_s, Dictionary()).to<Dictionary>();
    enabled = true;
    source_data = spawn.duplicate(true);
}

Dictionary CityNPCRuntimeState::to_npc_dictionary() {
    Dictionary npc = source_data.duplicate(true);
    npc.set("local_position"_s, dict({{"x"_s, current_position.x}, {"y"_s, current_position.y}}));
    npc.set("movement_type"_s, CityNPCMovementType::type_to_string(movement_type));
    return npc;
}

void CityNPCRuntimeState::reset_to_start() {
    current_position = start_position;
    previous_position = start_position;
    current_direction = Vector2i::ZERO;
    is_drawn = movement_type != CityNPCMovementType::RANDOM_WALK_CARDINAL_ONCE;
    blocked_last_turn = false;
    moved_this_turn = false;
    active_interaction = false;
    turn_index = 0;
    last_rolls.clear();
    last_move_result = nullptr;
}

Int CityNPCRuntimeState::_movement_type_from_string(String value) {
    if (value == CityNPCMovementType::RANDOM_WALK_CARDINAL_ONCE_NAME) {
        return CityNPCMovementType::RANDOM_WALK_CARDINAL_ONCE;
    } else if (value == CityNPCMovementType::STATIC_NAME) {
        return CityNPCMovementType::STATIC;
    }
    return CityNPCMovementType::UNKNOWN;
}

Vector2i CityNPCRuntimeState::_direction_from_string(String value) {
    if (value == "north"_s) {
        return Vector2i::UP;
    } else if (value == "south"_s) {
        return Vector2i::DOWN;
    } else if (value == "west"_s) {
        return Vector2i::LEFT;
    } else if (value == "east"_s) {
        return Vector2i::RIGHT;
    }
    return Vector2i::ZERO;
}

static const ClassBinder<CityNPCRuntimeState> binder_CityNPCRuntimeState(
    "CityNPCRuntimeState", "res://scripts/cities/city_npc_runtime_state.gd", [](ClassInfo& c) {
        c.field("npc_id", &CityNPCRuntimeState::npc_id);
        c.field("city_id", &CityNPCRuntimeState::city_id);
        c.field("start_position", &CityNPCRuntimeState::start_position);
        c.field("movement_type", &CityNPCRuntimeState::movement_type);
        c.field("movement_parameter", &CityNPCRuntimeState::movement_parameter);
        c.field("movement_area", &CityNPCRuntimeState::movement_area);
    });

}  // namespace ddd
