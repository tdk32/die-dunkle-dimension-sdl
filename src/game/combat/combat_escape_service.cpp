#include "game/combat/combat_escape_service.h"

#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_escape_result.h"
#include "game/combat/combat_movement_rules.h"
#include "game/combat/combat_state.h"

namespace ddd {

// Liefert true genau dann, wenn die gegebene Bewegung eine gueltige
// Spielerflucht ist: Blockadegrund "out_of_bounds" UND der handelnde Akteur
// ist der Spieler. Kein RNG-Aufruf (Analyse Abschnitt 3.1: 100% garantierter
// Erfolg, kein Fluchtversuch kann "ungueltig" sein -- entweder normale
// Bewegung oder garantierte Flucht).
bool CombatEscapeService::is_escape_move(Ref<CombatState> combat_state, Ref<CombatActorState> actor, Vector2i direction) {
    if (combat_state == nullptr || actor == nullptr) {
        return false;
    }
    if (actor != combat_state->player_actor) {
        return false;
    }
    return CombatMovementRules::get_block_reason(combat_state, actor, direction) == "out_of_bounds"_s;
}

// Berechnet die Fluchtstrafe (Analyse Abschnitt 4.1): Summe der
// experience_reward-Werte aller aktuell lebenden combat_state.enemy_actors,
// unabhaengig von deren Tier-/Monsterkategorie (anders als die reguläre
// Toetungs-"ABZUG!"-Logik, siehe CombatState._kill_enemy()). Veraendert
// selbst weder CombatState noch CharacterData.
Ref<CombatEscapeResult> CombatEscapeService::resolve_escape(Ref<CombatState> combat_state) {
    Ref<CombatEscapeResult> result = make<CombatEscapeResult>();
    result->triggered = true;
    Int penalty = 0;
    for (Ref<CombatActorState> enemy : combat_state->enemy_actors) {
        penalty += to_int(enemy->metadata.get("experience_reward"_s, 0));
        result->penalized_enemy_ids.append(enemy->actor_instance_id);
    }
    result->experience_penalty = penalty;
    result->messages = array_of<String>({"-- DU FLIEHST --"_s});
    result->messages.append_array(array({"FÜR DEINE"_s, "FEIGHEIT WERDEN"_s, "DIR %d PUNKTE"_s % penalty, "ABGEZOGEN!"_s}));
    return result;
}

static const ClassBinder<CombatEscapeService> binder_CombatEscapeService(
    "CombatEscapeService", "res://scripts/combat/combat_escape_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
