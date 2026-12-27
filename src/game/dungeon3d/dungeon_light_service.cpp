#include "game/dungeon3d/dungeon_light_service.h"

#include "game/dungeon3d/dungeon_runtime_state.h"

namespace ddd {

void DungeonLightService::ignite_torch(Ref<DungeonRuntimeState> state) {
    if (state == nullptr) {
        return;
    }
    state->light_source = DungeonRuntimeState::LightSource::TORCH;
    state->light_remaining = DungeonRuntimeState::TORCH_STEPS;
}

void DungeonLightService::ignite_lamp(Ref<DungeonRuntimeState> state) {
    if (state == nullptr) {
        return;
    }
    state->light_source = DungeonRuntimeState::LightSource::LAMP;
    state->light_remaining = -1;
}

// MAG. LICHT (Zauber-ID 1), Original twnm/twnp Z. 4126: `F=100`. Setzt
// denselben Zaehler wie die Fackel -- auch dann, wenn gerade eine Lampe
// brennt (dann verkuerzt der Zauber das Licht, siehe Klassenkommentar).
void DungeonLightService::apply_magic_light(Ref<DungeonRuntimeState> state) {
    if (state == nullptr) {
        return;
    }
    state->light_source = DungeonRuntimeState::LightSource::TORCH;
    state->light_remaining = DungeonRuntimeState::MAGIC_LIGHT_STEPS;
}

// true, wenn `F` brennt -- egal ob durch Fackel, Lampe oder MAG. LICHT
// (Original Z. 300-301: `IFFGOTO308`).
bool DungeonLightService::is_lit(Ref<DungeonRuntimeState> state) {
    return state != nullptr && state->has_light();
}

// Wird nach jeder erfolgreich ausgefuehrten Vorwaertsbewegung aufgerufen
// (Original Zeile 220-222). Liefert eine Meldung, wenn das Fackellicht
// durch GENAU diesen Schritt erloschen ist, sonst "".
String DungeonLightService::consume_step(Ref<DungeonRuntimeState> state) {
    if (state == nullptr) {
        return ""_s;
    }
    if (state->consume_light_step()) {
        return MSG_LIGHT_CONSUMED;
    }
    return ""_s;
}

static const ClassBinder<DungeonLightService> binder_DungeonLightService(
    "DungeonLightService", "res://scripts/dungeon3d/dungeon_light_service.gd", [](ClassInfo& c) {
        c.constant("MSG_LIGHT_CONSUMED", [] { return Variant(DungeonLightService::MSG_LIGHT_CONSUMED); });
        c.constant("MSG_DARK", [] { return Variant(DungeonLightService::MSG_DARK); });
    });

}  // namespace ddd
