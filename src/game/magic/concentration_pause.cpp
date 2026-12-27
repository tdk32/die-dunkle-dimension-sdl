#include "game/magic/concentration_pause.h"

#include "game/ui/ingame_screen.h"

namespace ddd {

// Wie lange nach diesen Zeilen gewartet wird, 0 ohne Konzentrationsmeldung.
double ConcentrationPause::seconds_in(TypedArray<String> messages, Ref<IngameScreen> screen) {
    if (screen == nullptr || !messages.has(IngameScreen::SPELL_CONCENTRATION_LAST_LINE)) {
        return 0.0;
    }
    return maxf(0.0, screen->spell_concentration_seconds);
}

// `seconds` <= 0 laeuft ohne `await` durch. Rueckgabe `false`: der Ort wurde
// waehrenddessen verlassen.
Task<bool> ConcentrationPause::wait(Ref<Node> owner, double seconds) {
    if (seconds <= 0.0 || !owner->is_inside_tree()) {
        co_return true;
    }
    co_await owner->get_tree()->create_timer(seconds)->timeout;
    co_return is_instance_valid(owner) && owner->is_inside_tree();
}

static const ClassBinder<ConcentrationPause> binder_ConcentrationPause(
    "ConcentrationPause", "res://scripts/magic/concentration_pause.gd", [](ClassInfo& c) { c.method("wait", &ConcentrationPause::wait); });

}  // namespace ddd
