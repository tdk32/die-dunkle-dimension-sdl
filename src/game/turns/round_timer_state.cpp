#include "game/turns/round_timer_state.h"

namespace ddd {

String RoundTimerState::name_for(Int state) {
    switch (state) {
        case State::IDLE: {
            return "IDLE"_s;
        }
        case State::RUNNING: {
            return "RUNNING"_s;
        }
        case State::PAUSED: {
            return "PAUSED"_s;
        }
        case State::EXPIRED: {
            return "EXPIRED"_s;
        }
        case State::AUTO_WAIT_REQUESTED: {
            return "AUTO_WAIT_REQUESTED"_s;
        }
        case State::RESOLVING: {
            return "RESOLVING"_s;
        }
        case State::RESETTING: {
            return "RESETTING"_s;
        }
    }
    return "UNKNOWN"_s;
}

static const ClassBinder<RoundTimerState> binder_RoundTimerState(
    "RoundTimerState", "res://scripts/turns/round_timer_state.gd", [](ClassInfo&) {

    });

}  // namespace ddd
