// Uebersetzt aus scripts/death/death_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnisstruktur von DeathService.check_and_apply() (siehe
// docs/death_architecture.md). Reine Datenklasse, keine Anzeigelogik.
class DeathResult : public RefCounted {
    DDD_CLASS(DeathResult, RefCounted)
public:
    bool triggered = false;
    bool already_dead = false;
    Int cause = 0;
    String source_id;
    String source_context;
    Int turns_played = -1;
    Int vitality_before = 0;
    Int vitality_after = 0;
    // Leer bei Erfolg. Sonst einer von: "missing_state", "already_dead",
    // "not_lethal", "unknown_cause".
    String blocked_reason;

    DeathResult();
    bool is_blocked();
};

}  // namespace ddd
