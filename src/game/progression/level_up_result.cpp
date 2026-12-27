#include "game/progression/level_up_result.h"

namespace ddd {

static const ClassBinder<LevelUpResult> binder_LevelUpResult(
    "LevelUpResult", "res://scripts/progression/level_up_result.gd", [](ClassInfo& c) {
        c.field("applied", &LevelUpResult::applied);
        c.field("error", &LevelUpResult::error);
        c.field("vitality_before", &LevelUpResult::vitality_before);
        c.field("vitality_after", &LevelUpResult::vitality_after);
        c.field("astral_before", &LevelUpResult::astral_before);
        c.field("astral_after", &LevelUpResult::astral_after);
        c.field("messages", &LevelUpResult::messages);
    });

}  // namespace ddd
