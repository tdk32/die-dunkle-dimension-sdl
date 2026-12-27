#include "game/magic/spell_effect_result.h"

namespace ddd {

static const ClassBinder<SpellEffectResult> binder_SpellEffectResult(
    "SpellEffectResult", "res://scripts/magic/spell_effect_result.gd", [](ClassInfo& c) {
        c.field("spell_id", &SpellEffectResult::spell_id);
        c.field("success", &SpellEffectResult::success);
        c.field("messages", &SpellEffectResult::messages);
    });

}  // namespace ddd
