// Uebersetzt aus scripts/innkeepers/innkeeper_request.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class InnkeeperRequest : public RefCounted {
    DDD_CLASS(InnkeeperRequest, RefCounted)
public:
    String innkeeper_id;
    String city_id;
    String npc_id;
    String innkeeper_rule_id;
    Int food = 0;
    Int gold = 0;
    bool confirmed = false;
    String interaction_id;
};

}  // namespace ddd
