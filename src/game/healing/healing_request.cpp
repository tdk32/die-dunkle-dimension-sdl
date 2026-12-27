#include "game/healing/healing_request.h"

namespace ddd {

static const ClassBinder<HealingRequest> binder_HealingRequest(
    "HealingRequest", "res://scripts/healing/healing_request.gd", [](ClassInfo& c) {
        c.field("healer_id", &HealingRequest::healer_id);
        c.field("city_id", &HealingRequest::city_id);
        c.field("npc_id", &HealingRequest::npc_id);
        c.field("rule_id", &HealingRequest::rule_id);
        c.field("treatment_type", &HealingRequest::treatment_type);
        c.field("gold", &HealingRequest::gold);
        c.field("confirmed", &HealingRequest::confirmed);
        c.field("interaction_id", &HealingRequest::interaction_id);
    });

}  // namespace ddd
