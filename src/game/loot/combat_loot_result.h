// Uebersetzt aus scripts/loot/combat_loot_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class LootItemResult;

// Gesamtbeuteergebnis fuer genau einen Kampf (Aufgabenstufe 2/3, siehe
// docs/combat_loot_analysis.md). Durchlaeuft zwei Phasen, die von
// verschiedenen Diensten zu verschiedenen Zeitpunkten befuellt werden:
//
// 1. Erzeugung (LootRollService.roll_combat_loot(), Aufgabenstufe 2,
//    aufgerufen aus CombatState.initialize_from_encounter() -- zeitgleich
//    zum Original-Goldwurf VOR dem ersten Spielerzug, siehe Analyse
//    Abschnitt 3): fuellt eligible_enemy_ids/gold_total/item_results/
//    generation_processed. outcome/victory sind zu diesem Zeitpunkt noch
//    unbekannt (Kampfausgang steht erst am Ende fest).
// 2. Einsammeln (LootCollectionService, Aufgabenstufe 3, aufgerufen aus
//    CombatCompletionService.complete() nur bei victory): fuellt
//    outcome/victory/collection_processed/gold_collected/
//    item_collection_results/rejected_items/inventory_full_items/messages.
class CombatLootResult : public RefCounted {
    DDD_CLASS(CombatLootResult, RefCounted)
public:
    struct Outcome {
        static constexpr Int NONE = 0;
        static constexpr Int VICTORY = 1;
        static constexpr Int DEFEAT = 2;
        static constexpr Int ESCAPED = 3;
    };

    Int outcome = Outcome::NONE;
    bool victory = false;
    TypedArray<String> eligible_enemy_ids;
    Int gold_total = 0;
    TypedArray<Ref<LootItemResult>> item_results;
    bool generation_processed = false;
    bool collection_processed = false;
    Int gold_collected = 0;
    TypedArray<Ref<LootItemResult>> item_collection_results;
    TypedArray<Ref<LootItemResult>> rejected_items;
    TypedArray<Ref<LootItemResult>> inventory_full_items;
    TypedArray<String> messages;
    TypedArray<String> errors;
};

}  // namespace ddd
