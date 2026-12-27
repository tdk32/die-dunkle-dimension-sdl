#include "game/magic/spell_target_result.h"

#include "game/magic/spell_target_type.h"

namespace ddd {

SpellTargetResult::SpellTargetResult() {
    target_type = SpellTargetType::Type::SELF;
}

static const ClassBinder<SpellTargetResult> binder_SpellTargetResult(
    "SpellTargetResult", "res://scripts/magic/spell_target_result.gd", [](ClassInfo& c) {
        c.field("spell_id", &SpellTargetResult::spell_id);
        c.field("target_type", &SpellTargetResult::target_type);
        c.field("path", &SpellTargetResult::path);
        c.field("blocked_reason", &SpellTargetResult::blocked_reason);
    });

}  // namespace ddd
