// Uebersetzt aus scripts/training/training_point_type.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Zentrale Definition der beiden Trainingspunktarten (siehe
// docs/training_system_analysis.md Abschnitt "Gesicherter Befund --
// Trainingspunktarten"). Kampf- und allgemeine Trainingspunkte werden im
// Original technisch nie vermischt (getrennte Speicherzellen 49344/49287)
// -- Controller und Dialogcode duerfen deshalb nur diese Enum-Werte
// vergleichen, keine Stringliterale.
class TrainingPointType : public RefCounted {
    DDD_CLASS(TrainingPointType, RefCounted)
public:
    struct Type {
        static constexpr Int COMBAT = 0;
        static constexpr Int GENERAL = 1;
    };

    static Int from_string(String value);
    static String to_string_value(Int point_type);
};

}  // namespace ddd
