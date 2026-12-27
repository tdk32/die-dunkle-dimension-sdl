#include "game/fire_castle/lava_hazard_result.h"

namespace ddd {

static const ClassBinder<LavaHazardResult> binder_LavaHazardResult(
    "LavaHazardResult", "res://scripts/fire_castle/lava_hazard_result.gd", [](ClassInfo& c) {
        c.field("damage", &LavaHazardResult::damage);
        c.field("vitality_before", &LavaHazardResult::vitality_before);
        c.field("vitality_after", &LavaHazardResult::vitality_after);
        c.field("rescued", &LavaHazardResult::rescued);
        c.field("lines", &LavaHazardResult::lines);
    });

}  // namespace ddd
