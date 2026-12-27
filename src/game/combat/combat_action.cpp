#include "game/combat/combat_action.h"

namespace ddd {

static const ClassBinder<CombatAction> binder_CombatAction("CombatAction", "res://scripts/combat/combat_action.gd", [](ClassInfo& c) {
    c.field("spell_id", &CombatAction::spell_id);
    c.field("direction", &CombatAction::direction);
});

}  // namespace ddd
