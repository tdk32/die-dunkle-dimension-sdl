#include "game/world/world_turn_result.h"

namespace ddd {

// Die Meldungen dieses Zuges in Originalreihenfolge (Z. 4 -> Z. 8):
// Gift (Z. 259), Hunger (Z. 263), Sumpfgas (Z. 265) und die tatsaechliche
// Vergiftung (Z. 266).
//
// Die Lavazeilen aus Z. 285 stehen NICHT hier: Lava ist ein eigener
// Ergebnistyp (WorldLavaResult.messages()) und schliesst sich mit dem
// Sumpfgas aus, weil beide an derselben Kachel-ID haengen.
//
// Astralregeneration (Z. 268-270) und Nahrungsverbrauch (Z. 7/581) drucken
// im Original keinen Text -- sie schreiben nur die Statuszahlen um.
TypedArray<String> WorldTurnResult::messages() {
    TypedArray<String> lines;
    if (poison_damage_applied) {
        lines.append(POISON_DAMAGE_MESSAGE);
    }
    if (hunger_damage_applied) {
        lines.append(HUNGER_DAMAGE_MESSAGE);
    }
    // Z. 265 druckt "SUMPFGAS!" VOR der Geschicklichkeitsprobe, Z. 266
    // "VERGIFTET!" erst dahinter -- die zweite Zeile ist deshalb an
    // swamp_gas_poisoned gebunden, nicht an swamp_gas_triggered.
    if (swamp_gas_triggered) {
        lines.append(SWAMP_GAS_MESSAGE);
    }
    if (swamp_gas_poisoned) {
        lines.append(POISON_ACQUIRED_MESSAGE);
    }
    return lines;
}

String WorldTurnResult::death_cause_to_string(Int cause) {
    switch (cause) {
        case DeathCause::POISON: {
            return "GIFT"_s;
        }
        case DeathCause::STARVATION: {
            return "VERHUNGERT"_s;
        }
        case DeathCause::MONSTER: {
            return "MONSTER"_s;
        }
        case DeathCause::BURNED: {
            return "VERBRANNT"_s;
        }
    }
    return "KEINE"_s;
}

static const ClassBinder<WorldTurnResult> binder_WorldTurnResult(
    "WorldTurnResult", "res://scripts/world/world_turn_result.gd", [](ClassInfo& c) {
        c.field("is_dead", &WorldTurnResult::is_dead);
        c.field("sound_event_ids", &WorldTurnResult::sound_event_ids);
        c.method("messages", &WorldTurnResult::messages);
    });

}  // namespace ddd
