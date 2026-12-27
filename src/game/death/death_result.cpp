#include "game/death/death_result.h"

#include "game/death/death_cause_data.h"

namespace ddd {

DeathResult::DeathResult() {
    cause = DeathCauseData::Cause::NONE;
}

bool DeathResult::is_blocked() {
    return !blocked_reason.is_empty();
}

static const ClassBinder<DeathResult> binder_DeathResult("DeathResult", "res://scripts/death/death_result.gd", [](ClassInfo& c) {
    c.field("already_dead", &DeathResult::already_dead);
    c.field("source_id", &DeathResult::source_id);
    c.field("vitality_before", &DeathResult::vitality_before);
    c.field("vitality_after", &DeathResult::vitality_after);
    c.field("blocked_reason", &DeathResult::blocked_reason);
});

}  // namespace ddd
