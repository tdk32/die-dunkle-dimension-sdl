#include "game/ui/paced_wait.h"

namespace ddd {

Task<void> PacedWait::wait(Ref<SceneTree> tree, double seconds) {
    double remaining = seconds - _overrun;
    if (remaining <= 0.0) {
        _overrun = -remaining;
        co_return;
    }
    Int started = Time::get_ticks_usec();
    co_await tree->create_timer(remaining)->timeout;
    double elapsed = double(Time::get_ticks_usec() - started) / 1000000.0 * Engine::time_scale;
    // Ein echter Haenger (Fenster verschoben, Laden) wird nicht aufgeholt.
    _overrun = clampf(elapsed - remaining, 0.0, MAX_OVERRUN);
}

// Nach einer Taste beginnt eine neue Zeitrechnung.
void PacedWait::reset() {
    _overrun = 0.0;
}

static const ClassBinder<PacedWait> binder_PacedWait("PacedWait", "res://scripts/ui/paced_wait.gd", [](ClassInfo& c) {
    c.method("wait", &PacedWait::wait);
    c.method("reset", &PacedWait::reset);
});

}  // namespace ddd
