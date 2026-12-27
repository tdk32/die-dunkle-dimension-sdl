#include "game/items/equipment_catalog.h"

#include "game/items/armor_data.h"
#include "game/items/shield_data.h"
#include "game/items/weapon_data.h"

namespace ddd {

Dictionary EquipmentCatalog::_load_json(String path) {
    if (!FileAccess::file_exists(path)) {
        push_error("EquipmentCatalog: Datendatei nicht gefunden: %s"_s % path);
        return Dictionary();
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        push_error("EquipmentCatalog: Datendatei konnte nicht geoeffnet werden: %s"_s % path);
        return Dictionary();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        push_error("EquipmentCatalog: Ungueltiges JSON-Format in %s"_s % path);
        return Dictionary();
    }
    return parsed.to<Dictionary>();
}

TypedArray<Ref<WeaponData>> EquipmentCatalog::get_all_weapons(String path) {
    Dictionary data = _load_json(path);
    TypedArray<Ref<WeaponData>> weapons;
    for (Variant entry : each<Variant>(data.get("weapons"_s, Array()))) {
        weapons.append(WeaponData::from_dict(entry.to<Dictionary>()));
    }
    return weapons;
}

Ref<WeaponData> EquipmentCatalog::get_weapon(Int index, String path) {
    for (Ref<WeaponData> weapon : get_all_weapons(path)) {
        if (weapon->index == index) {
            return weapon;
        }
    }
    push_error("EquipmentCatalog: Unbekannte Waffen-ID: %d"_s % index);
    return nullptr;
}

TypedArray<Ref<ArmorData>> EquipmentCatalog::get_all_armor(String path) {
    Dictionary data = _load_json(path);
    TypedArray<Ref<ArmorData>> armor;
    for (Variant entry : each<Variant>(data.get("armor"_s, Array()))) {
        armor.append(ArmorData::from_dict(entry.to<Dictionary>()));
    }
    return armor;
}

Ref<ArmorData> EquipmentCatalog::get_armor(Int index, String path) {
    for (Ref<ArmorData> armor : get_all_armor(path)) {
        if (armor->index == index) {
            return armor;
        }
    }
    push_error("EquipmentCatalog: Unbekannte Ruestungs-ID: %d"_s % index);
    return nullptr;
}

TypedArray<Ref<ShieldData>> EquipmentCatalog::get_all_shields(String path) {
    Dictionary data = _load_json(path);
    TypedArray<Ref<ShieldData>> shields;
    for (Variant entry : each<Variant>(data.get("shields"_s, Array()))) {
        shields.append(ShieldData::from_dict(entry.to<Dictionary>()));
    }
    return shields;
}

Ref<ShieldData> EquipmentCatalog::get_shield(Int index, String path) {
    if (index < 0) {
        return nullptr;
    }
    for (Ref<ShieldData> shield : get_all_shields(path)) {
        if (shield->index == index) {
            return shield;
        }
    }
    push_error("EquipmentCatalog: Unbekannte Schild-ID: %d"_s % index);
    return nullptr;
}

static const ClassBinder<EquipmentCatalog> binder_EquipmentCatalog(
    "EquipmentCatalog", "res://scripts/items/equipment_catalog.gd", [](ClassInfo&) {

    });

}  // namespace ddd
