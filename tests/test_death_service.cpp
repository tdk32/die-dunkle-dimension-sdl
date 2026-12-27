// Uebersetzt aus tests/test_death_service.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/death/death_cause_data.h"
#include "game/death/death_request.h"
#include "game/death/death_result.h"
#include "game/death/death_service.h"
#include "game/death/death_state.h"

namespace ddd {

// Prueft DeathService.check_and_apply() als alleinige Instanz, die ueber
// Tod entscheidet (siehe docs/death_architecture.md).
class TestDeathService : public McpTestSuite {
    DDD_CLASS(TestDeathService, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character(Int vitality);
    void test_vitality_above_zero_is_not_lethal();
    void test_vitality_exactly_zero_triggers_death();
    void test_vitality_below_zero_triggers_death();
    void test_single_trigger_only();
    void test_repeated_request_with_still_lethal_vitality_is_blocked();
    void test_different_cause_ids_all_trigger_independently();
    void test_unknown_cause_is_blocked_and_does_not_change_state();
    void test_none_cause_is_blocked();
    void test_missing_character_or_state_is_blocked();
    void test_fresh_death_state_after_reset_can_trigger_again();
};

String TestDeathService::suite_name() {
    return "death_service"_s;
}

Ref<CharacterData> TestDeathService::_character(Int vitality) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->vitality = vitality;
    character->vitality_max = 99;
    return character;
}

void TestDeathService::test_vitality_above_zero_is_not_lethal() {
    Ref<CharacterData> character = _character(5);
    Ref<DeathState> death_state = make<DeathState>();
    Ref<DeathRequest> request = make<DeathRequest>(character, DeathCauseData::Cause::POISON);
    Ref<DeathResult> result = DeathService::check_and_apply(character, death_state, request);
    assert_false(result->triggered);
    assert_eq(result->blocked_reason, "not_lethal"_s);
    assert_true(death_state->is_alive());
}

void TestDeathService::test_vitality_exactly_zero_triggers_death() {
    Ref<CharacterData> character = _character(0);
    Ref<DeathState> death_state = make<DeathState>();
    Ref<DeathRequest> request = make<DeathRequest>(character, DeathCauseData::Cause::STARVATION);
    Ref<DeathResult> result = DeathService::check_and_apply(character, death_state, request);
    assert_true(result->triggered);
    assert_true(death_state->is_dead());
    assert_eq(death_state->cause, DeathCauseData::Cause::STARVATION);
}

void TestDeathService::test_vitality_below_zero_triggers_death() {
    Ref<CharacterData> character = _character(-3);
    Ref<DeathState> death_state = make<DeathState>();
    Ref<DeathRequest> request = make<DeathRequest>(character, DeathCauseData::Cause::BURNED);
    Ref<DeathResult> result = DeathService::check_and_apply(character, death_state, request);
    assert_true(result->triggered);
    assert_eq(result->vitality_before, -3);
}

void TestDeathService::test_single_trigger_only() {
    Ref<CharacterData> character = _character(0);
    Ref<DeathState> death_state = make<DeathState>();
    Ref<DeathResult> first =
        DeathService::check_and_apply(character, death_state, make<DeathRequest>(character, DeathCauseData::Cause::POISON));
    Ref<DeathResult> second = DeathService::check_and_apply(
        character, death_state, make<DeathRequest>(character, DeathCauseData::Cause::MONSTER, "MOORLEICHE"_s));
    assert_true(first->triggered);
    assert_false(second->triggered);
    assert_true(second->already_dead);
    assert_eq(second->blocked_reason, "already_dead"_s);
    // Die urspruengliche Ursache bleibt massgeblich -- ein zweiter (spaeterer)
    // Schaden darf die bereits festgestellte Todesursache nicht ueberschreiben.
    assert_eq(death_state->cause, DeathCauseData::Cause::POISON);
}

void TestDeathService::test_repeated_request_with_still_lethal_vitality_is_blocked() {
    Ref<CharacterData> character = _character(0);
    Ref<DeathState> death_state = make<DeathState>();
    DeathService::check_and_apply(character, death_state, make<DeathRequest>(character, DeathCauseData::Cause::MONSTER, "TROLL"_s));
    Ref<DeathResult> repeated =
        DeathService::check_and_apply(character, death_state, make<DeathRequest>(character, DeathCauseData::Cause::MONSTER, "TROLL"_s));
    assert_false(repeated->triggered);
    assert_eq(death_state->last_death_interaction_id, 1);
}

void TestDeathService::test_different_cause_ids_all_trigger_independently() {
    for (Int cause : array_of<Int>(
             {DeathCauseData::Cause::POISON, DeathCauseData::Cause::STARVATION, DeathCauseData::Cause::MONSTER,
              DeathCauseData::Cause::BURNED})) {
        Ref<CharacterData> character = _character(0);
        Ref<DeathState> death_state = make<DeathState>();
        Ref<DeathResult> result = DeathService::check_and_apply(character, death_state, make<DeathRequest>(character, cause));
        assert_true(result->triggered, "Ursache %d muss ausloesen koennen"_s % cause);
        assert_eq(death_state->cause, cause);
    }
}

void TestDeathService::test_unknown_cause_is_blocked_and_does_not_change_state() {
    Ref<CharacterData> character = _character(0);
    Ref<DeathState> death_state = make<DeathState>();
    Ref<DeathResult> result = DeathService::check_and_apply(character, death_state, make<DeathRequest>(character, 999));
    assert_false(result->triggered);
    assert_eq(result->blocked_reason, "unknown_cause"_s);
    assert_true(death_state->is_alive());
}

void TestDeathService::test_none_cause_is_blocked() {
    Ref<CharacterData> character = _character(0);
    Ref<DeathState> death_state = make<DeathState>();
    Ref<DeathResult> result =
        DeathService::check_and_apply(character, death_state, make<DeathRequest>(character, DeathCauseData::Cause::NONE));
    assert_false(result->triggered);
    assert_eq(result->blocked_reason, "unknown_cause"_s);
}

void TestDeathService::test_missing_character_or_state_is_blocked() {
    Ref<DeathState> death_state = make<DeathState>();
    Ref<DeathResult> result =
        DeathService::check_and_apply(nullptr, death_state, make<DeathRequest>(nullptr, DeathCauseData::Cause::POISON));
    assert_false(result->triggered);
    assert_eq(result->blocked_reason, "missing_state"_s);
}

// Reset bei neuem Runtime-State: eine frische DeathState-Instanz (wie sie
// GameStateData.replace_runtime_state() nach Tod anlegt) ist immer wieder
// ALIVE und kann erneut ausloesen.
void TestDeathService::test_fresh_death_state_after_reset_can_trigger_again() {
    Ref<CharacterData> character = _character(0);
    Ref<DeathState> death_state = make<DeathState>();
    DeathService::check_and_apply(character, death_state, make<DeathRequest>(character, DeathCauseData::Cause::POISON));
    assert_true(death_state->is_dead());
    Ref<DeathState> fresh_state = make<DeathState>();
    Ref<CharacterData> fresh_character = _character(0);
    Ref<DeathResult> result =
        DeathService::check_and_apply(fresh_character, fresh_state, make<DeathRequest>(fresh_character, DeathCauseData::Cause::BURNED));
    assert_true(result->triggered);
    assert_eq(fresh_state->last_death_interaction_id, 1);
}

static const ClassBinder<TestDeathService> binder_TestDeathService(
    "TestDeathService", "res://tests/test_death_service.gd", [](ClassInfo& c) {
        c.test("test_vitality_above_zero_is_not_lethal", &TestDeathService::test_vitality_above_zero_is_not_lethal);
        c.test("test_vitality_exactly_zero_triggers_death", &TestDeathService::test_vitality_exactly_zero_triggers_death);
        c.test("test_vitality_below_zero_triggers_death", &TestDeathService::test_vitality_below_zero_triggers_death);
        c.test("test_single_trigger_only", &TestDeathService::test_single_trigger_only);
        c.test(
            "test_repeated_request_with_still_lethal_vitality_is_blocked",
            &TestDeathService::test_repeated_request_with_still_lethal_vitality_is_blocked);
        c.test("test_different_cause_ids_all_trigger_independently", &TestDeathService::test_different_cause_ids_all_trigger_independently);
        c.test(
            "test_unknown_cause_is_blocked_and_does_not_change_state",
            &TestDeathService::test_unknown_cause_is_blocked_and_does_not_change_state);
        c.test("test_none_cause_is_blocked", &TestDeathService::test_none_cause_is_blocked);
        c.test("test_missing_character_or_state_is_blocked", &TestDeathService::test_missing_character_or_state_is_blocked);
        c.test(
            "test_fresh_death_state_after_reset_can_trigger_again",
            &TestDeathService::test_fresh_death_state_after_reset_can_trigger_again);
    });

}  // namespace ddd
