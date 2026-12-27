// Uebersetzt aus scripts/loot/loot_roll_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class LootItemResult;

// Ergebnis eines Item-Wurfs fuer EINEN Gegner (siehe
// LootRollService.roll_enemy_loot(), docs/combat_loot_analysis.md).
// Gold ist hier bewusst NICHT enthalten -- die Goldformel ist keine
// Pro-Gegner-Regel, sondern eine Pro-Kampf-Regel (Abschnitt 3, nur der
// erste Gegnerslot entscheidet), siehe CombatLootResult.gold_total.
class LootRollResult : public RefCounted {
    DDD_CLASS(LootRollResult, RefCounted)
public:
    String enemy_id;
    TypedArray<Ref<LootItemResult>> item_results;
    Array roll_values;
    String table_id;
    bool valid = false;
    TypedArray<String> errors;
};

}  // namespace ddd
