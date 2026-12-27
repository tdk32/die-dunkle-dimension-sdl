#include "game/healing/treatment_type.h"

namespace ddd {

Int TreatmentType::from_string(String value) {
    if (value == "vitality"_s) {
        return Type::VITALITY;
    } else if (value == "poison"_s) {
        return Type::POISON;
    }
    return -1;
}

String TreatmentType::to_string_value(Int value) {
    switch (value) {
        case Type::VITALITY: {
            return "vitality"_s;
        }
        case Type::POISON: {
            return "poison"_s;
        }
    }
    return ""_s;
}

static const ClassBinder<TreatmentType> binder_TreatmentType("TreatmentType", "res://scripts/healing/treatment_type.gd", [](ClassInfo&) {

});

}  // namespace ddd
