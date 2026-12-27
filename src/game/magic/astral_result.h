// Uebersetzt aus scripts/magic/astral_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnis einer Astralkostenpruefung/-abbuchung (AstralService, siehe
// docs/combat_magic_analysis.md Abschnitt 3). Reine Datenklasse.
class AstralResult : public RefCounted {
    DDD_CLASS(AstralResult, RefCounted)
public:
    bool valid = false;
    Int cost = 0;
    Int astral_before = 0;
    Int astral_after = 0;
    bool insufficient_astral = false;
    // true, sobald die Kosten tatsaechlich abgebucht wurden (Analyse Abschnitt
    // 3.1: geschieht VOR dem Gelingenswurf -- `consumed` ist unabhaengig vom
    // spaeteren Zaubererfolg).
    bool consumed = false;
    bool action_consumed = false;
    TypedArray<String> messages;
    TypedArray<String> errors;
};

}  // namespace ddd
