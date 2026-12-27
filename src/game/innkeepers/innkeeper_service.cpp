#include "game/innkeepers/innkeeper_service.h"

#include "game/character/character_data.h"
#include "game/core/cbm_float.h"
#include "game/core/game_state.h"
#include "game/innkeepers/innkeeper_catalog.h"
#include "game/innkeepers/innkeeper_data.h"
#include "game/innkeepers/innkeeper_quote.h"
#include "game/innkeepers/innkeeper_request.h"
#include "game/innkeepers/innkeeper_result.h"
#include "game/innkeepers/innkeeper_rule_data.h"

namespace ddd {

Ref<InnkeeperQuote> InnkeeperService::quote_innkeeper_service(Ref<InnkeeperRequest> request, Ref<CharacterData> character) {
    Ref<InnkeeperQuote> quote = make<InnkeeperQuote>();
    String error = _validate_request(request, character);
    if (!error.is_empty()) {
        quote->blocked_reason = error;
        return quote;
    }
    Ref<InnkeeperRuleData> rule = InnkeeperCatalog::get_rule(request->innkeeper_rule_id);
    if (rule->service_type == "dialog_only"_s) {
        quote->blocked_reason = NO_ORIGINAL_INNKEEPER_SERVICE_REASON;
        return quote;
    }
    quote->applicable = true;
    quote->calculated_cost = _calculate_cost(rule, character);
    quote->affordable = character->gold >= quote->calculated_cost;
    quote->expected_food = _calculate_food_after(rule, character);
    if (!quote->affordable) {
        quote->blocked_reason = NO_GOLD_REASON;
    }
    return quote;
}

String InnkeeperService::can_apply(Ref<InnkeeperRequest> request, Ref<CharacterData> character) {
    Ref<InnkeeperQuote> quote = quote_innkeeper_service(request, character);
    if (!quote->applicable) {
        return quote->blocked_reason;
    }
    return quote->affordable ? ""_s : NO_GOLD_REASON;
}

Ref<InnkeeperResult> InnkeeperService::apply_innkeeper_service(
    Ref<InnkeeperRequest> request, Ref<CharacterData> character, Ref<GameStateData> game_state) {
    Ref<InnkeeperResult> result = make<InnkeeperResult>();
    result->innkeeper_id = request != nullptr ? request->innkeeper_id : ""_s;
    result->rule_id = request != nullptr ? request->innkeeper_rule_id : ""_s;
    String error = _validate_request(request, character);
    if (!error.is_empty()) {
        result->add_error(error);
        return result;
    }
    Ref<InnkeeperRuleData> rule = InnkeeperCatalog::get_rule(request->innkeeper_rule_id);
    result->gold_before = character->gold;
    result->gold_after = character->gold;
    result->vitality_before = character->vitality;
    result->vitality_after = character->vitality;
    result->astral_before = character->astral_energy;
    result->astral_after = character->astral_energy;
    result->food_before = character->food;
    result->food_after = character->food;
    result->poison_before = character->poison_level;
    result->poison_after = character->poison_level;
    if (rule->service_type == "dialog_only"_s) {
        result->add_error(NO_ORIGINAL_INNKEEPER_SERVICE_REASON);
        return result;
    }
    Int cost = _calculate_cost(rule, character);
    result->calculated_cost = cost;
    if (character->gold < cost) {
        result->add_error(NO_GOLD_REASON);
        return result;
    }
    character->gold -= cost;
    character->food = _calculate_food_after(rule, character);
    result->gold_after = character->gold;
    result->food_after = character->food;
    result->success = true;
    result->messages.append("Verpflegung gekauft."_s);
    if (game_state != nullptr) {
        game_state->character_updated.emit(character);
    }
    return result;
}

String InnkeeperService::_validate_request(Ref<InnkeeperRequest> request, Ref<CharacterData> character) {
    if (character == nullptr) {
        return "Kein Charakter fuer Wirtinteraktion vorhanden."_s;
    }
    if (request == nullptr) {
        return "Keine Wirtanfrage vorhanden."_s;
    }
    Ref<InnkeeperData> innkeeper = InnkeeperCatalog::get_innkeeper(request->innkeeper_id);
    if (innkeeper == nullptr) {
        return "Unbekannter Wirt: %s"_s % request->innkeeper_id;
    }
    if (innkeeper->city_id != request->city_id || innkeeper->npc_id != request->npc_id) {
        return "Wirtanfrage passt nicht zu Stadt oder NPC."_s;
    }
    Ref<InnkeeperRuleData> rule = InnkeeperCatalog::get_rule(request->innkeeper_rule_id);
    if (rule == nullptr) {
        return "Unbekannte Wirtregel: %s"_s % request->innkeeper_rule_id;
    }
    if (rule->innkeeper_id != innkeeper->id) {
        return "Wirtregel %s gehoert nicht zu Wirt %s."_s % array({request->innkeeper_rule_id, innkeeper->id});
    }
    if (!innkeeper->innkeeper_rule_ids.has(rule->rule_id)) {
        return "Wirtregel %s ist bei Wirt %s nicht gelistet."_s % array({rule->rule_id, innkeeper->id});
    }
    return ""_s;
}

Int InnkeeperService::_calculate_cost(Ref<InnkeeperRuleData> rule, Ref<CharacterData> character) {
    const Variant subject = rule->gold_cost_formula.get("mode"_s, ""_s);
    if (subject == "charisma_divisor"_s) {
        Int base_cost = to_int(rule->gold_cost_formula.get("base_cost"_s, rule->fixed_gold_cost));
        double divisor = to_float(rule->gold_cost_formula.get("charisma_divisor"_s, 1.5));
        // `INT(CH/1.6)` mit der Genauigkeit des C64-BASIC (Nr. 360).
        Ref<CbmFloat> discount = CbmFloat::from_int(character->charisma)->divided_by(CbmFloat::from_decimal(divisor));
        return maxi(0, base_cost - discount->to_int());
    }
    return rule->fixed_gold_cost;
}

Int InnkeeperService::_calculate_food_after(Ref<InnkeeperRuleData> rule, Ref<CharacterData> character) {
    const Variant subject = rule->food_rule.get("mode"_s, ""_s);
    if (subject == "add_rations_capped"_s) {
        Int maximum = to_int(rule->food_rule.get("maximum"_s, FOOD_CAP));
        return mini(maximum, character->food + to_int(rule->food_rule.get("amount"_s, 0)));
    }
    return character->food;
}

static const ClassBinder<InnkeeperService> binder_InnkeeperService(
    "InnkeeperService", "res://scripts/innkeepers/innkeeper_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
