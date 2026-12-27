// Uebersetzt aus scripts/cities/city_npc_movement_rules.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CityMapData;
class CityNPCMoveRequest;
class CityNPCMoveResult;
class CityNPCRuntimeState;

class CityNPCMovementRules : public RefCounted {
    DDD_CLASS(CityNPCMovementRules, RefCounted)
public:
    inline static const String BLOCK_INVALID_DIRECTION = "invalid_direction"_s;
    inline static const String BLOCK_MAP_BOUNDS = "map_bounds"_s;
    inline static const String BLOCK_TERRAIN = "terrain_blocked"_s;
    inline static const String BLOCK_ROW_LIMIT = "row_limit"_s;
    inline static const String BLOCK_CELL_LIMIT = "cell_limit"_s;
    inline static const String BLOCK_PLAYER = "player"_s;
    inline static const String BLOCK_NPC = "npc"_s;

    static Vector2i get_target_position(Vector2i source_position, Vector2i direction);
    static bool is_cardinal_direction(Vector2i direction);
    static Ref<CityNPCMoveResult> can_move(
        Ref<CityNPCMoveRequest> request, Ref<CityMapData> map_data, Vector2i player_position,
        TypedArray<Ref<CityNPCRuntimeState>> runtime_states);
    static Ref<CityNPCRuntimeState> get_npc_at(
        Vector2i position, TypedArray<Ref<CityNPCRuntimeState>> runtime_states, String excluded_npc_id = ""_s);
    static bool is_position_occupied(Vector2i position, TypedArray<Ref<CityNPCRuntimeState>> runtime_states, String excluded_npc_id = ""_s);
    static bool is_reserved_position(Vector2i _position);
    static bool _is_tile_allowed(Int tile_id, PackedInt32Array allowed_tile_values);
    static Ref<CityNPCMoveResult> _blocked(Ref<CityNPCMoveResult> result, String reason);
};

}  // namespace ddd
