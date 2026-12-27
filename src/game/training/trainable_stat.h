// Uebersetzt aus scripts/training/trainable_stat.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Nur belegte trainierbare Werte (siehe docs/training_system_analysis.md
// Abschnitte "Gesicherte Befund -- Steigerungsformel" und "-- Obergrenzen").
// Vitalitaets-/Astralmaximum sind hier bewusst NICHT enthalten -- dafuer
// existiert kein Trainerbeleg, nur der Koenig veraendert vitality_max
// (siehe docs/king_level_up_analysis.md).
class TrainableStat : public RefCounted {
    DDD_CLASS(TrainableStat, RefCounted)
public:
    struct Stat {
        static constexpr Int ATTACK = 0;
        static constexpr Int PARRY = 1;
        static constexpr Int STRENGTH = 2;
        static constexpr Int DEXTERITY = 3;
        static constexpr Int INTELLIGENCE = 4;
        static constexpr Int CHARISMA = 5;
    };

    static Int from_string(String value);
    static String to_string_value(Int stat);
};

}  // namespace ddd
