#include "game/turns/round_timer_result.h"

#include "game/turns/round_timer_state.h"

namespace ddd {

RoundTimerResult::RoundTimerResult() {
    state = RoundTimerState::State::IDLE;
}

static const ClassBinder<RoundTimerResult> binder_RoundTimerResult(
    "RoundTimerResult", "res://scripts/turns/round_timer_result.gd", [](ClassInfo& c) {
        c.field("state", &RoundTimerResult::state);
        c.field("elapsed_seconds", &RoundTimerResult::elapsed_seconds);
    });

}  // namespace ddd
