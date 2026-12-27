// Uebersetzt aus scripts/kings/king_level_up_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class LevelUpResult;

class KingLevelUpResult : public RefCounted {
    DDD_CLASS(KingLevelUpResult, RefCounted)
public:
    bool success = false;
    String king_id;
    Int level_before = 0;
    Int level_after = 0;
    Int levels_applied = 0;
    Int experience_before = 0;
    Int experience_after = 0;
    Int available_before = 0;
    Int available_after = 0;
    TypedArray<Ref<LevelUpResult>> level_up_results;
    bool max_level_reached = false;
    String blocked_reason;
    TypedArray<String> messages;
    TypedArray<String> errors;

    void add_error(String message);
};

}  // namespace ddd
