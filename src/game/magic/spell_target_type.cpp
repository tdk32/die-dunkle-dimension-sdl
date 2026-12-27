#include "game/magic/spell_target_type.h"

namespace ddd {

Int SpellTargetType::from_string(String value) {
    if (value == "self"_s) {
        return Type::SELF;
    } else if (value == "direction_first_enemy"_s) {
        return Type::DIRECTION_FIRST_ENEMY;
    } else if (value == "direction_all_in_line"_s) {
        return Type::DIRECTION_ALL_IN_LINE;
    } else if (value == "all_matching_enemies"_s) {
        return Type::ALL_MATCHING_ENEMIES;
    } else if (value == "all_enemies_and_self"_s) {
        return Type::ALL_ENEMIES_AND_SELF;
    } else if (value == "player_implicit"_s) {
        return Type::PLAYER_IMPLICIT;
    }
    return Type::SELF;
}

bool SpellTargetType::requires_direction(Int target_type) {
    return target_type == Type::DIRECTION_FIRST_ENEMY || target_type == Type::DIRECTION_ALL_IN_LINE;
}

static const ClassBinder<SpellTargetType> binder_SpellTargetType(
    "SpellTargetType", "res://scripts/magic/spell_target_type.gd", [](ClassInfo&) {

    });

}  // namespace ddd
