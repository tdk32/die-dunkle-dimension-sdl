// Uebersetzt aus tests/test_innkeeper_service.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/innkeepers/innkeeper_catalog.h"
#include "game/innkeepers/innkeeper_data.h"
#include "game/innkeepers/innkeeper_quote.h"
#include "game/innkeepers/innkeeper_request.h"
#include "game/innkeepers/innkeeper_result.h"
#include "game/innkeepers/innkeeper_rule_data.h"
#include "game/innkeepers/innkeeper_service.h"

namespace ddd {

class TestInnkeeperService : public McpTestSuite {
    DDD_CLASS(TestInnkeeperService, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character();
    Ref<InnkeeperRequest> _request(String innkeeper_id, String rule_id);
    void test_quote_food_cost_formula();
    void test_every_original_food_formula();
    void test_apply_food_adds_rations_and_charges_gold_only();
    void test_food_caps_at_250();
    void test_not_enough_gold_is_atomic();
    void test_unavailable_innkeeper_has_no_state_change();
    void test_wrong_city_rejected_atomically();
};

String TestInnkeeperService::suite_name() {
    return "innkeeper_service"_s;
}

Ref<CharacterData> TestInnkeeperService::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->charisma = 12;
    character->gold = 100;
    character->food = 10;
    character->vitality = 40;
    character->vitality_max = 99;
    character->astral_energy = 3;
    character->astral_energy_max = 12;
    character->poison_level = 4;
    return character;
}

Ref<InnkeeperRequest> TestInnkeeperService::_request(String innkeeper_id, String rule_id) {
    Ref<InnkeeperData> innkeeper = InnkeeperCatalog::get_innkeeper(innkeeper_id);
    Ref<InnkeeperRequest> request = make<InnkeeperRequest>();
    request->innkeeper_id = innkeeper_id;
    request->city_id = innkeeper->city_id;
    request->npc_id = innkeeper->npc_id;
    request->innkeeper_rule_id = rule_id;
    request->confirmed = true;
    request->interaction_id = "%s:%s"_s % array({innkeeper->city_id, innkeeper->npc_id});
    return request;
}

void TestInnkeeperService::test_quote_food_cost_formula() {
    Ref<InnkeeperQuote> quote = [&] {
        const Ref<InnkeeperRequest> part1 = _request("trisdic_quorus"_s, "food_trisdic_quorus"_s);
        const Ref<CharacterData> part2 = _character();
        return InnkeeperService::quote_innkeeper_service(part1, part2);
    }();
    assert_true(quote->applicable);
    assert_eq(quote->calculated_cost, 10);
    assert_eq(quote->expected_food, 30);
}

void TestInnkeeperService::test_every_original_food_formula() {
    // Z. 1044 je Ortstreiber, CHA=12. Das Schloss ist der einzige Ort ohne
    // INT-Division (Z=45-CH), Ackbah der einzige, dessen Text (20 Rationen)
    // nicht zum Code passt (NA=NA+10) -- Original-Bug, absichtlich uebernommen.
    Dictionary expected = dict(
        {{"food_castle_corollus"_s, array({33, 35})},
         {"food_trisdic_quorus"_s, array({10, 30})},
         {"food_worthal_kulinarus"_s, array({8, 25})},
         {"food_gaht_elrond"_s, array({7, 20})},
         {"food_ackbah_ali"_s, array({7, 20})},
         {"food_damraskan_talenc"_s, array({5, 22})},
         {"food_muspel_osmond"_s, array({9, 26})},
         {"food_mubrak_raskell"_s, array({7, 20})}});
    for (Variant rule_id : expected.keys()) {
        Ref<InnkeeperRuleData> rule = InnkeeperCatalog::get_rule(rule_id.to<String>());
        assert_true(rule != nullptr, "Regel %s fehlt"_s % rule_id);
        Ref<CharacterData> character = _character();
        character->gold = 999;
        Ref<InnkeeperQuote> quote =
            InnkeeperService::quote_innkeeper_service(_request(rule->innkeeper_id, rule_id.to<String>()), character);
        assert_true(quote->applicable, "%s nicht anwendbar"_s % rule_id);
        assert_eq(quote->calculated_cost, to_int(expected[rule_id][0]), "Preis %s"_s % rule_id);
        assert_eq(quote->expected_food, to_int(expected[rule_id][1]), "Rationen %s"_s % rule_id);
    }
}

void TestInnkeeperService::test_apply_food_adds_rations_and_charges_gold_only() {
    Ref<CharacterData> character = _character();
    Ref<InnkeeperResult> result =
        InnkeeperService::apply_innkeeper_service(_request("trisdic_quorus"_s, "food_trisdic_quorus"_s), character);
    assert_true(result->success);
    assert_eq(character->gold, 90);
    assert_eq(character->food, 30);
    assert_eq(character->vitality, 40);
    assert_eq(character->astral_energy, 3);
    assert_eq(character->poison_level, 4);
}

void TestInnkeeperService::test_food_caps_at_250() {
    Ref<CharacterData> character = _character();
    character->food = 245;
    Ref<InnkeeperResult> result =
        InnkeeperService::apply_innkeeper_service(_request("trisdic_quorus"_s, "food_trisdic_quorus"_s), character);
    assert_true(result->success);
    assert_eq(character->food, 250);
}

void TestInnkeeperService::test_not_enough_gold_is_atomic() {
    Ref<CharacterData> character = _character();
    character->gold = 9;
    Ref<InnkeeperResult> result =
        InnkeeperService::apply_innkeeper_service(_request("trisdic_quorus"_s, "food_trisdic_quorus"_s), character);
    assert_false(result->success);
    assert_eq(result->blocked_reason, InnkeeperService::NO_GOLD_REASON);
    assert_eq(character->gold, 9);
    assert_eq(character->food, 10);
}

void TestInnkeeperService::test_unavailable_innkeeper_has_no_state_change() {
    Ref<CharacterData> character = _character();
    Ref<InnkeeperResult> result =
        InnkeeperService::apply_innkeeper_service(_request("worthal_dolph"_s, "dialog_only_worthal_dolph"_s), character);
    assert_false(result->success);
    assert_eq(result->blocked_reason, InnkeeperService::NO_ORIGINAL_INNKEEPER_SERVICE_REASON);
    assert_eq(character->gold, 100);
    assert_eq(character->food, 10);
}

void TestInnkeeperService::test_wrong_city_rejected_atomically() {
    Ref<CharacterData> character = _character();
    Ref<InnkeeperRequest> request = _request("trisdic_quorus"_s, "food_trisdic_quorus"_s);
    request->city_id = "worthal"_s;
    Ref<InnkeeperResult> result = InnkeeperService::apply_innkeeper_service(request, character);
    assert_false(result->success);
    assert_eq(character->gold, 100);
    assert_eq(character->food, 10);
}

static const ClassBinder<TestInnkeeperService> binder_TestInnkeeperService(
    "TestInnkeeperService", "res://tests/test_innkeeper_service.gd", [](ClassInfo& c) {
        c.test("test_quote_food_cost_formula", &TestInnkeeperService::test_quote_food_cost_formula);
        c.test("test_every_original_food_formula", &TestInnkeeperService::test_every_original_food_formula);
        c.test(
            "test_apply_food_adds_rations_and_charges_gold_only",
            &TestInnkeeperService::test_apply_food_adds_rations_and_charges_gold_only);
        c.test("test_food_caps_at_250", &TestInnkeeperService::test_food_caps_at_250);
        c.test("test_not_enough_gold_is_atomic", &TestInnkeeperService::test_not_enough_gold_is_atomic);
        c.test("test_unavailable_innkeeper_has_no_state_change", &TestInnkeeperService::test_unavailable_innkeeper_has_no_state_change);
        c.test("test_wrong_city_rejected_atomically", &TestInnkeeperService::test_wrong_city_rejected_atomically);
    });

}  // namespace ddd
