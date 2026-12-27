// Uebersetzt aus tests/test_sid_effect_renderer.gd
#include "tests/suite.h"

#include "game/audio/original_sound_effect_catalog.h"
#include "game/audio/sid_effect_render_result.h"
#include "game/audio/sid_effect_renderer.h"
#include "game/audio/sid_envelope_generator.h"
#include "game/audio/sid_envelope_table.h"
#include "game/audio/sid_expression_evaluator.h"
#include "game/audio/sound_effect_event_catalog.h"

namespace ddd {

// Prueft die Effektsynthese (Stufe A3 des Audiokapitels): Huellkurventabelle,
// Ausdrucksauswertung und den Renderer, jeweils gegen die in
// docs/original_sound_effect_analysis.md belegten Originalzeilen.
//
// Leitgedanke der Auswahl: nicht 243 Stellen oberflaechlich, sondern die
// Stellen mit den meisten Aufrufen gruendlich -- die drei Kampfunterroutinen
// (twna Z. 590/591/592, wortgleich kopiert nach twnm/twnp Z. 30050/30052/30054)
// und die zwei sauber gemessenen Sweeps. Dazu ein Rundumschlag, der alle 243
// Stellen einmal rendert, damit eine neue Katalogfassung nicht unbemerkt eine
// Stelle unrenderbar macht.
class TestSidEffectRenderer : public McpTestSuite {
    DDD_CLASS(TestSidEffectRenderer, McpTestSuite)
public:
    inline static const String CATALOG_PATH = "res://data/audio/original_sound_effects.json"_s;
    // Die drei zentralen Kampfunterroutinen der Weltkarte, mit ihrer
    // Originalzeile zur Nachpruefung.
    inline static const String HIT_EFFECT = "twna_l590"_s;        // SYS6041:POKES+5,86:POKES+1,99:POKES+4,129
    inline static const String MAGIC_EFFECT = "twna_l591"_s;      // SYS6041:POKES+5,8:POKES+1,40+FNR(50):POKES+4,21
    inline static const String LOW_NOISE_EFFECT = "twna_l592"_s;  // SYS6041:POKES+5,41:POKES+1,20+FNR(20):POKES+4,129
    inline static const String FLIGHT_SWEEP = "twna_l150"_s;      // FORI=5TO50:POKES+1,I:NEXT
    inline static const String SPELL_SWEEP = "twna_l345"_s;       // Zauber GEWANDTHEIT, twna Z. 342/345
    // Der Wandstoss im Ego-3D-Dungeon: die einzige Stelle mit einer gemessenen
    // Einzelanweisung als Wartezeit (twnm/twnp Z. 30053).
    inline static const String WALL_BUMP = "twnm_l30053"_s;
    // --- Pegelkalibrierung gegen die Live-Messung --------------------------------

    // Spitzenpegel EINER Stimme bei voller Huellkurve, in Prozent der
    // Vollaussteuerung -- gemessen an parade2.wav (siehe
    // docs/original_step_sound_live_measurement.md).
    static constexpr double MEASURED_SINGLE_VOICE_PEAK_PERCENT = 11.26;
    // --- Das Rauschregister laeuft weiter -----------------------------------------

    // Der Schrittklang der Weltkarte: 14 ms Rauschen, in denen das
    // Schieberegister rund 40-mal schiebt (twna Z. 584,
    // `SYS6041:POKES+5,16:POKES+1,12:POKES+4,129`).
    inline static const String STEP_EFFECT = "twna_l584"_s;
    // --- Klangfolgen ueber mehrere Zeilen ----------------------------------------

    // Der Heilerklang: Z. 1034 setzt Huellkurve und Gate beider Stimmen, Z. 1035
    // faehrt die Tonhoehe hoch, Z. 1036 nimmt die Gates zurueck.
    inline static const String SEQUENCE_HEAD = "twnd_l1034"_s;
    inline static const String SEQUENCE_RAMP = "twnd_l1035"_s;
    // --- Verschachtelte Schleifen (`NEXT J,I`) ------------------------------------

    // twna Z. 369 (FLAMMENSPUR): `FORI=1TO5:FORJ=3TO99STEP3:POKES+1,J:NEXTJ,I`.
    // Ein `NEXT` schliesst zwei Schleifen. Die AEUSSERE fuehrt die Zeit -- die
    // A2-Messung hat einen vollen Durchlauf von ihr gemessen, also die ganze
    // innere Schleife --, die INNERE fuehrt die Tonhoehe.
    inline static const String NESTED_RAMP = "twna_l369"_s;
    // twna Z. 377 (TODESBLITZ): dort haengen die inneren Grenzen an der aeusseren
    // Variablen (`FORJ=ITOI+30`), die Rampe wandert also mit.
    inline static const String NESTED_RELATIVE = "twna_l377"_s;

    String suite_name() override;
    Ref<OriginalSoundEffectCatalog> _catalog();
    Ref<SidEffectRenderer> _renderer(Int seed_value = 12345);
    Ref<SidEffectRenderResult> _render(String effect_id, Int seed_value = 12345);
    void test_attack_times_match_the_sid_datasheet();
    void test_decay_is_derived_and_lands_on_the_datasheet_ratio();
    void test_sustain_nibble_mirrors_into_both_halves();
    void test_envelope_generator_rises_then_falls_to_silence();
    void test_expression_evaluator_handles_the_forms_used_in_the_drivers();
    void test_fnr_matches_the_original_definition();
    void test_unknown_variable_is_an_error_not_a_silent_zero();
    void test_random_with_the_jiffy_clock_is_evaluable();
    void test_jiffy_clock_outside_a_random_call_stays_an_error();
    void test_hit_subroutine_renders_high_noise_with_the_original_envelope();
    void test_magic_subroutine_is_ring_modulated_triangle();
    void test_low_noise_subroutine_stays_inside_the_original_random_range();
    void test_flight_sweep_rings_on_after_the_measured_ramp();
    void test_spell_sweep_couples_sound_and_screen_flash();
    void test_continuation_lines_are_silent_without_being_an_error();
    void test_rendered_stream_is_sixteen_bit_mono();
    void test_rendered_signal_stays_within_the_measured_level_band();
    void test_every_catalog_effect_renders_without_error();
    void test_catalog_exposes_the_central_subroutines_by_caller_count();
    double _peak_percent(Ref<AudioStreamWAV> stream, double seconds);
    void test_single_voice_peak_matches_the_live_measurement();
    void test_all_waveforms_share_one_level();
    void test_step_attack_matches_the_measured_rise_time();
    void test_encounter_start_sounds_despite_being_gated_off_at_line_end();
    void test_encounter_start_ramps_its_two_voices_in_opposite_directions();
    void test_ring_modulated_triangle_stays_at_the_carrier_frequency();
    Dictionary _effect(String effect_id);
    void test_noise_phase_carries_from_one_effect_to_the_next();
    void test_a_fresh_renderer_reproduces_the_same_noise();
    void test_a_voice_without_noise_leaves_the_register_alone();
    void test_a_sound_split_over_two_lines_needs_the_whole_sequence();
    void test_the_catalog_carries_the_sequences();
    void test_a_trailing_reset_does_not_start_a_new_sound();
    void test_a_trailing_reset_ends_the_sound_with_its_ramp();
    Dictionary _sweep_of(String effect_id);
    void test_the_catalog_separates_the_inner_loop();
    void test_a_nested_ramp_produces_the_inner_values();
    void test_inner_bounds_may_depend_on_the_outer_variable();
    void test_a_trailing_delay_loop_is_not_an_inner_ramp();
    void test_a_reset_in_the_loop_body_strikes_every_pass();
    void test_the_magic_bomb_flashes_nine_times();
    void test_an_enemy_spell_lights_the_screen_until_it_is_decided();
    void test_the_hold_after_a_strike_is_rolled_per_pass();
    void test_the_border_flash_of_a_strike_is_short();
    Ref<SidEffectRenderResult> _render_seeded(String effect_id);
    Int _count_strikes(Ref<AudioStreamWAV> stream);
    void test_a_toggling_basic_variable_carries_across_lines_and_iterations();
    void test_the_same_toggle_appears_in_the_skull_keep_with_other_numbers();
    void test_an_unresolvable_assignment_leaves_the_variable_unknown();
    void test_a_loop_split_over_two_lines_is_read_as_one_loop();
    void test_the_join_rule_still_guards_against_unmeasured_loops();
    void test_the_waveform_chosen_while_gating_off_still_sounds();
    void test_the_test_bit_keeps_the_voice_silent_until_it_is_released();
    void test_clearing_the_control_byte_does_not_take_the_waveform_away();
    void test_wall_bump_flash_lasts_as_long_as_the_whole_line();
    void test_an_unmeasured_assignment_still_costs_no_time();
    Array _sequence(Ref<OriginalSoundEffectCatalog> catalog, String effect_id);
    Dictionary _voice_summary(Ref<SidEffectRenderResult> result, Int voice);
    void test_a_wait_loop_holds_the_gate_until_its_measured_end();
    void test_a_gate_set_again_in_the_same_instant_is_no_release();
    void test_an_explicit_gate_off_releases_from_the_decay();
    void test_an_empty_loop_does_not_take_the_place_of_the_next_ramp();
};

String TestSidEffectRenderer::suite_name() {
    return "sid_effect_renderer"_s;
}

Ref<OriginalSoundEffectCatalog> TestSidEffectRenderer::_catalog() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file(CATALOG_PATH), "Klangkatalog laedt nicht: %s"_s % catalog->last_error);
    return catalog;
}

Ref<SidEffectRenderer> TestSidEffectRenderer::_renderer(Int seed_value) {
    Ref<SidEffectRenderer> renderer = make<SidEffectRenderer>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    renderer->set_rng(rng);
    return renderer;
}

Ref<SidEffectRenderResult> TestSidEffectRenderer::_render(String effect_id, Int seed_value) {
    Ref<OriginalSoundEffectCatalog> catalog = _catalog();
    assert_true(catalog->has_effect(effect_id), "Klangstelle fehlt im Katalog: %s"_s % effect_id);
    return _renderer(seed_value)->render(catalog->get_effect(effect_id));
}

// --- Huellkurventabelle ------------------------------------------------------

// Datenblattwerte des 6581 (dort auf 1 MHz und ganze Millisekunden gerundet):
// Attack 0 = 2 ms, Attack 9 = 250 ms, Attack 15 = 8 s. Mit dem PAL-Takt
// 985248 Hz liegen die Werte rund 1,5 % darueber -- genau das muss
// herauskommen, wenn die Tabelle nachgeschlagen und nicht geschaetzt ist.
void TestSidEffectRenderer::test_attack_times_match_the_sid_datasheet() {
    assert_true(
        absf(SidEnvelopeTable::attack_seconds(0) - 0.00234) < 0.0002,
        "Attack 0 soll rund 2,3 ms sein, ist %f"_s % SidEnvelopeTable::attack_seconds(0));
    assert_true(
        absf(SidEnvelopeTable::attack_seconds(9) - 0.2538) < 0.005,
        "Attack 9 soll rund 254 ms sein, ist %f"_s % SidEnvelopeTable::attack_seconds(9));
    assert_true(
        absf(SidEnvelopeTable::attack_seconds(15) - 8.12) < 0.1,
        "Attack 15 soll rund 8,1 s sein, ist %f"_s % SidEnvelopeTable::attack_seconds(15));
}

// Das Datenblatt gibt Decay/Release als exakt dreifache Attackzeit an. Diese
// Zahl wird hier NICHT eingetragen, sondern faellt aus dem Exponentialmodell
// heraus: 756 Ratenschritte gegen 256 beim Attack.
void TestSidEffectRenderer::test_decay_is_derived_and_lands_on_the_datasheet_ratio() {
    Int steps = SidEnvelopeTable::decay_rate_steps(SidEnvelopeTable::PEAK_LEVEL, 0);
    assert_eq(steps, 756, "Abfall von 255 auf 0 soll 756 Ratenschritte kosten"_s);
    double ratio = double(steps) / double(SidEnvelopeTable::ATTACK_STEPS);
    assert_true(absf(ratio - 3.0) < 0.1, "Verhaeltnis Decay zu Attack soll rund 3 sein, ist %f"_s % ratio);
}

void TestSidEffectRenderer::test_sustain_nibble_mirrors_into_both_halves() {
    assert_eq(SidEnvelopeTable::sustain_level(0), 0);
    assert_eq(SidEnvelopeTable::sustain_level(15), 255, "Sustain 15 ist der volle Anschlagspegel"_s);
    assert_eq(SidEnvelopeTable::sustain_level(8), 136);
}

void TestSidEffectRenderer::test_envelope_generator_rises_then_falls_to_silence() {
    Ref<SidEnvelopeGenerator> envelope = make<SidEnvelopeGenerator>();
    // POKES+5,86 aus twna Z. 590: Attack 5, Decay 6, Sustain/Release 0.
    envelope->configure_from_registers(86, 0);
    double attack_time = SidEnvelopeTable::attack_seconds(5);
    assert_true(envelope->level_at(attack_time * 0.5) < 0.9, "auf halbem Attackweg noch nicht am Anschlag"_s);
    assert_true(envelope->level_at(attack_time) > 0.95, "am Ende des Attack am Anschlag"_s);
    double total = envelope->natural_duration_seconds();
    assert_true(envelope->level_at(total + 0.01) < 0.01, "nach Attack+Decay verstummt"_s);
    assert_true(envelope->is_finished());
}

// --- Ausdruecke --------------------------------------------------------------

void TestSidEffectRenderer::test_expression_evaluator_handles_the_forms_used_in_the_drivers() {
    Ref<SidExpressionEvaluator> evaluator = make<SidExpressionEvaluator>();
    assert_eq(evaluator->evaluate_register("99"_s), 99);
    assert_eq(evaluator->evaluate_register("153-I"_s, dict({{"I"_s, 3}})), 150);
    assert_eq(evaluator->evaluate_register("K*8"_s, dict({{"K"_s, 10}})), 80);
    assert_eq(evaluator->evaluate_register("30+I*20"_s, dict({{"I"_s, 2}})), 70, "Punkt vor Strich wie in BASIC"_s);
    // `.` ist die C64-Kurzform fuer 0 -- POKE53281,. schaltet auf Schwarz.
    assert_eq(evaluator->evaluate_register("."_s), 0);
}

// DEFFNR(X)=INT(X*RND(TI)+1) steht in twna Z. 473 und twnm/twnp Z. 11004 --
// der Wertebereich ist also 1..X, nicht 0..X-1.
void TestSidEffectRenderer::test_fnr_matches_the_original_definition() {
    Ref<SidExpressionEvaluator> evaluator = make<SidExpressionEvaluator>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(7);
    Int lowest = 999;
    Int highest = -1;
    for (Int _index = 0; _index < 200; ++_index) {
        Int value = evaluator->evaluate_register("40+FNR(50)"_s, Dictionary(), rng);
        lowest = mini(lowest, value);
        highest = maxi(highest, value);
    }
    assert_true(lowest >= 41, "40+FNR(50) darf nicht unter 41 liegen, war %d"_s % lowest);
    assert_true(highest <= 90, "40+FNR(50) darf nicht ueber 90 liegen, war %d"_s % highest);
}

// Eine still zu 0 ausgewertete Variable erzeugt einen lautlosen Effekt, den
// niemand als Fehler bemerkt -- deshalb muss sie als Fehler auffallen.
void TestSidEffectRenderer::test_unknown_variable_is_an_error_not_a_silent_zero() {
    Ref<SidExpressionEvaluator> evaluator = make<SidExpressionEvaluator>();
    assert_eq(evaluator->evaluate_register("Q+1"_s), -1);
    assert_true(evaluator->last_error.contains("Q"_s), "Fehlermeldung soll den Namen nennen"_s);
}

// `RND(TI)` ist die haeufigste Wuerfelform der Treiber nach FNR -- die
// Jiffy-Uhr sagt dort nur "wuerfle neu". Solange sie ein unbekannter Name war,
// wurde der GANZE Ausdruck unauswertbar: kein Frequenzschritt, Klang bei 0 Hz,
// und hoerbar blieb er trotzdem, weil die Huellkurve stand.
void TestSidEffectRenderer::test_random_with_the_jiffy_clock_is_evaluable() {
    Ref<SidExpressionEvaluator> evaluator = make<SidExpressionEvaluator>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(11);
    Int lowest = 999;
    Int highest = -1;
    for (Int _index = 0; _index < 200; ++_index) {
        // twno Z. 6220, die Lava der Feuerburg.
        Int value = evaluator->evaluate_register("130*RND(TI)"_s, Dictionary(), rng);
        lowest = mini(lowest, value);
        highest = maxi(highest, value);
    }
    assert_true(lowest >= 0 && highest <= 130, "130*RND(TI) liegt in 0..130, war %d..%d"_s % array({lowest, highest}));
    assert_true(highest > 100, "der obere Rand soll auch erreicht werden, hoechstens %d"_s % highest);
    // twnc Z. 1080, das Training.
    assert_true(evaluator->evaluate_register("50+30*RND(TI)"_s, Dictionary(), rng) >= 50);
}

// Nur IM Argument von RND ist die Jiffy-Uhr ein gueltiger Name. Anderswo waere
// ihr Wert eine echte Groesse -- und die kennt dieser Auswerter nicht, also
// muss sie dort ein Fehler bleiben statt still zu 0 zu werden.
void TestSidEffectRenderer::test_jiffy_clock_outside_a_random_call_stays_an_error() {
    Ref<SidExpressionEvaluator> evaluator = make<SidExpressionEvaluator>();
    assert_eq(evaluator->evaluate_register("TI/60"_s), -1);
    assert_true(evaluator->last_error.contains("TI"_s));
}

// --- Die drei zentralen Kampfunterroutinen -----------------------------------

// twna Z. 590 (und wortgleich twnm/twnp Z. 30050):
// SYS6041:POKES+5,86:POKES+1,99:POKES+4,129:RETURN
// Steuerbyte 129 = $81 = Rauschen + Gate; Hi-Byte 99 -> 1488,34 Hz.
void TestSidEffectRenderer::test_hit_subroutine_renders_high_noise_with_the_original_envelope() {
    Ref<SidEffectRenderResult> result = _render(HIT_EFFECT);
    assert_false(result->has_errors(), "Renderfehler: %s"_s % ", "_s.join(result->errors));
    assert_true(result->is_audible(), "Trefferklang muss hoerbar sein"_s);
    assert_eq(result->voices.size(), 1, "nur Stimme 1 klingt"_s);
    Dictionary voice = result->voices[0];
    assert_eq(to_string(voice["waveform"_s]), "noise"_s);
    assert_eq(to_int(voice["attack"_s]), 5, "Hi-Nibble von 86"_s);
    assert_eq(to_int(voice["decay"_s]), 6, "Lo-Nibble von 86"_s);
    assert_true(
        absf(to_float(voice["frequency_hz"_s]) - 1488.34) < 0.5,
        "Hi-Byte 99 ergibt 1488,34 Hz, ist %f"_s % to_float(voice["frequency_hz"_s]));
    // Dauer = Attack(5) + Decay(6), Sustain 0 -> der Ton klingt von selbst aus.
    double expected = SidEnvelopeTable::attack_seconds(5) + SidEnvelopeTable::decay_seconds(6, 0);
    assert_true(
        absf(result->duration_seconds - expected) < 0.01, "Dauer soll %f s sein, ist %f s"_s % array({expected, result->duration_seconds}));
}

// twna Z. 591: Steuerbyte 21 = $15 = Dreieck + Ringmodulation + Gate.
// Ringmodulation nimmt das MSB von Stimme 3 -- und die steht still, weil kein
// Treiber ausser twnq je S+14..S+20 beschreibt und SYS6041 nur $D400-$D40D
// nullt. Der Renderer muss das als "triangle_ring" ausweisen, damit die
// Abweichung sichtbar bleibt.
void TestSidEffectRenderer::test_magic_subroutine_is_ring_modulated_triangle() {
    Ref<SidEffectRenderResult> result = _render(MAGIC_EFFECT);
    assert_false(result->has_errors(), "Renderfehler: %s"_s % ", "_s.join(result->errors));
    assert_true(result->is_audible());
    Dictionary voice = result->voices[0];
    assert_eq(to_int(voice["control_raw"_s]), 21);
    assert_true(truthy(voice["ring_modulation"_s]), "Steuerbyte 21 setzt Bit 2 (Ring)"_s);
    assert_eq(to_string(voice["waveform"_s]), "triangle_ring"_s);
    assert_eq(to_int(voice["attack"_s]), 0, "POKES+5,8 -> Attack 0"_s);
    assert_eq(to_int(voice["decay"_s]), 8);
}

// twna Z. 592: POKES+1,20+FNR(20) -> Hi-Byte 21..40, also 315,8..601,5 Hz.
void TestSidEffectRenderer::test_low_noise_subroutine_stays_inside_the_original_random_range() {
    Ref<OriginalSoundEffectCatalog> catalog = _catalog();
    Dictionary effect = catalog->get_effect(LOW_NOISE_EFFECT);
    double lowest = 99999.0;
    double highest = 0.0;
    for (Int seed_value = 0; seed_value < 40; ++seed_value) {
        Ref<SidEffectRenderResult> result = _renderer(seed_value)->render(effect);
        assert_false(result->has_errors(), "Renderfehler: %s"_s % ", "_s.join(result->errors));
        double frequency = to_float(result->voices[0]["frequency_hz"_s]);
        lowest = minf(lowest, frequency);
        highest = maxf(highest, frequency);
    }
    assert_true(
        lowest >= SidEffectRenderer::frequency_hz(21) - 0.5, "Hi-Byte darf nicht unter 21 fallen, tiefste Frequenz war %f Hz"_s % lowest);
    assert_true(
        highest <= SidEffectRenderer::frequency_hz(40) + 0.5,
        "Hi-Byte darf nicht ueber 40 steigen, hoechste Frequenz war %f Hz"_s % highest);
}

// --- Sweeps ------------------------------------------------------------------

// twna Z. 150: FORI=5TO50:POKES+1,I:NEXT -- 46 Durchlaeufe zu je 5,396 ms,
// gemessen im laufenden Treiber (Nr. 406). Die Frequenz springt
// stufig mit, sie wird NICHT interpoliert.
//
// Die 0,248 s sind die Dauer der RAMPE. Der Ton selbst ist laenger: POKES+5,10
// setzt Decay 10, also 1,50 s Ausklang auf der zuletzt erreichten Frequenz.
// Nach der Schleife folgt in Z. 150 kein zweiter SYS6041, der ihn abschneiden
// wuerde -- die Zeile druckt nur noch "-- DU FLIEHST --".
void TestSidEffectRenderer::test_flight_sweep_rings_on_after_the_measured_ramp() {
    Ref<SidEffectRenderResult> result = _render(FLIGHT_SWEEP);
    assert_false(result->has_errors(), "Renderfehler: %s"_s % ", "_s.join(result->errors));
    assert_true(absf(result->sweep_seconds - 0.2482) < 0.005, "Die Rampe dauert 0,2482 s, gerendert wurden %f s"_s % result->sweep_seconds);
    double expected = SidEnvelopeTable::attack_seconds(0) + SidEnvelopeTable::decay_seconds(10, 0);
    assert_true(
        absf(result->duration_seconds - expected) < 0.01,
        "Der Ton klingt bis %f s aus, gerendert wurden %f s"_s % array({expected, result->duration_seconds}));
    assert_true(
        result->duration_seconds > result->sweep_seconds * 4.0,
        "der Ausklang ist ein Vielfaches der Rampe -- wer nur die Rampe rendert, schneidet ihn ab"_s);
    assert_true(result->is_audible());
    Dictionary voice = result->voices[0];
    assert_eq(to_string(voice["waveform"_s]), "sawtooth"_s, "Steuerbyte 33 = $21 = Saegezahn + Gate"_s);
}

// twna Z. 345 ist der Beleg dafuer, dass Ton und Blitz EIN Ereignis sind:
// der Rumpf setzt abwechselnd Frequenz und Bildschirmfarbe.
// FORI=3TO150STEP3 -> 50 Durchlaeufe, je zwei Farbwechsel auf beiden
// Registern, also 200 Blitzschritte. Dauer 2,2236 s (Nr. 406).
void TestSidEffectRenderer::test_spell_sweep_couples_sound_and_screen_flash() {
    Ref<SidEffectRenderResult> result = _render(SPELL_SWEEP);
    assert_false(result->has_errors(), "Renderfehler: %s"_s % ", "_s.join(result->errors));
    assert_true(
        absf(result->sweep_seconds - 2.2236) < 0.02, "Die Blitzschleife dauert 2,2236 s, gerendert wurden %f s"_s % result->sweep_seconds);
    assert_true(result->duration_seconds >= result->sweep_seconds, "der Ton (Decay 11) reicht ueber die Schleife hinaus"_s);
    assert_eq(result->flash_steps.size(), 200, "50 Durchlaeufe zu je 4 Farbpokes"_s);
    Dictionary first = result->flash_steps[0];
    assert_eq(to_int(first["register"_s]), 53281, "erst der Hintergrund"_s);
    assert_eq(to_int(first["color_index"_s]), 3, "POKE53281,3"_s);
    Dictionary second = result->flash_steps[1];
    assert_eq(to_int(second["register"_s]), 53280, "dann der Rahmen"_s);
    assert_eq(to_int(second["color_index"_s]), 3);
    Dictionary third = result->flash_steps[2];
    assert_eq(to_int(third["color_index"_s]), 0, "und zurueck auf Schwarz"_s);
    // Die Blitze liegen innerhalb des Durchlaufs, nicht alle auf 0 s.
    assert_true(to_float(third["time_seconds"_s]) > 0.0, "der Ruecksprung auf Schwarz darf nicht auf 0 s liegen"_s);
    assert_true(to_float(result->flash_steps[199]["time_seconds"_s]) < result->sweep_seconds);
}

// --- Randfaelle und Rundumschlag ---------------------------------------------

// 86 der 243 Stellen sind Fortsetzungszeilen ohne Steuerbyte (`register_only`).
// Sie duerfen keinen Ton erzeugen -- und keinen Fehler, denn sie sind korrekt
// erfasst, nur eben fuer sich genommen stumm.
void TestSidEffectRenderer::test_continuation_lines_are_silent_without_being_an_error() {
    Ref<SidEffectRenderResult> result = _render("twnn_l5240"_s);
    assert_false(result->has_errors(), "Fortsetzungszeile ist kein Fehler"_s);
    assert_false(result->is_audible(), "ohne Gate darf nichts klingen"_s);
    assert_true(result->warnings.size() > 0, "der fehlende SYS6041 soll vermerkt sein"_s);
}

void TestSidEffectRenderer::test_rendered_stream_is_sixteen_bit_mono() {
    Ref<SidEffectRenderResult> result = _render(HIT_EFFECT);
    Ref<AudioStreamWAV> stream = result->stream;
    assert_true(stream != nullptr);
    assert_eq(stream->format, AudioStreamWAV::FORMAT_16_BITS);
    assert_eq(stream->mix_rate, SidEffectRenderer::SAMPLE_RATE);
    assert_false(stream->stereo);
    Int expected_samples = Int(roundf(result->duration_seconds * double(SidEffectRenderer::SAMPLE_RATE)));
    assert_eq(stream->data.size(), expected_samples * 2, "16 Bit mono = 2 Byte je Sample"_s);
}

// Zwei Schranken statt einer: unten faellt Stille auf, oben ein zu hoch
// gedrehter Pegel. Die obere Schranke hat einen Anlass -- VOICE_GAIN stand
// einmal auf 0,45 und war damit knapp sechsmal zu laut, ohne dass ein Test
// etwas gemerkt haette (siehe docs/original_step_sound_live_measurement.md).
// Am Original erreicht eine einzelne Stimme rund 10 % der Vollaussteuerung.
void TestSidEffectRenderer::test_rendered_signal_stays_within_the_measured_level_band() {
    Ref<SidEffectRenderResult> result = _render(HIT_EFFECT);
    PackedByteArray data = result->stream->data;
    Int peak = 0;
    for (Int index = 0, index_end = data.size(); index < index_end; index += 2) {
        peak = maxi(peak, absi(data.decode_s16(index)));
    }
    double percent = double(peak) / 32768.0 * 100.0;
    assert_gt(percent, 3.0, "ein Rauschstoss darf nicht in der Stille verschwinden (%.1f %%)"_s % percent);
    assert_true(percent < 25.0, "eine einzelne Stimme erreicht im Original rund 10 %% -- hier sind es %.1f %%"_s % percent);
}

// Rundumschlag: keine der 243 Stellen darf einen Renderfehler werfen. Damit
// faellt eine kuenftige Katalogaenderung (neue Ausdrucksform, neuer
// Registername) sofort auf, statt erst im Spiel als Stille.
void TestSidEffectRenderer::test_every_catalog_effect_renders_without_error() {
    Ref<OriginalSoundEffectCatalog> catalog = _catalog();
    Ref<SidEffectRenderer> renderer = _renderer();
    PackedStringArray failures;
    Int audible = 0;
    for (String effect_id : catalog->get_effect_ids()) {
        Ref<SidEffectRenderResult> result = renderer->render(catalog->get_effect(effect_id));
        if (result->has_errors()) {
            failures.append("%s: %s"_s % array({effect_id, ", "_s.join(result->errors)}));
        } else if (result->is_audible()) {
            audible += 1;
        }
    }
    assert_eq(failures.size(), 0, "nicht renderbare Klangstellen: %s"_s % ", "_s.join(failures));
    assert_gt(audible, 120, "es muessen deutlich mehr als 120 Stellen hoerbar sein, waren %d"_s % audible);
}

void TestSidEffectRenderer::test_catalog_exposes_the_central_subroutines_by_caller_count() {
    Ref<OriginalSoundEffectCatalog> catalog = _catalog();
    // 249 seit Nr. 519/520 (ausgerollte Aufrufer: Bombe, Gegnerzauber). 245 seit 2026-08-19: `twnf_l1114` und `twng_l1114` sind
    // dazugekommen -- Schleifenkoepfe ohne eigene SID-Poke.
    assert_eq(catalog->get_effect_count(), 249);
    TypedArray<Dictionary> subroutines = catalog->get_subroutines_by_caller_count(5);
    assert_gt(subroutines.size(), 0);
    Int previous = 999;
    for (Dictionary entry : subroutines) {
        Int callers = to_int(entry.get("caller_count"_s, 0));
        assert_true(callers <= previous, "nach Aufrufzahl absteigend sortiert"_s);
        previous = callers;
    }
}

double TestSidEffectRenderer::_peak_percent(Ref<AudioStreamWAV> stream, double seconds) {
    PackedByteArray data = stream->data;
    Int samples = mini(Int(seconds * double(stream->mix_rate)), data.size() / 2);
    Int peak = 0;
    for (Int index = 0, index_end = samples; index < index_end; ++index) {
        peak = maxi(peak, absi(data.decode_s16(index * 2)));
    }
    return double(peak) / 32768.0 * 100.0;
}

// Angelegt am Dreieck, nicht am Rauschen: ein Dreieck erreicht seine volle
// Auslenkung in jeder Periode, ein Rauschsignal nur zufaellig. Der Anker ist
// damit frei von Statistik.
void TestSidEffectRenderer::test_single_voice_peak_matches_the_live_measurement() {
    Ref<SidEffectRenderResult> result = _render(MAGIC_EFFECT);
    assert_true(result->is_audible());
    double measured = _peak_percent(result->stream, 0.05);
    assert_true(
        absf(measured - MEASURED_SINGLE_VOICE_PEAK_PERCENT) < 1.5,
        "eine Stimme soll rund %.1f %% Spitze erreichen (am Original gemessen), sind %.2f %%"_s
            % array({MEASURED_SINGLE_VOICE_PEAK_PERCENT, measured}));
}

// Der SID-Wandler spannt fuer ALLE Wellenformen denselben Bereich -- im
// Original erreichen Dreieck (11,26 %) und Rauschen (11,16 %) dieselbe
// Spitze. Deshalb gibt es genau EINEN gemeinsamen Pegelwert und keine
// Tabelle je Wellenform. Faellt dieser Test, hat jemand angefangen, einzelne
// Wellenformen nachzuregeln.
void TestSidEffectRenderer::test_all_waveforms_share_one_level() {
    double triangle = _peak_percent(_render(MAGIC_EFFECT)->stream, 0.05);
    double noise = _peak_percent(_render(HIT_EFFECT)->stream, 0.05);
    assert_true(
        absf(triangle - noise) / triangle < 0.25,
        "Dreieck %.2f %% und Rauschen %.2f %% duerfen nicht auseinanderlaufen"_s % array({triangle, noise}));
}

// Attack 1 = 8,31 ms laut Tabelle, am Original 8,38 ms gemessen. Die
// Huellkurventabelle ist damit nicht nur aus dem Datenblatt abgeleitet,
// sondern am laufenden Chip bestaetigt.
void TestSidEffectRenderer::test_step_attack_matches_the_measured_rise_time() {
    double attack = SidEnvelopeTable::attack_seconds(1);
    assert_true(absf(attack - 0.00838) < 0.0005, "Attack 1 soll rund 8,4 ms sein (Messung 8,38 ms), ist %f s"_s % attack);
}

// twna Z. 58, der Kampfbeginn -- die meistgehoerte Klangstelle des Spiels.
//
//   58 SYS6041:POKES+6,250:POKES+13,250:POKES+4,33:POKES+11,33:
//      FORI=5TO80:POKES+1,I:POKES+8,90-I:NEXT:POKES+4,32:POKES+11,32:...
//
// Zwei Saegezahnstimmen, gegenlaeufig gerampt, Sustain 15 / Release 10. Am
// Zeilenende gated die Zeile beide Stimmen WIEDER AB (33 -> 32), damit die
// Release-Phase einsetzt.
//
// Genau daran ist der Renderer einmal gescheitert: er las den Endstand des
// Steuerbytes, sah ein geloeschtes Gate und lieferte STILLE. Kein Test hat es
// bemerkt -- aufgefallen ist es erst an einer Tonaufnahme des Originals, in
// der der Kampfbeginn deutlich zu hoeren war.
void TestSidEffectRenderer::test_encounter_start_sounds_despite_being_gated_off_at_line_end() {
    Ref<SidEffectRenderResult> result = _render("twna_l58"_s);
    assert_false(result->has_errors(), "Renderfehler: %s"_s % ", "_s.join(result->errors));
    assert_true(result->is_audible(), "das Abgaten am Zeilenende ist der Ausklang, nicht der Widerruf des Tones"_s);
    assert_eq(result->voices.size(), 2, "zwei Saegezahnstimmen"_s);
    for (Dictionary entry : result->voices) {
        Dictionary voice = entry;
        assert_eq(to_string(voice["waveform"_s]), "sawtooth"_s);
        assert_eq(to_int(voice["sustain"_s]), 15, "POKES+6,250 -> Sustain 15"_s);
        assert_eq(to_int(voice["release"_s]), 10, "POKES+6,250 -> Release 10"_s);
    }
    // Rampe (76 Durchlaeufe zu 11,810 ms) plus Release -- deutlich laenger
    // als die Rampe allein.
    assert_true(absf(result->sweep_seconds - 0.898) < 0.02, "Rampe soll 0,898 s dauern, ist %f s"_s % result->sweep_seconds);
    assert_true(result->duration_seconds > result->sweep_seconds + 1.0, "nach dem Abgaten folgt der Release ueber rund 1,5 s"_s);
}

// Die beiden Stimmen laufen GEGENLAEUFIG: Stimme 1 rampt 5->80 aufwaerts,
// Stimme 2 ueber `90-I` abwaerts. Am Original per Nulldurchgangsrate
// gegengeprueft (siehe docs/original_step_sound_live_measurement.md).
void TestSidEffectRenderer::test_encounter_start_ramps_its_two_voices_in_opposite_directions() {
    Ref<SidEffectRenderResult> result = _render("twna_l58"_s);
    Dictionary first = result->voices[0];
    Dictionary second = result->voices[1];
    assert_true(truthy(first["frequency_is_swept"_s]));
    assert_true(truthy(second["frequency_is_swept"_s]));
    // Stimme 1 startet tief (Hi-Byte 5), Stimme 2 hoch (90-5 = 85).
    assert_true(to_float(first["frequency_hz_low"_s]) < to_float(second["frequency_hz_low"_s]), "Stimme 2 beginnt oberhalb von Stimme 1"_s);
}

// Ringmodulation verknuepft die beiden MSBs mit XOR -- sie ersetzt das eigene
// nicht durch das der Vorgaengerstimme. Steht Stimme 3 still (der Regelfall:
// nur twnq beschreibt sie), bleibt die Spiegelung erhalten und es klingt ein
// ganz normales Dreieck bei f.
//
// Die erste Fassung modellierte "ersetzen" und erzeugte damit einen Saegezahn
// bei DOPPELTER Frequenz. Am Original entschieden: mit stillgelegter Stimme 3
// zeigt die Parade nur ungerade Harmonische und den Grundton exakt beim
// Registerwert (siehe docs/original_step_sound_live_measurement.md).
//
// Geprueft ueber die Nulldurchgangsrate, weil sie die beiden Modelle sauber
// trennt: ein Dreieck bei f kreuzt 2f-mal je Sekunde, ein Saegezahn bei 2f
// dagegen 4f-mal.
void TestSidEffectRenderer::test_ring_modulated_triangle_stays_at_the_carrier_frequency() {
    Ref<OriginalSoundEffectCatalog> catalog = _catalog();
    Ref<SidEffectRenderer> renderer = _renderer(4242);
    Ref<SidEffectRenderResult> result = renderer->render(catalog->get_effect(MAGIC_EFFECT));
    assert_true(result->is_audible());
    Dictionary voice = result->voices[0];
    double carrier = to_float(voice["frequency_hz"_s]);
    assert_true(carrier > 600.0 && carrier < 1400.0, "40+FNR(50) ergibt Hi-Byte 41..90, also 616..1353 Hz -- war %f"_s % carrier);
    // Nulldurchgaenge nur im lauten Anfangsteil zaehlen, wo die Huellkurve
    // noch traegt; danach verschwindet das Signal im Quantisierungsrauschen.
    PackedByteArray data = result->stream->data;
    Int samples = mini(Int(0.05 * double(result->stream->mix_rate)), data.size() / 2);
    Int crossings = 0;
    Int previous = data.decode_s16(0);
    for (Int index = 1, index_end = samples; index < index_end; ++index) {
        Int current = data.decode_s16(index * 2);
        if (previous < 0 != current < 0) {
            crossings += 1;
        }
        previous = current;
    }
    double rate = double(crossings) / (double(samples) / double(result->stream->mix_rate));
    assert_true(
        absf(rate - 2.0 * carrier) < 0.25 * carrier,
        "Dreieck bei f kreuzt rund %.0f-mal/s; %.0f-mal waere der Saegezahn bei 2f, gemessen %.0f"_s
            % array({2.0 * carrier, 4.0 * carrier, rate}));
}

Dictionary TestSidEffectRenderer::_effect(String effect_id) {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file(CATALOG_PATH), "Klangkatalog laedt nicht"_s);
    return catalog->get_effect(effect_id);
}

// `SYS6041` nullt `$D400-$D40D`, also die REGISTER der Stimmen 1 und 2. Das
// 23-Bit-Schieberegister der Rauscherzeugung liegt im Chip und kennt nur das
// TEST-Bit und den Chipreset als Ruecksetzweg -- beides kommt in keiner
// Klangstelle vor. Zwei Rauschstoesse hintereinander klingen deshalb nicht
// gleich, und beim kuerzesten Klang des Spiels hoert man genau das.
void TestSidEffectRenderer::test_noise_phase_carries_from_one_effect_to_the_next() {
    Ref<SidEffectRenderer> renderer = make<SidEffectRenderer>();
    assert_eq(renderer->noise_phase, SidEffectRenderer::INITIAL_NOISE_PHASE);
    Dictionary effect = _effect(STEP_EFFECT);
    Ref<SidEffectRenderResult> first = renderer->render(effect);
    assert_true(
        renderer->noise_phase != SidEffectRenderer::INITIAL_NOISE_PHASE, "nach einem Rauschstoss muss das Register weitergelaufen sein"_s);
    Ref<SidEffectRenderResult> second = renderer->render(effect);
    assert_true(first->stream->data != second->stream->data, "zwei Schritte hintereinander duerfen nicht Bit fuer Bit gleich sein"_s);
}

// Gegenprobe: eine frische Instanz faengt beim festen Startwert an. Nur
// deshalb sind Referenzvergleich und Testfixtures reproduzierbar (die Suite
// `sid_reference_match` legt fuer jede Messung eine eigene an).
void TestSidEffectRenderer::test_a_fresh_renderer_reproduces_the_same_noise() {
    Dictionary effect = _effect(STEP_EFFECT);
    Ref<SidEffectRenderResult> a = make<SidEffectRenderer>()->render(effect);
    Ref<SidEffectRenderResult> b = make<SidEffectRenderer>()->render(effect);
    assert_true(a->stream->data == b->stream->data, "gleicher Startzustand muss gleiches Rauschen ergeben"_s);
}

// Eine Stimme ohne Rauschen laesst das Register unberuehrt -- sie schiebt es
// nicht, also darf sie den naechsten Rauschstoss auch nicht verschieben.
void TestSidEffectRenderer::test_a_voice_without_noise_leaves_the_register_alone() {
    Ref<SidEffectRenderer> renderer = make<SidEffectRenderer>();
    renderer->render(_effect(MAGIC_EFFECT));
    assert_eq(renderer->noise_phase, SidEffectRenderer::INITIAL_NOISE_PHASE, "twna Z. 591 ist ein Dreieck, kein Rauschen"_s);
}

// Einzeln gerendert ergibt keine der beiden Haelften einen brauchbaren Ton --
// genau deshalb gibt es render_sequence(). Dieser Test haelt BEIDE Seiten
// fest: was die Einzelzeile liefert und was die Folge daraus macht.
void TestSidEffectRenderer::test_a_sound_split_over_two_lines_needs_the_whole_sequence() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file(CATALOG_PATH));
    Ref<SidEffectRenderer> renderer = make<SidEffectRenderer>();
    // Die Kopfzeile allein: Gate und Huellkurve, aber Frequenz 0.
    Ref<SidEffectRenderResult> head_only = renderer->render(catalog->get_effect(SEQUENCE_HEAD));
    assert_gt(head_only->voices.size(), 0);
    for (Dictionary entry : head_only->voices) {
        assert_eq(to_float(entry.get("frequency_hz"_s, -1.0)), 0.0, "ohne die Rampenzeile gibt es keine Tonhoehe"_s);
    }
    // Die Rampenzeile allein: kein Gate, also kein Ton.
    Ref<SidEffectRenderResult> ramp_only = renderer->render(catalog->get_effect(SEQUENCE_RAMP));
    assert_false(ramp_only->is_audible(), "ohne Gate klingt nichts"_s);
    // Zusammen: ein Klang mit Tonhoehe.
    Ref<SidEffectRenderResult> together =
        renderer->render_sequence(array({catalog->get_effect(SEQUENCE_HEAD), catalog->get_effect(SEQUENCE_RAMP)}));
    assert_true(together->is_audible());
    assert_eq(together->voices.size(), 2);
    for (Dictionary entry : together->voices) {
        assert_gt(to_float(entry.get("frequency_hz"_s, 0.0)), 0.0);
    }
    // Die Gesamtdauer haengt hier an der Huellkurve (Attack 12/Decay 9 sind
    // laenger als die Rampe), deshalb ist sie KEIN Unterschied. Die Rampe
    // selbst ist es: `sweep_seconds` misst nur die Schleifenzeit.
    assert_eq(head_only->sweep_seconds, 0.0, "die Kopfzeile hat keine Schleife"_s);
    assert_gt(together->sweep_seconds, 1.0, "die Rampe aus Z. 1035 laeuft 1,6 s"_s);
}

// Der Katalog sagt, welche Zeilen zusammengehoeren -- gerechnet aus dem
// Kontrollfluss, nicht von Hand gepflegt. Stichprobe an beiden Richtungen:
// Gate zuerst (twnd) und Gate zuletzt (twnq Z. 630/632).
void TestSidEffectRenderer::test_the_catalog_carries_the_sequences() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file(CATALOG_PATH));
    assert_eq(catalog->get_effect("twnd_l1034"_s).get("sequence"_s, Array()), array({"twnd_l1034"_s, "twnd_l1035"_s, "twnd_l1036"_s}));
    // Rueckwaerts: Z. 630 setzt die Tonhoehe, erst Z. 632 gatet.
    assert_eq(catalog->get_effect("twnq_l632"_s).get("sequence"_s, Array()), array({"twnq_l630"_s, "twnq_l632"_s}));
    // Eine gewoehnliche Einzelzeile traegt KEINE Folge.
    assert_eq(catalog->get_effect(HIT_EFFECT).get("sequence"_s, Array()), Array());
}

// Ein `SYS6041` am ZEILENENDE beendet den laufenden Klang, es beginnt keinen
// neuen -- sonst zerschneidet die Gruppenbildung genau die Folgen, die sie
// finden soll. twnb Z. 1004/1005 ist der Fall: die Rampe steht auf 1005 und
// legt die Stimme danach still.
void TestSidEffectRenderer::test_a_trailing_reset_does_not_start_a_new_sound() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file(CATALOG_PATH));
    assert_eq(catalog->get_effect("twnb_l1004"_s).get("sequence"_s, Array()), array({"twnb_l1004"_s, "twnb_l1005"_s}));
}

// Nr. 529: und dieses `SYS6041` macht die Stimme auch wirklich stumm. `twna`
// Z. 329 (TOTENBANN) und `twnb` Z. 1005 klangen sonst bis zum Dauerlimit von
// 6 s weiter, statt mit der Rampe zu enden.
void TestSidEffectRenderer::test_a_trailing_reset_ends_the_sound_with_its_ramp() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file(CATALOG_PATH));
    for (Array lines : array_of<Array>({array_of<String>({"twna_l329"_s}), array_of<String>({"twnb_l1004"_s, "twnb_l1005"_s})})) {
        Array effects = lines.map(lambda(this, [=, this](String id) mutable -> Dictionary { return catalog->get_effect(id); }));
        Ref<SidEffectRenderResult> result = make<SidEffectRenderer>()->render_sequence(effects);
        assert_true(result->is_audible(), lines[0].to<String>());
        assert_true(
            absf(result->duration_seconds - result->sweep_seconds) < 0.001,
            "%s: %.3f s statt %.3f s"_s % array({lines[0], result->duration_seconds, result->sweep_seconds}));
    }
}

Dictionary TestSidEffectRenderer::_sweep_of(String effect_id) {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file(CATALOG_PATH));
    Array sweeps = catalog->get_effect(effect_id).get("sweeps"_s, Array()).to<Array>();
    assert_gt(sweeps.size(), 0, "%s hat keine Schleife"_s % effect_id);
    return sweeps[0].to<Dictionary>();
}

void TestSidEffectRenderer::test_the_catalog_separates_the_inner_loop() {
    Dictionary sweep = _sweep_of(NESTED_RAMP);
    assert_eq(to_int(sweep.get("iterations"_s, 0)), 5, "die aeussere Schleife laeuft 5x"_s);
    Dictionary inner = sweep.get("inner_loop"_s, Dictionary()).to<Dictionary>();
    assert_eq(to_string(inner.get("loop_variable"_s, ""_s)), "J"_s);
    assert_eq(to_int(inner.get("iterations"_s, 0)), 33, "3 bis 99 in Dreierschritten"_s);
    // Die Pokes gehoeren zum INNEREN Rumpf, die Zeitmessung zum aeusseren.
    Array events = sweep.get("body_events"_s, Array()).to<Array>();
    assert_eq(events.size(), 1);
    assert_eq(to_string(events[0].to<Dictionary>().get("expression"_s, ""_s)), "J"_s);
    assert_eq(to_string(sweep.get("timing_confidence"_s, ""_s)), "measured"_s);
}

// Vorher blieb `J` ungebunden und die Rampe damit stumm -- der Effekt
// meldete Tonhoehe 0. Jetzt laeuft sie 5 x 33 Stufen durch.
void TestSidEffectRenderer::test_a_nested_ramp_produces_the_inner_values() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file(CATALOG_PATH));
    Ref<SidEffectRenderResult> rendered = make<SidEffectRenderer>()->render(catalog->get_effect(NESTED_RAMP));
    assert_true(rendered->is_audible());
    assert_eq(rendered->voices.size(), 1);
    Dictionary voice = rendered->voices[0];
    assert_gt(to_float(voice.get("frequency_hz"_s, 0.0)), 0.0, "die Rampe muss Werte liefern"_s);
    assert_true(truthy(voice.get("frequency_is_swept"_s, false)), "und sie muss wandern"_s);
    // 3..99 in Dreierschritten -> hoechster Registerwert 99.
    assert_eq(roundf(to_float(voice.get("frequency_hz_high"_s, 0.0))), roundf(SidEffectRenderer::frequency_hz(99)));
    assert_eq(roundf(to_float(voice.get("frequency_hz_low"_s, 0.0))), roundf(SidEffectRenderer::frequency_hz(3)));
}

// Haengen die inneren Grenzen an der aeusseren Variablen, wandert die Rampe
// mit: I laeuft 10,20,…,80 und J jeweils von I bis I+30 -- die tiefste Stufe
// ist also 10, die hoechste 110.
void TestSidEffectRenderer::test_inner_bounds_may_depend_on_the_outer_variable() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file(CATALOG_PATH));
    Dictionary sweep = _sweep_of(NESTED_RELATIVE);
    assert_eq(to_string(sweep.get("inner_loop"_s, Dictionary()).to<Dictionary>().get("start_expression"_s, ""_s)), "I"_s);
    Ref<SidEffectRenderResult> rendered = make<SidEffectRenderer>()->render(catalog->get_effect(NESTED_RELATIVE));
    Dictionary voice = rendered->voices[0];
    assert_eq(roundf(to_float(voice.get("frequency_hz_low"_s, 0.0))), roundf(SidEffectRenderer::frequency_hz(10)));
    assert_eq(roundf(to_float(voice.get("frequency_hz_high"_s, 0.0))), roundf(SidEffectRenderer::frequency_hz(110)));
}

// Gegenprobe: ein `FOR` am Rumpfanfang, dessen `NEXT` nur EINE Schleife
// schliesst, ist keine Verschachtelung. twnj Z. 4140 hat zwar `NEXTJ,I`, die
// innere Schleife steht aber am Rumpfende und ist eine reine Warteschleife
// ohne SID-Ziel -- sie darf die Rampe ueber I nicht verdraengen.
void TestSidEffectRenderer::test_a_trailing_delay_loop_is_not_an_inner_ramp() {
    Dictionary sweep = _sweep_of("twnj_l4140"_s);
    assert_false(sweep.has("inner_loop"_s));
    assert_eq(to_string(sweep.get("loop_variable"_s, ""_s)), "I"_s);
}

// --- Anschlaege im Schleifenrumpf (Abweichung Nr. 391) -----------------------

// `FORI=0TO9:...:SYS6041:...:POKES+4,17:...:FORJ=0TOK:NEXTJ,I` schlaegt die
// Stimme in JEDEM Durchlauf neu an. Bis Nr. 391 kannte der Renderer nur einen
// Anschlag je Stimme: zu hoeren war der erste, danach Stille.
void TestSidEffectRenderer::test_a_reset_in_the_loop_body_strikes_every_pass() {
    Dictionary expected = dict({{"twnc_l1080"_s, 10}, {"twne_l1162"_s, 8}, {"twnf_l1114"_s, 7}, {"twng_l1114"_s, 7}, {"twnj_l4140"_s, 23}});
    for (Variant effect_id : expected.keys()) {
        Ref<SidEffectRenderResult> result = _render_seeded(effect_id.to<String>());
        assert_eq(to_int(result->voices[0]["stroke_count"_s]), to_int(expected[effect_id]), "%s: Zahl der Anschlaege"_s % effect_id);
        assert_eq(_count_strikes(result->stream), to_int(expected[effect_id]), "%s: hoerbare Anschlaege"_s % effect_id);
    }
}

// Nr. 519: `twna` Z. 381 ruft Z. 387/388 dreimal mit Weiss, Gelb, Hellrot und
// zweimal Schwarz. Gemessen: ein Durchlauf 0,754 s; danach schneidet das
// `SYS6041` des Einschlags den Ausklang ab.
void TestSidEffectRenderer::test_the_magic_bomb_flashes_nine_times() {
    Ref<SidEffectRenderResult> result = _render_seeded("twna_l381"_s);
    assert_eq(to_int(result->voices[0]["stroke_count"_s]), 9);
    assert_true(is_equal_approx(result->duration_seconds, 2.262), str(result->duration_seconds));
    Array background = result->flash_steps.filter(
        lambda(this, [=, this](Dictionary step) mutable -> bool { return to_int(step["register"_s]) == 53281; }));
    assert_eq(
        background.map(lambda(this, [=, this](Dictionary step) mutable -> Int { return to_int(step["color_index"_s]); })),
        array({1, 7, 10, 0, 1, 7, 10, 0, 1, 7, 10, 0}));
    assert_true(is_equal_approx(to_float(background[5]["time_seconds"_s]), 0.754 + 0.1696));
}

// Nr. 520: `twna` Z. 219-222 -- weiss, bis der Wurf gefallen ist; der
// ZAUBERBANN (Z. 220) leuchtet danach hellrot.
void TestSidEffectRenderer::test_an_enemy_spell_lights_the_screen_until_it_is_decided() {
    Dictionary expected = dict(
        {{"twna_l219"_s, array({array({0.0, 1}), array({0.113, 0})})},
         {"twna_l220"_s, array({array({0.0, 1}), array({0.121, 10}), array({0.198, 0})})},
         {"twna_l222"_s, array({array({0.0, 1}), array({0.22, 0})})}});
    for (String effect_id : each<String>(expected.keys())) {
        Array steps = _render_seeded(effect_id)->flash_steps.filter(
            lambda(this, [=, this](Dictionary step) mutable -> bool { return to_int(step["register"_s]) == 53281; }));
        assert_eq(
            steps.map(lambda(
                this,
                [=, this](Dictionary step) mutable -> Array {
                    return array({snappedf(to_float(step["time_seconds"_s]), 0.001), to_int(step["color_index"_s])});
                })),
            expected[effect_id], effect_id);
    }
}

// Die Warteschleife hinter dem Anschlag ist je Durchlauf neu gewuerfelt
// (`K=60+200*RND(TI)`): gleich lange Toene waeren ein Metronom.
void TestSidEffectRenderer::test_the_hold_after_a_strike_is_rolled_per_pass() {
    Ref<SidEffectRenderResult> result = _render_seeded("twnc_l1080"_s);
    TypedArray<double> starts;
    for (Dictionary entry : result->flash_steps) {
        if (to_int(entry["color_index"_s]) == 10) {
            starts.append(to_float(entry["time_seconds"_s]));
        }
    }
    assert_eq(starts.size(), 10);
    double shortest = INF;
    double longest = 0.0;
    for (Int index = 1, index_end = starts.size(); index < index_end; ++index) {
        shortest = minf(shortest, starts[index] - starts[index - 1]);
        longest = maxf(longest, starts[index] - starts[index - 1]);
    }
    assert_gt(shortest, 0.19, "K ist mindestens 60"_s);
    assert_true(longest < 0.71, "K ist hoechstens 260, gemessen %f s"_s % longest);
    assert_gt(longest - shortest, 0.1, "die Toene sind verschieden lang"_s);
}

// Der Rahmenblitz dauert nur die Anweisungen zwischen `POKE53280,10` und
// `POKE53280,0`, nicht den halben Durchlauf.
void TestSidEffectRenderer::test_the_border_flash_of_a_strike_is_short() {
    Ref<SidEffectRenderResult> result = _render_seeded("twnc_l1080"_s);
    for (Int index = 0, index_end = result->flash_steps.size(); index < index_end; index += 2) {
        double lit = to_float(result->flash_steps[index + 1]["time_seconds"_s]) - to_float(result->flash_steps[index]["time_seconds"_s]);
        assert_true(lit > 0.0 && lit < 0.07, "Blitz %d dauert %f s"_s % array({index / 2, lit}));
    }
}

Ref<SidEffectRenderResult> TestSidEffectRenderer::_render_seeded(String effect_id) {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file(CATALOG_PATH));
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20261225);
    Ref<SidEffectRenderer> renderer = make<SidEffectRenderer>();
    renderer->set_rng(rng);
    return renderer->render(catalog->get_effect(effect_id));
}

// Zaehlt Stille-Ton-Uebergaenge: zwischen `SYS6041` und dem naechsten Gate ist
// die Stimme exakt stumm. Ein Fenster von 3 ms genuegt, die Luecke ist beim
// kuerzesten Klang (`twnj` Z. 4140) rund 20 ms lang.
Int TestSidEffectRenderer::_count_strikes(Ref<AudioStreamWAV> stream) {
    Int window = Int(0.003 * double(stream->mix_rate));
    Int silent_run = window;
    Int strikes = 0;
    for (Int index = 0, index_end = stream->data.size() / 2; index < index_end; ++index) {
        if (stream->data.decode_s16(index * 2) == 0) {
            silent_run += 1;
            continue;
        }
        if (silent_run >= window) {
            strikes += 1;
        }
        silent_run = 0;
    }
    return strikes;
}

// --- Kippende BASIC-Variablen ------------------------------------------------

// Die Empfaenglichkeit beim Druiden -- die Rampe laeuft NICHT ueber die
// Schleifenvariable:
//
//   twnb 1004  ...:POKES+4,33:K=7:...
//   twnb 1005  FORI=0TO66:K=10-K:POKES+1,K*8:POKE53281,K:POKE53280,K:NEXT
//
// `K` kippt bei jedem Durchlauf zwischen 3 und 7. Tonhoehe (K*8 -> 24 und 56)
// und Bildschirmfarbe springen im Gleichtakt -- ein Zweitonpendel mit
// mitlaufendem Blinken, kein Sweep.
//
// Zwei Dinge muessen dafuer stimmen, und beide sind leicht falsch zu machen:
// `K=7` steht auf einer ANDEREN Zeile als die Schleife, und der Kippschritt
// muss den Durchlauf ueberleben. Ein je Durchlauf frisch angelegtes
// Woerterbuch ergaebe immer 10-7=3.
void TestSidEffectRenderer::test_a_toggling_basic_variable_carries_across_lines_and_iterations() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file(CATALOG_PATH));
    Ref<SidEffectRenderResult> result =
        make<SidEffectRenderer>()->render_sequence(array({catalog->get_effect("twnb_l1004"_s), catalog->get_effect("twnb_l1005"_s)}));
    assert_false(result->has_errors(), "Renderfehler: %s"_s % ", "_s.join(result->errors));
    assert_true(result->is_audible());
    assert_eq(result->voices.size(), 1);
    Dictionary voice = result->voices[0];
    // 3*8 = 24 und 7*8 = 56 Registerstufen, mal 15,03 Hz.
    assert_true(
        absf(to_float(voice["frequency_hz_low"_s]) - 360.8) < 1.0,
        "der tiefe Ton ist K=3 -> 24 -> 360,8 Hz, ist %.1f"_s % to_float(voice["frequency_hz_low"_s]));
    assert_true(
        absf(to_float(voice["frequency_hz_high"_s]) - 841.9) < 1.0,
        "der hohe Ton ist K=7 -> 56 -> 841,9 Hz, ist %.1f"_s % to_float(voice["frequency_hz_high"_s]));
    // Die Farbe kippt mit -- und zwar zwischen genau diesen beiden Werten.
    // Faende jemand hier eine 10 oder eine 0, waere `K=7` aus Z. 1004
    // verlorengegangen.
    TypedArray<Int> colors;
    for (Dictionary entry : result->flash_steps) {
        Dictionary flash = entry;
        if (!colors.has(to_int(flash["color_index"_s]))) {
            colors.append(to_int(flash["color_index"_s]));
        }
    }
    colors.sort();
    assert_eq(colors, array_of<Int>({3, 7}), "Bildschirmfarbe kippt zwischen 3 und 7"_s);
}

// Dieselbe Form in der Schaedelfeste, mit anderen Zahlen: `K=12` auf twnq
// Z. 5030, `K=65-K` in der Schleife auf Z. 5032 -- also ein Pendel zwischen
// 12 und 53. Zwei Belege statt einem, weil eine einzelne Stelle auch zufaellig
// passen kann.
void TestSidEffectRenderer::test_the_same_toggle_appears_in_the_skull_keep_with_other_numbers() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file(CATALOG_PATH));
    Ref<SidEffectRenderResult> result =
        make<SidEffectRenderer>()->render_sequence(array({catalog->get_effect("twnq_l5030"_s), catalog->get_effect("twnq_l5032"_s)}));
    assert_true(result->is_audible());
    Dictionary voice = result->voices[0];
    assert_true(
        absf(to_float(voice["frequency_hz_low"_s]) - 180.4) < 1.0, "K=12 -> 180,4 Hz, ist %.1f"_s % to_float(voice["frequency_hz_low"_s]));
    assert_true(
        absf(to_float(voice["frequency_hz_high"_s]) - 796.8) < 1.0,
        "K=53 -> 796,8 Hz, ist %.1f"_s % to_float(voice["frequency_hz_high"_s]));
}

// Eine Zuweisung, deren rechte Seite dieser Auswerter nicht kennt, macht die
// Variable UNGUELTIG -- sie darf nicht still auf 0 fallen. `HP=HP-30` in twno
// Z. 6210 ist der Fall: der Trefferpunktestand gehoert dem Treiber, nicht dem
// Klang. Eine erfundene 0 waere hier eine erfundene Tonhoehe.
void TestSidEffectRenderer::test_an_unresolvable_assignment_leaves_the_variable_unknown() {
    Ref<SidExpressionEvaluator> evaluator = make<SidExpressionEvaluator>();
    assert_eq(evaluator->evaluate_register("HP-30"_s, Dictionary()), -1);
    assert_true(evaluator->last_error.contains("HP"_s));
}

// --- Schleifen ueber mehrere Zeilen ------------------------------------------

// Der Zauber GEWANDTHEIT im Dungeon -- Schleifenkopf und Rumpf stehen auf
// verschiedenen Zeilen:
//
//   twnm 4404  ...:SYS6041:POKES+5,11:POKES+4,17:FORI=3TO150STEP3
//   twnm 4406  POKES+1,I:POKE53281,3:POKE53280,3:POKES+1,153-I:...:NEXT
//
// Zeilenweise gelesen hat die eine eine Schleife ohne Rumpf und die andere
// einen Rumpf ohne Schleife: `I` bleibt ungebunden, es entsteht kein einziger
// Frequenzschritt, und der Klang liegt bei 0 Hz -- hoerbar, weil die
// Huellkurve steht, und deshalb lange unbemerkt.
//
// Gegenprobe zur Weltkartenfassung desselben Zaubers (twna Z. 342/345): dort
// steht dasselbe auf EINER Zeile und klang immer.
void TestSidEffectRenderer::test_a_loop_split_over_two_lines_is_read_as_one_loop() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file(CATALOG_PATH));
    Dictionary head = catalog->get_effect("twnm_l4404"_s);
    assert_false(truthy(head.get("multi_line_loop"_s, false)), "nach dem Zusammenlegen ist die Schleife vollstaendig"_s);
    assert_eq(head.get("sweeps"_s, Array()).to<Array>().size(), 1, "die Schleife gehoert zur Kopfzeile"_s);
    // Die Rumpfzeile behaelt ihre Kennung -- die Ereigniszuordnung und die
    // `sequence`-Listen zeigen darauf --, gibt ihren Inhalt aber ab. Sonst
    // zaehlten die Pokes doppelt.
    Dictionary body = catalog->get_effect("twnm_l4406"_s);
    assert_eq(
        body.get("line_events"_s, Array()).to<Array>().size(), 0, "der Rumpf zaehlt nur EINMAL, naemlich in der Schleife der Kopfzeile"_s);
    assert_true(to_string(body.get("raw_line"_s, ""_s)).contains("POKES+1,I"_s), "die Originalzeile bleibt zur Nachpruefung erhalten"_s);
    Ref<SidEffectRenderResult> result = make<SidEffectRenderer>()->render_sequence(array({head, body}));
    assert_true(result->is_audible());
    Dictionary voice = result->voices[0];
    assert_true(
        to_float(voice["frequency_hz_low"_s]) < 100.0 && to_float(voice["frequency_hz_high"_s]) > 2000.0,
        "die Rampe laeuft von 3 bis 150 Registerstufen, ist %.0f..%.0f Hz"_s
            % array({to_float(voice["frequency_hz_low"_s]), to_float(voice["frequency_hz_high"_s])}));
    assert_eq(result->flash_steps.size(), 200, "50 Durchlaeufe mit je vier Farbpokes"_s);
    // twna Z. 345 ist derselbe Zauber auf einer einzigen Zeile.
    Ref<SidEffectRenderResult> on_the_world_map = _render(SPELL_SWEEP);
    assert_true(
        absf(result->sweep_seconds - on_the_world_map->sweep_seconds) < 0.2,
        "Dungeon- und Weltkartenfassung sind derselbe Klang: %.2f s gegen %.2f s"_s
            % array({result->sweep_seconds, on_the_world_map->sweep_seconds}));
}

// Zusammengelegt wird NUR, wenn die entstehende Schleife auch zeitlich
// bekannt ist. Ohne Messung liefert der Renderer fuer eine Schleife GAR
// KEINE Frequenzschritte; die Zeilen zusammenzulegen machte den Klang dann
// stumm statt nur einzeltoenig.
//
// GEAENDERT 2026-08-19: dieser Test hing bis dahin an `twnq_l5042` als
// Beispiel fuer "ungemessen". Genau diese Stelle ist seither **gemessen**
// (docs/sound_loop_repetition_analysis.md Abschnitt 14), und der Katalog
// hat ueberhaupt keine ungemessene Rumpfform mehr. Ein Test, der auf einen
// bestimmten ungemessenen Eintrag zeigt, haelt damit nur noch einen
// Zwischenstand fest -- die REGEL prueft er nicht. Jetzt steht hier die
// Regel selbst, an beiden Enden: die Sperre im Extraktor und ihr Ergebnis
// im Katalog.
void TestSidEffectRenderer::test_the_join_rule_still_guards_against_unmeasured_loops() {
    String source = FileAccess::get_file_as_string("res://tools/extract_sound_effects.py"_s);
    assert_false(source.is_empty(), "Extraktor nicht lesbar"_s);
    assert_true(
        source.contains("timing_confidence\"] == \"unmeasured\""_s),
        "die Sperre gegen ungemessene Zusammenlegungen muss im Extraktor stehen"_s);
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file(CATALOG_PATH));
    // Fuer die Stummheitsprobe zaehlen nur Stellen, die als Ereignis auch
    // wirklich angeschlagen werden. `twnr_l3040` etwa ist ein reiner
    // Huellkurvenkopf der Trauermusik und fuer sich genommen stumm -- der
    // Ton steht in Z. 3042. Im Port klingt der Todesbildschirm ohnehin ueber
    // DeathScreenMusicRenderer, nicht ueber diesen Katalogpfad; `twnr` hat
    // null Ereignisse in sound_effect_events.json.
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    Dictionary triggered;
    for (String event_id : events->get_event_ids()) {
        triggered.set(events->get_effect_id(event_id), true);
    }
    PackedStringArray unmeasured;
    PackedStringArray silent_loops;
    for (String effect_id : catalog->get_effect_ids()) {
        Dictionary effect = catalog->get_effect(effect_id);
        for (Variant entry : effect.get("sweeps"_s, Array()).to<Array>()) {
            if (to_string(entry.to<Dictionary>().get("timing_confidence"_s, ""_s)) == "unmeasured"_s) {
                unmeasured.append(effect_id);
            }
        }
        // Eine noch nicht zusammengelegte Rumpfzeile darf nie stumm sein --
        // einzeltoenig ist die zulaessige Notloesung, stumm nicht.
        if (truthy(effect.get("multi_line_loop"_s, false)) && triggered.has(effect_id)) {
            if (!make<SidEffectRenderer>()->render(effect)->is_audible()) {
                silent_loops.append(effect_id);
            }
        }
    }
    assert_eq(
        unmeasured.size(), 0, "ein ungemessener Sweep haette gar nicht zusammengelegt werden duerfen: %s"_s % ", "_s.join(unmeasured));
    assert_eq(silent_loops.size(), 0, "stumm waere schlechter als einzeltoenig: %s"_s % ", "_s.join(silent_loops));
}

// --- Wellenform beim Abgaten -------------------------------------------------

// Der Kristallsplitter in der Schatzhoehle -- die Stelle, an der der echte SID
// eine Behauptung widerlegt hat:
//
//   twnm 5530  SYS6041:POKES+5,128:POKES+6,250:POKES+1,30:POKES+4,13
//   twnm 5532  FORI=0TO444:NEXT:POKES+4,32:FORI=0TO500:NEXT
//
// Steuerbyte 13 = TEST + Ring + Gate, und KEIN Wellenformbit. Die Zeile galt
// deshalb als "zu Recht stumm: das Original macht hier nichts hoerbar" -- ein
// Befund, der aus dem Steuerbyte allein voellig plausibel folgt.
//
// Der Chip spielt sie: 0,68 s bei 12,4 % Spitze, in zwei unabhaengigen
// Referenzdurchgaengen auf 0,1 % gleich gemessen. Der Ton entsteht erst in der
// RELEASE-Phase, weil das Abgaten (32) die Saegezahnwellenform auswaehlt und
// das TEST-Bit loescht, das den Oszillator bis dahin anhielt.
void TestSidEffectRenderer::test_the_waveform_chosen_while_gating_off_still_sounds() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file(CATALOG_PATH));
    Ref<SidEffectRenderResult> result =
        make<SidEffectRenderer>()->render_sequence(array({catalog->get_effect("twnm_l5530"_s), catalog->get_effect("twnm_l5532"_s)}));
    assert_true(result->is_audible(), "der Chip spielt diese Stelle -- Warnungen: %s"_s % ", "_s.join(result->warnings));
    assert_eq(result->voices.size(), 1);
    Dictionary voice = result->voices[0];
    assert_eq(to_string(voice["waveform"_s]), "sawtooth"_s, "die Wellenform kommt vom Abgaten auf Z. 5532"_s);
    assert_true(
        absf(to_float(voice["frequency_hz"_s]) - 451.0) < 2.0,
        "Registerstufe 30 -> 451 Hz, ist %.1f"_s % to_float(voice["frequency_hz"_s]));
}

// Nr. 347: bis zum Abgaten ist die Stelle STUMM. Das Testbit haelt den
// Oszillator an, und 13 waehlt keine Wellenform; die Huellkurve laeuft
// trotzdem hoch. Erst Z. 5532 (`FORI=0TO444:NEXT` = 0,4948 s, dann 32) gibt
// ihn frei -- zu hoeren ist nur der Release, vom Spitzenpegel aus. Bis
// Nr. 347 spielte der Port den Saegezahn ab 0 s mit voller Lautstaerke.
void TestSidEffectRenderer::test_the_test_bit_keeps_the_voice_silent_until_it_is_released() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file(CATALOG_PATH));
    Ref<SidEffectRenderResult> result =
        make<SidEffectRenderer>()->render_sequence(array({catalog->get_effect("twnm_l5530"_s), catalog->get_effect("twnm_l5532"_s)}));
    PackedByteArray data = result->stream->data;
    Int rate = result->stream->mix_rate;
    Int before = 0;
    for (Int index = 0, index_end = Int(0.48 * rate); index < index_end; ++index) {
        before = maxi(before, absi(data.decode_s16(index * 2)));
    }
    Int after = 0;
    for (Int index = Int(0.49 * rate), index_end = Int(0.55 * rate); index < index_end; ++index) {
        after = maxi(after, absi(data.decode_s16(index * 2)));
    }
    assert_eq(before, 0, "vor dem Abgaten steht der Oszillator"_s);
    assert_true(after > 3000, "danach der Release vom Spitzenpegel, Spitze %d"_s % after);
}

// Die Gegenprobe, und der Grund, warum die Wellenformbits VEREINIGT und nicht
// ersetzt werden: die Heilerbehandlung loescht ihr Steuerbyte beim Abgaten
// ganz (`twnd` Z. 1036 `POKES+4,0`). Wer nur den Endstand nimmt, hat danach
// keine Wellenform mehr und rendert Stille -- genau das ist beim ersten Anlauf
// dieser Aenderung passiert.
void TestSidEffectRenderer::test_clearing_the_control_byte_does_not_take_the_waveform_away() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file(CATALOG_PATH));
    Ref<SidEffectRenderResult> result = make<SidEffectRenderer>()->render_sequence(
        array({catalog->get_effect("twnd_l1034"_s), catalog->get_effect("twnd_l1035"_s), catalog->get_effect("twnd_l1036"_s)}));
    assert_true(result->is_audible(), "die Heilerbehandlung muss klingen"_s);
    assert_eq(result->voices.size(), 2, "Dreieck und Rauschen zusammen"_s);
}

// twnm/twnp Z. 30053, der Wandstoss ("RUMMS!"): der rote Farbpoke steht am
// Zeilenanfang, der schwarze am Zeilenende. Dazwischen liegen `J=9^40`
// (3,3133 Jiffies = 0,055 s, Nr. 251), `SYS6041` und drei `POKE`. An der
// Originalstelle steht das Rot 0,0946 s (Nr. 532).
void TestSidEffectRenderer::test_wall_bump_flash_lasts_as_long_as_the_whole_line() {
    Ref<SidEffectRenderResult> result = _render(WALL_BUMP);
    assert_false(result->has_errors(), "Renderfehler: %s"_s % ", "_s.join(result->errors));
    assert_eq(result->flash_steps.size(), 2, "genau zwei Farbpokes auf derselben Zeile"_s);
    Dictionary red = result->flash_steps[0];
    assert_eq(to_int(red["color_index"_s]), 2, "POKE53281,2"_s);
    assert_eq(to_float(red["time_seconds"_s]), 0.0, "der rote Poke steht am Zeilenanfang"_s);
    Dictionary black = result->flash_steps[1];
    assert_eq(to_int(black["color_index"_s]), 0, "POKE53281,."_s);
    double measured = SidEffectRenderer::MEASURED_STATEMENT_SECONDS()["9^40"_s].to<double>();
    assert_true(
        absf(to_float(black["time_seconds"_s]) - measured) < 0.0001,
        "Der Blitz muss %f s stehen, gemessen wurden %f s"_s % array({measured, to_float(black["time_seconds"_s])}));
    assert_true(absf(measured - 93180.0 / 985248.0) < 0.001, "gemessen am Farbregister, hier stehen %f s"_s % measured);
}

// Gegenprobe: eine Zuweisung OHNE gemessene Dauer darf den Zeitstrahl
// weiterhin nicht bewegen -- sonst waere aus der einen Messung ein
// Kostenmodell geworden.
void TestSidEffectRenderer::test_an_unmeasured_assignment_still_costs_no_time() {
    assert_false(SidEffectRenderer::MEASURED_STATEMENT_SECONDS().has("1+FNR(4)"_s), "nur belegte Ausdruecke duerfen eine Dauer haben"_s);
    assert_eq(SidEffectRenderer::MEASURED_STATEMENT_SECONDS().size(), 1, "bisher ist genau eine Anweisung gemessen"_s);
}

// --- Gate-aus und Warteschleifen (Abweichung Nr. 342) -------------------------

Array TestSidEffectRenderer::_sequence(Ref<OriginalSoundEffectCatalog> catalog, String effect_id) {
    Array members;
    for (Variant id : each<Variant>(catalog->get_effect(effect_id).get("sequence"_s, array({effect_id})))) {
        members.append(catalog->get_effect(to_string(id)));
    }
    return members;
}

Dictionary TestSidEffectRenderer::_voice_summary(Ref<SidEffectRenderResult> result, Int voice) {
    for (Dictionary entry : result->voices) {
        if (to_int(entry.get("voice"_s, 0)) == voice) {
            return entry;
        }
    }
    return Dictionary();
}

// twnm Z. 5522 `FORI=0TO444:NEXT:POKES+4,16:FORI=0TO500:NEXT`: das Gate faellt
// erst nach der gemessenen Warteschleife (0,4948 s, Nr. 406), nicht bei 0 s. Bis
// Nr. 342 klang der Ton des Kristallsplitters direkt nach dem Anschlag aus.
void TestSidEffectRenderer::test_a_wait_loop_holds_the_gate_until_its_measured_end() {
    Ref<OriginalSoundEffectCatalog> catalog = _catalog();
    Array events = catalog->get_effect("twnm_l5522"_s).get("line_events"_s, Array()).to<Array>();
    assert_eq(to_string(events[0].to<Dictionary>().get("kind"_s, ""_s)), "wait"_s);
    assert_true(
        absf(to_float(events[0].to<Dictionary>()["seconds"_s]) - 0.4948) < 0.001,
        "FORI=0TO444:NEXT ist im laufenden twnm mit 0,4948 s gemessen"_s);
    Ref<SidEffectRenderResult> result = make<SidEffectRenderer>()->render_sequence(_sequence(catalog, "twnm_l5520"_s));
    Dictionary voice = _voice_summary(result, 1);
    double hold = to_float(voice["natural_duration_seconds"_s])
                  - SidEnvelopeTable::release_seconds(to_int(voice["release"_s]), to_int(voice["sustain"_s]));
    assert_true(absf(hold - 0.4948) < 0.001, "Gate-aus bei %f s statt bei 0,4948 s"_s % hold);
}

// Z. 6100 in elf Treibern: `POKES+4,0:...:POKES+4,129` loescht das Gate und
// setzt es im selben Augenblick wieder. Das ist ein Anschlag, kein Gate-aus --
// sonst klaenge der Klick bei Release aus jeder Phase gar nicht.
void TestSidEffectRenderer::test_a_gate_set_again_in_the_same_instant_is_no_release() {
    Ref<SidEffectRenderResult> result = _render("twnc_l6100"_s);
    Dictionary voice = _voice_summary(result, 1);
    double expected = SidEnvelopeTable::attack_seconds(1) + SidEnvelopeTable::decay_seconds(0, 0);
    assert_true(
        absf(to_float(voice["natural_duration_seconds"_s]) - expected) < 0.0001, "der Klick laeuft Attack 1 und Decay 0 ganz durch"_s);
}

// Die Heilerklaenge (twnd Z. 1034-1036, A12 D9 S0) loesen das Gate nach der
// 1,56-s-Rampe (Nr. 406) -- im Abfall, der erst bei 1,77 s am Boden waere. Der
// SID geht dort in den Release (R0, wenige Millisekunden), wie bei der
// Trauermusik (Nr. 337).
void TestSidEffectRenderer::test_an_explicit_gate_off_releases_from_the_decay() {
    Ref<OriginalSoundEffectCatalog> catalog = _catalog();
    Ref<SidEffectRenderResult> result = make<SidEffectRenderer>()->render_sequence(_sequence(catalog, "twnd_l1034"_s));
    double to_floor = SidEnvelopeTable::attack_seconds(12) + SidEnvelopeTable::decay_seconds(9, 0);
    for (Int voice_number : array_of<Int>({1, 2})) {
        Dictionary voice = _voice_summary(result, voice_number);
        double ends = to_float(voice["natural_duration_seconds"_s]);
        assert_true(
            ends < result->sweep_seconds + 0.05,
            "Stimme %d endet bei %f s, die Rampe bei %f s"_s % array({voice_number, ends, result->sweep_seconds}));
        assert_true(ends < to_floor - 0.1, "der Abfall bis %f s wird abgeschnitten"_s % to_floor);
    }
    // Und zwar durch den Release, nicht durch das Streamende: bis Nr. 342 lief
    // der Abfall weiter und riss am Rampenende auf halbem Pegel ab.
    PackedByteArray data = result->stream->data;
    Int total = data.size() / 2;
    Int tail = Int(0.002 * double(result->stream->mix_rate));
    Int peak = 0;
    for (Int index = total - tail, index_end = total; index < index_end; ++index) {
        peak = maxi(peak, absi(data.decode_s16(index * 2)));
    }
    double tail_percent = double(peak) / 32768.0 * 100.0;
    assert_true(tail_percent < 0.5, "die letzten 2 ms stehen noch bei %f %%"_s % tail_percent);
}

// twna Z. 329: `...:POKE53281,1:POKE53280,1:FORI=0TO333:NEXT:POKE53281,7:
// POKE53280,7:FORI=1TO240STEP3:POKES+1,240-I:NEXT:...`. Die leere Schleife hat
// keinen Sweep -- bis Nr. 342 stand die Abwaertsrampe auf ihrem Platz, und
// der gelbe Blitz kam erst NACH der Rampe.
void TestSidEffectRenderer::test_an_empty_loop_does_not_take_the_place_of_the_next_ramp() {
    Ref<SidEffectRenderResult> result = _render("twna_l329"_s);
    TypedArray<Int> colors;
    TypedArray<double> times;
    for (Dictionary step : result->flash_steps) {
        if (to_int(step["register"_s]) == 53281) {
            colors.append(to_int(step["color_index"_s]));
            times.append(to_float(step["time_seconds"_s]));
        }
    }
    assert_eq(colors, array_of<Int>({7, 1, 7, 0}));
    // Im laufenden twna gemessen (Nr. 406).
    double wait = 0.3869;
    assert_true(
        absf(times[2] - times[1] - wait) < 0.001,
        "Weiss steht die Warteschleife lang (%f s), nicht %f s"_s % array({wait, times[2] - times[1]}));
    assert_true(times[3] - times[2] > 0.5, "Gelb steht die ganze Abwaertsrampe"_s);
}

static const ClassBinder<TestSidEffectRenderer> binder_TestSidEffectRenderer(
    "TestSidEffectRenderer", "res://tests/test_sid_effect_renderer.gd", [](ClassInfo& c) {
        c.test("test_attack_times_match_the_sid_datasheet", &TestSidEffectRenderer::test_attack_times_match_the_sid_datasheet);
        c.test(
            "test_decay_is_derived_and_lands_on_the_datasheet_ratio",
            &TestSidEffectRenderer::test_decay_is_derived_and_lands_on_the_datasheet_ratio);
        c.test("test_sustain_nibble_mirrors_into_both_halves", &TestSidEffectRenderer::test_sustain_nibble_mirrors_into_both_halves);
        c.test(
            "test_envelope_generator_rises_then_falls_to_silence",
            &TestSidEffectRenderer::test_envelope_generator_rises_then_falls_to_silence);
        c.test(
            "test_expression_evaluator_handles_the_forms_used_in_the_drivers",
            &TestSidEffectRenderer::test_expression_evaluator_handles_the_forms_used_in_the_drivers);
        c.test("test_fnr_matches_the_original_definition", &TestSidEffectRenderer::test_fnr_matches_the_original_definition);
        c.test(
            "test_unknown_variable_is_an_error_not_a_silent_zero",
            &TestSidEffectRenderer::test_unknown_variable_is_an_error_not_a_silent_zero);
        c.test("test_random_with_the_jiffy_clock_is_evaluable", &TestSidEffectRenderer::test_random_with_the_jiffy_clock_is_evaluable);
        c.test(
            "test_jiffy_clock_outside_a_random_call_stays_an_error",
            &TestSidEffectRenderer::test_jiffy_clock_outside_a_random_call_stays_an_error);
        c.test(
            "test_hit_subroutine_renders_high_noise_with_the_original_envelope",
            &TestSidEffectRenderer::test_hit_subroutine_renders_high_noise_with_the_original_envelope);
        c.test(
            "test_magic_subroutine_is_ring_modulated_triangle", &TestSidEffectRenderer::test_magic_subroutine_is_ring_modulated_triangle);
        c.test(
            "test_low_noise_subroutine_stays_inside_the_original_random_range",
            &TestSidEffectRenderer::test_low_noise_subroutine_stays_inside_the_original_random_range);
        c.test(
            "test_flight_sweep_rings_on_after_the_measured_ramp",
            &TestSidEffectRenderer::test_flight_sweep_rings_on_after_the_measured_ramp);
        c.test("test_spell_sweep_couples_sound_and_screen_flash", &TestSidEffectRenderer::test_spell_sweep_couples_sound_and_screen_flash);
        c.test(
            "test_continuation_lines_are_silent_without_being_an_error",
            &TestSidEffectRenderer::test_continuation_lines_are_silent_without_being_an_error);
        c.test("test_rendered_stream_is_sixteen_bit_mono", &TestSidEffectRenderer::test_rendered_stream_is_sixteen_bit_mono);
        c.test(
            "test_rendered_signal_stays_within_the_measured_level_band",
            &TestSidEffectRenderer::test_rendered_signal_stays_within_the_measured_level_band);
        c.test("test_every_catalog_effect_renders_without_error", &TestSidEffectRenderer::test_every_catalog_effect_renders_without_error);
        c.test(
            "test_catalog_exposes_the_central_subroutines_by_caller_count",
            &TestSidEffectRenderer::test_catalog_exposes_the_central_subroutines_by_caller_count);
        c.test(
            "test_single_voice_peak_matches_the_live_measurement",
            &TestSidEffectRenderer::test_single_voice_peak_matches_the_live_measurement);
        c.test("test_all_waveforms_share_one_level", &TestSidEffectRenderer::test_all_waveforms_share_one_level);
        c.test("test_step_attack_matches_the_measured_rise_time", &TestSidEffectRenderer::test_step_attack_matches_the_measured_rise_time);
        c.test(
            "test_encounter_start_sounds_despite_being_gated_off_at_line_end",
            &TestSidEffectRenderer::test_encounter_start_sounds_despite_being_gated_off_at_line_end);
        c.test(
            "test_encounter_start_ramps_its_two_voices_in_opposite_directions",
            &TestSidEffectRenderer::test_encounter_start_ramps_its_two_voices_in_opposite_directions);
        c.test(
            "test_ring_modulated_triangle_stays_at_the_carrier_frequency",
            &TestSidEffectRenderer::test_ring_modulated_triangle_stays_at_the_carrier_frequency);
        c.test(
            "test_noise_phase_carries_from_one_effect_to_the_next",
            &TestSidEffectRenderer::test_noise_phase_carries_from_one_effect_to_the_next);
        c.test("test_a_fresh_renderer_reproduces_the_same_noise", &TestSidEffectRenderer::test_a_fresh_renderer_reproduces_the_same_noise);
        c.test(
            "test_a_voice_without_noise_leaves_the_register_alone",
            &TestSidEffectRenderer::test_a_voice_without_noise_leaves_the_register_alone);
        c.test(
            "test_a_sound_split_over_two_lines_needs_the_whole_sequence",
            &TestSidEffectRenderer::test_a_sound_split_over_two_lines_needs_the_whole_sequence);
        c.test("test_the_catalog_carries_the_sequences", &TestSidEffectRenderer::test_the_catalog_carries_the_sequences);
        c.test(
            "test_a_trailing_reset_does_not_start_a_new_sound", &TestSidEffectRenderer::test_a_trailing_reset_does_not_start_a_new_sound);
        c.test(
            "test_a_trailing_reset_ends_the_sound_with_its_ramp",
            &TestSidEffectRenderer::test_a_trailing_reset_ends_the_sound_with_its_ramp);
        c.test("test_the_catalog_separates_the_inner_loop", &TestSidEffectRenderer::test_the_catalog_separates_the_inner_loop);
        c.test("test_a_nested_ramp_produces_the_inner_values", &TestSidEffectRenderer::test_a_nested_ramp_produces_the_inner_values);
        c.test(
            "test_inner_bounds_may_depend_on_the_outer_variable",
            &TestSidEffectRenderer::test_inner_bounds_may_depend_on_the_outer_variable);
        c.test("test_a_trailing_delay_loop_is_not_an_inner_ramp", &TestSidEffectRenderer::test_a_trailing_delay_loop_is_not_an_inner_ramp);
        c.test(
            "test_a_reset_in_the_loop_body_strikes_every_pass", &TestSidEffectRenderer::test_a_reset_in_the_loop_body_strikes_every_pass);
        c.test("test_the_magic_bomb_flashes_nine_times", &TestSidEffectRenderer::test_the_magic_bomb_flashes_nine_times);
        c.test(
            "test_an_enemy_spell_lights_the_screen_until_it_is_decided",
            &TestSidEffectRenderer::test_an_enemy_spell_lights_the_screen_until_it_is_decided);
        c.test("test_the_hold_after_a_strike_is_rolled_per_pass", &TestSidEffectRenderer::test_the_hold_after_a_strike_is_rolled_per_pass);
        c.test("test_the_border_flash_of_a_strike_is_short", &TestSidEffectRenderer::test_the_border_flash_of_a_strike_is_short);
        c.test(
            "test_a_toggling_basic_variable_carries_across_lines_and_iterations",
            &TestSidEffectRenderer::test_a_toggling_basic_variable_carries_across_lines_and_iterations);
        c.test(
            "test_the_same_toggle_appears_in_the_skull_keep_with_other_numbers",
            &TestSidEffectRenderer::test_the_same_toggle_appears_in_the_skull_keep_with_other_numbers);
        c.test(
            "test_an_unresolvable_assignment_leaves_the_variable_unknown",
            &TestSidEffectRenderer::test_an_unresolvable_assignment_leaves_the_variable_unknown);
        c.test(
            "test_a_loop_split_over_two_lines_is_read_as_one_loop",
            &TestSidEffectRenderer::test_a_loop_split_over_two_lines_is_read_as_one_loop);
        c.test(
            "test_the_join_rule_still_guards_against_unmeasured_loops",
            &TestSidEffectRenderer::test_the_join_rule_still_guards_against_unmeasured_loops);
        c.test(
            "test_the_waveform_chosen_while_gating_off_still_sounds",
            &TestSidEffectRenderer::test_the_waveform_chosen_while_gating_off_still_sounds);
        c.test(
            "test_the_test_bit_keeps_the_voice_silent_until_it_is_released",
            &TestSidEffectRenderer::test_the_test_bit_keeps_the_voice_silent_until_it_is_released);
        c.test(
            "test_clearing_the_control_byte_does_not_take_the_waveform_away",
            &TestSidEffectRenderer::test_clearing_the_control_byte_does_not_take_the_waveform_away);
        c.test(
            "test_wall_bump_flash_lasts_as_long_as_the_whole_line",
            &TestSidEffectRenderer::test_wall_bump_flash_lasts_as_long_as_the_whole_line);
        c.test(
            "test_an_unmeasured_assignment_still_costs_no_time", &TestSidEffectRenderer::test_an_unmeasured_assignment_still_costs_no_time);
        c.test(
            "test_a_wait_loop_holds_the_gate_until_its_measured_end",
            &TestSidEffectRenderer::test_a_wait_loop_holds_the_gate_until_its_measured_end);
        c.test(
            "test_a_gate_set_again_in_the_same_instant_is_no_release",
            &TestSidEffectRenderer::test_a_gate_set_again_in_the_same_instant_is_no_release);
        c.test(
            "test_an_explicit_gate_off_releases_from_the_decay", &TestSidEffectRenderer::test_an_explicit_gate_off_releases_from_the_decay);
        c.test(
            "test_an_empty_loop_does_not_take_the_place_of_the_next_ramp",
            &TestSidEffectRenderer::test_an_empty_loop_does_not_take_the_place_of_the_next_ramp);
    });

}  // namespace ddd
