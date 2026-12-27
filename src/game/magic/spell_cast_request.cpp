#include "game/magic/spell_cast_request.h"

#include "game/character/character_data.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_state.h"
#include "game/magic/spell_target_type.h"

namespace ddd {

SpellCastRequest::SpellCastRequest() {
    target_type = SpellTargetType::Type::SELF;
}

Ref<SpellCastRequest> SpellCastRequest::from_combat_action(Ref<CombatState> combat_state, Ref<CombatAction> action) {
    Ref<SpellCastRequest> request = make<SpellCastRequest>();
    request->spell_id = action != nullptr ? action->spell_id : -1;
    request->caster_actor_id = action != nullptr ? action->actor_instance_id : ""_s;
    request->caster_id = request->caster_actor_id;
    request->usage_context = "combat"_s;
    request->direction = action != nullptr ? action->direction : Vector2i::ZERO;
    request->variable_amount = action != nullptr ? action->spell_variable_amount : -1;
    request->caster_position = action != nullptr ? action->source_position : Vector2i::ZERO;
    request->combat_context = combat_state;
    if (combat_state != nullptr) {
        request->combat_round = combat_state->round_number;
        if (combat_state->character != nullptr) {
            request->astral_before = combat_state->character->astral_energy;
            request->known_spell_ids = combat_state->character->known_spell_ids.duplicate();
        }
        if (combat_state->player_actor != nullptr) {
            request->caster_position = combat_state->player_actor->position;
        }
    }
    return request;
}

static const ClassBinder<SpellCastRequest> binder_SpellCastRequest(
    "SpellCastRequest", "res://scripts/magic/spell_cast_request.gd", [](ClassInfo& c) {
        c.field("spell_id", &SpellCastRequest::spell_id);
        c.field("usage_context", &SpellCastRequest::usage_context);
        c.field("target_type", &SpellCastRequest::target_type);
        c.field("direction", &SpellCastRequest::direction);
        c.field("astral_before", &SpellCastRequest::astral_before);
        c.field("known_spell_ids", &SpellCastRequest::known_spell_ids);
        c.field("interaction_id", &SpellCastRequest::interaction_id);
        c.field("confirmed", &SpellCastRequest::confirmed);
        c.field("variable_amount", &SpellCastRequest::variable_amount);
    });

}  // namespace ddd
