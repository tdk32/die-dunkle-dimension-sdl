#include "game/kings/king_level_up_request.h"

namespace ddd {

static const ClassBinder<KingLevelUpRequest> binder_KingLevelUpRequest(
    "KingLevelUpRequest", "res://scripts/kings/king_level_up_request.gd", [](ClassInfo& c) {
        c.field("king_id", &KingLevelUpRequest::king_id);
        c.field("city_id", &KingLevelUpRequest::city_id);
        c.field("npc_id", &KingLevelUpRequest::npc_id);
        c.field("experience", &KingLevelUpRequest::experience);
        c.field("confirmed", &KingLevelUpRequest::confirmed);
        c.field("interaction_id", &KingLevelUpRequest::interaction_id);
    });

}  // namespace ddd
