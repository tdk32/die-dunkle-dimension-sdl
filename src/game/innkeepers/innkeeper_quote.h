// Uebersetzt aus scripts/innkeepers/innkeeper_quote.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class InnkeeperQuote : public RefCounted {
    DDD_CLASS(InnkeeperQuote, RefCounted)
public:
    bool applicable = false;
    Int calculated_cost = 0;
    bool affordable = false;
    Int expected_food = 0;
    String blocked_reason;
};

}  // namespace ddd
