#include "game/progression/experience_result.h"

namespace ddd {

static const ClassBinder<ExperienceResult> binder_ExperienceResult(
    "ExperienceResult", "res://scripts/progression/experience_result.gd", [](ClassInfo& c) {
        c.field("applied", &ExperienceResult::applied);
        c.field("messages", &ExperienceResult::messages);
    });

}  // namespace ddd
