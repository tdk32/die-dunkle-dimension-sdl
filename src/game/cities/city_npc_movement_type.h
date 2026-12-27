// Uebersetzt aus scripts/cities/city_npc_movement_type.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CityNPCMovementType : public RefCounted {
    DDD_CLASS(CityNPCMovementType, RefCounted)
public:
    static constexpr Int UNKNOWN = -1;
    static constexpr Int STATIC = 0;
    static constexpr Int RANDOM_WALK_CARDINAL_ONCE = 1;
    inline static const String STATIC_NAME = "static"_s;
    inline static const String RANDOM_WALK_CARDINAL_ONCE_NAME = "random_walk_cardinal_once"_s;
    inline static const String UNKNOWN_NAME = "unknown"_s;

    static Int type_from_string(String value);
    static String type_to_string(Int value);
    static bool is_valid(Int value);
};

}  // namespace ddd
