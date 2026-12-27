#include "game/loot/loot_roll_result.h"

namespace ddd {

static const ClassBinder<LootRollResult> binder_LootRollResult(
    "LootRollResult", "res://scripts/loot/loot_roll_result.gd", [](ClassInfo& c) { c.field("enemy_id", &LootRollResult::enemy_id); });

}  // namespace ddd
