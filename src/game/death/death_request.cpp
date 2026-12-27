#include "game/death/death_request.h"

namespace ddd {

DeathRequest::DeathRequest() {
    cause = DeathCauseData::Cause::NONE;
}

void DeathRequest::_init(Ref<CharacterData> p_character, Int p_cause, String p_source_id, String p_source_context, Int p_turns_played) {
    character = p_character;
    cause = p_cause;
    source_id = p_source_id;
    source_context = p_source_context;
    turns_played = p_turns_played;
}

static const ClassBinder<DeathRequest> binder_DeathRequest("DeathRequest", "res://scripts/death/death_request.gd", [](ClassInfo& c) {
    c.field("character", &DeathRequest::character);
    c.field("source_id", &DeathRequest::source_id);
});

}  // namespace ddd
