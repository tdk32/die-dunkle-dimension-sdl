#include "game/combat/ranged_attack_data.h"

namespace ddd {

static const ClassBinder<RangedAttackData> binder_RangedAttackData(
    "RangedAttackData", "res://scripts/combat/ranged_attack_data.gd", [](ClassInfo& c) {
        c.field("weapon_id", &RangedAttackData::weapon_id);
        c.field("ammunition_type", &RangedAttackData::ammunition_type);
        c.field("direction", &RangedAttackData::direction);
    });

}  // namespace ddd
