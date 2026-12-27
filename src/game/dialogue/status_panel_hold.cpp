#include "game/dialogue/status_panel_hold.h"

#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"

namespace ddd {

Ref<LocationDialogueStep> StatusPanelHold::show_values_step() {
    return LocationDialogueStep::make(LocationDialogueStep::Kind::EFFECT, SHOW_VALUES);
}

Ref<LocationDialogueStep> StatusPanelHold::show_gold_step() {
    return LocationDialogueStep::make(LocationDialogueStep::Kind::EFFECT, SHOW_GOLD);
}

// Vor der Ausgabe neuer Schritte: was sie spaeter zeigen, bleibt solange stehen.
void StatusPanelHold::begin(Ref<GameStateData> game_state, TypedArray<Ref<LocationDialogueStep>> steps) {
    if (game_state == nullptr) {
        return;
    }
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind != LocationDialogueStep::Kind::EFFECT) {
            continue;
        }
        if (step->text == SHOW_VALUES) {
            game_state->status_values_held = true;
        } else if (step->text == SHOW_GOLD) {
            game_state->status_gold_held = true;
        }
    }
}

// Fuehrt einen der beiden Schritte aus; `false`, wenn es ein anderer Effekt ist.
bool StatusPanelHold::release(Ref<GameStateData> game_state, String effect_id) {
    if (effect_id != SHOW_VALUES && effect_id != SHOW_GOLD) {
        return false;
    }
    if (game_state == nullptr) {
        return true;
    }
    if (effect_id == SHOW_VALUES) {
        game_state->status_values_held = false;
    } else {
        game_state->status_gold_held = false;
    }
    game_state->character_updated.emit(game_state->character);
    return true;
}

static const ClassBinder<StatusPanelHold> binder_StatusPanelHold(
    "StatusPanelHold", "res://scripts/dialogue/status_panel_hold.gd", [](ClassInfo& c) { c.method("release", &StatusPanelHold::release); });

}  // namespace ddd
