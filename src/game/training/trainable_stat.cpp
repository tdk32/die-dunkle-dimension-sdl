#include "game/training/trainable_stat.h"

namespace ddd {

Int TrainableStat::from_string(String value) {
    if (value == "attack"_s) {
        return Stat::ATTACK;
    } else if (value == "parry"_s) {
        return Stat::PARRY;
    } else if (value == "strength"_s) {
        return Stat::STRENGTH;
    } else if (value == "dexterity"_s) {
        return Stat::DEXTERITY;
    } else if (value == "intelligence"_s) {
        return Stat::INTELLIGENCE;
    } else if (value == "charisma"_s) {
        return Stat::CHARISMA;
    }
    return -1;
}

String TrainableStat::to_string_value(Int stat) {
    switch (stat) {
        case Stat::ATTACK: {
            return "attack"_s;
        }
        case Stat::PARRY: {
            return "parry"_s;
        }
        case Stat::STRENGTH: {
            return "strength"_s;
        }
        case Stat::DEXTERITY: {
            return "dexterity"_s;
        }
        case Stat::INTELLIGENCE: {
            return "intelligence"_s;
        }
        case Stat::CHARISMA: {
            return "charisma"_s;
        }
    }
    return ""_s;
}

static const ClassBinder<TrainableStat> binder_TrainableStat("TrainableStat", "res://scripts/training/trainable_stat.gd", [](ClassInfo&) {

});

}  // namespace ddd
