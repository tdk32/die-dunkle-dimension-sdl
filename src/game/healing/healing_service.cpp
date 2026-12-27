#include "game/healing/healing_service.h"

#include "game/character/character_data.h"
#include "game/healing/healer_catalog.h"
#include "game/healing/healer_data.h"
#include "game/healing/healing_quote.h"
#include "game/healing/healing_request.h"
#include "game/healing/healing_result.h"
#include "game/healing/treatment_rule_data.h"

namespace ddd {

TypedArray<Ref<TreatmentRuleData>> HealingService::get_available_rules(String healer_id, Ref<CharacterData> character) {
    TypedArray<Ref<TreatmentRuleData>> available;
    if (character == nullptr) {
        return available;
    }
    for (Ref<TreatmentRuleData> rule : HealerCatalog::get_treatment_rules(healer_id)) {
        available.append(rule);
    }
    return available;
}

// Reine Preisvorschau, veraendert CharacterData nicht (siehe
// docs/healing_system_analysis.md Abschnitt 5, GOSUB9000 vor der J/N-
// Bestaetigung).
Ref<HealingQuote> HealingService::quote_treatment(String healer_id, String rule_id, Ref<CharacterData> character) {
    Ref<HealingQuote> quote = make<HealingQuote>();
    Ref<HealerData> healer = HealerCatalog::get_healer(healer_id);
    Ref<TreatmentRuleData> rule = HealerCatalog::get_rule(rule_id);
    if (character == nullptr || healer == nullptr || rule == nullptr || rule->healer_id != healer->id) {
        quote->blocked_reason = "Unbekannter Heiler oder unbekannte Behandlungsregel."_s;
        return quote;
    }
    quote->valid = true;
    quote->treatment_type = rule->treatment_type;
    quote->calculated_cost = _calculate_cost(rule, character);
    quote->affordable = character->gold >= quote->calculated_cost;
    return quote;
}

// Prueft, ob `request` derzeit angewendet werden koennte, ohne
// CharacterData zu veraendern. Gibt bei Blockade einen Kurzgrund zurueck,
// sonst einen leeren String.
String HealingService::can_apply_treatment(Ref<HealingRequest> request, Ref<CharacterData> character) {
    String error = _validate_healer_and_rule(request, character);
    if (!error.is_empty()) {
        return error;
    }
    Ref<TreatmentRuleData> rule = HealerCatalog::get_rule(request->rule_id);
    Int cost = _calculate_cost(rule, character);
    if (character->gold < cost) {
        return NO_GOLD_REASON;
    }
    return ""_s;
}

Ref<HealingResult> HealingService::apply_treatment(Ref<HealingRequest> request, Ref<CharacterData> character) {
    Ref<HealingResult> result = make<HealingResult>();
    result->healer_id = request != nullptr ? request->healer_id : ""_s;
    result->rule_id = request != nullptr ? request->rule_id : ""_s;
    String validation_error = _validate_healer_and_rule(request, character);
    if (!validation_error.is_empty()) {
        result->add_error(validation_error);
        return result;
    }
    Ref<TreatmentRuleData> rule = HealerCatalog::get_rule(request->rule_id);
    result->treatment_type = rule->treatment_type;
    result->vitality_before = character->vitality;
    result->vitality_after = character->vitality;
    result->poison_before = character->poison_level;
    result->poison_after = character->poison_level;
    result->gold_before = character->gold;
    result->gold_after = character->gold;
    Int cost = _calculate_cost(rule, character);
    result->cost = cost;
    if (character->gold < cost) {
        result->add_error(NO_GOLD_REASON);
        return result;
    }
    character->gold -= cost;
    _apply_effect(rule, character);
    result->vitality_after = character->vitality;
    result->poison_after = character->poison_level;
    result->gold_after = character->gold;
    result->success = true;
    result->messages.append("Behandlung erfolgreich."_s);
    return result;
}

String HealingService::_validate_healer_and_rule(Ref<HealingRequest> request, Ref<CharacterData> character) {
    if (character == nullptr) {
        return "Kein Charakter fuer Behandlung vorhanden."_s;
    }
    if (request == nullptr) {
        return "Keine Behandlungsanfrage vorhanden."_s;
    }
    Ref<HealerData> healer = HealerCatalog::get_healer(request->healer_id);
    if (healer == nullptr) {
        return "Unbekannter Heiler: %s"_s % request->healer_id;
    }
    if (healer->city_id != request->city_id || healer->npc_id != request->npc_id) {
        return "Behandlungsanfrage passt nicht zu Stadt oder NPC."_s;
    }
    Ref<TreatmentRuleData> rule = HealerCatalog::get_rule(request->rule_id);
    if (rule == nullptr) {
        return "Unbekannte Behandlungsregel: %s"_s % request->rule_id;
    }
    if (rule->healer_id != healer->id) {
        return "Behandlungsregel %s gehoert nicht zu Heiler %s."_s % array({request->rule_id, healer->id});
    }
    if (!healer->treatment_rule_ids.has(rule->rule_id)) {
        return "Behandlungsregel %s ist bei Heiler %s nicht gelistet."_s % array({request->rule_id, healer->id});
    }
    return ""_s;
}

// Kostenberechnung ausschliesslich hier (siehe
// docs/healing_system_analysis.md Abschnitt 5) -- keine Preisberechnung
// im CityController, Dialog oder Statuspanel.
Int HealingService::_calculate_cost(Ref<TreatmentRuleData> rule, Ref<CharacterData> character) {
    const Variant subject = rule->cost_rule.get("mode"_s, ""_s);
    if (subject == "poison_scaled"_s) {
        Int poison_multiplier = to_int(rule->cost_rule.get("poison_multiplier"_s, 4));
        Int minimum_cost = to_int(rule->cost_rule.get("minimum_gold_cost"_s, 2));
        Int raw_cost = poison_multiplier * character->poison_level - character->charisma;
        return maxi(minimum_cost, raw_cost);
    } else if (subject == "vitality_scaled"_s) {
        Int base_cost = to_int(rule->cost_rule.get("base_cost"_s, 80));
        Int charisma_multiplier = to_int(rule->cost_rule.get("charisma_multiplier"_s, 4));
        Int minimum_vitality_cost = to_int(rule->cost_rule.get("minimum_gold_cost"_s, 10));
        Int raw_vitality_cost = base_cost - charisma_multiplier * (character->charisma - character->level);
        return maxi(minimum_vitality_cost, raw_vitality_cost);
    }
    return 0;
}

void HealingService::_apply_effect(Ref<TreatmentRuleData> rule, Ref<CharacterData> character) {
    const Variant subject = rule->effect_rule.get("mode"_s, ""_s);
    if (subject == "set_zero"_s) {
        character->poison_level = 0;
    } else if (subject == "full_restore"_s) {
        character->vitality = character->vitality_max;
    }
}

static const ClassBinder<HealingService> binder_HealingService(
    "HealingService", "res://scripts/healing/healing_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
