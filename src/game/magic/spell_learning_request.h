// Uebersetzt aus scripts/magic/spell_learning_request.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class SpellOfferData;
class SpellTeacherData;

// Anfrage fuer einen einzelnen Zauberkauf/-lernvorgang (analog
// HealingRequest/TrainingRequest). Wird von SpellTeacherConversation
// (Stufe 5) erzeugt und an SpellLearningService.learn_spell() uebergeben.
// Kauf und Lernen sind im Original EIN atomarer Vorgang (siehe
// docs/magic_orders_and_spell_learning_analysis.md Abschnitt 6) -- es gibt
// keine getrennte "Kauf"- und "Lern"-Anfrage.
class SpellLearningRequest : public RefCounted {
    DDD_CLASS(SpellLearningRequest, RefCounted)
public:
    String teacher_id;
    String magic_order_id;
    String npc_id;
    Int spell_id = -1;
    Int gold = 0;
    Int level = 0;
    Int intelligence = 0;
    Int charisma = 0;
    TypedArray<Int> known_spells;
    bool confirmed = false;
    String interaction_id;

    static Ref<SpellLearningRequest> from_character(
        Ref<CharacterData> character, Ref<SpellTeacherData> teacher, Ref<SpellOfferData> offer, bool confirmed = false);
};

}  // namespace ddd
