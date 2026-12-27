#include "game/merchant/shop_entry_view_data.h"

#include "game/character/character_data.h"
#include "game/items/equipment_service.h"
#include "game/loot/gold_service.h"
#include "game/merchant/merchant_inventory_entry.h"
#include "game/merchant/merchant_price_result.h"

namespace ddd {

// Baut eine Kaufzeile (Haendlersortiment, siehe MerchantCatalog.get_inventory()).
// `owned`/`equipped` beziehen sich auf den BESITZ des Spielers, nicht auf
// den (im Original unbegrenzten) Haendlerbestand -- ein bereits besessenes
// Item ist nicht erneut kaufbar (siehe docs/merchant_system_analysis.md
// Abschnitt 3, "HAST DU DOCH.").
Ref<ShopEntryViewData> ShopEntryViewData::for_buy(
    Ref<MerchantInventoryEntry> entry, Ref<MerchantPriceResult> price, Ref<CharacterData> character) {
    Ref<ShopEntryViewData> view = make<ShopEntryViewData>();
    view->catalog_index = entry->catalog_index;
    view->category = entry->category;
    view->display_name = entry->get_display_name();
    view->unit_price = price->final_price;
    view->unlimited_stock = entry->unlimited_stock;
    view->letter = entry->letter;
    view->source_index = entry->catalog_index;
    view->owned = _owns(character, entry->category, entry->catalog_index);
    view->equipped = _is_equipped(character, entry->category, entry->catalog_index);
    view->affordable = character != nullptr && GoldService::can_afford(character, price->final_price);
    view->selectable = !view->owned;
    return view;
}

// Baut eine Verkaufszeile (Spielerbesitz, gefiltert auf das, was dieser
// Haendler ankauft -- siehe MerchantCatalog.can_sell_item()).
Ref<ShopEntryViewData> ShopEntryViewData::for_sell(
    Ref<MerchantInventoryEntry> entry, Ref<MerchantPriceResult> price, Ref<CharacterData> character) {
    Ref<ShopEntryViewData> view = make<ShopEntryViewData>();
    view->catalog_index = entry->catalog_index;
    view->category = entry->category;
    view->display_name = entry->get_display_name();
    view->unit_price = price->final_price;
    view->unlimited_stock = entry->unlimited_stock;
    view->letter = entry->letter;
    view->source_index = entry->catalog_index;
    view->owned = _owns(character, entry->category, entry->catalog_index);
    view->equipped = _is_equipped(character, entry->category, entry->catalog_index);
    view->affordable = true;
    view->selectable = view->owned;
    return view;
}

bool ShopEntryViewData::_owns(Ref<CharacterData> character, String category, Int catalog_index) {
    if (character == nullptr) {
        return false;
    }
    if (category == EquipmentService::SLOT_WEAPON) {
        return character->owned_weapon_ids.has(catalog_index);
    } else if (category == EquipmentService::SLOT_ARMOR) {
        return character->owned_armor_ids.has(catalog_index);
    } else if (category == EquipmentService::SLOT_SHIELD) {
        return character->owned_shield_ids.has(catalog_index);
    }
    return false;
}

bool ShopEntryViewData::_is_equipped(Ref<CharacterData> character, String category, Int catalog_index) {
    if (character == nullptr) {
        return false;
    }
    if (category == EquipmentService::SLOT_WEAPON) {
        return character->equipped_weapon_id == catalog_index;
    } else if (category == EquipmentService::SLOT_ARMOR) {
        return character->equipped_armor_id == catalog_index;
    } else if (category == EquipmentService::SLOT_SHIELD) {
        return character->equipped_shield_id == catalog_index;
    }
    return false;
}

static const ClassBinder<ShopEntryViewData> binder_ShopEntryViewData(
    "ShopEntryViewData", "res://scripts/merchant/shop_entry_view_data.gd", [](ClassInfo& c) {
        c.field("catalog_index", &ShopEntryViewData::catalog_index);
        c.field("category", &ShopEntryViewData::category);
        c.field("display_name", &ShopEntryViewData::display_name);
        c.field("unlimited_stock", &ShopEntryViewData::unlimited_stock);
        c.field("letter", &ShopEntryViewData::letter);
        c.field("source_index", &ShopEntryViewData::source_index);
    });

}  // namespace ddd
