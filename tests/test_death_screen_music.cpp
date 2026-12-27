// Uebersetzt aus tests/test_death_screen_music.gd
#include "tests/suite.h"

#include "game/audio/death_screen_music_renderer.h"
#include "game/audio/original_audio_controller.h"
#include "game/audio/sid_effect_renderer.h"
#include "game/death/death_scene_controller.h"

namespace ddd {

// Die Trauermusik des Todesbildschirms (`ddd.twnr.prg` Z. 3000-3046).
//
// Belege: docs/death_screen_music_analysis.md. Die Notentabelle stammt aus
// `tools/extract_death_screen_music.py`, die Tremolo-Dauer ist im
// geladenen Treiber gemessen.
class TestDeathScreenMusic : public McpTestSuite {
    DDD_CLASS(TestDeathScreenMusic, McpTestSuite)
public:
    String suite_name() override;
    Ref<DeathScreenMusicRenderer> _renderer();
    void test_tables_have_the_original_lengths();
    void test_verse_registers_match_the_data_lines();
    void test_a_missing_bass_field_means_silence();
    void test_tremolo_cycle_carries_the_measured_duration();
    void test_sequence_plays_verse_detuned_verse_coda_twice_and_verse();
    void test_the_repeat_is_detuned_but_the_bass_is_not();
    void test_the_detuning_is_spread_not_a_fixed_interval();
    void test_only_the_final_note_of_the_last_verse_is_stretched();
    void test_the_coda_has_no_bass_although_the_data_carries_one();
    void test_total_duration_matches_the_measured_tempo();
    void test_each_part_lasts_as_long_as_on_the_original();
    void test_the_tremolo_repeats_once_per_cycle();
    void test_render_produces_audible_sixteen_bit_mono();
    void test_the_audio_controller_offers_the_dirge();
    void test_the_skull_hold_follows_the_music_not_the_old_guess();
    void test_a_note_with_bass_has_the_longer_lead();
    void test_the_coda_has_a_lead_and_a_longer_gap_between_its_passes();
};

String TestDeathScreenMusic::suite_name() {
    return "death_screen_music"_s;
}

Ref<DeathScreenMusicRenderer> TestDeathScreenMusic::_renderer() {
    Ref<DeathScreenMusicRenderer> renderer = make<DeathScreenMusicRenderer>();
    assert_true(renderer->load_default(), renderer->last_error);
    return renderer;
}

// --- Die Daten ---------------------------------------------------------------

// Z. 30 liest elf Tripel und fuenfzehn Einzelwerte.
void TestDeathScreenMusic::test_tables_have_the_original_lengths() {
    Dictionary data = _renderer()->get_data();
    assert_eq(data["verse"_s].to<Array>().size(), 11);
    assert_eq(data["coda"_s].to<Array>().size(), 5);
    assert_eq(data["unused_coda_bass_registers"_s].to<Array>().size(), 5);
}

// Z. 11000-11006: die Melodie ist H2 H2 H2 H2 D3 CIS3 CIS3 H2 H2 AIS2 H2.
void TestDeathScreenMusic::test_verse_registers_match_the_data_lines() {
    Array verse = _renderer()->get_data()["verse"_s].to<Array>();
    Array expected = array({2146, 2146, 2146, 2146, 2551, 2408, 2408, 2146, 2146, 2025, 2145});
    for (Int index = 0, index_end = expected.size(); index < index_end; ++index) {
        assert_eq(to_int(verse[index].to<Dictionary>()["melody_register"_s]), to_int(expected[index]), "Note %d"_s % index);
    }
}

// Z. 3004 `IFXTHEN…`: ein leeres DATA-Feld heisst, dass Stimme 2 schweigt.
void TestDeathScreenMusic::test_a_missing_bass_field_means_silence() {
    Array verse = _renderer()->get_data()["verse"_s].to<Array>();
    for (Int index : array_of<Int>({2, 5, 7, 9})) {
        assert_eq(to_float(verse[index].to<Dictionary>()["bass_hz"_s]), 0.0, "Note %d hat keinen Bass"_s % index);
    }
    for (Int index : array_of<Int>({0, 3, 6, 10})) {
        assert_true(to_float(verse[index].to<Dictionary>()["bass_hz"_s]) > 0.0, "Note %d hat einen Bass"_s % index);
    }
}

// Die gemessene Zykluszeit: 6,881 J im laufenden Stueck (Nr. 346, Ton fuer
// Ton; die 6,8625 vom 2026-08-19 waren ohne die Sprites gemessen), in der
// Schlussstrophe ohne Sprites 6,805 J.
void TestDeathScreenMusic::test_tremolo_cycle_carries_the_measured_duration() {
    Dictionary data = _renderer()->get_data();
    Dictionary tremolo = data["tremolo"_s].to<Dictionary>();
    assert_true(absf(to_float(tremolo["cycle_jiffies"_s]) - 6.881) < 0.0001);
    Dictionary final_step = data["sequence"_s].to<Array>()[3].to<Dictionary>();
    assert_true(absf(to_float(final_step["cycle_seconds"_s]) * 60.0 - 6.805) < 0.001, "Schlussstrophe ohne Sprites"_s);
    // Vierzehn Lautstaerkewerte, mit dem Sprung von 10 auf 15 (Z. 3006).
    Array steps = tremolo["steps"_s].to<Array>();
    assert_eq(steps.size(), 14);
    assert_eq(to_int(steps[4]), 10);
    assert_eq(to_int(steps[5]), 15);
    // Die Schlusspassage zaehlt gruober: STEP 2 (Z. 3044/3045).
    assert_eq(tremolo["steps_coda"_s].to<Array>().size(), 9);
}

// --- Die Notenfolge ----------------------------------------------------------

// Z. 3002 -> 3022 -> 3040 (zweimal) -> 3001: vier Teile, 11+11+5+5+11 Noten.
void TestDeathScreenMusic::test_sequence_plays_verse_detuned_verse_coda_twice_and_verse() {
    TypedArray<Dictionary> notes = _renderer()->build_note_sequence();
    assert_eq(notes.size(), 11 + 11 + 5 + 5 + 11);
    assert_eq(to_string(notes[0]["part"_s]), "verse"_s);
    assert_eq(to_string(notes[22]["part"_s]), "coda"_s);
    assert_eq(to_string(notes[32]["part"_s]), "verse"_s);
}

// Z. 3012 `X=X^1.02`: die Wiederholung transponiert GESPREIZT -- und nur
// die Melodie. Z. 3024 ruft weiterhin GOSUB3010, der Bass bleibt stehen.
void TestDeathScreenMusic::test_the_repeat_is_detuned_but_the_bass_is_not() {
    TypedArray<Dictionary> notes = _renderer()->build_note_sequence();
    Dictionary first = notes[0];
    Dictionary repeat = notes[11];
    assert_true(to_float(repeat["melody_hz"_s]) > to_float(first["melody_hz"_s]), "die Wiederholung liegt hoeher"_s);
    double ratio = to_float(repeat["melody_hz"_s]) / to_float(first["melody_hz"_s]);
    assert_true(absf(ratio - 1.1658) < 0.001, "Verhaeltnis %f"_s % ratio);
    assert_eq(to_float(repeat["bass_hz"_s]), to_float(first["bass_hz"_s]), "der Bass wird NICHT mittransponiert"_s);
}

// Und die Spreizung ist wirklich eine: eine hoehere Note rueckt weiter.
void TestDeathScreenMusic::test_the_detuning_is_spread_not_a_fixed_interval() {
    TypedArray<Dictionary> notes = _renderer()->build_note_sequence();
    double low_ratio = to_float(notes[11]["melody_hz"_s]) / to_float(notes[0]["melody_hz"_s]);
    double high_ratio = to_float(notes[15]["melody_hz"_s]) / to_float(notes[4]["melody_hz"_s]);
    assert_true(high_ratio > low_ratio, "die hoehere Note rueckt weiter: %f gegen %f"_s % array({high_ratio, low_ratio}));
}

// Z. 3046 `TN(10)=20`: nur der Schlusston des LETZTEN Durchgangs.
void TestDeathScreenMusic::test_only_the_final_note_of_the_last_verse_is_stretched() {
    TypedArray<Dictionary> notes = _renderer()->build_note_sequence();
    Dictionary first_verse_end = notes[10];
    Dictionary last_verse_end = notes[notes.size() - 1];
    assert_true(
        to_float(last_verse_end["seconds"_s]) > to_float(first_verse_end["seconds"_s]),
        "%f gegen %f"_s % array({to_float(last_verse_end["seconds"_s]), to_float(first_verse_end["seconds"_s])}));
    // Ohne den gemessenen Vorlauf (Z. 3004) gezaehlt, in Zyklen des eigenen
    // Teils -- die Schlussstrophe hat einen kuerzeren (Nr. 346).
    double first_cycles = (to_float(first_verse_end["seconds"_s]) - to_float(first_verse_end["lead_seconds"_s]))
                          / to_float(first_verse_end["cycle_seconds"_s]);
    double last_cycles =
        (to_float(last_verse_end["seconds"_s]) - to_float(last_verse_end["lead_seconds"_s])) / to_float(last_verse_end["cycle_seconds"_s]);
    assert_true(absf(first_cycles - 12.0) < 0.001, "erster Durchgang %f Zyklen"_s % first_cycles);
    assert_true(absf(last_cycles - 20.0) < 0.001, "letzter Durchgang %f Zyklen"_s % last_cycles);
}

// Die Schlusspassage schweigt zweistimmig -- Z. 3042-3046 fassen Stimme 2
// nie an, obwohl Z. 12000 fuenf Bassnoten dafuer mitbringt.
void TestDeathScreenMusic::test_the_coda_has_no_bass_although_the_data_carries_one() {
    Ref<DeathScreenMusicRenderer> renderer = _renderer();
    for (Dictionary note : renderer->build_note_sequence()) {
        if (to_string(note["part"_s]) == "coda"_s) {
            assert_eq(to_float(note["bass_hz"_s]), 0.0);
        }
    }
    Array unused = renderer->get_data()["unused_coda_bass_registers"_s].to<Array>();
    assert_eq(to_int(unused[0]), 1114, "die ungenutzte Basslinie steht trotzdem in den Daten"_s);
}

// Abweichung Nr. 337, am Original gemessen: von Z. 3001 bis Z. 50 vergehen
// 1960 Jiffies = 32,67 s. Bis dahin spielte der Port nur die Tremolo-Zyklen
// (26,3 s) -- ohne Vorlauf und Pause zwischen den Toenen.
void TestDeathScreenMusic::test_total_duration_matches_the_measured_tempo() {
    double total = _renderer()->total_seconds();
    assert_true(absf(total - 1960.0 / 60.0) < 0.33, "Gesamtdauer %f s, gemessen 32,67 s"_s % total);
}

// Die vier Teile, wie lange sie am Original dauern (Jiffies, Gate-an bis
// zum naechsten Teil). Nr. 346, Ton fuer Ton gemessen, zwei Laeufe gleich
// bis 0,05 J: Strophe 443,92 + 26,08, Wiederholung 485,95 + 5,44,
// Schlusspassage 490,80 + 5,99, letzte Strophe 493,49 (bis zum letzten
// Gate-aus). Vorher galt 2 % auf einen groben Lauf (469/492/497/496) -- und
// der Port lag in allen vier Teilen daneben, weil sich drei Fehler in
// Strophe 1 fast aufhoben. Jetzt 0,5 J -- daran haengt die Animation.
void TestDeathScreenMusic::test_each_part_lasts_as_long_as_on_the_original() {
    TypedArray<double> starts = _renderer()->section_start_seconds();
    assert_eq(starts.size(), 5, "vier Teile und das Ende"_s);
    Array measured = array({470.0, 491.39, 496.79, 493.49});
    for (Int index = 0; index < 4; ++index) {
        double length = (starts[index + 1] - starts[index]) * 60.0;
        assert_true(
            absf((length - measured[index]).to<double>()) < 0.5,
            "Teil %d: %.1f J, gemessen %.0f"_s % array({index, length, measured[index]}));
    }
}

// Ein Tremolo-Durchlauf dauert EINEN Zyklus und wiederholt sich (Nr. 337)
// -- nicht einen Durchlauf je Note. Ein Achtzyklenton zittert achtmal.
void TestDeathScreenMusic::test_the_tremolo_repeats_once_per_cycle() {
    Dictionary note = _renderer()->build_note_sequence()[0];
    double cycles = (to_float(note["seconds"_s]) - to_float(note["lead_seconds"_s])) / to_float(note["cycle_seconds"_s]);
    assert_true(absf(cycles - 8.0) < 0.001, "erster Ton: %f Zyklen"_s % cycles);
}

// --- Die Synthese ------------------------------------------------------------

void TestDeathScreenMusic::test_render_produces_audible_sixteen_bit_mono() {
    Ref<DeathScreenMusicRenderer> renderer = _renderer();
    Ref<AudioStreamWAV> stream = renderer->render();
    assert_true(stream != nullptr, renderer->last_error);
    assert_eq(stream->format, AudioStreamWAV::FORMAT_16_BITS);
    assert_false(stream->stereo);
    assert_eq(stream->mix_rate, SidEffectRenderer::SAMPLE_RATE);
    Int peak = 0;
    PackedByteArray data = stream->data;
    // Stichprobe reicht: eine stumme Synthese faellt schon hier auf.
    Int step = maxi(data.size() / 2 / 20000, 1);
    Int index = 0;
    while (index * 2 + 1 < data.size()) {
        peak = maxi(peak, absi(data.decode_s16(index * 2)));
        index += step;
    }
    assert_true(peak > 1000, "die Melodie muss hoerbar sein, Spitze %d"_s % peak);
}

// --- Verdrahtung im Todesbildschirm ------------------------------------------

// twnr Z. 40 endet auf `GOTO3000`: die Musik setzt unmittelbar nach
// "DU BIST TOT!" ein. Bis 2026-08-19 war der Todesbildschirm stumm.
void TestDeathScreenMusic::test_the_audio_controller_offers_the_dirge() {
    Ref<OriginalAudioController> controller = make<OriginalAudioController>();
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(controller);
    // NOTIFICATION_READY von Hand: `add_child()` stellt sie nicht selbst zu.
    // Godot tut das im naechsten Frame, und der headless-Ersatzlaeufer
    // arbeitet alle Suiten in `_initialize()` ab, ohne einen einzigen
    // Frame -- jedes `@onready`-Feld der Szene bliebe null (2026-09-07
    // gemessen). Im EDITOR stellt `add_child()` READY dagegen SOFORT zu --
    // dort liefe `_ready()` sonst ein zweites Mal (am 2026-09-07 gemessen:
    // `is_node_ready()` ist direkt hinter `add_child()` schon wahr). Daher
    // die Abfrage davor.
    if (!controller->is_node_ready()) {
        controller->propagate_notification(Node::NOTIFICATION_READY);
    }
    Ref<AudioStreamWAV> stream = controller->get_death_screen_music_stream();
    assert_true(stream != nullptr, controller->last_warning);
    // Zweiter Aufruf liefert dieselbe Instanz -- 26 Sekunden Synthese
    // sollen nicht zweimal laufen.
    assert_true(stream == controller->get_death_screen_music_stream(), "der gerenderte Stream wird behalten"_s);
    assert_true(controller->get_death_screen_music_seconds() > 24.0);
    controller->queue_free();
}

// Die Haltezeit des Totenkopfs ist im Original keine freie Wahl, sondern
// die Spielzeit der Musik. Der bisherige Wert (2 s) war ausdruecklich ein
// Naeherungswert und bleibt nur als Rueckfall stehen.
void TestDeathScreenMusic::test_the_skull_hold_follows_the_music_not_the_old_guess() {
    Ref<DeathScreenMusicRenderer> renderer = _renderer();
    assert_true(
        renderer->total_seconds() > DeathSceneController::SKULL_HOLD_SECONDS * 10.0,
        "die Musik laeuft um ein Vielfaches laenger als der alte Naeherungswert"_s);
}

// Nr. 346: Z. 3004 setzt den Bass nur `IFX`. Ein Ton mit Bass braucht
// 2,3 J laenger bis zum Tremolo -- gemessen 3,49 gegen 1,18 J (Strophe 1).
void TestDeathScreenMusic::test_a_note_with_bass_has_the_longer_lead() {
    TypedArray<Dictionary> notes = _renderer()->build_note_sequence();
    double with_bass = -1.0;
    double without_bass = -1.0;
    for (Int index = 0; index < 11; ++index) {
        Dictionary note = notes[index];
        if (to_float(note["bass_hz"_s]) > 0.0) {
            with_bass = to_float(note["lead_seconds"_s]) * 60.0;
        } else {
            without_bass = to_float(note["lead_seconds"_s]) * 60.0;
        }
    }
    assert_true(absf(with_bass - 3.49) < 0.01, "mit Bass %.2f J"_s % with_bass);
    assert_true(absf(without_bass - 1.18) < 0.01, "ohne Bass %.2f J"_s % without_bass);
}

// Nr. 346: die Schlusspassage hat einen Vorlauf (0,83 J) und zwischen den
// beiden Durchgaengen `FORL=0TO1` eine laengere Pause (4,04 statt 3,03 J).
void TestDeathScreenMusic::test_the_coda_has_a_lead_and_a_longer_gap_between_its_passes() {
    TypedArray<Dictionary> coda;
    for (Dictionary note : _renderer()->build_note_sequence()) {
        if (to_int(note["section"_s]) == 2) {
            coda.append(note);
        }
    }
    assert_eq(coda.size(), 10, "zwei Durchgaenge zu je fuenf Toenen"_s);
    assert_true(absf(to_float(coda[0]["lead_seconds"_s]) * 60.0 - 0.83) < 0.01, "Vorlauf"_s);
    assert_true(absf(to_float(coda[0]["gap_seconds"_s]) * 60.0 - 3.03) < 0.01, "Pause im Durchgang"_s);
    assert_true(absf(to_float(coda[4]["gap_seconds"_s]) * 60.0 - 4.04) < 0.01, "Pause zwischen den Durchgaengen"_s);
    assert_true(absf(to_float(coda[9]["gap_seconds"_s]) * 60.0 - 5.99) < 0.01, "Uebergang in die Schlussstrophe"_s);
}

static const ClassBinder<TestDeathScreenMusic> binder_TestDeathScreenMusic(
    "TestDeathScreenMusic", "res://tests/test_death_screen_music.gd", [](ClassInfo& c) {
        c.test("test_tables_have_the_original_lengths", &TestDeathScreenMusic::test_tables_have_the_original_lengths);
        c.test("test_verse_registers_match_the_data_lines", &TestDeathScreenMusic::test_verse_registers_match_the_data_lines);
        c.test("test_a_missing_bass_field_means_silence", &TestDeathScreenMusic::test_a_missing_bass_field_means_silence);
        c.test("test_tremolo_cycle_carries_the_measured_duration", &TestDeathScreenMusic::test_tremolo_cycle_carries_the_measured_duration);
        c.test(
            "test_sequence_plays_verse_detuned_verse_coda_twice_and_verse",
            &TestDeathScreenMusic::test_sequence_plays_verse_detuned_verse_coda_twice_and_verse);
        c.test("test_the_repeat_is_detuned_but_the_bass_is_not", &TestDeathScreenMusic::test_the_repeat_is_detuned_but_the_bass_is_not);
        c.test("test_the_detuning_is_spread_not_a_fixed_interval", &TestDeathScreenMusic::test_the_detuning_is_spread_not_a_fixed_interval);
        c.test(
            "test_only_the_final_note_of_the_last_verse_is_stretched",
            &TestDeathScreenMusic::test_only_the_final_note_of_the_last_verse_is_stretched);
        c.test(
            "test_the_coda_has_no_bass_although_the_data_carries_one",
            &TestDeathScreenMusic::test_the_coda_has_no_bass_although_the_data_carries_one);
        c.test("test_total_duration_matches_the_measured_tempo", &TestDeathScreenMusic::test_total_duration_matches_the_measured_tempo);
        c.test("test_each_part_lasts_as_long_as_on_the_original", &TestDeathScreenMusic::test_each_part_lasts_as_long_as_on_the_original);
        c.test("test_the_tremolo_repeats_once_per_cycle", &TestDeathScreenMusic::test_the_tremolo_repeats_once_per_cycle);
        c.test("test_render_produces_audible_sixteen_bit_mono", &TestDeathScreenMusic::test_render_produces_audible_sixteen_bit_mono);
        c.test("test_the_audio_controller_offers_the_dirge", &TestDeathScreenMusic::test_the_audio_controller_offers_the_dirge);
        c.test(
            "test_the_skull_hold_follows_the_music_not_the_old_guess",
            &TestDeathScreenMusic::test_the_skull_hold_follows_the_music_not_the_old_guess);
        c.test("test_a_note_with_bass_has_the_longer_lead", &TestDeathScreenMusic::test_a_note_with_bass_has_the_longer_lead);
        c.test(
            "test_the_coda_has_a_lead_and_a_longer_gap_between_its_passes",
            &TestDeathScreenMusic::test_the_coda_has_a_lead_and_a_longer_gap_between_its_passes);
    });

}  // namespace ddd
