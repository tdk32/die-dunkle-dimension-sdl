// Uebersetzt aus scripts/loot/loot_roll_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CombatActorState;
class CombatLootResult;
class LootEntryData;
class LootItemResult;
class LootRollResult;
class LootTableData;

// Wuerfelt Kampfbeute (Gold + Items, Aufgabenstufe 2, siehe
// docs/combat_loot_analysis.md). Reine Logik -- kein UI, keine
// Inventaraenderung (siehe LootCollectionService), keine CharacterData-
// Veraenderung (siehe GoldService.add_gold()). Injizierbarer RNG,
// keine eigene Zufallsquelle.
class LootRollService : public RefCounted {
    DDD_CLASS(LootRollService, RefCounted)
public:
    // `INT((P-6178)/144)` aus Z. 1710. Beide Karten beginnen im Original bei 6323,
    // `cell_index` zaehlt von dort ueber alle Ebenen hinweg. Die 144 ist die
    // Ebenengroesse der Schatzhoehle (12x12). `twnp` hat die Zeile unveraendert
    // behalten, obwohl seine Ebenen 400 Felder gross sind -- in beiden Auflagen.
    // Das Gold waechst dort also schon innerhalb einer Ebene nach Sueden.
    static constexpr Int GOLD_LEVEL_CELLS = 144;
    static constexpr Int GOLD_LEVEL_OFFSET = 6323 - 6178;

    static Ref<LootRollResult> roll_enemy_loot(Ref<CombatActorState> enemy, Ref<LootTableData> loot_table, Ref<RandomNumberGenerator> rng);
    static void _maybe_add_item(
        Ref<LootEntryData> entry, Ref<LootTableData> loot_table, Ref<CombatActorState> enemy, TypedArray<Ref<LootItemResult>> picked,
        TypedArray<Int> picked_item_ids, Array roll_values, Ref<RandomNumberGenerator> rng = nullptr);
    static Ref<CombatLootResult> roll_combat_loot(
        TypedArray<Ref<CombatActorState>> enemy_actors, Int character_level, Int group_size, Ref<RandomNumberGenerator> rng);
    static Int roll_dungeon_gold(Int gold_level, Ref<RandomNumberGenerator> rng);
    static Int dungeon_gold_level(Int cell_index);
};

}  // namespace ddd
