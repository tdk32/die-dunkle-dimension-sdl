#include "game/loot/combat_loot_result.h"

namespace ddd {

static const ClassBinder<CombatLootResult> binder_CombatLootResult(
    "CombatLootResult", "res://scripts/loot/combat_loot_result.gd", [](ClassInfo& c) {
        c.field("outcome", &CombatLootResult::outcome);
        c.field("victory", &CombatLootResult::victory);
        c.field("messages", &CombatLootResult::messages);
    });

}  // namespace ddd
