#include "game/merchant/merchant_inventory_entry.h"

#include "game/items/armor_data.h"
#include "game/items/equipment_catalog.h"
#include "game/items/equipment_service.h"
#include "game/items/shield_data.h"
#include "game/items/weapon_data.h"

namespace ddd {

Ref<MerchantInventoryEntry> MerchantInventoryEntry::from_dict(Dictionary entry) {
    Ref<MerchantInventoryEntry> data = make<MerchantInventoryEntry>();
    data->category = to_string(entry.get("category"_s, ""_s));
    data->catalog_index = to_int(entry.get("catalog_index"_s, -1));
    data->letter = to_string(entry.get("letter"_s, ""_s));
    data->catalog_name = to_string(entry.get("catalog_name"_s, ""_s));
    data->base_price = to_int(entry.get("base_price"_s, 0));
    data->unlimited_stock = truthy(entry.get("unlimited_stock"_s, true));
    data->source_reference = to_string(entry.get("source_reference"_s, ""_s));
    data->confidence = to_string(entry.get("confidence"_s, ""_s));
    return data;
}

// Der Name, den der Haendler druckt (`W$` in Z. 2006/2026/2021/2051).
//
// KORRIGIERT 2026-09-06 (Abweichung Nr. 269): hier stand "kein eigener
// Namensspeicher, um keine Zweitquelle fuer Itemnamen zu schaffen" -- und
// genau die Zweitquelle HAT das Original. `catalog_name` kommt maschinell
// aus Z. 50000-50003 des Stadttreibers; der EquipmentCatalog bleibt der
// Rueckfall fuer Eintraege ohne Katalognamen (aeltere Datenstaende) und
// fuer alles ausserhalb des Handels.
String MerchantInventoryEntry::get_display_name() {
    if (!catalog_name.is_empty()) {
        return catalog_name;
    }
    if (category == EquipmentService::SLOT_WEAPON) {
        Ref<WeaponData> weapon = EquipmentCatalog::get_weapon(catalog_index);
        return weapon != nullptr ? weapon->item_name : ""_s;
    } else if (category == EquipmentService::SLOT_ARMOR) {
        Ref<ArmorData> armor = EquipmentCatalog::get_armor(catalog_index);
        return armor != nullptr ? armor->item_name : ""_s;
    } else if (category == EquipmentService::SLOT_SHIELD) {
        Ref<ShieldData> shield = EquipmentCatalog::get_shield(catalog_index);
        return shield != nullptr ? shield->item_name : ""_s;
    }
    return ""_s;
}

static const ClassBinder<MerchantInventoryEntry> binder_MerchantInventoryEntry(
    "MerchantInventoryEntry", "res://scripts/merchant/merchant_inventory_entry.gd", [](ClassInfo& c) {
        c.field("category", &MerchantInventoryEntry::category);
        c.field("catalog_index", &MerchantInventoryEntry::catalog_index);
        c.field("letter", &MerchantInventoryEntry::letter);
        c.field("catalog_name", &MerchantInventoryEntry::catalog_name);
        c.field("base_price", &MerchantInventoryEntry::base_price);
        c.field("unlimited_stock", &MerchantInventoryEntry::unlimited_stock);
        c.field("source_reference", &MerchantInventoryEntry::source_reference);
        c.field("confidence", &MerchantInventoryEntry::confidence);
    });

}  // namespace ddd
