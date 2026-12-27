#include "game/loot/loot_collection_service.h"

#include "game/character/character_data.h"
#include "game/items/equipment_service.h"
#include "game/items/inventory_service.h"
#include "game/loot/gold_service.h"
#include "game/loot/loot_item_result.h"

namespace ddd {

Ref<GoldResult> LootCollectionService::collect_gold(Ref<CharacterData> character, Int amount) {
    return GoldService::add_gold(character, amount);
}

TypedArray<Ref<LootItemResult>> LootCollectionService::collect_items(
    Ref<CharacterData> character, TypedArray<Ref<LootItemResult>> item_results, TypedArray<Int> rejected_indices) {
    TypedArray<Ref<LootItemResult>> processed;
    for (Int i = 0, i_end = item_results.size(); i < i_end; ++i) {
        processed.append(_collect_single_item(character, item_results[i], rejected_indices.has(i)));
    }
    return processed;
}

Ref<LootItemResult> LootCollectionService::_collect_single_item(Ref<CharacterData> character, Ref<LootItemResult> item, bool rejected) {
    if (rejected) {
        item->rejected = true;
        item->accepted = false;
        item->blocked_reason = "rejected_by_player"_s;
        return item;
    }
    if (!item->supported) {
        item->rejected = true;
        item->blocked_reason = "unsupported_category"_s;
        return item;
    }
    if (character == nullptr) {
        item->rejected = true;
        item->blocked_reason = "no_character"_s;
        return item;
    }
    if (!InventoryService::check_capacity(character)) {
        item->rejected = true;
        item->blocked_reason = "inventory_full"_s;
        return item;
    }
    String slot = _slot_for_item(item);
    if (slot == ""_s) {
        item->rejected = true;
        item->blocked_reason = "unsupported_category"_s;
        return item;
    }
    if (_owns_item(character, item)) {
        item->rejected = true;
        item->blocked_reason = "already_owned"_s;
        return item;
    }
    bool granted = InventoryService::grant_item(character, slot, item->item_id);
    if (!granted) {
        item->rejected = true;
        item->blocked_reason = "unknown_item_id"_s;
        return item;
    }
    item->accepted = true;
    return item;
}

String LootCollectionService::_slot_for_item(Ref<LootItemResult> item) {
    const String subject = item->category;
    if (subject == EquipmentService::SLOT_WEAPON || subject == EquipmentService::SLOT_ARMOR || subject == EquipmentService::SLOT_SHIELD) {
        return item->category;
    }
    return ""_s;
}

bool LootCollectionService::_owns_item(Ref<CharacterData> character, Ref<LootItemResult> item) {
    return character->owned_weapon_ids.has(item->item_id) || character->owned_armor_ids.has(item->item_id)
           || character->owned_shield_ids.has(item->item_id);
}

static const ClassBinder<LootCollectionService> binder_LootCollectionService(
    "LootCollectionService", "res://scripts/loot/loot_collection_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
