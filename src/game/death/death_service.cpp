#include "game/death/death_service.h"

#include "game/character/character_data.h"
#include "game/death/death_cause_data.h"
#include "game/death/death_request.h"
#include "game/death/death_result.h"
#include "game/death/death_state.h"

namespace ddd {

Ref<DeathResult> DeathService::check_and_apply(Ref<CharacterData> character, Ref<DeathState> death_state, Ref<DeathRequest> request) {
    Ref<DeathResult> result = make<DeathResult>();
    result->cause = request != nullptr ? request->cause : DeathCauseData::Cause::NONE;
    result->source_id = request != nullptr ? request->source_id : ""_s;
    result->source_context = request != nullptr ? request->source_context : ""_s;
    result->turns_played = request != nullptr ? request->turns_played : -1;
    if (character == nullptr || death_state == nullptr || request == nullptr) {
        result->blocked_reason = "missing_state"_s;
        return result;
    }
    result->vitality_before = character->vitality;
    result->vitality_after = character->vitality;
    if (death_state->is_dead()) {
        result->already_dead = true;
        result->blocked_reason = "already_dead"_s;
        return result;
    }
    if (character->vitality > 0) {
        result->blocked_reason = "not_lethal"_s;
        return result;
    }
    if (!DeathCauseData::is_known(request->cause) || request->cause == DeathCauseData::Cause::NONE) {
        result->blocked_reason = "unknown_cause"_s;
        return result;
    }
    death_state->status = DeathState::Status::DEAD;
    death_state->cause = request->cause;
    death_state->source_id = request->source_id;
    death_state->source_context = request->source_context;
    death_state->turns_played = request->turns_played;
    death_state->vitality_before = result->vitality_before;
    death_state->vitality_after = result->vitality_after;
    death_state->last_death_interaction_id += 1;
    result->triggered = true;
    death_state->last_death_result = result;
    return result;
}

static const ClassBinder<DeathService> binder_DeathService("DeathService", "res://scripts/death/death_service.gd", [](ClassInfo&) {

});

}  // namespace ddd
