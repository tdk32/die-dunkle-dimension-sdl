#include "game/magic/spell_learning_quote.h"

namespace ddd {

static const ClassBinder<SpellLearningQuote> binder_SpellLearningQuote(
    "SpellLearningQuote", "res://scripts/magic/spell_learning_quote.gd", [](ClassInfo& c) {
        c.field("spell_id", &SpellLearningQuote::spell_id);
        c.field("gold_cost", &SpellLearningQuote::gold_cost);
        c.field("intelligence_requirement", &SpellLearningQuote::intelligence_requirement);
        c.field("blocked_reason", &SpellLearningQuote::blocked_reason);
    });

}  // namespace ddd
