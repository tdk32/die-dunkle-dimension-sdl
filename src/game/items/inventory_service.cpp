#include "game/items/inventory_service.h"

#include "game/character/character_data.h"
#include "game/items/armor_data.h"
#include "game/items/equipment_catalog.h"
#include "game/items/equipment_service.h"
#include "game/items/inventory_entry_view_data.h"
#include "game/items/shield_data.h"
#include "game/items/weapon_data.h"

namespace ddd {

// Originalfolge (Analyse Abschnitt 4): Waffen (nach Grip gruppiert), dann
// Ruestungen, dann Schilde. Keine Kapazitaetsgrenze (Analyse Abschnitt 5) --
// alle besessenen Eintraege werden immer vollstaendig geliefert.
TypedArray<Ref<InventoryEntryViewData>> InventoryService::build_entries(Ref<CharacterData> character) {
    TypedArray<Ref<InventoryEntryViewData>> entries;
    entries.append_array(_build_weapon_entries(character));
    entries.append_array(_build_armor_entries(character));
    entries.append_array(_build_shield_entries(character));
    return entries;
}

TypedArray<Ref<InventoryEntryViewData>> InventoryService::_build_weapon_entries(Ref<CharacterData> character) {
    TypedArray<Ref<InventoryEntryViewData>> entries;
    for (Ref<WeaponData> weapon : EquipmentCatalog::get_all_weapons()) {
        if (weapon->index != EquipmentCatalog::UNARMED_WEAPON_INDEX && !character->owned_weapon_ids.has(weapon->index)) {
            continue;
        }
        Ref<InventoryEntryViewData> entry = make<InventoryEntryViewData>();
        entry->item_id = weapon->index;
        entry->source_index = weapon->index;
        entry->display_name = weapon->item_name;
        entry->category = _weapon_category(weapon);
        entry->equipped = character->equipped_weapon_id == weapon->index;
        entry->action_hint = entry->equipped ? ACTION_HINT_UNEQUIP : ACTION_HINT_EQUIP;
        entries.append(entry);
    }
    return entries;
}

String InventoryService::_weapon_category(Ref<WeaponData> weapon) {
    switch (weapon->grip) {
        case WeaponData::Grip::TWO_HANDED: {
            return CATEGORY_TWO_HANDED;
        }
        case WeaponData::Grip::RANGED: {
            return CATEGORY_RANGED;
        }
        default: {
            return CATEGORY_ONE_HANDED;
        }
    }
}

TypedArray<Ref<InventoryEntryViewData>> InventoryService::_build_armor_entries(Ref<CharacterData> character) {
    TypedArray<Ref<InventoryEntryViewData>> entries;
    for (Ref<ArmorData> armor : EquipmentCatalog::get_all_armor()) {
        if (armor->index != EquipmentCatalog::DEFAULT_ARMOR_INDEX && !character->owned_armor_ids.has(armor->index)) {
            continue;
        }
        Ref<InventoryEntryViewData> entry = make<InventoryEntryViewData>();
        entry->item_id = armor->index;
        entry->source_index = armor->index;
        entry->display_name = armor->item_name;
        entry->category = CATEGORY_ARMOR;
        entry->equipped = character->equipped_armor_id == armor->index;
        entry->action_hint = entry->equipped ? ACTION_HINT_UNEQUIP : ACTION_HINT_EQUIP;
        entries.append(entry);
    }
    return entries;
}

TypedArray<Ref<InventoryEntryViewData>> InventoryService::_build_shield_entries(Ref<CharacterData> character) {
    TypedArray<Ref<InventoryEntryViewData>> entries;
    for (Ref<ShieldData> shield : EquipmentCatalog::get_all_shields()) {
        if (!character->owned_shield_ids.has(shield->index)) {
            continue;
        }
        Ref<InventoryEntryViewData> entry = make<InventoryEntryViewData>();
        entry->item_id = shield->index;
        entry->source_index = shield->index;
        entry->display_name = shield->item_name;
        entry->category = CATEGORY_SHIELDS;
        entry->equipped = character->equipped_shield_id == shield->index;
        entry->action_hint = entry->equipped ? ACTION_HINT_UNEQUIP : ACTION_HINT_EQUIP;
        entries.append(entry);
    }
    return entries;
}

// Original kennt kein Trageraum-/Gewichtslimit fuer den in diesem Auftrag
// modellierten Umfang (Waffen/Ruestung/Schild sind feste Typ-Slots, siehe
// Analyse Abschnitt 5) -- diese Methode existiert nur, damit Aufrufer nicht
// selbst annehmen muessen, dass es keine Grenze gibt.
bool InventoryService::check_capacity(Ref<CharacterData> _character) {
    return true;
}

// Bildet eine Anzeigekategorie (siehe build_entries()) auf den
// EquipmentService-Slot ab -- InventoryMenu nutzt dies, um aus der
// gewaehlten Zeile die richtige EquipmentService-Methode anzusteuern.
String InventoryService::slot_for_category(String category) {
    if (category == CATEGORY_ONE_HANDED || category == CATEGORY_TWO_HANDED || category == CATEGORY_RANGED) {
        return EquipmentService::SLOT_WEAPON;
    } else if (category == CATEGORY_ARMOR) {
        return EquipmentService::SLOT_ARMOR;
    } else if (category == CATEGORY_SHIELDS) {
        return EquipmentService::SLOT_SHIELD;
    }
    return ""_s;
}

bool InventoryService::owns_weapon(Ref<CharacterData> character, Int weapon_id) {
    return weapon_id == EquipmentCatalog::UNARMED_WEAPON_INDEX || character->owned_weapon_ids.has(weapon_id);
}

bool InventoryService::owns_armor(Ref<CharacterData> character, Int armor_id) {
    return armor_id == EquipmentCatalog::DEFAULT_ARMOR_INDEX || character->owned_armor_ids.has(armor_id);
}

bool InventoryService::owns_shield(Ref<CharacterData> character, Int shield_id) {
    return character->owned_shield_ids.has(shield_id);
}

// Debughook-Grundlage (Auftrag 2.9): fuegt eine Waffen-/Ruestungs-/
// Schild-ID zum Besitz hinzu, sofern im jeweiligen EquipmentCatalog
// vorhanden und noch nicht besessen (keine doppelte Besitzhaltung, siehe
// Architekturregeln). `catalog` ist einer von EquipmentService.SLOT_WEAPON/
// SLOT_ARMOR/SLOT_SHIELD.
bool InventoryService::grant_item(Ref<CharacterData> character, String catalog, Int item_id) {
    if (catalog == EquipmentService::SLOT_WEAPON) {
        if (EquipmentCatalog::get_weapon(item_id) == nullptr) {
            return false;
        }
        if (character->owned_weapon_ids.has(item_id)) {
            return false;
        }
        character->owned_weapon_ids.append(item_id);
        return true;
    } else if (catalog == EquipmentService::SLOT_ARMOR) {
        if (EquipmentCatalog::get_armor(item_id) == nullptr) {
            return false;
        }
        if (character->owned_armor_ids.has(item_id)) {
            return false;
        }
        character->owned_armor_ids.append(item_id);
        return true;
    } else if (catalog == EquipmentService::SLOT_SHIELD) {
        if (EquipmentCatalog::get_shield(item_id) == nullptr) {
            return false;
        }
        if (character->owned_shield_ids.has(item_id)) {
            return false;
        }
        character->owned_shield_ids.append(item_id);
        return true;
    }
    return false;
}

// Gegenstueck zu grant_item() -- entfernt eine Waffen-/Ruestungs-/Schild-ID
// aus dem Besitz (Auftrag Merchant-Stufe 2, MerchantTransactionService.sell()).
// Original prueft beim Verkauf nur Besitz, nicht Ausruestungsstatus (siehe
// docs/merchant_system_analysis.md Abschnitt 3/7) -- diese Implementierung
// setzt trotzdem konsistent auf die permanente Grundausstattung zurueck,
// falls das verkaufte Item gerade ausgeruestet war (analog zur bereits
// etablierten "Ablegen"-Konvention, siehe equipment_service.gd), statt den
// Charakter mit einem nicht mehr besessenen ausgeruesteten Item
// zurueckzulassen.
//
// **Praezisierung 2026-08-21**: das Original raeumt genauso auf -- nur
// spaeter. Jeder Treiberstart gleicht Ausruestung und Besitz ab:
//
//     twna   471 …J=PEEK(49246):IFJTHENIFPEEK(49247+J)=0THENPOKE49246,0
//     twna   472 …J=PEEK(49247):IFJTHENIFPEEK(49266+J)=0THENPOKE49247,0
//     twna   473 …J=PEEK(49167):IFJTHENIFPEEK(49272+J)=0THENPOKE49167,0
//     twnm 11001/11003/11005  dieselben drei Zeilen
//
// Der Unterschied ist also kein "ob", sondern ein "wann": im Original
// behaelt man die verkaufte Waffe bis zum naechsten Ortswechsel in der
// Hand, im Port legt man sie sofort ab. Weil der Port den inkonsistenten
// Zustand gar nicht erst herstellt, braucht er den Abgleich beim
// Ortswechsel nicht -- die drei Originalzeilen haben deshalb bewusst
// keine Entsprechung.
bool InventoryService::revoke_item(Ref<CharacterData> character, String catalog, Int item_id) {
    if (catalog == EquipmentService::SLOT_WEAPON) {
        if (!character->owned_weapon_ids.has(item_id)) {
            return false;
        }
        character->owned_weapon_ids.erase(item_id);
        if (character->equipped_weapon_id == item_id) {
            character->equipped_weapon_id = EquipmentCatalog::UNARMED_WEAPON_INDEX;
        }
        return true;
    } else if (catalog == EquipmentService::SLOT_ARMOR) {
        if (!character->owned_armor_ids.has(item_id)) {
            return false;
        }
        character->owned_armor_ids.erase(item_id);
        if (character->equipped_armor_id == item_id) {
            character->equipped_armor_id = EquipmentCatalog::DEFAULT_ARMOR_INDEX;
        }
        return true;
    } else if (catalog == EquipmentService::SLOT_SHIELD) {
        if (!character->owned_shield_ids.has(item_id)) {
            return false;
        }
        character->owned_shield_ids.erase(item_id);
        if (character->equipped_shield_id == item_id) {
            character->equipped_shield_id = EquipmentCatalog::NO_SHIELD_INDEX;
        }
        return true;
    }
    return false;
}

// Debughook-Grundlage (Auftrag 2.9): leert Besitz UND Ausruestung
// vollstaendig (kein Item darf nach dem Leeren noch als ausgeruestet
// gelten, siehe Architekturregel "keine doppelte Ausruestungshaltung").
void InventoryService::clear_all(Ref<CharacterData> character) {
    character->owned_weapon_ids.clear();
    character->owned_armor_ids.clear();
    character->owned_shield_ids.clear();
    character->equipped_weapon_id = EquipmentCatalog::UNARMED_WEAPON_INDEX;
    character->equipped_armor_id = EquipmentCatalog::DEFAULT_ARMOR_INDEX;
    character->equipped_shield_id = EquipmentCatalog::NO_SHIELD_INDEX;
}

static const ClassBinder<InventoryService> binder_InventoryService(
    "InventoryService", "res://scripts/items/inventory_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
