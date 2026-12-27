#include "game/world/world_search_dot_cadence.h"

#include "game/core/original_timing.h"

namespace ddd {

const TypedArray<Int>& WorldSearchDotCadence::ANIMATION_CELL_SEQUENCE() {
    static const TypedArray<Int> value = array_of<Int>({240, 0, 0, 1, 14, 12, 48, 48, 192, 0, 0, 0, 0, 0, 1, 14});
    return value;
}

// Animationsphase (0..15) zu einem Zeitpunkt in Sekunden. Das Original hat
// keine definierte Startphase -- der IRQ laeuft, seit der Ort geladen wurde.
Int WorldSearchDotCadence::phase_at(double seconds) {
    Int step = Int(floorf(seconds / OriginalTiming::ANIMATION_STEP_SECONDS));
    return posmod(step, ANIMATION_CELL_SEQUENCE().size());
}

// Wartezeit je Punkt in ANIMATIONSSCHRITTEN, ausgehend von `start_phase`.
// Ergebnis hat DOT_COUNT Einträge.
TypedArray<Int> WorldSearchDotCadence::step_counts(Int start_phase) {
    TypedArray<Int> counts;
    Int phase = posmod(start_phase, ANIMATION_CELL_SEQUENCE().size());
    for (Int _dot = 0; _dot < DOT_COUNT; ++_dot) {
        // `WAIT2568,48` prueft sofort (Mindestabstand 0).
        Int first = _steps_until(phase, FIRST_WAIT_MASK, 0);
        phase = posmod(phase + first, ANIMATION_CELL_SEQUENCE().size());
        // `WAIT2568,12` danach: die beiden Masken sind in dieser Folge
        // disjunkt, der Zustand muss also mindestens einen Schritt weiter.
        Int second = _steps_until(phase, SECOND_WAIT_MASK, 1);
        phase = posmod(phase + second, ANIMATION_CELL_SEQUENCE().size());
        counts.append(first + second);
    }
    return counts;
}

// Dieselben Werte in Sekunden.
TypedArray<double> WorldSearchDotCadence::delays_seconds(Int start_phase) {
    TypedArray<double> delays;
    for (Int steps : step_counts(start_phase)) {
        delays.append(double(steps) * OriginalTiming::ANIMATION_STEP_SECONDS);
    }
    return delays;
}

// Gesamtdauer der fuenf Punkte in Sekunden.
double WorldSearchDotCadence::total_seconds(Int start_phase) {
    double total = 0.0;
    for (double delay : delays_seconds(start_phase)) {
        total += delay;
    }
    return total;
}

Int WorldSearchDotCadence::_steps_until(Int phase, Int mask, Int minimum_steps) {
    Int size = ANIMATION_CELL_SEQUENCE().size();
    for (Int step = minimum_steps; step < MAX_STEPS_PER_WAIT; ++step) {
        if ((ANIMATION_CELL_SEQUENCE()[posmod(phase + step, size)] & mask) != 0) {
            return step;
        }
    }
    push_error("WorldSearchDotCadence: Maske %d wird von der Zellfolge nie getroffen."_s % mask);
    return minimum_steps;
}

static const ClassBinder<WorldSearchDotCadence> binder_WorldSearchDotCadence(
    "WorldSearchDotCadence", "res://scripts/world/world_search_dot_cadence.gd",
    [](ClassInfo& c) { c.method("total_seconds", &WorldSearchDotCadence::total_seconds); });

}  // namespace ddd
