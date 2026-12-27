#include "game/combat/combat_status_effect_data.h"

namespace ddd {

static const ClassBinder<CombatStatusEffectData> binder_CombatStatusEffectData(
    "CombatStatusEffectData", "res://scripts/combat/combat_status_effect_data.gd", [](ClassInfo& c) {
        c.field("effect_type", &CombatStatusEffectData::effect_type);
        c.field("strength", &CombatStatusEffectData::strength);
        c.field("applied", &CombatStatusEffectData::applied);
    });

}  // namespace ddd
