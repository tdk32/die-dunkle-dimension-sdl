// Uebersetzt aus tests/test_healing_service.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/healing/healer_catalog.h"
#include "game/healing/healer_data.h"
#include "game/healing/healing_quote.h"
#include "game/healing/healing_request.h"
#include "game/healing/healing_result.h"
#include "game/healing/healing_service.h"

namespace ddd {

// Prueft HealingService (siehe docs/healing_system_analysis.md). Deckt
// gueltige Behandlung, Kostenformeln, Mindestkosten, Goldmangel, atomare
// Anwendung, Mehrfachbehandlung und den gesicherten Negativbefund ab, dass
// das Original vor der Bezahlung NICHT prueft, ob eine Behandlung
// ueberhaupt noetig ist (Abschnitt 7.1).
class TestHealingService : public McpTestSuite {
    DDD_CLASS(TestHealingService, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character();
    Ref<HealingRequest> _request(String healer_id, String rule_id);
    void test_vitality_cost_formula();
    void test_poison_cost_formula();
    void test_vitality_cost_hits_minimum_of_ten();
    void test_poison_cost_hits_minimum_of_two_when_not_poisoned();
    void test_quote_does_not_change_character_state();
    void test_valid_vitality_treatment_restores_to_maximum_and_charges_gold();
    void test_valid_poison_treatment_sets_poison_to_zero_and_charges_gold();
    void test_vitality_treatment_never_overheals_beyond_maximum();
    void test_vitality_treatment_can_be_bought_at_full_vitality();
    void test_poison_treatment_can_be_bought_without_being_poisoned();
    void test_not_enough_gold_blocks_treatment();
    void test_exactly_enough_gold_succeeds();
    void test_one_gold_short_fails();
    void test_blocked_treatment_never_partially_changes_state();
    void test_multiple_treatments_in_one_session();
    void test_wrong_healer_for_rule_is_rejected();
    void test_unknown_healer_is_rejected();
    void test_wrong_city_is_rejected_atomically();
    void test_wrong_npc_is_rejected_atomically();
    void test_no_character_is_rejected();
    void test_can_apply_treatment_returns_empty_string_when_allowed();
    void test_can_apply_treatment_reports_reason_without_changing_state();
    void test_get_available_rules_returns_both_rules();
    void test_higher_charisma_lowers_both_costs();
    void test_higher_level_raises_vitality_cost();
    void test_training_system_untouched_by_healer_catalog_load();
    void test_gold_and_inventory_fields_untouched_by_catalog_load();
};

String TestHealingService::suite_name() {
    return "healing_service"_s;
}

Ref<CharacterData> TestHealingService::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 5;
    character->charisma = 10;
    character->gold = 100;
    character->vitality = 40;
    character->vitality_max = 100;
    character->poison_level = 5;
    return character;
}

Ref<HealingRequest> TestHealingService::_request(String healer_id, String rule_id) {
    Ref<HealerData> healer = HealerCatalog::get_healer(healer_id);
    Ref<HealingRequest> request = make<HealingRequest>();
    request->healer_id = healer_id;
    request->city_id = healer->city_id;
    request->npc_id = healer->npc_id;
    request->rule_id = rule_id;
    request->confirmed = true;
    request->interaction_id = "%s:%s"_s % array({healer->city_id, healer->npc_id});
    return request;
}

// --- Kostenformeln ---

void TestHealingService::test_vitality_cost_formula() {
    // 80 - 4*(10-5) = 60
    Ref<HealingQuote> quote = HealingService::quote_treatment("hypochondrius"_s, "vitality_hypochondrius"_s, _character());
    assert_true(quote->valid);
    assert_eq(quote->calculated_cost, 60);
}

void TestHealingService::test_poison_cost_formula() {
    // 4*5 - 10 = 10
    Ref<HealingQuote> quote = HealingService::quote_treatment("hypochondrius"_s, "poison_hypochondrius"_s, _character());
    assert_true(quote->valid);
    assert_eq(quote->calculated_cost, 10);
}

void TestHealingService::test_vitality_cost_hits_minimum_of_ten() {
    Ref<CharacterData> character = _character();
    character->charisma = 40;
    character->level = 1;
    // 80 - 4*(40-1) = -76 -> Mindestkosten 10
    Ref<HealingQuote> quote = HealingService::quote_treatment("hypochondrius"_s, "vitality_hypochondrius"_s, character);
    assert_eq(quote->calculated_cost, 10);
}

void TestHealingService::test_poison_cost_hits_minimum_of_two_when_not_poisoned() {
    Ref<CharacterData> character = _character();
    character->poison_level = 0;
    // 4*0 - 10 = -10 -> Mindestkosten 2
    Ref<HealingQuote> quote = HealingService::quote_treatment("hypochondrius"_s, "poison_hypochondrius"_s, character);
    assert_eq(quote->calculated_cost, 2);
}

void TestHealingService::test_quote_does_not_change_character_state() {
    Ref<CharacterData> character = _character();
    Int gold_before = character->gold;
    HealingService::quote_treatment("hypochondrius"_s, "vitality_hypochondrius"_s, character);
    assert_eq(character->gold, gold_before);
    assert_eq(character->vitality, 40);
}

// --- Gueltige Behandlung ---

void TestHealingService::test_valid_vitality_treatment_restores_to_maximum_and_charges_gold() {
    Ref<CharacterData> character = _character();
    Ref<HealingResult> result = HealingService::apply_treatment(_request("hypochondrius"_s, "vitality_hypochondrius"_s), character);
    assert_true(result->success);
    assert_eq(character->vitality, character->vitality_max);
    assert_eq(result->cost, 60);
    assert_eq(character->gold, 40);
}

void TestHealingService::test_valid_poison_treatment_sets_poison_to_zero_and_charges_gold() {
    Ref<CharacterData> character = _character();
    Ref<HealingResult> result = HealingService::apply_treatment(_request("hypochondrius"_s, "poison_hypochondrius"_s), character);
    assert_true(result->success);
    assert_eq(character->poison_level, 0);
    assert_eq(result->cost, 10);
    assert_eq(character->gold, 90);
}

void TestHealingService::test_vitality_treatment_never_overheals_beyond_maximum() {
    Ref<CharacterData> character = _character();
    character->vitality = 100;
    character->vitality_max = 100;
    character->gold = 200;
    Ref<HealingResult> result = HealingService::apply_treatment(_request("hypochondrius"_s, "vitality_hypochondrius"_s), character);
    assert_true(result->success);
    assert_eq(character->vitality, 100);
}

// --- Gesicherter Negativbefund: keine Pruefung "bereits noetig" ---

void TestHealingService::test_vitality_treatment_can_be_bought_at_full_vitality() {
    // docs/healing_system_analysis.md Abschnitt 7.1: das Original prueft
    // nicht, ob Vitalitaet fehlt -- Bezahlung erfolgt trotzdem.
    Ref<CharacterData> character = _character();
    character->vitality = character->vitality_max;
    Ref<HealingResult> result = HealingService::apply_treatment(_request("hypochondrius"_s, "vitality_hypochondrius"_s), character);
    assert_true(result->success);
    assert_eq(character->gold, 40);
}

void TestHealingService::test_poison_treatment_can_be_bought_without_being_poisoned() {
    // docs/healing_system_analysis.md Abschnitt 7.1: keine "kein Gift"-
    // Meldung im Original, Mindestpreis 2 wird trotzdem verlangt.
    Ref<CharacterData> character = _character();
    character->poison_level = 0;
    Ref<HealingResult> result = HealingService::apply_treatment(_request("hypochondrius"_s, "poison_hypochondrius"_s), character);
    assert_true(result->success);
    assert_eq(result->cost, 2);
    assert_eq(character->gold, 98);
}

// --- Goldmangel ---

void TestHealingService::test_not_enough_gold_blocks_treatment() {
    Ref<CharacterData> character = _character();
    character->gold = 5;
    Ref<HealingResult> result = HealingService::apply_treatment(_request("hypochondrius"_s, "poison_hypochondrius"_s), character);
    assert_false(result->success);
    assert_eq(result->blocked_reason, HealingService::NO_GOLD_REASON);
    assert_eq(character->poison_level, 5, "kein Effekt bei Goldmangel"_s);
    assert_eq(character->gold, 5, "kein Goldverbrauch bei Ablehnung"_s);
}

void TestHealingService::test_exactly_enough_gold_succeeds() {
    Ref<CharacterData> character = _character();
    character->gold = 10;
    Ref<HealingResult> result = HealingService::apply_treatment(_request("hypochondrius"_s, "poison_hypochondrius"_s), character);
    assert_true(result->success);
    assert_eq(character->gold, 0);
}

void TestHealingService::test_one_gold_short_fails() {
    Ref<CharacterData> character = _character();
    character->gold = 9;
    Ref<HealingResult> result = HealingService::apply_treatment(_request("hypochondrius"_s, "poison_hypochondrius"_s), character);
    assert_false(result->success);
    assert_eq(character->gold, 9);
}

// --- Atomare Anwendung ---

void TestHealingService::test_blocked_treatment_never_partially_changes_state() {
    Ref<CharacterData> character = _character();
    character->gold = 0;
    Int vitality_before = character->vitality;
    Int poison_before = character->poison_level;
    HealingService::apply_treatment(_request("hypochondrius"_s, "vitality_hypochondrius"_s), character);
    assert_eq(character->vitality, vitality_before);
    assert_eq(character->poison_level, poison_before);
    assert_eq(character->gold, 0);
}

// --- Mehrfachbehandlung ---

void TestHealingService::test_multiple_treatments_in_one_session() {
    Ref<CharacterData> character = _character();
    Ref<HealingResult> first = HealingService::apply_treatment(_request("hypochondrius"_s, "vitality_hypochondrius"_s), character);
    Ref<HealingResult> second = HealingService::apply_treatment(_request("hypochondrius"_s, "poison_hypochondrius"_s), character);
    assert_true(first->success);
    assert_true(second->success);
    assert_eq(character->vitality, character->vitality_max);
    assert_eq(character->poison_level, 0);
    assert_eq(character->gold, 30, "100 - 60 (Vitalitaet) - 10 (Gift)"_s);
}

// --- Ungueltiger Heiler / falsche Stadt / falscher NPC ---

void TestHealingService::test_wrong_healer_for_rule_is_rejected() {
    Ref<CharacterData> character = _character();
    Ref<HealingRequest> request = _request("hypochondrius"_s, "vitality_simulantus"_s);
    Ref<HealingResult> result = HealingService::apply_treatment(request, character);
    assert_false(result->success);
    assert_eq(character->vitality, 40);
}

void TestHealingService::test_unknown_healer_is_rejected() {
    Ref<CharacterData> character = _character();
    Ref<HealingRequest> request = make<HealingRequest>();
    request->healer_id = "does_not_exist"_s;
    request->rule_id = "vitality_hypochondrius"_s;
    Ref<HealingResult> result = HealingService::apply_treatment(request, character);
    assert_false(result->success);
}

void TestHealingService::test_wrong_city_is_rejected_atomically() {
    Ref<CharacterData> character = _character();
    Ref<HealingRequest> request = _request("hypochondrius"_s, "vitality_hypochondrius"_s);
    request->city_id = "trisdic"_s;
    Ref<HealingResult> result = HealingService::apply_treatment(request, character);
    assert_false(result->success);
    assert_eq(character->vitality, 40);
    assert_eq(character->gold, 100);
}

void TestHealingService::test_wrong_npc_is_rejected_atomically() {
    Ref<CharacterData> character = _character();
    Ref<HealingRequest> request = _request("hypochondrius"_s, "vitality_hypochondrius"_s);
    request->npc_id = "wrong_npc"_s;
    Ref<HealingResult> result = HealingService::apply_treatment(request, character);
    assert_false(result->success);
    assert_eq(character->vitality, 40);
}

void TestHealingService::test_no_character_is_rejected() {
    Ref<HealingRequest> request = _request("hypochondrius"_s, "vitality_hypochondrius"_s);
    Ref<HealingResult> result = HealingService::apply_treatment(request, nullptr);
    assert_false(result->success);
}

// --- can_apply_treatment() / get_available_rules() ---

void TestHealingService::test_can_apply_treatment_returns_empty_string_when_allowed() {
    Ref<CharacterData> character = _character();
    assert_eq(HealingService::can_apply_treatment(_request("hypochondrius"_s, "poison_hypochondrius"_s), character), ""_s);
}

void TestHealingService::test_can_apply_treatment_reports_reason_without_changing_state() {
    Ref<CharacterData> character = _character();
    character->gold = 0;
    String reason = HealingService::can_apply_treatment(_request("hypochondrius"_s, "vitality_hypochondrius"_s), character);
    assert_eq(reason, HealingService::NO_GOLD_REASON);
    assert_eq(character->gold, 0);
}

void TestHealingService::test_get_available_rules_returns_both_rules() {
    Ref<CharacterData> character = _character();
    TypedArray<Ref<TreatmentRuleData>> rules = HealingService::get_available_rules("hypochondrius"_s, character);
    assert_eq(rules.size(), 2);
}

// --- Charisma senkt Preis, Stufe erhoeht Vitalitaetspreis (gesicherte Formeleigenschaften) ---

void TestHealingService::test_higher_charisma_lowers_both_costs() {
    Ref<CharacterData> low_charisma = _character();
    low_charisma->charisma = 0;
    Ref<CharacterData> high_charisma = _character();
    high_charisma->charisma = 18;
    Ref<HealingQuote> low_quote = HealingService::quote_treatment("hypochondrius"_s, "poison_hypochondrius"_s, low_charisma);
    Ref<HealingQuote> high_quote = HealingService::quote_treatment("hypochondrius"_s, "poison_hypochondrius"_s, high_charisma);
    assert_true(high_quote->calculated_cost < low_quote->calculated_cost);
}

void TestHealingService::test_higher_level_raises_vitality_cost() {
    Ref<CharacterData> low_level = _character();
    low_level->level = 1;
    Ref<CharacterData> high_level = _character();
    high_level->level = 10;
    Ref<HealingQuote> low_quote = HealingService::quote_treatment("hypochondrius"_s, "vitality_hypochondrius"_s, low_level);
    Ref<HealingQuote> high_quote = HealingService::quote_treatment("hypochondrius"_s, "vitality_hypochondrius"_s, high_level);
    assert_true(high_quote->calculated_cost > low_quote->calculated_cost);
}

// --- Regression: bestehende Systeme unveraendert ---

void TestHealingService::test_training_system_untouched_by_healer_catalog_load() {
    Ref<CharacterData> character = _character();
    character->pending_combat_training_points = 2;
    HealerCatalog::get_all_healers();
    assert_eq(character->pending_combat_training_points, 2);
}

void TestHealingService::test_gold_and_inventory_fields_untouched_by_catalog_load() {
    Ref<CharacterData> character = _character();
    Int gold_before = character->gold;
    TypedArray<Int> owned_before = character->owned_weapon_ids.duplicate();
    HealerCatalog::get_all_healers();
    assert_eq(character->gold, gold_before);
    assert_eq(character->owned_weapon_ids, owned_before);
}

static const ClassBinder<TestHealingService> binder_TestHealingService(
    "TestHealingService", "res://tests/test_healing_service.gd", [](ClassInfo& c) {
        c.test("test_vitality_cost_formula", &TestHealingService::test_vitality_cost_formula);
        c.test("test_poison_cost_formula", &TestHealingService::test_poison_cost_formula);
        c.test("test_vitality_cost_hits_minimum_of_ten", &TestHealingService::test_vitality_cost_hits_minimum_of_ten);
        c.test(
            "test_poison_cost_hits_minimum_of_two_when_not_poisoned",
            &TestHealingService::test_poison_cost_hits_minimum_of_two_when_not_poisoned);
        c.test("test_quote_does_not_change_character_state", &TestHealingService::test_quote_does_not_change_character_state);
        c.test(
            "test_valid_vitality_treatment_restores_to_maximum_and_charges_gold",
            &TestHealingService::test_valid_vitality_treatment_restores_to_maximum_and_charges_gold);
        c.test(
            "test_valid_poison_treatment_sets_poison_to_zero_and_charges_gold",
            &TestHealingService::test_valid_poison_treatment_sets_poison_to_zero_and_charges_gold);
        c.test(
            "test_vitality_treatment_never_overheals_beyond_maximum",
            &TestHealingService::test_vitality_treatment_never_overheals_beyond_maximum);
        c.test(
            "test_vitality_treatment_can_be_bought_at_full_vitality",
            &TestHealingService::test_vitality_treatment_can_be_bought_at_full_vitality);
        c.test(
            "test_poison_treatment_can_be_bought_without_being_poisoned",
            &TestHealingService::test_poison_treatment_can_be_bought_without_being_poisoned);
        c.test("test_not_enough_gold_blocks_treatment", &TestHealingService::test_not_enough_gold_blocks_treatment);
        c.test("test_exactly_enough_gold_succeeds", &TestHealingService::test_exactly_enough_gold_succeeds);
        c.test("test_one_gold_short_fails", &TestHealingService::test_one_gold_short_fails);
        c.test(
            "test_blocked_treatment_never_partially_changes_state",
            &TestHealingService::test_blocked_treatment_never_partially_changes_state);
        c.test("test_multiple_treatments_in_one_session", &TestHealingService::test_multiple_treatments_in_one_session);
        c.test("test_wrong_healer_for_rule_is_rejected", &TestHealingService::test_wrong_healer_for_rule_is_rejected);
        c.test("test_unknown_healer_is_rejected", &TestHealingService::test_unknown_healer_is_rejected);
        c.test("test_wrong_city_is_rejected_atomically", &TestHealingService::test_wrong_city_is_rejected_atomically);
        c.test("test_wrong_npc_is_rejected_atomically", &TestHealingService::test_wrong_npc_is_rejected_atomically);
        c.test("test_no_character_is_rejected", &TestHealingService::test_no_character_is_rejected);
        c.test(
            "test_can_apply_treatment_returns_empty_string_when_allowed",
            &TestHealingService::test_can_apply_treatment_returns_empty_string_when_allowed);
        c.test(
            "test_can_apply_treatment_reports_reason_without_changing_state",
            &TestHealingService::test_can_apply_treatment_reports_reason_without_changing_state);
        c.test("test_get_available_rules_returns_both_rules", &TestHealingService::test_get_available_rules_returns_both_rules);
        c.test("test_higher_charisma_lowers_both_costs", &TestHealingService::test_higher_charisma_lowers_both_costs);
        c.test("test_higher_level_raises_vitality_cost", &TestHealingService::test_higher_level_raises_vitality_cost);
        c.test(
            "test_training_system_untouched_by_healer_catalog_load",
            &TestHealingService::test_training_system_untouched_by_healer_catalog_load);
        c.test(
            "test_gold_and_inventory_fields_untouched_by_catalog_load",
            &TestHealingService::test_gold_and_inventory_fields_untouched_by_catalog_load);
    });

}  // namespace ddd
