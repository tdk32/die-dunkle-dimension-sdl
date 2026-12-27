// Uebersetzt aus scripts/healing/healing_request.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Anfrage fuer eine einzelne Heilbehandlung (analog TrainingRequest). Wird
// von HealingConversation erzeugt und an HealingService.apply_treatment()
// uebergeben. Keine Astralfelder -- siehe
// docs/healing_system_analysis.md Abschnitt 7.4 (gesicherter
// Negativbefund, keine Astralbehandlung belegt).
class HealingRequest : public RefCounted {
    DDD_CLASS(HealingRequest, RefCounted)
public:
    String healer_id;
    String city_id;
    String npc_id;
    String rule_id;
    Int treatment_type = -1;
    Int gold = 0;
    bool confirmed = false;
    String interaction_id;
};

}  // namespace ddd
