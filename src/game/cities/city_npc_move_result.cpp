#include "game/cities/city_npc_move_result.h"

namespace ddd {

Ref<CityNPCMoveResult> CityNPCMoveResult::not_attempted(String id, Vector2i position) {
    Ref<CityNPCMoveResult> result = make<CityNPCMoveResult>();
    result->npc_id = id;
    result->source_position = position;
    result->target_position = position;
    return result;
}

static const ClassBinder<CityNPCMoveResult> binder_CityNPCMoveResult(
    "CityNPCMoveResult", "res://scripts/cities/city_npc_move_result.gd", [](ClassInfo& c) {
        c.field("npc_id", &CityNPCMoveResult::npc_id);
        c.field("moved", &CityNPCMoveResult::moved);
        c.field("direction", &CityNPCMoveResult::direction);
        c.field("blocked", &CityNPCMoveResult::blocked);
        c.field("blocked_reason", &CityNPCMoveResult::blocked_reason);
    });

}  // namespace ddd
