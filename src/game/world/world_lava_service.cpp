#include "game/world/world_lava_service.h"

#include "game/character/character_data.h"
#include "game/quests/game_flag_state.h"
#include "game/world/world_lava_result.h"

namespace ddd {

// Z. 6 und Z. 284: Lava ohne Feuerring.
bool WorldLavaService::burns(Int tile_id, Ref<GameFlagState> flag_state) {
    return tile_id == LAVA_TILE_ID && !_has_fire_ring(flag_state);
}

// `position` ist das Feld, auf dem der Spieler nach seinem Schritt steht,
// `direction` die Richtung dieses Schrittes (fuer den Rueckschub).
Ref<WorldLavaResult> WorldLavaService::evaluate(
    Int tile_id, Ref<CharacterData> character, Ref<GameFlagState> flag_state, Vector2i position, Vector2i direction) {
    Ref<WorldLavaResult> result = make<WorldLavaResult>();
    result->position_after = position;
    if (character != nullptr) {
        result->vitality_before = character->vitality;
        result->vitality_after = character->vitality;
    }
    if (tile_id != LAVA_TILE_ID) {
        return result;
    }
    if (_has_fire_ring(flag_state)) {
        result->outcome = WorldLavaResult::Outcome::PROTECTED;
        return result;
    }
    if (character == nullptr) {
        return result;
    }
    // Z. 285: der Klang (`GOSUB592`) steht auf derselben Zeile wie die
    // Meldung und VOR `HP=HP-30` -- er faellt also auch beim toedlichen
    // Schritt. Deshalb hier und nicht erst im BURNED-Zweig.
    result->sound_event_id = "world_lava_burns"_s;
    // Z. 285: der Schaden faellt an, bevor ueber Tod oder Rueckschub
    // entschieden wird.
    character->vitality = character->vitality - DAMAGE;
    result->vitality_after = character->vitality;
    if (character->vitality < 1) {
        character->vitality = 0;
        result->vitality_after = 0;
        result->outcome = WorldLavaResult::Outcome::DIED;
        return result;
    }
    result->outcome = WorldLavaResult::Outcome::BURNED;
    // Z. 286-289: zurueck in die Richtung, aus der man kam.
    result->position_after = position - direction;
    return result;
}

bool WorldLavaService::_has_fire_ring(Ref<GameFlagState> flag_state) {
    if (flag_state == nullptr) {
        return false;
    }
    return truthy(flag_state->get_value(FIRE_RING_FLAG));
}

static const ClassBinder<WorldLavaService> binder_WorldLavaService(
    "WorldLavaService", "res://scripts/world/world_lava_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
