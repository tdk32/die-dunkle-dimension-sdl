#include "game/innkeepers/innkeeper_request.h"

namespace ddd {

static const ClassBinder<InnkeeperRequest> binder_InnkeeperRequest(
    "InnkeeperRequest", "res://scripts/innkeepers/innkeeper_request.gd", [](ClassInfo& c) {
        c.field("innkeeper_id", &InnkeeperRequest::innkeeper_id);
        c.field("city_id", &InnkeeperRequest::city_id);
        c.field("npc_id", &InnkeeperRequest::npc_id);
        c.field("food", &InnkeeperRequest::food);
        c.field("gold", &InnkeeperRequest::gold);
        c.field("confirmed", &InnkeeperRequest::confirmed);
        c.field("interaction_id", &InnkeeperRequest::interaction_id);
    });

}  // namespace ddd
