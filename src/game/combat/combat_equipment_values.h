// Uebersetzt aus scripts/combat/combat_equipment_values.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reines Ergebnisobjekt von CombatEquipmentCalculator.calculate(). Enthaelt
// nur Werte, keine Logik.
class CombatEquipmentValues : public RefCounted {
    DDD_CLASS(CombatEquipmentValues, RefCounted)
public:
    Int effective_attack = 0;
    Int effective_parry = 0;
    Int weapon_min_damage = 0;
    Int weapon_max_damage = 0;
    Int armor_value = 0;
    Int shield_value = 0;
    Int melee_range = 1;
    bool is_unarmed = true;
    String critical_rule;
    TypedArray<String> equipment_errors;
};

}  // namespace ddd
