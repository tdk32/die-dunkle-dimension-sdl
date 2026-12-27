#include "game/loot/gold_result.h"

namespace ddd {

static const ClassBinder<GoldResult> binder_GoldResult("GoldResult", "res://scripts/loot/gold_result.gd", [](ClassInfo& c) {
    c.field("gold_before", &GoldResult::gold_before);
    c.field("gold_after", &GoldResult::gold_after);
    c.field("capped", &GoldResult::capped);
    c.field("insufficient_gold", &GoldResult::insufficient_gold);
    c.field("applied", &GoldResult::applied);
    c.field("messages", &GoldResult::messages);
});

}  // namespace ddd
