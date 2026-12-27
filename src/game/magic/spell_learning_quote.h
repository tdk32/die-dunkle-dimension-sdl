// Uebersetzt aus scripts/magic/spell_learning_quote.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reine Preis-/Voraussetzungsvorschau ohne Zustandsaenderung (analog
// HealingQuote), siehe docs/magic_orders_and_spell_learning_analysis.md
// Abschnitt 9 Schritt 5-6: der Lehrer nennt den Preis, BEVOR die J/N-
// Bestaetigung erfolgt. Verursacht selbst keine Gold-/Zauberaenderung.
class SpellLearningQuote : public RefCounted {
    DDD_CLASS(SpellLearningQuote, RefCounted)
public:
    bool valid = false;
    Int spell_id = -1;
    Int gold_cost = 0;
    Int intelligence_requirement = 0;
    bool intelligence_met = true;
    bool affordable = true;
    String blocked_reason;
};

}  // namespace ddd
