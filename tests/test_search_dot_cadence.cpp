// Uebersetzt aus tests/test_search_dot_cadence.gd
#include "tests/suite.h"

#include "game/cities/city_controller.h"
#include "game/combat/combat_tileset_builder.h"
#include "game/core/original_timing.h"
#include "game/map/map_tileset_builder.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/world/world_search_dot_cadence.h"

namespace ddd {

// Wartezeit der fuenf SUCHEN-Punkte, gegen die Messungen in
// docs/search_dot_delay_analysis.md:
//   - Weltkarte (twna Z. 426): WAIT auf die Animationszelle $0A08,
//     abwechselnd 5 und 11 Animationsschritte je Punkt.
//   - Stadt (twnd-twnj Z. 3200): Zaehlschleife, 281,25 Jiffies fuer fuenf
//     Punkte -- aber nur bei `J` an Position 26. Seit Nr. 250 haengt der
//     Wert an der Variablentabelle des jeweiligen Treibers.
class TestSearchDotCadence : public McpTestSuite {
    DDD_CLASS(TestSearchDotCadence, McpTestSuite)
public:
    String suite_name() override;
    void test_animation_step_is_twelve_irqs_at_sixty_hertz();
    void test_all_animation_users_share_one_constant();
    void test_animation_cell_sequence_matches_simulation();
    void test_both_wait_masks_occur_in_the_sequence();
    void test_wait_masks_are_disjoint();
    void test_steady_cadence_alternates_between_five_and_eleven_steps();
    void test_first_dot_depends_on_starting_phase();
    void test_total_duration_is_between_seven_and_ten_seconds();
    void test_delays_seconds_matches_step_counts();
    void test_phase_is_wrapped_safely();
    void test_phase_at_advances_one_step_per_animation_step();
    void test_city_dot_delay_matches_measurement();
    void test_search_dot_delay_differs_per_city();
    void test_the_step_per_variable_position_is_the_measured_slope();
    void test_the_castle_has_no_entry_but_still_a_delay();
    void test_city_is_faster_than_world_map();
};

String TestSearchDotCadence::suite_name() {
    return "search_dot_cadence"_s;
}

// --- IRQ-Takt (docs/original_irq_rate_measurement.md) ---

// Der Animationszaehler zaehlt KERNAL-IRQs, und die IRQ-Kette laeuft auch auf
// PAL bei 60 Hz -- nicht im Bildtakt von 50 Hz. Live in VICE gemessen.
void TestSearchDotCadence::test_animation_step_is_twelve_irqs_at_sixty_hertz() {
    assert_eq(OriginalTiming::ANIMATION_IRQ_TICKS, 12);
    assert_true(is_equal_approx(OriginalTiming::IRQ_HERTZ, 60.0));
    assert_true(
        is_equal_approx(OriginalTiming::ANIMATION_STEP_SECONDS, 0.2),
        "12 IRQs bei 60 Hz sind 0,2 s, war %f"_s % OriginalTiming::ANIMATION_STEP_SECONDS);
    assert_true(is_equal_approx(OriginalTiming::JIFFY_SECONDS, 1.0 / 60.0));
}

// Alle vier Systeme, die dieselbe Original-IRQ-Routine antreibt, muessen
// denselben Wert benutzen -- die Groesse lag bis 2026-08-09 vierfach im Code.
void TestSearchDotCadence::test_all_animation_users_share_one_constant() {
    assert_true(is_equal_approx(MapTilesetBuilder::ANIMATION_FRAME_DURATION_SECONDS, OriginalTiming::ANIMATION_STEP_SECONDS));
    assert_true(is_equal_approx(CombatTilesetBuilder::ANIMATION_FRAME_DURATION_SECONDS, OriginalTiming::ANIMATION_STEP_SECONDS));
    assert_true(is_equal_approx(DddBitmapLabel::CURSOR_FRAME_DURATION_SECONDS, OriginalTiming::ANIMATION_STEP_SECONDS));
}

// --- Weltkarte: Zellfolge (twna Z. 426) ---

// Die Folge stammt aus der Nachsimulation der Original-Schieberoutine auf
// ddd.chra.prg. Zykluslaenge 16, weil $41 und $43 beim Umlauf ihre Reihen
// tauschen.
void TestSearchDotCadence::test_animation_cell_sequence_matches_simulation() {
    assert_eq(WorldSearchDotCadence::ANIMATION_CELL_SEQUENCE(), array_of<Int>({240, 0, 0, 1, 14, 12, 48, 48, 192, 0, 0, 0, 0, 0, 1, 14}));
}

// Beide WAIT-Masken muessen in der Folge ueberhaupt vorkommen, sonst haengt
// das Original (und der Port faellt in seine Notbremse).
void TestSearchDotCadence::test_both_wait_masks_occur_in_the_sequence() {
    Int first = 0;
    Int second = 0;
    for (Int value : WorldSearchDotCadence::ANIMATION_CELL_SEQUENCE()) {
        if ((value & WorldSearchDotCadence::FIRST_WAIT_MASK) != 0) {
            first += 1;
        }
        if ((value & WorldSearchDotCadence::SECOND_WAIT_MASK) != 0) {
            second += 1;
        }
    }
    assert_eq(first, 3, "Maske 48 trifft bei 240, 48, 48"_s);
    assert_eq(second, 3, "Maske 12 trifft bei 14, 12, 14"_s);
}

// Die Masken sind disjunkt -- deshalb kann das zweite WAIT nie im selben
// Animationsschritt erfuellt sein wie das erste.
void TestSearchDotCadence::test_wait_masks_are_disjoint() {
    for (Int value : WorldSearchDotCadence::ANIMATION_CELL_SEQUENCE()) {
        bool hits_first = (value & WorldSearchDotCadence::FIRST_WAIT_MASK) != 0;
        bool hits_second = (value & WorldSearchDotCadence::SECOND_WAIT_MASK) != 0;
        assert_false(hits_first && hits_second, "Wert %d trifft beide Masken"_s % value);
    }
}

// --- Weltkarte: Kadenz ---

// Ab dem zweiten Punkt pendelt die Wartezeit zwischen 5 und 11 Schritten.
void TestSearchDotCadence::test_steady_cadence_alternates_between_five_and_eleven_steps() {
    for (Int phase = 0, phase_end = WorldSearchDotCadence::ANIMATION_CELL_SEQUENCE().size(); phase < phase_end; ++phase) {
        TypedArray<Int> counts = WorldSearchDotCadence::step_counts(phase);
        assert_eq(counts.size(), WorldSearchDotCadence::DOT_COUNT);
        for (Int i = 1, i_end = counts.size(); i < i_end; ++i) {
            assert_true(
                counts[i] == 5 || counts[i] == 11,
                "Phase %d, Punkt %d: erwartet 5 oder 11 Schritte, war %d"_s % array({phase, i, counts[i]}));
            if (i >= 2) {
                assert_true(
                    counts[i] != counts[i - 1], "Phase %d: Punkt %d und %d duerfen nicht gleich lang sein"_s % array({phase, i - 1, i}));
            }
        }
    }
}

// Der erste Punkt haengt an der Phase, in der die Suche beginnt (4 bis 14
// Schritte) -- im Original ist diese Phase nicht definiert.
void TestSearchDotCadence::test_first_dot_depends_on_starting_phase() {
    Dictionary seen;
    for (Int phase = 0, phase_end = WorldSearchDotCadence::ANIMATION_CELL_SEQUENCE().size(); phase < phase_end; ++phase) {
        Int first = WorldSearchDotCadence::step_counts(phase)[0];
        assert_true(first >= 4 && first <= 14, "Phase %d: erster Punkt %d Schritte"_s % array({phase, first}));
        seen.set(first, true);
    }
    assert_true(seen.size() > 1, "die Startphase muss den ersten Punkt messbar veraendern"_s);
}

// Gesamtdauer der Anzeige: 36 bis 46 Animationsschritte, also 7,2 bis 9,2 s.
void TestSearchDotCadence::test_total_duration_is_between_seven_and_ten_seconds() {
    double minimum = 999.0;
    double maximum = 0.0;
    for (Int phase = 0, phase_end = WorldSearchDotCadence::ANIMATION_CELL_SEQUENCE().size(); phase < phase_end; ++phase) {
        double total = WorldSearchDotCadence::total_seconds(phase);
        minimum = minf(minimum, total);
        maximum = maxf(maximum, total);
    }
    assert_true(is_equal_approx(minimum, 36.0 * 0.2), "Minimum war %f"_s % minimum);
    assert_true(is_equal_approx(maximum, 46.0 * 0.2), "Maximum war %f"_s % maximum);
}

void TestSearchDotCadence::test_delays_seconds_matches_step_counts() {
    TypedArray<Int> counts = WorldSearchDotCadence::step_counts(3);
    TypedArray<double> delays = WorldSearchDotCadence::delays_seconds(3);
    assert_eq(delays.size(), counts.size());
    for (Int i = 0, i_end = counts.size(); i < i_end; ++i) {
        assert_true(is_equal_approx(delays[i], double(counts[i]) * OriginalTiming::ANIMATION_STEP_SECONDS));
    }
}

// Negative und ueberlaufende Phasen duerfen nicht abstuerzen (posmod).
void TestSearchDotCadence::test_phase_is_wrapped_safely() {
    TypedArray<Int> reference = WorldSearchDotCadence::step_counts(3);
    assert_eq(WorldSearchDotCadence::step_counts(19), reference);
    assert_eq(WorldSearchDotCadence::step_counts(-13), reference);
}

// Die Phase leitet sich im Spiel aus der laufenden Zeit ab -- ein
// Animationsschritt je 0,2 s.
void TestSearchDotCadence::test_phase_at_advances_one_step_per_animation_step() {
    assert_eq(WorldSearchDotCadence::phase_at(0.0), 0);
    assert_eq(WorldSearchDotCadence::phase_at(0.19), 0);
    assert_eq(WorldSearchDotCadence::phase_at(0.21), 1);
    assert_eq(WorldSearchDotCadence::phase_at(1.0), 5);
    // Zykluslaenge 16, danach von vorn.
    assert_eq(WorldSearchDotCadence::phase_at(16.0 * 0.2), 0);
}

// --- Stadt (twnd-twnj Z. 3200) ---

// Gemessen: 281,25 Jiffies fuer alle fuenf Punkte, also 56,25 Jiffies =
// 0,9375 s je Punkt. Gleichmaessig, weil es eine reine Zaehlschleife ist.
//
// Bis 2026-08-30 standen hier 168 / 33,6 / 0,56 aus einer Messung im nackten
// BASIC. Die war nicht schlecht gemessen, sondern in einer Umgebung mit zu
// kurzer Variablentabelle: `NEXTJ,I` sucht `J` bei jeder Iteration linear,
// und im Stadttreiber steht `J` an Position 26 statt an 3 (Nr. 238). Der
// Endwert ist im LAUFENDEN `twnd` gemessen, Kontrollzeile 655 Jiffies.
// NACHTRAG 2026-09-04 (Nr. 250): 281,4 -> 281,25. Position 26 ist jetzt
// der Mittelwert zweier direkt gemessener Treiber (`twnd` 56,28, `twng`
// 56,22) statt des Einzelwerts aus `twnd`.
void TestSearchDotCadence::test_city_dot_delay_matches_measurement() {
    assert_true(
        is_equal_approx(CityController::SEARCH_DOT_DELAY_SECONDS, 281.25 / 5.0 / 60.0),
        "war %f"_s % CityController::SEARCH_DOT_DELAY_SECONDS);
    assert_true(absf(CityController::SEARCH_DOT_DELAY_SECONDS - 0.9375) < 0.001, "war %f"_s % CityController::SEARCH_DOT_DELAY_SECONDS);
}

// Abweichung Nr. 250: die sieben Stadttreiber legen bis zum ersten `J=`
// unterschiedlich viele Skalare an, und `NEXTJ,I` sucht `J` linear. Damit
// kostet ein Suchpunkt in Damraskan/Muspel weniger als in Gaht/Ackbah.
void TestSearchDotCadence::test_search_dot_delay_differs_per_city() {
    Dictionary expected = dict(
        {{"trisdic"_s, 26}, {"worthal"_s, 26}, {"mubrak"_s, 26}, {"gaht"_s, 27}, {"ackbah"_s, 27}, {"damraskan"_s, 25}, {"muspel"_s, 25}});
    assert_eq(CityController::SEARCH_DOT_VARIABLE_POSITION_BY_CITY().size(), expected.size());
    for (Variant id : expected.keys()) {
        assert_eq(
            CityController::SEARCH_DOT_VARIABLE_POSITION_BY_CITY()[id].to<Int>(), expected[id],
            "%s steht an der falschen Variablenposition"_s % id);
    }
    // Die drei Positionen muessen echt verschiedene Wartezeiten ergeben --
    // sonst ist die Tabelle nur Zierde.
    double slow = CityController::search_dot_delay_for_city("gaht"_s);
    double middle = CityController::search_dot_delay_for_city("trisdic"_s);
    double fast = CityController::search_dot_delay_for_city("damraskan"_s);
    assert_true(fast < middle && middle < slow, "%f < %f < %f"_s % array({fast, middle, slow}));
    assert_true(is_equal_approx(middle, CityController::SEARCH_DOT_DELAY_SECONDS), "Position 26 ist der Vorgabewert"_s);
}

// Die gemessene Steigung ist 0,93 Jiffies je Position (`twng` 2026-09-04:
// 55,30 / 56,22 / 57,16), im nackten BASIC und in `twnd` 0,92. Ein
// Prueffenster von 0,90-0,96 haelt die Tabelle daran fest, ohne die
// Messstreuung zu ueberzeichnen.
void TestSearchDotCadence::test_the_step_per_variable_position_is_the_measured_slope() {
    Dictionary table = CityController::SEARCH_DOT_JIFFIES_BY_VARIABLE_POSITION();
    assert_eq(table.size(), 3);
    double lower = table[26].to<double>() - table[25].to<double>();
    double upper = table[27].to<double>() - table[26].to<double>();
    assert_true(lower > 0.90 && lower < 0.96, "25->26 war %f"_s % lower);
    assert_true(upper > 0.90 && upper < 0.96, "26->27 war %f"_s % upper);
}

// Das Schloss (`twnc`) hat keine Z. 132 und damit keine SUCHEN-Taste --
// es steht deshalb NICHT in der Tabelle, faellt aber trotzdem nicht auf
// 0,0 zurueck.
void TestSearchDotCadence::test_the_castle_has_no_entry_but_still_a_delay() {
    assert_true(!CityController::SEARCH_DOT_VARIABLE_POSITION_BY_CITY().has(CityController::CASTLE_CITY_ID));
    assert_true(is_equal_approx(
        CityController::search_dot_delay_for_city(CityController::CASTLE_CITY_ID), CityController::SEARCH_DOT_DELAY_SECONDS));
    assert_true(CityController::search_dot_delay_for_city("gibtesnicht"_s) > 0.0);
}

// Beide Orte zeigen fuenf Punkte (Z. 426 und Z. 3200: `FORI=1TO5`), aber die
// Stadt ist deutlich schneller als die Weltkarte -- das ist Original, kein
// Versehen.
void TestSearchDotCadence::test_city_is_faster_than_world_map() {
    assert_eq(CityController::SEARCH_DOT_COUNT, WorldSearchDotCadence::DOT_COUNT);
    double city_total = CityController::SEARCH_DOT_DELAY_SECONDS * double(CityController::SEARCH_DOT_COUNT);
    [&] {
        const bool part1 = city_total < WorldSearchDotCadence::total_seconds(0);
        const String part2 =
            "Stadt %f s muss kuerzer sein als Weltkarte %f s"_s % array({city_total, WorldSearchDotCadence::total_seconds(0)});
        return assert_true(part1, part2);
    }();
}

static const ClassBinder<TestSearchDotCadence> binder_TestSearchDotCadence(
    "TestSearchDotCadence", "res://tests/test_search_dot_cadence.gd", [](ClassInfo& c) {
        c.test(
            "test_animation_step_is_twelve_irqs_at_sixty_hertz", &TestSearchDotCadence::test_animation_step_is_twelve_irqs_at_sixty_hertz);
        c.test("test_all_animation_users_share_one_constant", &TestSearchDotCadence::test_all_animation_users_share_one_constant);
        c.test("test_animation_cell_sequence_matches_simulation", &TestSearchDotCadence::test_animation_cell_sequence_matches_simulation);
        c.test("test_both_wait_masks_occur_in_the_sequence", &TestSearchDotCadence::test_both_wait_masks_occur_in_the_sequence);
        c.test("test_wait_masks_are_disjoint", &TestSearchDotCadence::test_wait_masks_are_disjoint);
        c.test(
            "test_steady_cadence_alternates_between_five_and_eleven_steps",
            &TestSearchDotCadence::test_steady_cadence_alternates_between_five_and_eleven_steps);
        c.test("test_first_dot_depends_on_starting_phase", &TestSearchDotCadence::test_first_dot_depends_on_starting_phase);
        c.test(
            "test_total_duration_is_between_seven_and_ten_seconds",
            &TestSearchDotCadence::test_total_duration_is_between_seven_and_ten_seconds);
        c.test("test_delays_seconds_matches_step_counts", &TestSearchDotCadence::test_delays_seconds_matches_step_counts);
        c.test("test_phase_is_wrapped_safely", &TestSearchDotCadence::test_phase_is_wrapped_safely);
        c.test(
            "test_phase_at_advances_one_step_per_animation_step",
            &TestSearchDotCadence::test_phase_at_advances_one_step_per_animation_step);
        c.test("test_city_dot_delay_matches_measurement", &TestSearchDotCadence::test_city_dot_delay_matches_measurement);
        c.test("test_search_dot_delay_differs_per_city", &TestSearchDotCadence::test_search_dot_delay_differs_per_city);
        c.test(
            "test_the_step_per_variable_position_is_the_measured_slope",
            &TestSearchDotCadence::test_the_step_per_variable_position_is_the_measured_slope);
        c.test("test_the_castle_has_no_entry_but_still_a_delay", &TestSearchDotCadence::test_the_castle_has_no_entry_but_still_a_delay);
        c.test("test_city_is_faster_than_world_map", &TestSearchDotCadence::test_city_is_faster_than_world_map);
    });

}  // namespace ddd
