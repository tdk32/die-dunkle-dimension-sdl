// Uebersetzt aus scripts/magic/spell_learning_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnis eines Zauberkauf-/Lernversuchs (analog HealingResult/
// TrainingResult). Kauf und Lernen sind ein atomarer Schritt (siehe
// docs/magic_orders_and_spell_learning_analysis.md Abschnitt 6) -- bei
// Blockade (Klugheit/Gold/unbekannter Lehrer) bleibt CharacterData
// vollstaendig unveraendert (`known_after`/`gold_after` == `_before`).
class SpellLearningResult : public RefCounted {
    DDD_CLASS(SpellLearningResult, RefCounted)
public:
    bool success = false;
    String teacher_id;
    Int spell_id = -1;
    TypedArray<Int> known_before;
    TypedArray<Int> known_after;
    Int gold_before = 0;
    Int gold_after = 0;
    Int calculated_cost = 0;
    bool prerequisites_met = true;
    String blocked_reason;
    TypedArray<String> messages;
    TypedArray<String> errors;

    void add_error(String message);
};

}  // namespace ddd
