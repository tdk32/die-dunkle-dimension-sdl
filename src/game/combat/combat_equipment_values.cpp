#include "game/combat/combat_equipment_values.h"

namespace ddd {

static const ClassBinder<CombatEquipmentValues> binder_CombatEquipmentValues(
    "CombatEquipmentValues", "res://scripts/combat/combat_equipment_values.gd", [](ClassInfo& c) {
        c.field("armor_value", &CombatEquipmentValues::armor_value);
        c.field("is_unarmed", &CombatEquipmentValues::is_unarmed);
    });

}  // namespace ddd
