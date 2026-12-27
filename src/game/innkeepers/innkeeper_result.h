// Uebersetzt aus scripts/innkeepers/innkeeper_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class InnkeeperResult : public RefCounted {
    DDD_CLASS(InnkeeperResult, RefCounted)
public:
    bool success = false;
    String innkeeper_id;
    String rule_id;
    Int gold_before = 0;
    Int gold_after = 0;
    Int vitality_before = 0;
    Int vitality_after = 0;
    Int astral_before = 0;
    Int astral_after = 0;
    Int food_before = 0;
    Int food_after = 0;
    Int poison_before = 0;
    Int poison_after = 0;
    Int calculated_cost = 0;
    String blocked_reason;
    TypedArray<String> messages;
    TypedArray<String> errors;

    void add_error(String message);
};

}  // namespace ddd
