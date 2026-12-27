// Uebersetzt aus tests/test_gold_service.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/loot/gold_result.h"
#include "game/loot/gold_service.h"

namespace ddd {

// Prueft GoldService (Aufgabenstufe 2, siehe docs/combat_loot_analysis.md
// Abschnitt 3/4): Originalformel `G = roll_base + INT(X*RND(TI)+1)`,
// Tier-Ausschluss, Obergrenze 50000, Meldungstext.
class TestGoldService : public McpTestSuite {
    DDD_CLASS(TestGoldService, McpTestSuite)
public:
    static const Dictionary& MONSTER_RULE();
    static const Dictionary& ANIMAL_RULE();

    String suite_name() override;
    void test_gold_cap_loaded_from_data();
    void test_no_gold_when_not_eligible();
    void test_gold_formula_matches_manual_fnr_computation();
    void test_gold_result_is_always_at_least_one_when_eligible();
    void test_add_gold_credits_character();
    void test_add_gold_respects_cap_without_overflow();
    void test_add_gold_message_shows_full_rolled_amount_even_when_capped();
    void test_add_gold_with_zero_amount_is_not_applied();
    void test_add_gold_without_character_reports_error();
    void test_remove_gold_debits_character();
    void test_remove_gold_with_insufficient_gold_is_not_applied();
    void test_remove_gold_never_goes_negative();
    void test_remove_gold_with_zero_amount_is_not_applied();
    void test_remove_gold_without_character_reports_error();
    void test_can_afford_reflects_current_gold();
};

const Dictionary& TestGoldService::MONSTER_RULE() {
    static const Dictionary value = dict({{"type"_s, "level_group_formula"_s}, {"eligible"_s, true}});
    return value;
}

const Dictionary& TestGoldService::ANIMAL_RULE() {
    static const Dictionary value = dict({{"type"_s, "none"_s}, {"eligible"_s, false}});
    return value;
}

String TestGoldService::suite_name() {
    return "gold_service"_s;
}

void TestGoldService::test_gold_cap_loaded_from_data() {
    assert_eq(GoldService::get_gold_cap(), 50000);
}

void TestGoldService::test_no_gold_when_not_eligible() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(42);
    Int amount = GoldService::roll_gold(ANIMAL_RULE(), 5, 3, rng);
    assert_eq(amount, 0, "Tier-Kategorie darf niemals Gold liefern (Z. 70: PEEK(50900+M(0))=0)"_s);
}

void TestGoldService::test_gold_formula_matches_manual_fnr_computation() {
    // Originalformel (docs/combat_loot_analysis.md Abschnitt 3):
    // X = 20 + Stufe*(1+Gruppengroesse/16), G = 1 + INT(X*RND(TI)+1).
    Int level = 7;
    Int group_size = 4;
    double x = 20.0 + double(level) * (1.0 + double(group_size) / 16.0);
    Ref<RandomNumberGenerator> rng_a = make<RandomNumberGenerator>();
    rng_a->set_seed(12345);
    Int actual = GoldService::roll_gold(MONSTER_RULE(), level, group_size, rng_a);
    Ref<RandomNumberGenerator> rng_b = make<RandomNumberGenerator>();
    rng_b->set_seed(12345);
    double raw = rng_b->randf();
    Int expected = 1 + Int(x * raw + 1.0);
    assert_eq(actual, expected, "GoldService muss exakt dieselbe Formel wie das Original anwenden"_s);
}

void TestGoldService::test_gold_result_is_always_at_least_one_when_eligible() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(999);
    for (Int i = 0; i < 20; ++i) {
        Int amount = GoldService::roll_gold(MONSTER_RULE(), 1, 1, rng);
        assert_gt(amount, 0, "FNR(X)>=1, daher G>=1 (roll_base=1)"_s);
    }
}

void TestGoldService::test_add_gold_credits_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->gold = 100;
    Ref<GoldResult> result = GoldService::add_gold(character, 50);
    assert_true(result->applied);
    assert_eq(result->gold_before, 100);
    assert_eq(result->gold_added, 50);
    assert_eq(result->gold_after, 150);
    assert_eq(character->gold, 150);
    assert_false(result->capped);
}

void TestGoldService::test_add_gold_respects_cap_without_overflow() {
    Ref<CharacterData> character = make<CharacterData>();
    character->gold = 49990;
    Ref<GoldResult> result = GoldService::add_gold(character, 100);
    assert_true(result->capped);
    assert_eq(result->gold_after, 50000);
    assert_eq(character->gold, 50000);
    assert_false(result->overflow, "Original saettigt vor dem Schreiben, kein Wraparound"_s);
}

void TestGoldService::test_add_gold_message_shows_full_rolled_amount_even_when_capped() {
    // Z. 256 druckt G VOR der Deckelung in Z. 257 -- die Meldung zeigt immer
    // den vollen Wurf, nicht den tatsaechlich gutgeschriebenen Restbetrag.
    Ref<CharacterData> character = make<CharacterData>();
    character->gold = 49990;
    Ref<GoldResult> result = GoldService::add_gold(character, 100);
    assert_contains(result->messages, "DU ERBEUTEST"_s);
    assert_contains(result->messages, "100 GOLDSTÜCKE!"_s);
}

void TestGoldService::test_add_gold_with_zero_amount_is_not_applied() {
    Ref<CharacterData> character = make<CharacterData>();
    character->gold = 10;
    Ref<GoldResult> result = GoldService::add_gold(character, 0);
    assert_false(result->applied);
    assert_eq(character->gold, 10);
    assert_true(result->messages.is_empty());
}

void TestGoldService::test_add_gold_without_character_reports_error() {
    Ref<GoldResult> result = GoldService::add_gold(nullptr, 50);
    assert_false(result->applied);
    assert_false(result->errors.is_empty());
}

// Merchant-Stufe 2 (docs/merchant_system_analysis.md Abschnitt 7):
// remove_gold() fuer Haendlerkaeufe, kein Deckel (betrifft nur add_gold()),
// keine negativen Werte.
void TestGoldService::test_remove_gold_debits_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->gold = 100;
    Ref<GoldResult> result = GoldService::remove_gold(character, 30);
    assert_true(result->applied);
    assert_eq(result->gold_before, 100);
    assert_eq(result->gold_removed, 30);
    assert_eq(result->gold_after, 70);
    assert_eq(character->gold, 70);
    assert_false(result->insufficient_gold);
}

void TestGoldService::test_remove_gold_with_insufficient_gold_is_not_applied() {
    Ref<CharacterData> character = make<CharacterData>();
    character->gold = 10;
    Ref<GoldResult> result = GoldService::remove_gold(character, 30);
    assert_false(result->applied);
    assert_true(result->insufficient_gold);
    assert_eq(character->gold, 10, "kein Teilabzug bei unzureichendem Gold"_s);
    assert_contains(result->messages, "DU HAST NICHT"_s);
}

void TestGoldService::test_remove_gold_never_goes_negative() {
    Ref<CharacterData> character = make<CharacterData>();
    character->gold = 0;
    Ref<GoldResult> result = GoldService::remove_gold(character, 1);
    assert_false(result->applied);
    assert_eq(character->gold, 0);
}

void TestGoldService::test_remove_gold_with_zero_amount_is_not_applied() {
    Ref<CharacterData> character = make<CharacterData>();
    character->gold = 10;
    Ref<GoldResult> result = GoldService::remove_gold(character, 0);
    assert_false(result->applied);
    assert_eq(character->gold, 10);
}

void TestGoldService::test_remove_gold_without_character_reports_error() {
    Ref<GoldResult> result = GoldService::remove_gold(nullptr, 50);
    assert_false(result->applied);
    assert_false(result->errors.is_empty());
}

void TestGoldService::test_can_afford_reflects_current_gold() {
    Ref<CharacterData> character = make<CharacterData>();
    character->gold = 50;
    assert_true(GoldService::can_afford(character, 50));
    assert_true(GoldService::can_afford(character, 0));
    assert_false(GoldService::can_afford(character, 51));
    assert_false(GoldService::can_afford(nullptr, 0));
}

static const ClassBinder<TestGoldService> binder_TestGoldService("TestGoldService", "res://tests/test_gold_service.gd", [](ClassInfo& c) {
    c.test("test_gold_cap_loaded_from_data", &TestGoldService::test_gold_cap_loaded_from_data);
    c.test("test_no_gold_when_not_eligible", &TestGoldService::test_no_gold_when_not_eligible);
    c.test("test_gold_formula_matches_manual_fnr_computation", &TestGoldService::test_gold_formula_matches_manual_fnr_computation);
    c.test(
        "test_gold_result_is_always_at_least_one_when_eligible", &TestGoldService::test_gold_result_is_always_at_least_one_when_eligible);
    c.test("test_add_gold_credits_character", &TestGoldService::test_add_gold_credits_character);
    c.test("test_add_gold_respects_cap_without_overflow", &TestGoldService::test_add_gold_respects_cap_without_overflow);
    c.test(
        "test_add_gold_message_shows_full_rolled_amount_even_when_capped",
        &TestGoldService::test_add_gold_message_shows_full_rolled_amount_even_when_capped);
    c.test("test_add_gold_with_zero_amount_is_not_applied", &TestGoldService::test_add_gold_with_zero_amount_is_not_applied);
    c.test("test_add_gold_without_character_reports_error", &TestGoldService::test_add_gold_without_character_reports_error);
    c.test("test_remove_gold_debits_character", &TestGoldService::test_remove_gold_debits_character);
    c.test(
        "test_remove_gold_with_insufficient_gold_is_not_applied", &TestGoldService::test_remove_gold_with_insufficient_gold_is_not_applied);
    c.test("test_remove_gold_never_goes_negative", &TestGoldService::test_remove_gold_never_goes_negative);
    c.test("test_remove_gold_with_zero_amount_is_not_applied", &TestGoldService::test_remove_gold_with_zero_amount_is_not_applied);
    c.test("test_remove_gold_without_character_reports_error", &TestGoldService::test_remove_gold_without_character_reports_error);
    c.test("test_can_afford_reflects_current_gold", &TestGoldService::test_can_afford_reflects_current_gold);
});

}  // namespace ddd
