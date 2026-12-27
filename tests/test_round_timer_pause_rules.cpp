// Uebersetzt aus tests/test_round_timer_pause_rules.gd
#include "tests/suite.h"

#include "game/turns/round_timer_result.h"
#include "game/turns/round_timer_service.h"
#include "game/turns/round_timer_state.h"

namespace ddd {

// Prueft Pausegruende des RoundTimerService (mehrere gleichzeitige Gruende,
// Doppelschutz gegen versehentliches Fortsetzen, solange noch ein Grund
// aktiv ist -- siehe docs/original_round_timer_and_auto_wait_analysis.md
// Abschnitt 4).
class TestRoundTimerPauseRules : public McpTestSuite {
    DDD_CLASS(TestRoundTimerPauseRules, McpTestSuite)
public:
    String suite_name() override;
    void test_pause_stops_advancing();
    void test_resume_without_remaining_reasons_returns_to_running();
    void test_multiple_pause_reasons_require_all_to_clear();
    void test_pause_before_start_keeps_state_paused_after_start();
    void test_resume_of_unknown_reason_is_a_no_op();
};

String TestRoundTimerPauseRules::suite_name() {
    return "round_timer_pause_rules"_s;
}

void TestRoundTimerPauseRules::test_pause_stops_advancing() {
    Ref<RoundTimerService> timer = make<RoundTimerService>(1.0);
    timer->start();
    timer->pause("modal"_s);
    assert_eq(timer->state, RoundTimerState::State::PAUSED);
    Ref<RoundTimerResult> result = timer->advance(5.0);
    assert_false(result->auto_wait_requested);
    assert_eq(timer->elapsed_seconds, 0.0, "pausierter Timer darf keine Zeit ansammeln"_s);
}

void TestRoundTimerPauseRules::test_resume_without_remaining_reasons_returns_to_running() {
    Ref<RoundTimerService> timer = make<RoundTimerService>(1.0);
    timer->start();
    timer->pause("modal"_s);
    timer->resume("modal"_s);
    assert_eq(timer->state, RoundTimerState::State::RUNNING);
}

void TestRoundTimerPauseRules::test_multiple_pause_reasons_require_all_to_clear() {
    Ref<RoundTimerService> timer = make<RoundTimerService>(1.0);
    timer->start();
    timer->pause("combat"_s);
    timer->pause("dialogue"_s);
    timer->resume("combat"_s);
    assert_true(timer->is_paused(), "solange 'dialogue' noch aktiv ist, bleibt der Timer pausiert"_s);
    assert_eq(timer->state, RoundTimerState::State::PAUSED);
    timer->resume("dialogue"_s);
    assert_false(timer->is_paused());
    assert_eq(timer->state, RoundTimerState::State::RUNNING);
}

void TestRoundTimerPauseRules::test_pause_before_start_keeps_state_paused_after_start() {
    Ref<RoundTimerService> timer = make<RoundTimerService>(1.0);
    timer->pause("intro"_s);
    timer->start();
    assert_eq(timer->state, RoundTimerState::State::PAUSED);
}

void TestRoundTimerPauseRules::test_resume_of_unknown_reason_is_a_no_op() {
    Ref<RoundTimerService> timer = make<RoundTimerService>(1.0);
    timer->start();
    timer->resume("never_paused"_s);
    assert_eq(timer->state, RoundTimerState::State::RUNNING);
}

static const ClassBinder<TestRoundTimerPauseRules> binder_TestRoundTimerPauseRules(
    "TestRoundTimerPauseRules", "res://tests/test_round_timer_pause_rules.gd", [](ClassInfo& c) {
        c.test("test_pause_stops_advancing", &TestRoundTimerPauseRules::test_pause_stops_advancing);
        c.test(
            "test_resume_without_remaining_reasons_returns_to_running",
            &TestRoundTimerPauseRules::test_resume_without_remaining_reasons_returns_to_running);
        c.test(
            "test_multiple_pause_reasons_require_all_to_clear",
            &TestRoundTimerPauseRules::test_multiple_pause_reasons_require_all_to_clear);
        c.test(
            "test_pause_before_start_keeps_state_paused_after_start",
            &TestRoundTimerPauseRules::test_pause_before_start_keeps_state_paused_after_start);
        c.test("test_resume_of_unknown_reason_is_a_no_op", &TestRoundTimerPauseRules::test_resume_of_unknown_reason_is_a_no_op);
    });

}  // namespace ddd
