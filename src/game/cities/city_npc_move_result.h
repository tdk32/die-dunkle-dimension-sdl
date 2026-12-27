// Uebersetzt aus scripts/cities/city_npc_move_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CityNPCMoveResult : public RefCounted {
    DDD_CLASS(CityNPCMoveResult, RefCounted)
public:
    String npc_id;
    bool attempted = false;
    bool moved = false;
    Vector2i source_position = Vector2i::ZERO;
    Vector2i target_position = Vector2i::ZERO;
    Vector2i direction = Vector2i::ZERO;
    bool blocked = false;
    String blocked_reason;
    String blocked_by_npc_id;
    bool blocked_by_player = false;
    TypedArray<Int> roll_values;
    TypedArray<String> errors;

    static Ref<CityNPCMoveResult> not_attempted(String id, Vector2i position);
};

}  // namespace ddd
