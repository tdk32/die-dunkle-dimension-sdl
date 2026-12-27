#include "game/training/training_point_type.h"

namespace ddd {

Int TrainingPointType::from_string(String value) {
    if (value == "combat"_s) {
        return Type::COMBAT;
    } else if (value == "general"_s) {
        return Type::GENERAL;
    }
    return -1;
}

String TrainingPointType::to_string_value(Int point_type) {
    switch (point_type) {
        case Type::COMBAT: {
            return "combat"_s;
        }
        case Type::GENERAL: {
            return "general"_s;
        }
    }
    return ""_s;
}

static const ClassBinder<TrainingPointType> binder_TrainingPointType(
    "TrainingPointType", "res://scripts/training/training_point_type.gd", [](ClassInfo&) {

    });

}  // namespace ddd
