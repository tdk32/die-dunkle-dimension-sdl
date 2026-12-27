// Uebersetzt aus tests/test_astral_service.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/magic/astral_result.h"
#include "game/magic/astral_service.h"

namespace ddd {

// Prueft AstralService (Aufgabenstufe 2, siehe
// docs/combat_magic_analysis.md Abschnitt 3).
class TestAstralService : public McpTestSuite {
    DDD_CLASS(TestAstralService, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character(Int astral = 20, Int astral_max = 20);
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    void test_sufficient_astral_is_consumed_immediately();
    void test_insufficient_astral_consumes_nothing_but_still_consumes_action();
    void test_astral_never_goes_negative();
    void test_refund_adds_amount_capped_at_maximum();
    void test_refund_ignores_null_or_non_positive_amount();
    void test_regenerate_outside_combat_respects_maximum();
    void test_regenerate_outside_combat_eventually_increments();
    void test_check_and_consume_handles_missing_character();
};

String TestAstralService::suite_name() {
    return "astral_service"_s;
}

Ref<CharacterData> TestAstralService::_character(Int astral, Int astral_max) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->astral_energy = astral;
    character->astral_energy_max = astral_max;
    return character;
}

Ref<RandomNumberGenerator> TestAstralService::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

void TestAstralService::test_sufficient_astral_is_consumed_immediately() {
    Ref<CharacterData> character = _character(20, 20);
    Ref<AstralResult> result = AstralService::check_and_consume(character, 5);
    assert_true(result->valid);
    assert_true(result->consumed);
    assert_eq(character->astral_energy, 15);
    assert_eq(result->astral_before, 20);
    assert_eq(result->astral_after, 15);
    assert_true(result->action_consumed, "Aktion wird immer verbraucht (Analyse Abschnitt 2 Punkt 5)"_s);
}

void TestAstralService::test_insufficient_astral_consumes_nothing_but_still_consumes_action() {
    Ref<CharacterData> character = _character(3, 20);
    Ref<AstralResult> result = AstralService::check_and_consume(character, 5);
    assert_false(result->valid);
    assert_true(result->insufficient_astral);
    assert_false(result->consumed);
    assert_eq(character->astral_energy, 3, "kein Abzug bei unzureichendem Guthaben"_s);
    assert_true(result->action_consumed);
    assert_true(result->messages.has("NICHT GENUG"_s));
}

// Analyse Abschnitt 3.1: Astralkosten werden IMMER vor dem Gelingenswurf
// abgezogen -- ein spaeterer Fehlschlag erstattet nichts zurueck. Dieser
// Test bildet nur den AstralService-Teil ab (der Gelingenswurf selbst ist
// Aufgabe der aufrufenden Zauberlogik, Aufgabenstufe 3).
void TestAstralService::test_astral_never_goes_negative() {
    Ref<CharacterData> character = _character(2, 20);
    Ref<AstralResult> result = AstralService::check_and_consume(character, 10);
    assert_false(result->consumed);
    assert_eq(character->astral_energy, 2);
}

void TestAstralService::test_refund_adds_amount_capped_at_maximum() {
    Ref<CharacterData> character = _character(18, 20);
    AstralService::refund(character, 1);
    assert_eq(character->astral_energy, 19);
    AstralService::refund(character, 5);
    assert_eq(character->astral_energy, 20, "Erstattung darf das Maximum nicht ueberschreiten"_s);
}

void TestAstralService::test_refund_ignores_null_or_non_positive_amount() {
    Ref<CharacterData> character = _character(10, 20);
    AstralService::refund(character, 0);
    assert_eq(character->astral_energy, 10);
    AstralService::refund(nullptr, 5);
}

void TestAstralService::test_regenerate_outside_combat_respects_maximum() {
    Ref<CharacterData> character = _character(20, 20);
    for (Int _i = 0; _i < 50; ++_i) {
        bool regenerated = AstralService::regenerate_outside_combat(character, _rng(1));
        assert_false(regenerated);
        assert_true(character->astral_energy <= character->astral_energy_max);
    }
}

void TestAstralService::test_regenerate_outside_combat_eventually_increments() {
    Ref<CharacterData> character = _character(0, 5);
    Ref<RandomNumberGenerator> rng = _rng(4);
    bool found = false;
    for (Int _i = 0; _i < 200; ++_i) {
        if (AstralService::regenerate_outside_combat(character, rng)) {
            found = true;
            break;
        }
    }
    assert_true(found, "innerhalb von 200 Versuchen muss mindestens eine Regeneration auftreten"_s);
}

void TestAstralService::test_check_and_consume_handles_missing_character() {
    Ref<AstralResult> result = AstralService::check_and_consume(nullptr, 5);
    assert_false(result->valid);
    assert_false(result->errors.is_empty());
}

static const ClassBinder<TestAstralService> binder_TestAstralService(
    "TestAstralService", "res://tests/test_astral_service.gd", [](ClassInfo& c) {
        c.test("test_sufficient_astral_is_consumed_immediately", &TestAstralService::test_sufficient_astral_is_consumed_immediately);
        c.test(
            "test_insufficient_astral_consumes_nothing_but_still_consumes_action",
            &TestAstralService::test_insufficient_astral_consumes_nothing_but_still_consumes_action);
        c.test("test_astral_never_goes_negative", &TestAstralService::test_astral_never_goes_negative);
        c.test("test_refund_adds_amount_capped_at_maximum", &TestAstralService::test_refund_adds_amount_capped_at_maximum);
        c.test("test_refund_ignores_null_or_non_positive_amount", &TestAstralService::test_refund_ignores_null_or_non_positive_amount);
        c.test("test_regenerate_outside_combat_respects_maximum", &TestAstralService::test_regenerate_outside_combat_respects_maximum);
        c.test(
            "test_regenerate_outside_combat_eventually_increments",
            &TestAstralService::test_regenerate_outside_combat_eventually_increments);
        c.test("test_check_and_consume_handles_missing_character", &TestAstralService::test_check_and_consume_handles_missing_character);
    });

}  // namespace ddd
