#include "game/magic/spell_learning_request.h"

#include "game/character/character_data.h"
#include "game/magic_orders/spell_offer_data.h"
#include "game/magic_orders/spell_teacher_data.h"

namespace ddd {

Ref<SpellLearningRequest> SpellLearningRequest::from_character(
    Ref<CharacterData> character, Ref<SpellTeacherData> teacher, Ref<SpellOfferData> offer, bool confirmed) {
    Ref<SpellLearningRequest> request = make<SpellLearningRequest>();
    if (teacher != nullptr) {
        request->teacher_id = teacher->id;
        request->magic_order_id = teacher->magic_order_id;
        request->npc_id = teacher->npc_id;
        request->interaction_id = teacher->npc_id;
    }
    if (offer != nullptr) {
        request->spell_id = offer->spell_id;
    }
    if (character != nullptr) {
        request->gold = character->gold;
        request->level = character->level;
        request->intelligence = character->intelligence;
        request->charisma = character->charisma;
        TypedArray<Int> known;
        for (Int spell_id : character->known_spell_ids) {
            known.append(spell_id);
        }
        request->known_spells = known;
    }
    request->confirmed = confirmed;
    return request;
}

static const ClassBinder<SpellLearningRequest> binder_SpellLearningRequest(
    "SpellLearningRequest", "res://scripts/magic/spell_learning_request.gd", [](ClassInfo& c) {
        c.field("teacher_id", &SpellLearningRequest::teacher_id);
        c.field("magic_order_id", &SpellLearningRequest::magic_order_id);
        c.field("npc_id", &SpellLearningRequest::npc_id);
        c.field("spell_id", &SpellLearningRequest::spell_id);
        c.field("gold", &SpellLearningRequest::gold);
        c.field("level", &SpellLearningRequest::level);
        c.field("intelligence", &SpellLearningRequest::intelligence);
        c.field("charisma", &SpellLearningRequest::charisma);
        c.field("confirmed", &SpellLearningRequest::confirmed);
        c.field("interaction_id", &SpellLearningRequest::interaction_id);
    });

}  // namespace ddd
