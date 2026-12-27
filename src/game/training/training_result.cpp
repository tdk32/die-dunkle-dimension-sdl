#include "game/training/training_result.h"

namespace ddd {

void TrainingResult::add_error(String message) {
    blocked_reason = message;
    errors.append(message);
    messages.append(message);
}

static const ClassBinder<TrainingResult> binder_TrainingResult(
    "TrainingResult", "res://scripts/training/training_result.gd", [](ClassInfo& c) {
        c.field("success", &TrainingResult::success);
        c.field("trainer_id", &TrainingResult::trainer_id);
        c.field("rule_id", &TrainingResult::rule_id);
        c.field("target_stat", &TrainingResult::target_stat);
        c.field("point_type", &TrainingResult::point_type);
        c.field("gold_before", &TrainingResult::gold_before);
        c.field("gold_after", &TrainingResult::gold_after);
        c.field("capped", &TrainingResult::capped);
        c.field("blocked_reason", &TrainingResult::blocked_reason);
        c.field("messages", &TrainingResult::messages);
    });

}  // namespace ddd
