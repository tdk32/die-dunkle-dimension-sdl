#include "game/combat/combat_equipment_calculator.h"

#include "game/character/character_data.h"
#include "game/combat/combat_equipment_values.h"
#include "game/items/armor_data.h"
#include "game/items/equipment_catalog.h"
#include "game/items/shield_data.h"
#include "game/items/weapon_data.h"

namespace ddd {

Ref<CombatEquipmentValues> CombatEquipmentCalculator::calculate(Ref<CharacterData> character) {
    Ref<CombatEquipmentValues> values = make<CombatEquipmentValues>();
    values->critical_rule = CRITICAL_RULE_DESCRIPTION;
    if (character == nullptr) {
        values->equipment_errors.append("character_missing"_s);
        return values;
    }
    values->effective_attack = character->attack;
    values->effective_parry = character->defense;
    Ref<WeaponData> weapon = EquipmentCatalog::get_weapon(character->equipped_weapon_id);
    if (weapon == nullptr) {
        values->equipment_errors.append("unknown_weapon_id"_s);
        weapon = EquipmentCatalog::get_weapon(EquipmentCatalog::UNARMED_WEAPON_INDEX);
    }
    if (weapon != nullptr) {
        values->is_unarmed = weapon->is_unarmed;
        // Analyse Abschnitt 3.3: untere Schadensgrenze INT(Basis/3+0.8),
        // obere Grenze ist der Basiswert selbst.
        Int lower = Int(double(weapon->damage_base) / 3.0 + 0.8);
        values->weapon_min_damage = lower + 1;
        values->weapon_max_damage = weapon->damage_base;
        if (weapon->is_ranged) {
            values->equipment_errors.append("ranged_weapon_not_supported_in_melee"_s);
        }
    }
    Ref<ArmorData> armor = EquipmentCatalog::get_armor(character->equipped_armor_id);
    if (armor == nullptr) {
        values->equipment_errors.append("unknown_armor_id"_s);
        armor = EquipmentCatalog::get_armor(EquipmentCatalog::DEFAULT_ARMOR_INDEX);
    }
    values->armor_value = armor != nullptr ? armor->armor_value : 0;
    Ref<ShieldData> shield;
    if (character->equipped_shield_id >= 0) {
        shield = EquipmentCatalog::get_shield(character->equipped_shield_id);
        if (shield == nullptr) {
            values->equipment_errors.append("unknown_shield_id"_s);
        } else if (weapon != nullptr && !weapon->shield_compatible) {
            // Ungueltige Kombination (z.B. Zweihandwaffe + Schild manuell
            // gesetzt) -- Schildwirkung faellt weg, kein falscher Wert.
            values->equipment_errors.append("incompatible_shield_for_weapon"_s);
            shield = nullptr;
        }
    }
    values->shield_value = shield != nullptr ? shield->block_value : 0;
    values->melee_range = 1;
    return values;
}

static const ClassBinder<CombatEquipmentCalculator> binder_CombatEquipmentCalculator(
    "CombatEquipmentCalculator", "res://scripts/combat/combat_equipment_calculator.gd", [](ClassInfo&) {

    });

}  // namespace ddd
