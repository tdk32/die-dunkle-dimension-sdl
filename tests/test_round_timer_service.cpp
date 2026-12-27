// Uebersetzt aus tests/test_round_timer_service.gd
#include "tests/suite.h"

#include "game/turns/round_timer_result.h"
#include "game/turns/round_timer_service.h"
#include "game/turns/round_timer_state.h"

namespace ddd {

// Prueft RoundTimerService gegen die in
// docs/original_round_timer_and_auto_wait_analysis.md dokumentierten
// Regeln: reiner Sekundenzaehler, Reset auf jede Aktion, Pausegruende,
// Auto-Wait-Anfrage genau einmal pro Ablauf (Doppelschutz).
class TestRoundTimerService : public McpTestSuite {
    DDD_CLASS(TestRoundTimerService, McpTestSuite)
public:
    String suite_name() override;
    void test_starts_idle_and_moves_to_running_on_start();
    void test_advance_below_duration_does_not_request_auto_wait();
    void test_advance_past_duration_requests_auto_wait_exactly_once();
    void test_acknowledge_then_reset_returns_to_running();
    void test_reset_restarts_the_countdown_like_every_original_loop_reentry();
    void test_get_remaining_seconds_clamped_to_zero();
    void test_measured_durations_match_the_in_game_measurement();
    void test_every_loop_carries_its_own_measured_duration();
    void test_durations_are_ordered_by_jump_target_depth();
    void test_newly_measured_durations();
};

String TestRoundTimerService::suite_name() {
    return "round_timer_service"_s;
}

void TestRoundTimerService::test_starts_idle_and_moves_to_running_on_start() {
    Ref<RoundTimerService> timer = make<RoundTimerService>(1.0);
    assert_eq(timer->state, RoundTimerState::State::IDLE);
    timer->start();
    assert_eq(timer->state, RoundTimerState::State::RUNNING);
}

void TestRoundTimerService::test_advance_below_duration_does_not_request_auto_wait() {
    Ref<RoundTimerService> timer = make<RoundTimerService>(1.0);
    timer->start();
    Ref<RoundTimerResult> result = timer->advance(0.5);
    assert_false(result->auto_wait_requested);
    assert_eq(timer->state, RoundTimerState::State::RUNNING);
    assert_true(result->remaining_seconds > 0.0);
}

void TestRoundTimerService::test_advance_past_duration_requests_auto_wait_exactly_once() {
    Ref<RoundTimerService> timer = make<RoundTimerService>(1.0);
    timer->start();
    Ref<RoundTimerResult> first = timer->advance(1.5);
    assert_true(first->auto_wait_requested, "erster Ablauf muss Auto-Wait anfordern"_s);
    assert_eq(timer->state, RoundTimerState::State::AUTO_WAIT_REQUESTED);
    // Doppelschutz: solange nicht acknowledge_auto_wait() aufgerufen wurde,
    // darf ein weiterer advance() keine zweite Anfrage auslösen.
    Ref<RoundTimerResult> second = timer->advance(1.0);
    assert_false(second->auto_wait_requested, "kein zweiter Auto-Wait-Trigger ohne acknowledge()"_s);
    assert_eq(timer->state, RoundTimerState::State::AUTO_WAIT_REQUESTED);
}

void TestRoundTimerService::test_acknowledge_then_reset_returns_to_running() {
    Ref<RoundTimerService> timer = make<RoundTimerService>(1.0);
    timer->start();
    timer->advance(1.5);
    timer->acknowledge_auto_wait();
    assert_eq(timer->state, RoundTimerState::State::RESOLVING);
    timer->reset("round_timer_wait"_s);
    assert_eq(timer->state, RoundTimerState::State::RUNNING);
    assert_eq(timer->elapsed_seconds, 0.0);
    assert_eq(timer->last_reset_reason, "round_timer_wait"_s);
}

void TestRoundTimerService::test_reset_restarts_the_countdown_like_every_original_loop_reentry() {
    Ref<RoundTimerService> timer = make<RoundTimerService>(1.0);
    timer->start();
    timer->advance(0.9);
    timer->reset("movement"_s);
    Ref<RoundTimerResult> result = timer->advance(0.5);
    assert_false(result->auto_wait_requested, "Reset muss die Uhr wirklich auf 0 zuruecksetzen"_s);
}

void TestRoundTimerService::test_get_remaining_seconds_clamped_to_zero() {
    Ref<RoundTimerService> timer = make<RoundTimerService>(1.0);
    timer->start();
    timer->advance(5.0);
    assert_eq(timer->get_remaining_seconds(), 0.0);
}

// Die im LAUFENDEN SPIEL gemessenen Werte (siehe
// RoundTimerService-Klassendoku). Nacktes BASIC liefert deutlich zu kurze
// Zeiten -- 470 statt 598 Jiffies fuer dieselbe Schleife.
void TestRoundTimerService::test_measured_durations_match_the_in_game_measurement() {
    assert_eq(RoundTimerService::DEFAULT_DURATION_JIFFIES, 598, "twna 13/14, volle Spanne, Nr. 354"_s);
    assert_eq(RoundTimerService::COMBAT_DURATION_JIFFIES, 753, "twna 74/75, im Spiel gemessen"_s);
    assert_true(is_equal_approx(RoundTimerService::DEFAULT_DURATION_SECONDS, 598.0 / 60.0));
    assert_true(is_equal_approx(RoundTimerService::COMBAT_DURATION_SECONDS, 753.0 / 60.0));
}

// Seit dem 2026-08-13 traegt **jede** der fuenf Schleifen ihren eigenen,
// im laufenden Spiel gemessenen Wert -- es gibt keine geerbten mehr.
// Dieser Test haelt genau das fest: sobald zwei Konstanten wieder
// gleichlaufen, hat jemand einen Wert von einer anderen Schleife
// uebernommen statt zu messen.
void TestRoundTimerService::test_every_loop_carries_its_own_measured_duration() {
    Dictionary measured = dict(
        {{"Weltkarte (twna 13/14)"_s, RoundTimerService::DEFAULT_DURATION_JIFFIES},
         {"Befehlseingabe Kampf (twna 74/75)"_s, RoundTimerService::COMBAT_DURATION_JIFFIES},
         {"Richtungsabfrage (twna 103/104)"_s, RoundTimerService::DIRECTION_PROMPT_DURATION_JIFFIES},
         {"Buchstabenabfrage (twna 233)"_s, RoundTimerService::LETTER_PROMPT_DURATION_JIFFIES},
         {"Dungeonerkundung (twnm 110/112)"_s, RoundTimerService::DUNGEON_DURATION_JIFFIES},
         {"Dungeonkampf (twnm 1110/1120)"_s, RoundTimerService::DUNGEON_COMBAT_DURATION_JIFFIES}});
    TypedArray<Int> seen;
    for (Variant label : measured.keys()) {
        Int jiffies = measured[label].to<Int>();
        assert_false(seen.has(jiffies), "%s teilt sich ihren Wert mit einer anderen Schleife -- geerbt statt gemessen"_s % label);
        seen.append(jiffies);
    }
}

// Die Reihenfolge der fuenf Wartezeiten ist selbst ein Messbefund: sie
// folgt der Position des Sprungziels im Programm, nicht der Bauform.
// Die Dungeonerkundung springt auf die achte Zeile ihres Treibers und ist
// deshalb die schnellste; die Buchstabenabfrage springt 233 Zeilen tief und
// ist die langsamste.
void TestRoundTimerService::test_durations_are_ordered_by_jump_target_depth() {
    assert_true(
        RoundTimerService::DUNGEON_DURATION_JIFFIES < RoundTimerService::COMBAT_DURATION_JIFFIES,
        "Dungeonerkundung (Ziel Z. 110, achte Zeile) ist die schnellste Schleife"_s);
    assert_true(
        RoundTimerService::COMBAT_DURATION_JIFFIES < RoundTimerService::DIRECTION_PROMPT_DURATION_JIFFIES,
        "Richtungsabfrage (Ziel Z. 103) wartet laenger als die Befehlseingabe (Ziel Z. 74)"_s);
    assert_true(
        RoundTimerService::DIRECTION_PROMPT_DURATION_JIFFIES < RoundTimerService::LETTER_PROMPT_DURATION_JIFFIES,
        "Buchstabenabfrage (Ziel Z. 233) ist die langsamste"_s);
}

// Die drei am 2026-08-13 neu gemessenen Werte, mit ihrer Messung.
void TestRoundTimerService::test_newly_measured_durations() {
    assert_eq(
        RoundTimerService::DIRECTION_PROMPT_DURATION_JIFFIES, 834,
        "twna 103/104: 1,390 Jiffies je Schritt, drei Stichproben im laufenden Kampf"_s);
    assert_eq(
        RoundTimerService::DUNGEON_DURATION_JIFFIES, 591, "twnm 110/112: 0,985 Jiffies je Schritt, vier Stichproben in der Schatzhoehle"_s);
    assert_eq(
        RoundTimerService::DUNGEON_COMBAT_DURATION_JIFFIES, 782,
        "twnm 1110/1120: 1,303 Jiffies je Schritt, drei Stichproben im Dungeonkampf"_s);
}

static const ClassBinder<TestRoundTimerService> binder_TestRoundTimerService(
    "TestRoundTimerService", "res://tests/test_round_timer_service.gd", [](ClassInfo& c) {
        c.test("test_starts_idle_and_moves_to_running_on_start", &TestRoundTimerService::test_starts_idle_and_moves_to_running_on_start);
        c.test(
            "test_advance_below_duration_does_not_request_auto_wait",
            &TestRoundTimerService::test_advance_below_duration_does_not_request_auto_wait);
        c.test(
            "test_advance_past_duration_requests_auto_wait_exactly_once",
            &TestRoundTimerService::test_advance_past_duration_requests_auto_wait_exactly_once);
        c.test("test_acknowledge_then_reset_returns_to_running", &TestRoundTimerService::test_acknowledge_then_reset_returns_to_running);
        c.test(
            "test_reset_restarts_the_countdown_like_every_original_loop_reentry",
            &TestRoundTimerService::test_reset_restarts_the_countdown_like_every_original_loop_reentry);
        c.test("test_get_remaining_seconds_clamped_to_zero", &TestRoundTimerService::test_get_remaining_seconds_clamped_to_zero);
        c.test(
            "test_measured_durations_match_the_in_game_measurement",
            &TestRoundTimerService::test_measured_durations_match_the_in_game_measurement);
        c.test(
            "test_every_loop_carries_its_own_measured_duration", &TestRoundTimerService::test_every_loop_carries_its_own_measured_duration);
        c.test("test_durations_are_ordered_by_jump_target_depth", &TestRoundTimerService::test_durations_are_ordered_by_jump_target_depth);
        c.test("test_newly_measured_durations", &TestRoundTimerService::test_newly_measured_durations);
    });

}  // namespace ddd
