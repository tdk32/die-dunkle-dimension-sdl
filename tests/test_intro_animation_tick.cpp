// Uebersetzt aus tests/test_intro_animation_tick.gd
#include "tests/suite.h"

#include "game/boot/original_intro_catalog.h"
#include "game/boot/original_intro_phase.h"
#include "game/boot/original_intro_scroller.h"
#include "game/boot/original_intro_sparkle_star.h"
#include "game/boot/original_intro_twinkle_star.h"
#include "game/core/original_timing.h"

namespace ddd {

// Zeitbasis der Intro-Animationen, gegen die Messungen in
// docs/original_intro_animation_tick_measurement.md.
//
// Kernpunkt: der Intro-Takt haengt an KEINEM Interrupt. Der GDG-Logo-
// Bildschirm laeuft in der Polling-Hauptschleife $3C2D (per SYS15391 aus
// ddd.dbas.prg Zeile 100); ein Zaehler-Tick ist ein Schleifendurchlauf.
// Diese Suite haelt fest, dass die Intro-Werte aus dieser gemessenen
// Schleifendauer abgeleitet sind und nicht wieder auf eine Jiffy-Annahme
// zurueckfallen.
class TestIntroAnimationTick : public McpTestSuite {
    DDD_CLASS(TestIntroAnimationTick, McpTestSuite)
public:
    String suite_name() override;
    void test_loop_tick_is_measured_cycle_count();
    void test_loop_tick_is_not_a_jiffy();
    void test_twinkle_star_interval_is_twelve_ticks();
    void test_twinkle_star_full_cycle();
    void test_overlay_color_cycle_is_thirteen_ticks();
    void test_ring_shimmer_is_seven_ticks();
    void test_scroll_speed_is_one_pixel_per_tick();
    void test_color_moves_eight_times_faster_than_text();
    void test_reveal_step_is_measured_basic_wait_loop();
    void test_reveal_sequence_total_duration();
    void test_g64_scroll_speed_lies_inside_the_measured_window();
    void test_g64_scroll_speed_is_two_pixels_per_measured_bit();
    void test_g64_scroll_speed_is_not_our_editions_rate();
    void test_g64_sparkle_phase_is_fourteen_scroll_bits();
    void test_g64_sparkle_cycle_matches_the_observed_jiffy_step();
};

String TestIntroAnimationTick::suite_name() {
    return "intro_animation_tick"_s;
}

// --- Die gemessene Schleifendauer ---

// Live in VICE gemessen: zwei Fenster, 6.255 Durchlaeufe, 128.491.272 Zyklen.
void TestIntroAnimationTick::test_loop_tick_is_measured_cycle_count() {
    assert_true(
        is_equal_approx(OriginalTiming::INTRO_LOOP_CYCLES, 20542.2),
        "gemessen sind 20.542,2 Zyklen je Durchlauf, war %f"_s % OriginalTiming::INTRO_LOOP_CYCLES);
    assert_true(
        absf(OriginalTiming::INTRO_LOOP_SECONDS - 0.020850) < 0.000005,
        "20.542,2 / 985.248,4 Hz sind 0,020850 s, war %f"_s % OriginalTiming::INTRO_LOOP_SECONDS);
}

// Der Intro-Tick ist ausdruecklich NICHT der Jiffy-Takt -- er ist 1,251
// Jiffies lang. Bis 2026-08-09 wurden beide gleichgesetzt.
void TestIntroAnimationTick::test_loop_tick_is_not_a_jiffy() {
    double ticks_per_jiffy = OriginalTiming::INTRO_LOOP_SECONDS / OriginalTiming::JIFFY_SECONDS;
    assert_true(absf(ticks_per_jiffy - 1.251) < 0.001, "ein Durchlauf sind 1,251 Jiffies, war %f"_s % ticks_per_jiffy);
    assert_false(is_equal_approx(OriginalTiming::INTRO_LOOP_SECONDS, OriginalTiming::JIFFY_SECONDS));
}

// --- Die abgeleiteten Intervalle ---

// $4FF8, Reload 12 -> Routine $3A25 (Zwinkerstern).
void TestIntroAnimationTick::test_twinkle_star_interval_is_twelve_ticks() {
    assert_true(is_equal_approx(OriginalIntroTwinkleStar::TICK_INTERVAL_SEC, 12.0 * OriginalTiming::INTRO_LOOP_SECONDS));
    assert_true(
        absf(OriginalIntroTwinkleStar::TICK_INTERVAL_SEC - 0.250) < 0.001,
        "12 Ticks sind 0,250 s, war %f"_s % OriginalIntroTwinkleStar::TICK_INTERVAL_SEC);
}

// Der volle Zwinkerzyklus sind 5 Schritte (4 Glyph-Stufen + Loeschen).
void TestIntroAnimationTick::test_twinkle_star_full_cycle() {
    double cycle = 5.0 * OriginalIntroTwinkleStar::TICK_INTERVAL_SEC;
    assert_true(absf(cycle - 1.251) < 0.002, "voller Zyklus 1,251 s, war %f"_s % cycle);
}

// $4FF7, Reload 13 -> Routine $3909 (Dreieck-Sprite-Farbrotation).
void TestIntroAnimationTick::test_overlay_color_cycle_is_thirteen_ticks() {
    Ref<OriginalIntroPhase> phase = make<OriginalIntroPhase>();
    assert_true(is_equal_approx(phase->overlay_color_cycle_interval_sec, 13.0 * OriginalTiming::INTRO_LOOP_SECONDS));
    assert_true(
        absf(phase->overlay_color_cycle_interval_sec - 0.271) < 0.001,
        "13 Ticks sind 0,271 s, war %f"_s % phase->overlay_color_cycle_interval_sec);
}

// $4FFA, Reload 7 -> Routine $3B6A (Ring-Farbwelle). Der Zaehlerwert war
// schon vorher richtig geraten, die Zeitbasis nicht.
void TestIntroAnimationTick::test_ring_shimmer_is_seven_ticks() {
    Ref<OriginalIntroPhase> phase = make<OriginalIntroPhase>();
    assert_true(is_equal_approx(phase->ring_logo_interval_sec, 7.0 * OriginalTiming::INTRO_LOOP_SECONDS));
    assert_true(absf(phase->ring_logo_interval_sec - 0.146) < 0.001, "7 Ticks sind 0,146 s, war %f"_s % phase->ring_logo_interval_sec);
}

// Routine $3810 schiebt jeden Durchlauf um genau ein Pixel -- die
// Scrollgeschwindigkeit ist damit direkt der Kehrwert der Schleifendauer.
void TestIntroAnimationTick::test_scroll_speed_is_one_pixel_per_tick() {
    Ref<OriginalIntroPhase> phase = make<OriginalIntroPhase>();
    assert_true(is_equal_approx(phase->scroll_pixels_per_second, 1.0 / OriginalTiming::INTRO_LOOP_SECONDS));
    assert_true(
        absf(phase->scroll_pixels_per_second - 47.96) < 0.01,
        "1 px je 20,85 ms sind 47,96 px/s, war %f"_s % phase->scroll_pixels_per_second);
}

// Die Farb-RAM-Zeile wandert eine ganze Bildschirmspalte (8 px) je
// Durchlauf, der Text nur ein Pixel -- Faktor 8, disassemblat-belegt.
void TestIntroAnimationTick::test_color_moves_eight_times_faster_than_text() {
    Ref<OriginalIntroPhase> phase = make<OriginalIntroPhase>();
    double color_pixels_per_second = 8.0 / OriginalTiming::INTRO_LOOP_SECONDS;
    assert_true(is_equal_approx(color_pixels_per_second, 8.0 * phase->scroll_pixels_per_second));
}

// --- Die BASIC-Warteschleife der Enthuellung (anderer Mechanismus) ---

// ddd.intr.prg Zeile 6: `FORJ=0TO99:NEXTJ,I`. Im nackten VICE-BASIC gemessen,
// 12 Schritte = 139 Jiffies (2026-08-30, dreimal identisch, mit der
// Variablenreihenfolge des Originals -- siehe Nr. 238; die Messung von
// 2026-08-09 ergab 140). Das ist KEIN Schleifentick, sondern eine
// BASIC-Warteschleife -- deshalb an JIFFY_SECONDS, nicht INTRO_LOOP_SECONDS.
void TestIntroAnimationTick::test_reveal_step_is_measured_basic_wait_loop() {
    Ref<OriginalIntroPhase> phase = make<OriginalIntroPhase>();
    assert_true(is_equal_approx(phase->reveal_sequence_frame_interval_sec, 139.0 / 12.0 * OriginalTiming::JIFFY_SECONDS));
    assert_true(
        absf(phase->reveal_sequence_frame_interval_sec - 0.19306) < 0.0001,
        "139/12 Jiffies sind 0,193 s, war %f"_s % phase->reveal_sequence_frame_interval_sec);
}

// Die 12 Schritte zusammen sind die Gesamtdauer der Enthuellung.
void TestIntroAnimationTick::test_reveal_sequence_total_duration() {
    Ref<OriginalIntroPhase> phase = make<OriginalIntroPhase>();
    double total = 12.0 * phase->reveal_sequence_frame_interval_sec;
    assert_true(absf(total - 2.317) < 0.002, "139 Jiffies sind 2,317 s, war %f"_s % total);
}

// --- Die Laufschrift der G64-Auflage (anderer Mechanismus, andere Engine) ---

// Am 2026-08-20 live gemessen: zehn Fenster ueber zwei Emulatorsitzungen
// ergaben 128,94 bis 130,25 px/s, Gesamtmittel 129,46. Der Test bindet den
// Katalogwert an dieses Messfenster, nicht an eine eingefrorene
// Nachkommastelle.
void TestIntroAnimationTick::test_g64_scroll_speed_lies_inside_the_measured_window() {
    double speed = OriginalTiming::G64_INTRO_SCROLL_PIXELS_PER_SECOND;
    assert_true(speed > 128.9 && speed < 130.3, "gemessenes Fenster 128,94-130,25 px/s, war %f"_s % speed);
    assert_true(
        is_equal_approx(OriginalIntroCatalog::G64_TITLE_PICTURE_SCROLL_PIXELS_PER_SECOND, speed),
        "der Katalog muss die gemessene Konstante benutzen, keine eigene Kopie"_s);
}

// Ein Schiebeschritt ist ein Bit der X-expandierten Sprites, also zwei
// Bildschirmpixel -- die Rate ist damit vollstaendig aus der gemessenen
// Zyklenzahl je Bit bestimmt.
void TestIntroAnimationTick::test_g64_scroll_speed_is_two_pixels_per_measured_bit() {
    double expected = 2.0 * OriginalTiming::PAL_CLOCK_HERTZ / OriginalTiming::G64_INTRO_SCROLL_CYCLES_PER_BIT;
    assert_true(is_equal_approx(OriginalTiming::G64_INTRO_SCROLL_PIXELS_PER_SECOND, expected));
    // 9 Bit je Zeichen ($10FE laedt $0FFF mit 9) sind 18 Pixel -- genau der
    // Zeichenvorschub, mit dem der Scroller die G64-Laufschrift zeichnet.
    Int advance = 8 * OriginalIntroScroller::G64_GLYPH_HORIZONTAL_SCALE + OriginalIntroScroller::G64_GLYPH_SPACING;
    assert_eq(advance, 18);
    double chars_per_second = OriginalTiming::G64_INTRO_SCROLL_PIXELS_PER_SECOND / double(advance);
    assert_true(absf(chars_per_second - 7.19) < 0.02, "18 px je Zeichen ergeben 7,19 Zeichen/s, war %f"_s % chars_per_second);
}

// Der bis zum 2026-08-20 uebernommene Naeherungswert war die Rate UNSERER
// Auflage. Beide Zahlen muessen sich deutlich unterscheiden, sonst ist die
// Naeherung stillschweigend zurueckgekehrt.
void TestIntroAnimationTick::test_g64_scroll_speed_is_not_our_editions_rate() {
    double ours = 1.0 / OriginalTiming::INTRO_LOOP_SECONDS;
    double ratio = OriginalTiming::G64_INTRO_SCROLL_PIXELS_PER_SECOND / ours;
    assert_true(absf(ratio - 2.699) < 0.01, "die G64 scrollt 2,70x so schnell, war %f"_s % ratio);
}

// --- Der Funkelstern der G64 haengt an derselben Schleife ---

// Der Vorteiler $0EBF wird mit 28 Schleifendurchlaeufen geladen, das sind
// 14 Bitschritte der Laufschrift -- der Takt des Sterns ist also KEIN
// eigener Messwert, sondern folgt aus dem der Laufschrift.
void TestIntroAnimationTick::test_g64_sparkle_phase_is_fourteen_scroll_bits() {
    double expected = 14.0 * OriginalTiming::G64_STARFIELD_SCROLL_CYCLES_PER_BIT / OriginalTiming::PAL_CLOCK_HERTZ;
    assert_true(is_equal_approx(OriginalTiming::G64_SPARKLE_PHASE_SECONDS, expected));
    assert_eq(OriginalTiming::G64_SPARKLE_PHASE_LOOPS, 28);
    assert_true(
        absf(OriginalTiming::G64_SPARKLE_PHASE_SECONDS - 0.2134) < 0.0005,
        "28 Durchlaeufe sind 0,2134 s, war %f"_s % OriginalTiming::G64_SPARKLE_PHASE_SECONDS);
}

// Zehn Phasen ergeben einen Auftritt. Gegenprobe: im Original lagen 29 Auftritte
// im Mittel 107 Bilder auseinander, die Jiffy-Uhr rueckte dabei um 227 vor.
void TestIntroAnimationTick::test_g64_sparkle_cycle_matches_the_observed_jiffy_step() {
    double cycle = OriginalTiming::G64_SPARKLE_CYCLE_SECONDS;
    assert_eq(OriginalTiming::G64_SPARKLE_PHASES, 10);
    assert_true(is_equal_approx(cycle, 10.0 * OriginalTiming::G64_SPARKLE_PHASE_SECONDS));
    assert_true(absf(cycle * 50.125 - 107.0) < 0.5, "107 Bilder je Auftritt, gerechnet %f"_s % (cycle * 50.125));
    double jiffy_steps = cycle * OriginalIntroSparkleStar::JIFFY_HERTZ;
    assert_true(absf(jiffy_steps - 227.0) < 1.0, "live beobachtet: 226 bis 229 Jiffies je Auftritt, gerechnet %f"_s % jiffy_steps);
}

static const ClassBinder<TestIntroAnimationTick> binder_TestIntroAnimationTick(
    "TestIntroAnimationTick", "res://tests/test_intro_animation_tick.gd", [](ClassInfo& c) {
        c.test("test_loop_tick_is_measured_cycle_count", &TestIntroAnimationTick::test_loop_tick_is_measured_cycle_count);
        c.test("test_loop_tick_is_not_a_jiffy", &TestIntroAnimationTick::test_loop_tick_is_not_a_jiffy);
        c.test("test_twinkle_star_interval_is_twelve_ticks", &TestIntroAnimationTick::test_twinkle_star_interval_is_twelve_ticks);
        c.test("test_twinkle_star_full_cycle", &TestIntroAnimationTick::test_twinkle_star_full_cycle);
        c.test("test_overlay_color_cycle_is_thirteen_ticks", &TestIntroAnimationTick::test_overlay_color_cycle_is_thirteen_ticks);
        c.test("test_ring_shimmer_is_seven_ticks", &TestIntroAnimationTick::test_ring_shimmer_is_seven_ticks);
        c.test("test_scroll_speed_is_one_pixel_per_tick", &TestIntroAnimationTick::test_scroll_speed_is_one_pixel_per_tick);
        c.test("test_color_moves_eight_times_faster_than_text", &TestIntroAnimationTick::test_color_moves_eight_times_faster_than_text);
        c.test("test_reveal_step_is_measured_basic_wait_loop", &TestIntroAnimationTick::test_reveal_step_is_measured_basic_wait_loop);
        c.test("test_reveal_sequence_total_duration", &TestIntroAnimationTick::test_reveal_sequence_total_duration);
        c.test(
            "test_g64_scroll_speed_lies_inside_the_measured_window",
            &TestIntroAnimationTick::test_g64_scroll_speed_lies_inside_the_measured_window);
        c.test(
            "test_g64_scroll_speed_is_two_pixels_per_measured_bit",
            &TestIntroAnimationTick::test_g64_scroll_speed_is_two_pixels_per_measured_bit);
        c.test("test_g64_scroll_speed_is_not_our_editions_rate", &TestIntroAnimationTick::test_g64_scroll_speed_is_not_our_editions_rate);
        c.test("test_g64_sparkle_phase_is_fourteen_scroll_bits", &TestIntroAnimationTick::test_g64_sparkle_phase_is_fourteen_scroll_bits);
        c.test(
            "test_g64_sparkle_cycle_matches_the_observed_jiffy_step",
            &TestIntroAnimationTick::test_g64_sparkle_cycle_matches_the_observed_jiffy_step);
    });

}  // namespace ddd
