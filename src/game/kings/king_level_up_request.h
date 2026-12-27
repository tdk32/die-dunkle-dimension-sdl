// Uebersetzt aus scripts/kings/king_level_up_request.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class KingLevelUpRequest : public RefCounted {
    DDD_CLASS(KingLevelUpRequest, RefCounted)
public:
    String king_id;
    String city_id;
    String npc_id;
    Int level_before = 0;
    Int experience = 0;
    Int available_level_ups = 0;
    bool confirmed = false;
    String interaction_id;
};

}  // namespace ddd
