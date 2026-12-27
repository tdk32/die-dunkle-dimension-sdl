// Uebersetzt aus tests/test_round_timer_race_conditions.gd
#include "tests/suite.h"

#include "game/turns/round_timer_result.h"
#include "game/turns/round_timer_service.h"
#include "game/turns/round_timer_state.h"

namespace ddd {

// Prueft Doppelschutz-/Gleichzeitigkeits-Faelle des RoundTimerService, die
// im normalen Betrieb selten, aber nicht unmoeglich sind (z.B. ein sehr
// grosser delta-Sprung nach Framedrops, oder Pause exakt beim Ablauf).
class TestRoundTimerRaceConditions : public McpTestSuite {
    DDD_CLASS(TestRoundTimerRaceConditions, McpTestSuite)
public:
    String suite_name() override;
    void test_large_delta_jump_still_requests_auto_wait_only_once();
    void test_pause_requested_exactly_at_expiry_is_honored_after_acknowledge();
    void test_acknowledge_without_prior_expiry_is_a_no_op();
    void test_reset_during_running_never_produces_negative_remaining_time();
};

String TestRoundTimerRaceConditions::suite_name() {
    return "round_timer_race_conditions"_s;
}

void TestRoundTimerRaceConditions::test_large_delta_jump_still_requests_auto_wait_only_once() {
    Ref<RoundTimerService> timer = make<RoundTimerService>(1.0);
    timer->start();
    // Simuliert einen grossen Frame-Drop (z.B. Editor-Hänger) -- weit über
    // der Dauer in einem einzigen advance()-Aufruf.
    Ref<RoundTimerResult> result = timer->advance(50.0);
    assert_true(result->auto_wait_requested);
    assert_eq(timer->get_remaining_seconds(), 0.0);
    // Ohne acknowledge()/reset() bleibt es bei genau einer Anfrage, egal wie
    // oft advance() weiter aufgerufen wird.
    for (Int i = 0; i < 5; ++i) {
        Ref<RoundTimerResult> repeated = timer->advance(50.0);
        assert_false(repeated->auto_wait_requested, "keine wiederholten Auto-Wait-Anfragen ohne reset()"_s);
    }
}

void TestRoundTimerRaceConditions::test_pause_requested_exactly_at_expiry_is_honored_after_acknowledge() {
    Ref<RoundTimerService> timer = make<RoundTimerService>(1.0);
    timer->start();
    timer->advance(1.0);
    assert_eq(timer->state, RoundTimerState::State::AUTO_WAIT_REQUESTED);
    // Ein Pausegrund, der waehrend der Aufloesung eintrifft (z.B. Kampfstart
    // durch dieselbe Aktion), darf den bereits gemeldeten Auto-Wait nicht
    // verschlucken -- der Aufrufer hat das Ergebnis schon erhalten.
    timer->acknowledge_auto_wait();
    timer->pause("combat_started_by_auto_wait"_s);
    assert_eq(timer->state, RoundTimerState::State::RESOLVING, "pause() waehrend RESOLVING darf den Zustand nicht überschreiben"_s);
    timer->reset("round_timer_wait"_s);
    assert_eq(timer->state, RoundTimerState::State::PAUSED, "reset() muss den zwischenzeitlich gesetzten Pausegrund respektieren"_s);
}

void TestRoundTimerRaceConditions::test_acknowledge_without_prior_expiry_is_a_no_op() {
    Ref<RoundTimerService> timer = make<RoundTimerService>(1.0);
    timer->start();
    timer->acknowledge_auto_wait();
    assert_eq(timer->state, RoundTimerState::State::RUNNING, "acknowledge() ohne vorherigen Ablauf darf nichts veraendern"_s);
}

void TestRoundTimerRaceConditions::test_reset_during_running_never_produces_negative_remaining_time() {
    Ref<RoundTimerService> timer = make<RoundTimerService>(1.0);
    timer->start();
    timer->advance(0.3);
    timer->reset("movement"_s);
    assert_eq(timer->get_remaining_seconds(), timer->duration_seconds);
}

static const ClassBinder<TestRoundTimerRaceConditions> binder_TestRoundTimerRaceConditions(
    "TestRoundTimerRaceConditions", "res://tests/test_round_timer_race_conditions.gd", [](ClassInfo& c) {
        c.test(
            "test_large_delta_jump_still_requests_auto_wait_only_once",
            &TestRoundTimerRaceConditions::test_large_delta_jump_still_requests_auto_wait_only_once);
        c.test(
            "test_pause_requested_exactly_at_expiry_is_honored_after_acknowledge",
            &TestRoundTimerRaceConditions::test_pause_requested_exactly_at_expiry_is_honored_after_acknowledge);
        c.test(
            "test_acknowledge_without_prior_expiry_is_a_no_op",
            &TestRoundTimerRaceConditions::test_acknowledge_without_prior_expiry_is_a_no_op);
        c.test(
            "test_reset_during_running_never_produces_negative_remaining_time",
            &TestRoundTimerRaceConditions::test_reset_during_running_never_produces_negative_remaining_time);
    });

}  // namespace ddd
