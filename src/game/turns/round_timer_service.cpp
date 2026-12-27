#include "game/turns/round_timer_service.h"

#include "game/turns/round_timer_result.h"
#include "game/turns/round_timer_state.h"

namespace ddd {

RoundTimerService::RoundTimerService() {
    state = RoundTimerState::State::IDLE;
}

void RoundTimerService::_init(double p_duration_seconds) {
    duration_seconds = p_duration_seconds;
}

// Erststart (z.B. beim Betreten der Weltkarte). Ohne Wirkung, wenn der
// Timer bereits laeuft/pausiert ist -- fuer einen echten Neustart reset()
// verwenden.
void RoundTimerService::start() {
    if (state != RoundTimerState::State::IDLE) {
        return;
    }
    elapsed_seconds = 0.0;
    state = is_paused() ? RoundTimerState::State::PAUSED : RoundTimerState::State::RUNNING;
}

// Setzt die verstrichene Zeit zurueck (Original: Z=0 bei jedem
// Hauptschleifendurchlauf, Z. 9) -- vom Aufrufer nach JEDER abgeschlossenen
// Aktion aufzurufen (Bewegung, Warten, Blockade, Rueckkehr aus einem
// Dialog/Menue), nicht nur nach Auto-Wait.
void RoundTimerService::reset(String reason) {
    last_reset_reason = reason;
    elapsed_seconds = 0.0;
    state = is_paused() ? RoundTimerState::State::PAUSED : RoundTimerState::State::RUNNING;
}

void RoundTimerService::pause(String reason) {
    pause_reasons.set(reason, true);
    if (state == RoundTimerState::State::RUNNING) {
        state = RoundTimerState::State::PAUSED;
    }
}

void RoundTimerService::resume(String reason) {
    pause_reasons.erase(reason);
    if (is_paused()) {
        return;
    }
    if (state == RoundTimerState::State::PAUSED) {
        state = RoundTimerState::State::RUNNING;
    }
}

bool RoundTimerService::is_paused() {
    return !pause_reasons.is_empty();
}

// Fortschritt um `delta` Sekunden. Zaehlt nur in RUNNING; alle anderen
// Zustaende (IDLE/PAUSED/EXPIRED/AUTO_WAIT_REQUESTED/RESOLVING) lassen die
// verstrichene Zeit unveraendert -- verhindert insbesondere, dass waehrend
// der Aufloesung eines bereits gemeldeten Auto-Wait ein zweiter ausgeloest
// wird (Doppelschutz).
Ref<RoundTimerResult> RoundTimerService::advance(double delta) {
    Ref<RoundTimerResult> result = make<RoundTimerResult>();
    if (state == RoundTimerState::State::RUNNING) {
        elapsed_seconds += delta;
        if (elapsed_seconds >= duration_seconds) {
            elapsed_seconds = duration_seconds;
            state = RoundTimerState::State::AUTO_WAIT_REQUESTED;
            result->auto_wait_requested = true;
        }
    }
    result->state = state;
    result->elapsed_seconds = elapsed_seconds;
    result->remaining_seconds = maxf(duration_seconds - elapsed_seconds, 0.0);
    return result;
}

// Vom Aufrufer aufzurufen, sobald er auf ein `auto_wait_requested=true`
// reagiert und die Auto-Wait-Aktion tatsaechlich auszufuehren beginnt.
// Verhindert einen zweiten advance()-Treffer, waehrend die Aktion selbst
// noch laeuft (z.B. ueber mehrere Frames einer Meldungsausgabe).
void RoundTimerService::acknowledge_auto_wait() {
    if (state != RoundTimerState::State::AUTO_WAIT_REQUESTED) {
        return;
    }
    state = RoundTimerState::State::RESOLVING;
}

double RoundTimerService::get_remaining_seconds() {
    return maxf(duration_seconds - elapsed_seconds, 0.0);
}

bool RoundTimerService::is_auto_wait_pending() {
    return state == RoundTimerState::State::AUTO_WAIT_REQUESTED;
}

static const ClassBinder<RoundTimerService> binder_RoundTimerService(
    "RoundTimerService", "res://scripts/turns/round_timer_service.gd", [](ClassInfo& c) {
        c.field("duration_seconds", &RoundTimerService::duration_seconds);
        c.field("elapsed_seconds", &RoundTimerService::elapsed_seconds);
        c.field("state", &RoundTimerService::state);
        c.method("start", &RoundTimerService::start);
        c.method("reset", &RoundTimerService::reset, [] { return array({""_s}); });
        c.method("is_paused", &RoundTimerService::is_paused);
    });

}  // namespace ddd
