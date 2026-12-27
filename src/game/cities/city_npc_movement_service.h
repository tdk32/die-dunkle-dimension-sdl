// Uebersetzt aus scripts/cities/city_npc_movement_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CityMapData;
class CityNPCMoveRequest;
class CityNPCMoveResult;
class CityNPCRuntimeState;

class CityNPCMovementService : public RefCounted {
    DDD_CLASS(CityNPCMovementService, RefCounted)
public:
    static const TypedArray<Vector2i>& DIRECTIONS();

    Ref<RandomNumberGenerator> rng;

    void _init(Ref<RandomNumberGenerator> p_rng = nullptr);
    TypedArray<Ref<CityNPCMoveResult>> process_all_npcs(
        Ref<CityMapData> map_data, Vector2i player_position, TypedArray<Ref<CityNPCRuntimeState>> runtime_states, Int city_turn_index);
    Ref<CityNPCMoveResult> process_npc_turn(
        Ref<CityNPCRuntimeState> state, Ref<CityMapData> map_data, Vector2i player_position,
        TypedArray<Ref<CityNPCRuntimeState>> runtime_states, Int city_turn_index);
    Vector2i choose_direction(Int roll);
    Ref<CityNPCMoveRequest> _make_request(Ref<CityNPCRuntimeState> state, Vector2i direction, Int city_turn_index);
    PackedInt32Array _allowed_tiles(Ref<CityNPCRuntimeState> state);
};

}  // namespace ddd
