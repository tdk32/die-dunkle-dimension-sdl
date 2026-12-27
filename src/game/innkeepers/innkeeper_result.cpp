#include "game/innkeepers/innkeeper_result.h"

namespace ddd {

void InnkeeperResult::add_error(String message) {
    blocked_reason = message;
    errors.append(message);
    messages.append(message);
}

static const ClassBinder<InnkeeperResult> binder_InnkeeperResult(
    "InnkeeperResult", "res://scripts/innkeepers/innkeeper_result.gd", [](ClassInfo& c) {
        c.field("success", &InnkeeperResult::success);
        c.field("innkeeper_id", &InnkeeperResult::innkeeper_id);
        c.field("rule_id", &InnkeeperResult::rule_id);
        c.field("gold_before", &InnkeeperResult::gold_before);
        c.field("gold_after", &InnkeeperResult::gold_after);
        c.field("vitality_before", &InnkeeperResult::vitality_before);
        c.field("vitality_after", &InnkeeperResult::vitality_after);
        c.field("astral_before", &InnkeeperResult::astral_before);
        c.field("astral_after", &InnkeeperResult::astral_after);
        c.field("blocked_reason", &InnkeeperResult::blocked_reason);
        c.field("messages", &InnkeeperResult::messages);
    });

}  // namespace ddd
