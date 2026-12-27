#include "game/magic/spell_cast_result.h"

namespace ddd {

static const ClassBinder<SpellCastResult> binder_SpellCastResult(
    "SpellCastResult", "res://scripts/magic/spell_cast_result.gd", [](ClassInfo& c) {
        c.field("success", &SpellCastResult::success);
        c.field("spell_id", &SpellCastResult::spell_id);
        c.field("astral_before", &SpellCastResult::astral_before);
        c.field("astral_after", &SpellCastResult::astral_after);
        c.field("effect_id", &SpellCastResult::effect_id);
        c.field("duration", &SpellCastResult::duration);
        c.field("cancelled", &SpellCastResult::cancelled);
        c.field("blocked_reason", &SpellCastResult::blocked_reason);
        c.field("messages", &SpellCastResult::messages);
        c.field("variable_amount", &SpellCastResult::variable_amount);
        c.field("sound_event_id", &SpellCastResult::sound_event_id);
        c.field("sound_event_ids", &SpellCastResult::sound_event_ids);
    });

}  // namespace ddd
