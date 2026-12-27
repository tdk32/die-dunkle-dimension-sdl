#include "game/combat/combat_action_result.h"

namespace ddd {

static const ClassBinder<CombatActionResult> binder_CombatActionResult(
    "CombatActionResult", "res://scripts/combat/combat_action_result.gd", [](ClassInfo& c) {
        c.field("blocked_reason", &CombatActionResult::blocked_reason);
        c.field("projectile_color_index", &CombatActionResult::projectile_color_index);
        c.field("sound_event_id", &CombatActionResult::sound_event_id);
        c.field("sound_event_ids", &CombatActionResult::sound_event_ids);
        c.field("messages", &CombatActionResult::messages);
    });

}  // namespace ddd
