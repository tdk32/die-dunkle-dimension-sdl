// Uebersetzt aus scripts/healing/healing_quote.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reine Preisvorschau ohne Zustandsaenderung (siehe
// docs/healing_system_analysis.md Abschnitt 5, Bezahl-Subroutine
// GOSUB9000). Wird von HealingConversation genutzt, um vor der J/N-
// Bestaetigung den Preis anzuzeigen -- verursacht selbst keine
// Gold-/Vitalitaets-/Giftaenderung.
class HealingQuote : public RefCounted {
    DDD_CLASS(HealingQuote, RefCounted)
public:
    bool valid = false;
    Int treatment_type = -1;
    Int calculated_cost = 0;
    bool affordable = true;
    String blocked_reason;
};

}  // namespace ddd
