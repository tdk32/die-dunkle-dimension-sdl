#include "game/cities/city_npc_movement_type.h"

namespace ddd {

Int CityNPCMovementType::type_from_string(String value) {
    if (value == STATIC_NAME) {
        return STATIC;
    } else if (value == RANDOM_WALK_CARDINAL_ONCE_NAME) {
        return RANDOM_WALK_CARDINAL_ONCE;
    }
    return UNKNOWN;
}

String CityNPCMovementType::type_to_string(Int value) {
    switch (value) {
        case STATIC: {
            return STATIC_NAME;
        }
        case RANDOM_WALK_CARDINAL_ONCE: {
            return RANDOM_WALK_CARDINAL_ONCE_NAME;
        }
    }
    return UNKNOWN_NAME;
}

bool CityNPCMovementType::is_valid(Int value) {
    return value == STATIC || value == RANDOM_WALK_CARDINAL_ONCE;
}

static const ClassBinder<CityNPCMovementType> binder_CityNPCMovementType(
    "CityNPCMovementType", "res://scripts/cities/city_npc_movement_type.gd",
    [](ClassInfo& c) { c.constant("UNKNOWN", [] { return Variant(CityNPCMovementType::UNKNOWN); }); });

}  // namespace ddd
