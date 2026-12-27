#include "game/magic/spell_learning_service.h"

#include "game/character/character_data.h"
#include "game/magic/spell_learning_quote.h"
#include "game/magic/spell_learning_request.h"
#include "game/magic/spell_learning_result.h"
#include "game/magic_orders/spell_offer_catalog.h"
#include "game/magic_orders/spell_offer_data.h"
#include "game/magic_orders/spell_teacher_catalog.h"
#include "game/magic_orders/spell_teacher_data.h"

namespace ddd {

TypedArray<Ref<SpellOfferData>> SpellLearningService::get_available_offers(String teacher_id) {
    return SpellOfferCatalog::get_offers_for_teacher(teacher_id);
}

// Reine Preis-/Voraussetzungsvorschau, veraendert CharacterData nicht
// (siehe Analyse Abschnitt 9 Schritt 5-6: Klugheitspruefung und
// Preisnennung erfolgen VOR der J/N-Bestaetigung).
Ref<SpellLearningQuote> SpellLearningService::quote_offer(String teacher_id, String offer_id, Ref<CharacterData> character) {
    Ref<SpellLearningQuote> quote = make<SpellLearningQuote>();
    Ref<SpellTeacherData> teacher = SpellTeacherCatalog::get_teacher(teacher_id);
    Ref<SpellOfferData> offer = SpellOfferCatalog::get_offer(offer_id);
    if (character == nullptr || teacher == nullptr || offer == nullptr || offer->teacher_id != teacher->id) {
        quote->blocked_reason = "Unbekannter Zauberlehrer oder unbekanntes Zauberangebot."_s;
        return quote;
    }
    quote->valid = true;
    quote->spell_id = offer->spell_id;
    quote->gold_cost = offer->gold_cost;
    quote->intelligence_requirement = offer->intelligence_requirement;
    quote->intelligence_met = character->intelligence >= offer->intelligence_requirement;
    quote->affordable = character->gold >= offer->gold_cost;
    if (!quote->intelligence_met) {
        quote->blocked_reason = INTELLIGENCE_NOT_MET_REASON;
    } else if (!quote->affordable) {
        quote->blocked_reason = NO_GOLD_REASON;
    }
    return quote;
}

// Prueft, ob `request` derzeit angewendet werden koennte, ohne
// CharacterData zu veraendern. Gibt bei Blockade einen Kurzgrund zurueck,
// sonst einen leeren String.
String SpellLearningService::can_learn_spell(Ref<SpellLearningRequest> request, Ref<CharacterData> character) {
    String error = _validate_teacher_and_offer(request, character);
    if (!error.is_empty()) {
        return error;
    }
    Ref<SpellOfferData> offer = SpellOfferCatalog::get_offer_for_teacher_and_spell(request->teacher_id, request->spell_id);
    if (character->intelligence < offer->intelligence_requirement) {
        return INTELLIGENCE_NOT_MET_REASON;
    }
    if (character->gold < offer->gold_cost) {
        return NO_GOLD_REASON;
    }
    return ""_s;
}

Ref<SpellLearningResult> SpellLearningService::learn_spell(Ref<SpellLearningRequest> request, Ref<CharacterData> character) {
    Ref<SpellLearningResult> result = make<SpellLearningResult>();
    result->teacher_id = request != nullptr ? request->teacher_id : ""_s;
    result->spell_id = request != nullptr ? request->spell_id : -1;
    String validation_error = _validate_teacher_and_offer(request, character);
    if (!validation_error.is_empty()) {
        result->add_error(validation_error);
        return result;
    }
    Ref<SpellOfferData> offer = SpellOfferCatalog::get_offer_for_teacher_and_spell(request->teacher_id, request->spell_id);
    result->calculated_cost = offer->gold_cost;
    result->gold_before = character->gold;
    result->gold_after = character->gold;
    TypedArray<Int> known_before;
    for (Int spell_id : character->known_spell_ids) {
        known_before.append(spell_id);
    }
    result->known_before = known_before;
    result->known_after = known_before.duplicate();
    if (character->intelligence < offer->intelligence_requirement) {
        result->prerequisites_met = false;
        result->add_error(INTELLIGENCE_NOT_MET_REASON);
        return result;
    }
    if (character->gold < offer->gold_cost) {
        result->add_error(NO_GOLD_REASON);
        return result;
    }
    character->gold -= offer->gold_cost;
    // Nr. 442: Z. 2031 `POKE49302+H,1` schreibt auch bei einem schon
    // bekannten Zauber -- bezahlt wird jedes Mal (Z. 2030 `GOSUB9004`).
    if (!character->known_spell_ids.has(offer->spell_id)) {
        character->known_spell_ids.append(offer->spell_id);
    }
    result->gold_after = character->gold;
    result->known_after = character->known_spell_ids.duplicate();
    result->success = true;
    result->messages.append("Zauber gelernt."_s);
    return result;
}

String SpellLearningService::_validate_teacher_and_offer(Ref<SpellLearningRequest> request, Ref<CharacterData> character) {
    if (character == nullptr) {
        return "Kein Charakter fuer Zaubererwerb vorhanden."_s;
    }
    if (request == nullptr) {
        return "Keine Zauberlernanfrage vorhanden."_s;
    }
    Ref<SpellTeacherData> teacher = SpellTeacherCatalog::get_teacher(request->teacher_id);
    if (teacher == nullptr) {
        return "Unbekannter Zauberlehrer: %s"_s % request->teacher_id;
    }
    if (teacher->magic_order_id != request->magic_order_id || teacher->npc_id != request->npc_id) {
        return "Zauberlernanfrage passt nicht zu Magierorden oder NPC."_s;
    }
    if (teacher->is_spell_master()) {
        return "%s lehrt selbst keinen Zauber."_s % teacher->id;
    }
    Ref<SpellOfferData> offer = SpellOfferCatalog::get_offer_for_teacher_and_spell(request->teacher_id, request->spell_id);
    if (offer == nullptr) {
        return "Zauber %d wird von %s nicht angeboten."_s % array({request->spell_id, teacher->id});
    }
    return ""_s;
}

static const ClassBinder<SpellLearningService> binder_SpellLearningService(
    "SpellLearningService", "res://scripts/magic/spell_learning_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
