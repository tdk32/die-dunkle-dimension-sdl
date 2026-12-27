// Uebersetzt aus scripts/turns/round_timer_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Rueckgabe eines RoundTimerService.advance()-Aufrufs. Reine Datenklasse,
// keine Logik -- der Aufrufer (z.B. WorldMapView._process()) entscheidet,
// was mit auto_wait_requested passiert (siehe
// docs/original_round_timer_and_auto_wait_analysis.md).
class RoundTimerResult : public RefCounted {
    DDD_CLASS(RoundTimerResult, RefCounted)
public:
    bool auto_wait_requested = false;
    Int state = 0;
    double remaining_seconds = 0.0;
    double elapsed_seconds = 0.0;

    RoundTimerResult();
};

}  // namespace ddd
