#include "game/items/equipment_result.h"

namespace ddd {

static const ClassBinder<EquipmentResult> binder_EquipmentResult(
    "EquipmentResult", "res://scripts/items/equipment_result.gd", [](ClassInfo& c) {
        c.field("success", &EquipmentResult::success);
        c.field("item_id", &EquipmentResult::item_id);
        c.field("slot", &EquipmentResult::slot);
        c.field("blocked_reason", &EquipmentResult::blocked_reason);
    });

}  // namespace ddd
