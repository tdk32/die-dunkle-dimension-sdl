// Uebersetzt aus tests/test_death_state.gd
#include "tests/suite.h"

#include "game/death/death_cause_data.h"
#include "game/death/death_state.h"

namespace ddd {

// Prueft DeathState als reine Datenklasse (siehe scripts/death/death_state.gd).
class TestDeathState : public McpTestSuite {
    DDD_CLASS(TestDeathState, McpTestSuite)
public:
    String suite_name() override;
    void test_fresh_state_is_alive();
    void test_status_can_be_set_to_dead();
    void test_diagnostic_fields_default_to_safe_values();
};

String TestDeathState::suite_name() {
    return "death_state"_s;
}

void TestDeathState::test_fresh_state_is_alive() {
    Ref<DeathState> state = make<DeathState>();
    assert_true(state->is_alive());
    assert_false(state->is_dead());
    assert_eq(state->status_name(), "ALIVE"_s);
    assert_eq(state->cause, DeathCauseData::Cause::NONE);
    assert_eq(state->last_death_result, Variant());
    assert_eq(state->last_death_interaction_id, 0);
}

void TestDeathState::test_status_can_be_set_to_dead() {
    Ref<DeathState> state = make<DeathState>();
    state->status = DeathState::Status::DEAD;
    assert_true(state->is_dead());
    assert_false(state->is_alive());
    assert_eq(state->status_name(), "DEAD"_s);
}

void TestDeathState::test_diagnostic_fields_default_to_safe_values() {
    Ref<DeathState> state = make<DeathState>();
    assert_false(state->combat_aborted);
    assert_false(state->conversation_aborted);
    assert_false(state->world_turn_aborted);
    assert_false(state->death_scene_active);
    assert_false(state->return_to_title_pending);
}

static const ClassBinder<TestDeathState> binder_TestDeathState("TestDeathState", "res://tests/test_death_state.gd", [](ClassInfo& c) {
    c.test("test_fresh_state_is_alive", &TestDeathState::test_fresh_state_is_alive);
    c.test("test_status_can_be_set_to_dead", &TestDeathState::test_status_can_be_set_to_dead);
    c.test("test_diagnostic_fields_default_to_safe_values", &TestDeathState::test_diagnostic_fields_default_to_safe_values);
});

}  // namespace ddd
