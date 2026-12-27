#include "game/healing/healing_result.h"

namespace ddd {

void HealingResult::add_error(String message) {
    blocked_reason = message;
    errors.append(message);
    messages.append(message);
}

static const ClassBinder<HealingResult> binder_HealingResult("HealingResult", "res://scripts/healing/healing_result.gd", [](ClassInfo& c) {
    c.field("success", &HealingResult::success);
    c.field("healer_id", &HealingResult::healer_id);
    c.field("rule_id", &HealingResult::rule_id);
    c.field("treatment_type", &HealingResult::treatment_type);
    c.field("vitality_before", &HealingResult::vitality_before);
    c.field("vitality_after", &HealingResult::vitality_after);
    c.field("gold_before", &HealingResult::gold_before);
    c.field("gold_after", &HealingResult::gold_after);
    c.field("cost", &HealingResult::cost);
    c.field("blocked_reason", &HealingResult::blocked_reason);
    c.field("messages", &HealingResult::messages);
});

}  // namespace ddd
