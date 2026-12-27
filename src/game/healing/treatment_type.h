// Uebersetzt aus scripts/healing/treatment_type.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Belegte Heilerbehandlungen (siehe docs/healing_system_analysis.md
// Abschnitt 2 und 6). Nur "vitality" (Keyword REGE, Vitalitaet auf
// Maximum) und "poison" (Keyword ENTG, Giftwert auf 0) sind belegt --
// keine Astralbehandlung, keine Wiederbelebung (Abschnitt 7.4, gesicherter
// Negativbefund).
class TreatmentType : public RefCounted {
    DDD_CLASS(TreatmentType, RefCounted)
public:
    struct Type {
        static constexpr Int VITALITY = 0;
        static constexpr Int POISON = 1;
    };

    static Int from_string(String value);
    static String to_string_value(Int value);
};

}  // namespace ddd
