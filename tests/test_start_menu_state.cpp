// Uebersetzt aus tests/test_start_menu_state.gd
#include "tests/suite.h"

#include "game/boot/start_menu_state.h"

namespace ddd {

class TestStartMenuState : public McpTestSuite {
    DDD_CLASS(TestStartMenuState, McpTestSuite)
public:
    String suite_name() override;
    void test_new_game_action_locks_state();
    void test_finish_and_reset_allow_next_action();
    void test_load_slot_prompt_keeps_the_action_locked();
    void test_finish_action_and_reset_clear_the_slot_prompt();
};

String TestStartMenuState::suite_name() {
    return "start_menu_state"_s;
}

void TestStartMenuState::test_new_game_action_locks_state() {
    Ref<StartMenuState> state = make<StartMenuState>();
    assert_true(state->begin_action(StartMenuState::Action::NEW_GAME));
    assert_eq(state->selected_action, StartMenuState::Action::NEW_GAME);
    assert_true(state->action_in_progress);
    assert_false(state->begin_action(StartMenuState::Action::LOAD_GAME));
}

void TestStartMenuState::test_finish_and_reset_allow_next_action() {
    Ref<StartMenuState> state = make<StartMenuState>();
    state->begin_action(StartMenuState::Action::LOAD_GAME);
    state->finish_action("KEIN SPIELSTAND."_s);
    assert_false(state->action_in_progress);
    assert_eq(state->message, "KEIN SPIELSTAND."_s);
    state->reset();
    assert_eq(state->selected_action, StartMenuState::Action::NONE);
}

// prep Z. 132-136: die Frage steht, waehrend die Ladeaktion schon laeuft --
// `action_in_progress` darf dabei nicht zurueckfallen, sonst liesse sich
// waehrend der Abfrage ein zweites Mal "L" ausloesen.
void TestStartMenuState::test_load_slot_prompt_keeps_the_action_locked() {
    Ref<StartMenuState> state = make<StartMenuState>();
    state->begin_action(StartMenuState::Action::LOAD_GAME);
    state->begin_load_slot_prompt();
    assert_true(state->awaiting_load_slot);
    assert_true(state->action_in_progress);
    assert_eq(state->message, StartMenuState::LOAD_SLOT_PROMPT_MESSAGE);
    assert_false(state->begin_action(StartMenuState::Action::NEW_GAME));
    state->finish_load_slot_prompt("LADE SPIELSTAND 7"_s);
    assert_false(state->awaiting_load_slot);
    assert_eq(state->message, "LADE SPIELSTAND 7"_s);
}

void TestStartMenuState::test_finish_action_and_reset_clear_the_slot_prompt() {
    Ref<StartMenuState> state = make<StartMenuState>();
    state->begin_action(StartMenuState::Action::LOAD_GAME);
    state->begin_load_slot_prompt();
    state->finish_action("KEIN SPIELSTAND."_s);
    assert_false(state->awaiting_load_slot);
    state->begin_action(StartMenuState::Action::LOAD_GAME);
    state->begin_load_slot_prompt();
    state->reset();
    assert_false(state->awaiting_load_slot);
}

static const ClassBinder<TestStartMenuState> binder_TestStartMenuState(
    "TestStartMenuState", "res://tests/test_start_menu_state.gd", [](ClassInfo& c) {
        c.test("test_new_game_action_locks_state", &TestStartMenuState::test_new_game_action_locks_state);
        c.test("test_finish_and_reset_allow_next_action", &TestStartMenuState::test_finish_and_reset_allow_next_action);
        c.test("test_load_slot_prompt_keeps_the_action_locked", &TestStartMenuState::test_load_slot_prompt_keeps_the_action_locked);
        c.test(
            "test_finish_action_and_reset_clear_the_slot_prompt", &TestStartMenuState::test_finish_action_and_reset_clear_the_slot_prompt);
    });

}  // namespace ddd
