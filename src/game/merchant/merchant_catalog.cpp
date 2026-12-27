#include "game/merchant/merchant_catalog.h"

#include "game/items/armor_data.h"
#include "game/items/equipment_catalog.h"
#include "game/items/equipment_service.h"
#include "game/items/shield_data.h"
#include "game/items/weapon_data.h"
#include "game/merchant/merchant_data.h"
#include "game/merchant/merchant_inventory_entry.h"

namespace ddd {

Variant MerchantCatalog::_load_json(String path) {
    if (!FileAccess::file_exists(path)) {
        push_error("MerchantCatalog: Datendatei nicht gefunden: %s"_s % path);
        return Variant();
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        push_error("MerchantCatalog: Datendatei konnte nicht geoeffnet werden: %s"_s % path);
        return Variant();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    return parsed;
}

TypedArray<Ref<MerchantData>> MerchantCatalog::get_all_merchants(String path) {
    Variant parsed = _load_json(path);
    TypedArray<Ref<MerchantData>> merchants;
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        return merchants;
    }
    for (Variant entry : each<Variant>(parsed.to<Dictionary>().get("merchants"_s, Array()))) {
        merchants.append(MerchantData::from_dict(entry.to<Dictionary>()));
    }
    return merchants;
}

Ref<MerchantData> MerchantCatalog::get_merchant(String id, String path) {
    for (Ref<MerchantData> merchant : get_all_merchants(path)) {
        if (merchant->id == id) {
            return merchant;
        }
    }
    push_error("MerchantCatalog: Unbekannte Haendler-ID: %s"_s % id);
    return nullptr;
}

// Ein Ort kann mehrere Haendler haben (Trisdic: Gundolf und Casparius,
// siehe Analyse Abschnitt 10) -- deshalb ein Array, kein Einzelergebnis.
TypedArray<Ref<MerchantData>> MerchantCatalog::get_merchants_for_location(String location_id, String path) {
    TypedArray<Ref<MerchantData>> result;
    for (Ref<MerchantData> merchant : get_all_merchants(path)) {
        if (merchant->location_id == location_id) {
            result.append(merchant);
        }
    }
    return result;
}

TypedArray<Ref<MerchantInventoryEntry>> MerchantCatalog::get_inventory(String merchant_id, String path) {
    Variant parsed = _load_json(path);
    TypedArray<Ref<MerchantInventoryEntry>> entries;
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        return entries;
    }
    for (Variant raw_entry : each<Variant>(parsed.to<Dictionary>().get(merchant_id, Array()))) {
        entries.append(MerchantInventoryEntry::from_dict(raw_entry.to<Dictionary>()));
    }
    return entries;
}

Ref<MerchantInventoryEntry> MerchantCatalog::get_entry(String merchant_id, String category, Int catalog_index, String inventories_path) {
    for (Ref<MerchantInventoryEntry> entry : get_inventory(merchant_id, inventories_path)) {
        if (entry->category == category && entry->catalog_index == catalog_index) {
            return entry;
        }
    }
    return nullptr;
}

bool MerchantCatalog::can_buy_item(String merchant_id, String category, Int catalog_index) {
    Ref<MerchantData> merchant = get_merchant(merchant_id);
    if (merchant == nullptr || !merchant->buy_enabled) {
        return false;
    }
    return get_entry(merchant_id, category, catalog_index) != nullptr;
}

bool MerchantCatalog::can_sell_item(String merchant_id, String category, Int catalog_index) {
    Ref<MerchantData> merchant = get_merchant(merchant_id);
    if (merchant == nullptr || !merchant->sell_enabled) {
        return false;
    }
    return get_entry(merchant_id, category, catalog_index) != nullptr;
}

// Prueft strukturelle Konsistenz gegen EquipmentCatalog (Auftrag: "Item-IDs
// gegen EquipmentCatalog validieren"). Liefert eine Liste menschenlesbarer
// Fehlermeldungen -- leer bedeutet vollstaendig konsistent.
TypedArray<String> MerchantCatalog::validate_data(String merchants_path, String inventories_path) {
    TypedArray<String> errors;
    TypedArray<Ref<MerchantData>> merchants = get_all_merchants(merchants_path);
    Dictionary seen_ids;
    for (Ref<MerchantData> merchant : merchants) {
        if (seen_ids.has(merchant->id)) {
            errors.append("Doppelte Haendler-ID: %s"_s % merchant->id);
        }
        seen_ids.set(merchant->id, true);
        for (Ref<MerchantInventoryEntry> entry : get_inventory(merchant->id, inventories_path)) {
            bool known = false;
            const String subject = entry->category;
            if (subject == EquipmentService::SLOT_WEAPON) {
                known = EquipmentCatalog::get_all_weapons().any(
                    lambda([=](Ref<WeaponData> w) mutable -> bool { return w->index == entry->catalog_index; }));
            } else if (subject == EquipmentService::SLOT_ARMOR) {
                known = EquipmentCatalog::get_all_armor().any(
                    lambda([=](Ref<ArmorData> a) mutable -> bool { return a->index == entry->catalog_index; }));
            } else if (subject == EquipmentService::SLOT_SHIELD) {
                known = EquipmentCatalog::get_all_shields().any(
                    lambda([=](Ref<ShieldData> s) mutable -> bool { return s->index == entry->catalog_index; }));
            } else {
                errors.append("%s: unbekannte Kategorie '%s'"_s % array({merchant->id, entry->category}));
                continue;
            }
            if (!known) {
                errors.append("%s: unbekannter Katalogindex %d (%s)"_s % array({merchant->id, entry->catalog_index, entry->category}));
            }
        }
    }
    return errors;
}

static const ClassBinder<MerchantCatalog> binder_MerchantCatalog(
    "MerchantCatalog", "res://scripts/merchant/merchant_catalog.gd", [](ClassInfo&) {

    });

}  // namespace ddd
