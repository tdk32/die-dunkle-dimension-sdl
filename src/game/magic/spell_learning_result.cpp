#include "game/magic/spell_learning_result.h"

namespace ddd {

void SpellLearningResult::add_error(String message) {
    blocked_reason = message;
    errors.append(message);
    messages.append(message);
}

static const ClassBinder<SpellLearningResult> binder_SpellLearningResult(
    "SpellLearningResult", "res://scripts/magic/spell_learning_result.gd", [](ClassInfo& c) {
        c.field("success", &SpellLearningResult::success);
        c.field("teacher_id", &SpellLearningResult::teacher_id);
        c.field("spell_id", &SpellLearningResult::spell_id);
        c.field("gold_before", &SpellLearningResult::gold_before);
        c.field("gold_after", &SpellLearningResult::gold_after);
        c.field("blocked_reason", &SpellLearningResult::blocked_reason);
        c.field("messages", &SpellLearningResult::messages);
    });

}  // namespace ddd
