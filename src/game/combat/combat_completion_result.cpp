#include "game/combat/combat_completion_result.h"

namespace ddd {

static const ClassBinder<CombatCompletionResult> binder_CombatCompletionResult(
    "CombatCompletionResult", "res://scripts/combat/combat_completion_result.gd", [](ClassInfo& c) {
        c.field("outcome", &CombatCompletionResult::outcome);
        c.field("victory", &CombatCompletionResult::victory);
        c.field("world_position", &CombatCompletionResult::world_position);
        c.field("messages", &CombatCompletionResult::messages);
    });

}  // namespace ddd
