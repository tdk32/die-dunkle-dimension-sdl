// Uebersetzt aus scripts/healing/healing_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnis eines Behandlungsversuchs (analog TrainingResult). Enthaelt
// bewusst KEINE "already_healthy"/"not_poisoned"-Felder: Das Original
// prueft vor der Bezahlung nicht, ob die Behandlung ueberhaupt noetig ist
// (docs/healing_system_analysis.md Abschnitt 7.1, gesicherter
// Negativbefund) -- der Spieler kann fuer eine wirkungslose Behandlung
// bezahlen. Einzige Blockadegruende sind ein ungueltiger Heiler/Regel-
// Bezug oder zu wenig Gold.
class HealingResult : public RefCounted {
    DDD_CLASS(HealingResult, RefCounted)
public:
    bool success = false;
    String healer_id;
    String rule_id;
    Int treatment_type = -1;
    Int vitality_before = 0;
    Int vitality_after = 0;
    Int poison_before = 0;
    Int poison_after = 0;
    Int gold_before = 0;
    Int gold_after = 0;
    Int cost = 0;
    String blocked_reason;
    TypedArray<String> messages;
    TypedArray<String> errors;

    void add_error(String message);
};

}  // namespace ddd
