#include "game/combat/combat_escape_result.h"

namespace ddd {

static const ClassBinder<CombatEscapeResult> binder_CombatEscapeResult(
    "CombatEscapeResult", "res://scripts/combat/combat_escape_result.gd",
    [](ClassInfo& c) { c.field("messages", &CombatEscapeResult::messages); });

}  // namespace ddd
