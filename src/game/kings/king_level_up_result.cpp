#include "game/kings/king_level_up_result.h"

namespace ddd {

void KingLevelUpResult::add_error(String message) {
    blocked_reason = message;
    errors.append(message);
    messages.append(message);
}

static const ClassBinder<KingLevelUpResult> binder_KingLevelUpResult(
    "KingLevelUpResult", "res://scripts/kings/king_level_up_result.gd", [](ClassInfo& c) {
        c.field("success", &KingLevelUpResult::success);
        c.field("king_id", &KingLevelUpResult::king_id);
        c.field("max_level_reached", &KingLevelUpResult::max_level_reached);
        c.field("blocked_reason", &KingLevelUpResult::blocked_reason);
        c.field("messages", &KingLevelUpResult::messages);
    });

}  // namespace ddd
