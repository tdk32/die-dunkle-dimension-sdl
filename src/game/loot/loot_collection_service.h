// Uebersetzt aus scripts/loot/loot_collection_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class GoldResult;
class LootItemResult;

// Uebernimmt gewuerfelte Beute in CharacterData/InventoryService
// (Aufgabenstufe 3, siehe docs/combat_loot_analysis.md). Reine Logik --
// keine UI, keine Wuerfe (siehe LootRollService). Gold wird originalgetreu
// IMMER automatisch uebernommen (Abschnitt 2.2: keine Bestaetigung im
// Original). Fuer Items existiert kein Originalvorbild (Abschnitt 0) --
// `rejected_indices` erlaubt einer kuenftigen UI, einzelne Eintraege
// abzulehnen; ohne Angabe wird alles automatisch genommen (analog zur
// einzigen belegten Fundregel im Spiel, SUCHEN-Aktion: "Gefundene Dinge
// werden automatisch genommen.", manuals/manual.md Z. 3484).
class LootCollectionService : public RefCounted {
    DDD_CLASS(LootCollectionService, RefCounted)
public:
    static Ref<GoldResult> collect_gold(Ref<CharacterData> character, Int amount);
    static TypedArray<Ref<LootItemResult>> collect_items(
        Ref<CharacterData> character, TypedArray<Ref<LootItemResult>> item_results, TypedArray<Int> rejected_indices = TypedArray<Int>());
    static Ref<LootItemResult> _collect_single_item(Ref<CharacterData> character, Ref<LootItemResult> item, bool rejected);
    static String _slot_for_item(Ref<LootItemResult> item);
    static bool _owns_item(Ref<CharacterData> character, Ref<LootItemResult> item);
};

}  // namespace ddd
