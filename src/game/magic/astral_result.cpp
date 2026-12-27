#include "game/magic/astral_result.h"

namespace ddd {

static const ClassBinder<AstralResult> binder_AstralResult("AstralResult", "res://scripts/magic/astral_result.gd", [](ClassInfo& c) {
    c.field("cost", &AstralResult::cost);
    c.field("astral_before", &AstralResult::astral_before);
    c.field("astral_after", &AstralResult::astral_after);
    c.field("insufficient_astral", &AstralResult::insufficient_astral);
    c.field("messages", &AstralResult::messages);
});

}  // namespace ddd
