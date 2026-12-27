#include "game/healing/healing_quote.h"

namespace ddd {

static const ClassBinder<HealingQuote> binder_HealingQuote("HealingQuote", "res://scripts/healing/healing_quote.gd", [](ClassInfo& c) {
    c.field("treatment_type", &HealingQuote::treatment_type);
    c.field("blocked_reason", &HealingQuote::blocked_reason);
});

}  // namespace ddd
