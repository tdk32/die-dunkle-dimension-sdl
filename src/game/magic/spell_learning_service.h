// Uebersetzt aus scripts/magic/spell_learning_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class SpellLearningQuote;
class SpellLearningRequest;
class SpellLearningResult;
class SpellOfferData;

// Wendet einen einzelnen Zauberkauf/-lernvorgang atomar an (siehe
// docs/magic_orders_and_spell_learning_analysis.md Abschnitt 4/6/9). Reine
// Logikklasse -- keine UI, keine lehrerspezifischen Textmeldungen (die
// gehoeren in SpellTeacherConversation, Stufe 5).
//
// Pruefreihenfolge (Original, ddd.twnk.prg/ddd.twnl.prg Z. 2004-2023):
// Themenauswahl -> Klugheitspruefung -> Preisnennung/Bestaetigung ->
// Goldpruefung -> Kauf+Lernen atomar. Kein Astralabzug beim Lernen (nur
// beim spaeteren Wirken im Kampf, siehe docs/combat_magic_analysis.md).
// Kauf und Lernen sind EIN Schritt, keine Teilzustaende.
//
// Bereits bekannter Zauber (Nr. 442): das Original prueft das nirgends.
// Der Lehrer erklaert ihn gegen Gold noch einmal, samt Rezept.
class SpellLearningService : public RefCounted {
    DDD_CLASS(SpellLearningService, RefCounted)
public:
    inline static const String INTELLIGENCE_NOT_MET_REASON = "intelligence_not_met"_s;
    inline static const String NO_GOLD_REASON = "no_gold"_s;

    static TypedArray<Ref<SpellOfferData>> get_available_offers(String teacher_id);
    static Ref<SpellLearningQuote> quote_offer(String teacher_id, String offer_id, Ref<CharacterData> character);
    static String can_learn_spell(Ref<SpellLearningRequest> request, Ref<CharacterData> character);
    static Ref<SpellLearningResult> learn_spell(Ref<SpellLearningRequest> request, Ref<CharacterData> character);
    static String _validate_teacher_and_offer(Ref<SpellLearningRequest> request, Ref<CharacterData> character);
};

}  // namespace ddd
