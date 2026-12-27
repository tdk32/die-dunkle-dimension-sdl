// Uebersetzt aus tests/test_original_sound_effect_catalog.gd
#include "tests/suite.h"

namespace ddd {

// Prueft den aus den Originaltreibern extrahierten Klangkatalog
// (tools/extract_sound_effects.py -> data/audio/original_sound_effects.json)
// gegen die in docs/original_sound_effect_analysis.md belegten Befunde.
// Vorbild: tests/test_skull_keep_map_extraction.gd -- Trennung zwischen
// "Datei ist plausibel" und "Regel steht so im Original".
class TestOriginalSoundEffectCatalog : public McpTestSuite {
    DDD_CLASS(TestOriginalSoundEffectCatalog, McpTestSuite)
public:
    inline static const String CATALOG_PATH = "res://data/audio/original_sound_effects.json"_s;
    // SID-Basis `S=54272` (`$D400`), in Zeile 1 jedes Treibers gesetzt.
    static constexpr Int SID_BASE = 54272;
    // PAL-Systemtakt; validiert daran, dass die twnn-Melodie damit exakte
    // gleichstufige Tonhoehen ergibt (Analyse Abschnitt 1).
    static constexpr double PAL_CLOCK_HZ = 985248.0;

    String suite_name() override;
    Dictionary _catalog();
    Array _effects();
    Dictionary _effect(String effect_id);
    void test_catalog_exists_and_declares_the_sid_base();
    void test_every_effect_carries_driver_line_and_raw_source();
    void test_reset_routine_is_documented_as_clearing_voice_one_and_two();
    void test_no_in_game_music_is_recorded_as_confirmed();
    void test_world_map_flight_sweep_matches_the_original_line();
    void test_shared_combat_subroutine_decodes_noise_with_gate();
    void test_dragon_melody_note_decodes_to_a_musical_pitch();
    void test_every_sweep_carries_a_measured_duration();
    void test_no_sweep_body_is_left_unmeasured();
    void test_variable_lookup_effect_is_quantified();
    void test_catalog_records_the_order_of_pokes_within_a_line();
    void test_sweep_body_keeps_sound_and_flash_interleaved();
    void test_dot_shorthand_is_decoded_as_colour_zero();
    void test_the_wall_bump_records_that_it_falls_through();
    void test_fallthrough_and_sequence_never_describe_the_same_pair();
    void test_every_fallthrough_points_forward_within_its_own_driver();
};

String TestOriginalSoundEffectCatalog::suite_name() {
    return "original_sound_effect_catalog"_s;
}

Dictionary TestOriginalSoundEffectCatalog::_catalog() {
    String text = FileAccess::get_file_as_string(CATALOG_PATH);
    assert_true(!text.is_empty(), "Katalog fehlt oder ist leer: %s"_s % CATALOG_PATH);
    Variant data = JSON::parse_string(text);
    assert_true(is<Dictionary>(data), "Katalog ist kein JSON-Objekt"_s);
    return data.to<Dictionary>();
}

Array TestOriginalSoundEffectCatalog::_effects() {
    return _catalog().get("effects"_s, Array()).to<Array>();
}

Dictionary TestOriginalSoundEffectCatalog::_effect(String effect_id) {
    for (Variant entry : _effects()) {
        if (to_string(entry.to<Dictionary>().get("effect_id"_s, ""_s)) == effect_id) {
            return entry.to<Dictionary>();
        }
    }
    assert_true(false, "Klangstelle fehlt: %s"_s % effect_id);
    return Dictionary();
}

// --- Grunddaten ---

void TestOriginalSoundEffectCatalog::test_catalog_exists_and_declares_the_sid_base() {
    Dictionary catalog = _catalog();
    assert_eq(to_int(catalog.get("sid_base_address"_s, 0)), SID_BASE);
    assert_eq(to_float(catalog.get("pal_clock_hz"_s, 0.0)), PAL_CLOCK_HZ);
    [&] {
        const bool part1 = _effects().size() > 200;
        const String part2 = "zu wenige Klangstellen: %d"_s % _effects().size();
        return assert_true(part1, part2);
    }();
}

// Jede Stelle muss ihre Herkunft mitbringen, sonst ist der Katalog nicht
// nachpruefbar.
void TestOriginalSoundEffectCatalog::test_every_effect_carries_driver_line_and_raw_source() {
    for (Variant entry : _effects()) {
        Dictionary effect = entry.to<Dictionary>();
        String id = to_string(effect.get("effect_id"_s, ""_s));
        assert_true(to_string(effect.get("driver"_s, ""_s)).begins_with("twn"_s), "Treiber fehlt: %s"_s % id);
        assert_true(to_int(effect.get("line"_s, 0)) > 0, "Zeilennummer fehlt: %s"_s % id);
        assert_true(!to_string(effect.get("raw_line"_s, ""_s)).is_empty(), "Originalzeile fehlt: %s"_s % id);
        // ERWEITERT 2026-08-19: bis dahin musste JEDE Rohzeile selbst eine
        // SID-Poke tragen. Seit die Rumpfdauer der Trainingsschleifen
        // gemessen ist, kann eine Klangstelle auch am SCHLEIFENKOPF sitzen,
        // der nur `FOR` und `SYS6041` enthaelt -- `twnf` Z. 1114 ist der
        // erste solche Fall. Sein Klang steht in der angehaengten
        // Folgezeile, und der Eintrag traegt ihn als Sweep.
        String raw = to_string(effect.get("raw_line"_s, ""_s));
        if (!raw.contains("POKES"_s)) {
            // Seit Nr. 519 auch eine Zeile, die ihren Klang per `GOSUB` ruft.
            assert_true(raw.contains("FOR"_s) || effect.has("unrolls_line"_s), "weder SID-Poke noch Schleifenkopf: %s"_s % id);
            assert_true(effect.get("sweeps"_s, Array()).to<Array>().size() > 0, "Schleifenkopf ohne zusammengelegten Klang: %s"_s % id);
        }
    }
}

// --- SYS6041 ---

// ddd.asmb.prg $1799: LDX #$0E / LDA #$00 / STA $D3FF,X / DEX / BNE / RTS.
void TestOriginalSoundEffectCatalog::test_reset_routine_is_documented_as_clearing_voice_one_and_two() {
    Dictionary reset = _catalog().get("reset_routine"_s, Dictionary()).to<Dictionary>();
    assert_eq(to_int(reset.get("sys_address"_s, 0)), 6041);
    assert_eq(to_string(reset.get("clears"_s, ""_s)), "$D400-$D40D"_s);
}

// --- Musik ---

// ddd.intr.prg Z. 590 stoppt den Musikspieler mit SYS37925, bevor in die
// Charaktererstellung gekettet wird; danach ruft kein Treiber mehr hinein.
void TestOriginalSoundEffectCatalog::test_no_in_game_music_is_recorded_as_confirmed() {
    Dictionary music = _catalog().get("no_in_game_music"_s, Dictionary()).to<Dictionary>();
    assert_true(truthy(music.get("confirmed"_s, false)));
    assert_true(to_string(music.get("note"_s, ""_s)).contains("SYS37925"_s));
}

// --- Belegte Einzelstellen ---

// twna Z. 150: Fluchtklang, die haeufigste Sweepform ueberhaupt.
void TestOriginalSoundEffectCatalog::test_world_map_flight_sweep_matches_the_original_line() {
    Dictionary effect = _effect("twna_l150"_s);
    assert_eq(to_string(effect.get("kind"_s, ""_s)), "sweep"_s);
    assert_true(truthy(effect.get("resets_voices"_s, false)), "SYS6041 fehlt"_s);
    Array sweeps = effect.get("sweeps"_s, Array()).to<Array>();
    assert_eq(sweeps.size(), 1);
    Dictionary sweep = sweeps[0].to<Dictionary>();
    assert_eq(to_int(sweep.get("start"_s, -1)), 5);
    assert_eq(to_int(sweep.get("end"_s, -1)), 50);
    assert_eq(to_int(sweep.get("iterations"_s, -1)), 46);
    assert_eq(to_string(sweep.get("direction"_s, ""_s)), "rising"_s);
    assert_eq(to_string(sweep.get("timing_confidence"_s, ""_s)), "measured"_s);
    // Im laufenden twna zyklengenau gemessen (Nr. 406).
    assert_true(
        absf(to_float(sweep.get("duration_seconds"_s, 0.0)) - 0.2482) < 0.001,
        "Dauer weicht ab: %s"_s % sweep.get("duration_seconds"_s, 0.0));
}

// twna Z. 592: eine der drei zentralen Kampf-Unterroutinen. Rauschen
// (Steuerbyte 129 = $81), zufaellige tiefe Tonhoehe.
void TestOriginalSoundEffectCatalog::test_shared_combat_subroutine_decodes_noise_with_gate() {
    Dictionary effect = _effect("twna_l592"_s);
    assert_true(truthy(effect.get("is_subroutine"_s, false)));
    assert_true(to_int(effect.get("caller_count"_s, 0)) >= 8, "Aufrufzahl zu klein"_s);
    Array voices = effect.get("voices"_s, Array()).to<Array>();
    assert_eq(voices.size(), 1);
    Dictionary voice = voices[0].to<Dictionary>();
    assert_eq(to_int(voice.get("voice"_s, 0)), 1);
    Dictionary control = voice.get("control"_s, Dictionary()).to<Dictionary>();
    assert_eq(to_string(control.get("waveform"_s, ""_s)), "noise"_s);
    assert_true(truthy(control.get("gate"_s, false)));
    Dictionary envelope = voice.get("envelope"_s, Dictionary()).to<Dictionary>();
    assert_eq(to_int(envelope.get("attack_decay_raw"_s, -1)), 41);
    assert_eq(to_int(envelope.get("attack"_s, -1)), 2);
    assert_eq(to_int(envelope.get("decay"_s, -1)), 9);
    assert_true(voice.get("randomized_registers"_s, Array()).to<Array>().has("freq_hi"_s), "FNR(20) muss als zufaellig erkannt sein"_s);
}

// twnn Z. 5310: erste Note der von Hand gepokten Drachenmelodie. Volle
// 16-Bit-Tonhoehe ueber `POKES+1,hi` UND `POKES,lo`.
void TestOriginalSoundEffectCatalog::test_dragon_melody_note_decodes_to_a_musical_pitch() {
    Dictionary effect = _effect("twnn_l5310"_s);
    Dictionary registers;
    for (Variant entry : effect.get("static_pokes"_s, Array()).to<Array>()) {
        Dictionary poke = entry.to<Dictionary>();
        if (poke.has("voice"_s)) {
            registers.set("%d_%s"_s % array({to_int(poke["voice"_s]), to_string(poke["register"_s])}), poke.get("value"_s));
        }
    }
    assert_eq(to_int(registers.get("1_freq_hi"_s, -1)), 8);
    assert_eq(to_int(registers.get("1_freq_lo"_s, -1)), 180);
    Int value = Int(8) * 256 + 180;
    double hertz = value * PAL_CLOCK_HZ / 16777216.0;
    // C3 = 130,81 Hz. Waere der Systemtakt falsch, laege der Ton daneben.
    assert_true(absf(hertz - 130.81) < 0.5, "Tonhoehe %f Hz statt C3"_s % hertz);
}

// --- Zeitmessung ---

// Gemessen wird, nicht gerechnet. `composed` gibt es genau einmal: eine
// Zeile ist laenger als der 80-Zeichen-Eingabepuffer des C64 und wird aus
// zwei gemessenen Haelften zusammengesetzt.
void TestOriginalSoundEffectCatalog::test_every_sweep_carries_a_measured_duration() {
    Int total = 0;
    for (Variant entry : _effects()) {
        for (Variant raw_sweep : entry.to<Dictionary>().get("sweeps"_s, Array()).to<Array>()) {
            Dictionary sweep = raw_sweep.to<Dictionary>();
            total += 1;
            String confidence = to_string(sweep.get("timing_confidence"_s, ""_s));
            assert_true(
                one_of(confidence, {"measured"_s, "composed"_s}),
                "Sweep ohne Zeitmessung (%s): %s"_s % array({confidence, sweep.get("body"_s, ""_s)}));
            assert_true(sweep.has("seconds_per_iteration"_s), "Dauer fehlt: %s"_s % sweep.get("body"_s, ""_s));
        }
    }
    assert_true(total >= 70, "zu wenige Sweeps: %d"_s % total);
}

// Alle Rumpfformen sind gemessen -- bleibt das so, faellt eine neu
// hinzukommende Form sofort auf.
void TestOriginalSoundEffectCatalog::test_no_sweep_body_is_left_unmeasured() {
    Dictionary counts = _catalog().get("counts"_s, Dictionary()).to<Dictionary>();
    assert_eq(counts.get("unmeasured_sweep_bodies"_s, Array()).to<Array>().size(), 0);
    assert_eq(to_int(counts.get("sweeps_measured"_s, 0)), to_int(counts.get("sweeps_total"_s, -1)));
}

// Der Variablensucheffekt ist die dominierende Unsicherheit der Messreihe
// und muss deshalb beziffert im Katalog stehen.
void TestOriginalSoundEffectCatalog::test_variable_lookup_effect_is_quantified() {
    Dictionary effect =
        invoke(_catalog().get("timing"_s, Dictionary()), "get"_s, "variable_lookup_effect"_s, Dictionary()).to<Dictionary>();
    Dictionary near_ = effect.get("near"_s, Dictionary()).to<Dictionary>();
    Dictionary far_ = effect.get("far"_s, Dictionary()).to<Dictionary>();
    assert_eq(to_int(near_.get("table_position"_s, 0)), 4);
    assert_eq(to_int(far_.get("table_position"_s, 0)), 12);
    double near_seconds = to_float(near_.get("seconds_per_iteration"_s, 0.0));
    double far_seconds = to_float(far_.get("seconds_per_iteration"_s, 0.0));
    assert_true(far_seconds > near_seconds, "spaetere Tabellenposition muss teurer sein"_s);
    double ratio = far_seconds / near_seconds;
    assert_true(ratio > 1.05 && ratio < 1.2, "Effekt %f ausserhalb des gemessenen Bereichs"_s % ratio);
}

// --- Schema 2: Reihenfolge von Ton und Blitz ---

// Ton und Bildschirmblitz sind im Original EIN Ereignis. Damit der Generator
// sie zeitlich verzahnen kann, braucht er ihre REIHENFOLGE -- zwei getrennte
// Listen genuegen nicht.
void TestOriginalSoundEffectCatalog::test_catalog_records_the_order_of_pokes_within_a_line() {
    assert_true(to_int(_catalog().get("schema_version"_s, 0)) >= 2, "line_events/body_events gibt es erst ab schema_version 2"_s);
    // twna Z. 309: Farbe 13 VOR der Rampe, Farbe 0 danach.
    Dictionary effect = _effect("twna_l309"_s);
    Array events = effect.get("line_events"_s, Array()).to<Array>();
    assert_true(events.size() > 0, "Zeilenereignisse fehlen"_s);
    PackedStringArray kinds;
    for (Variant entry : events) {
        kinds.append(to_string(entry.to<Dictionary>().get("kind"_s, ""_s)));
    }
    Int sweep_position = kinds.find("sweep"_s);
    assert_true(sweep_position > 0, "die Schleife muss mitten in der Zeile stehen"_s);
    Int flashes_before = 0;
    Int flashes_after = 0;
    for (Int index = 0, index_end = kinds.size(); index < index_end; ++index) {
        if (kinds[index] != "screen_flash"_s) {
            continue;
        }
        if (index < sweep_position) {
            flashes_before += 1;
        } else {
            flashes_after += 1;
        }
    }
    assert_eq(flashes_before, 2, "POKE53281,13 zweimal vor der Rampe"_s);
    assert_eq(flashes_after, 2, "POKE53281,0 und POKE53280,0 danach"_s);
}

// twna Z. 345 setzt die Farbe INNERHALB des Schleifenrumpfs, jeweils hinter
// einem Frequenzschritt. Diese Verzahnung steht in body_events.
void TestOriginalSoundEffectCatalog::test_sweep_body_keeps_sound_and_flash_interleaved() {
    Array sweeps = _effect("twna_l345"_s).get("sweeps"_s, Array()).to<Array>();
    assert_eq(sweeps.size(), 1);
    Array events = sweeps[0].to<Dictionary>().get("body_events"_s, Array()).to<Array>();
    assert_eq(events.size(), 6, "POKES+1,I / 2 Blitze / POKES+1,153-I / 2 Blitze"_s);
    assert_eq(to_string(events[0].to<Dictionary>().get("kind"_s, ""_s)), "sid"_s, "zuerst der Ton"_s);
    assert_eq(to_string(events[1].to<Dictionary>().get("kind"_s, ""_s)), "screen_flash"_s);
    assert_eq(to_string(events[3].to<Dictionary>().get("kind"_s, ""_s)), "sid"_s);
}

// `.` ist die C64-Kurzform fuer 0. Ein Muster, das nur Ziffern akzeptiert,
// verliert ausgerechnet die Rueckkehr auf Schwarz -- der Blitz bliebe stehen.
void TestOriginalSoundEffectCatalog::test_dot_shorthand_is_decoded_as_colour_zero() {
    Array flashes = _effect("twnm_l30053"_s).get("screen_flashes"_s, Array()).to<Array>();
    assert_eq(flashes.size(), 2, "POKE53281,2 und POKE53281,. -- beide"_s);
    assert_eq(to_int(flashes[0].to<Dictionary>().get("value"_s, -1)), 2);
    assert_eq(to_int(flashes[1].to<Dictionary>().get("value"_s, -1)), 0);
    assert_eq(to_string(flashes[1].to<Dictionary>().get("expression"_s, ""_s)), "."_s);
}

// `twnm`/`twnp` Z. 30053 hat KEIN `RETURN` und faellt nach Z. 30054 durch --
// `GOSUB30053` arbeitet also beide Zeilen ab. Der Katalog fuehrt das als
// `falls_through_to` (tools/extract_sound_effects.py::build_fallthroughs).
void TestOriginalSoundEffectCatalog::test_the_wall_bump_records_that_it_falls_through() {
    for (String driver : array_of<String>({"twnm"_s, "twnp"_s})) {
        Dictionary effect = _effect("%s_l30053"_s % driver);
        assert_eq(to_string(effect.get("falls_through_to"_s, ""_s)), "%s_l30054"_s % driver);
        assert_false(
            to_string(effect["raw_line"_s]).contains("RETURN"_s), "Der Befund haengt genau daran, dass die Zeile kein RETURN hat"_s);
        assert_true(to_string(_effect("%s_l30054"_s % driver)["raw_line"_s]).contains("RETURN"_s), "die Folgezeile beendet den GOSUB"_s);
    }
}

// Durchfallen und `sequence` sind zwei verschiedene Dinge und duerfen sich
// nicht ueberschneiden: `sequence` legt Zeilen zu EINEM Klang zusammen,
// `falls_through_to` spielt zwei eigene Klaenge nacheinander. Ein Paar in
// beiden Listen wuerde die zweite Zeile doppelt anhaengen.
void TestOriginalSoundEffectCatalog::test_fallthrough_and_sequence_never_describe_the_same_pair() {
    Int count = 0;
    for (Variant entry : _effects()) {
        Dictionary effect = entry.to<Dictionary>();
        String follower = to_string(effect.get("falls_through_to"_s, ""_s));
        if (follower.is_empty()) {
            continue;
        }
        count += 1;
        Array sequence = effect.get("sequence"_s, Array()).to<Array>();
        assert_false(sequence.has(follower), "%s fuehrt %s doppelt"_s % array({effect["effect_id"_s], follower}));
    }
    assert_true(count > 0, "es muss Durchfaelle geben, sonst prueft der Test nichts"_s);
}

// Der Durchfall zeigt IMMER auf die unmittelbar folgende Katalogzeile
// desselben Treibers -- niemals rueckwaerts und niemals in einen anderen
// Treiber. Beides waere ein Auswertungsfehler, kein Originalbefund.
void TestOriginalSoundEffectCatalog::test_every_fallthrough_points_forward_within_its_own_driver() {
    Array effects = _effects();
    Dictionary by_id;
    for (Variant entry : effects) {
        by_id.set(to_string(entry.to<Dictionary>()["effect_id"_s]), entry);
    }
    for (Variant entry : effects) {
        Dictionary effect = entry.to<Dictionary>();
        String follower_id = to_string(effect.get("falls_through_to"_s, ""_s));
        if (follower_id.is_empty()) {
            continue;
        }
        assert_true(by_id.has(follower_id), "%s zeigt auf eine unbekannte Stelle %s"_s % array({effect["effect_id"_s], follower_id}));
        Dictionary follower = by_id[follower_id].to<Dictionary>();
        assert_eq(to_string(follower["driver"_s]), to_string(effect["driver"_s]));
        assert_true(
            to_int(follower["line"_s]) > to_int(effect["line"_s]),
            "%s -> %s laeuft rueckwaerts"_s % array({effect["effect_id"_s], follower_id}));
    }
}

static const ClassBinder<TestOriginalSoundEffectCatalog> binder_TestOriginalSoundEffectCatalog(
    "TestOriginalSoundEffectCatalog", "res://tests/test_original_sound_effect_catalog.gd", [](ClassInfo& c) {
        c.test(
            "test_catalog_exists_and_declares_the_sid_base",
            &TestOriginalSoundEffectCatalog::test_catalog_exists_and_declares_the_sid_base);
        c.test(
            "test_every_effect_carries_driver_line_and_raw_source",
            &TestOriginalSoundEffectCatalog::test_every_effect_carries_driver_line_and_raw_source);
        c.test(
            "test_reset_routine_is_documented_as_clearing_voice_one_and_two",
            &TestOriginalSoundEffectCatalog::test_reset_routine_is_documented_as_clearing_voice_one_and_two);
        c.test(
            "test_no_in_game_music_is_recorded_as_confirmed",
            &TestOriginalSoundEffectCatalog::test_no_in_game_music_is_recorded_as_confirmed);
        c.test(
            "test_world_map_flight_sweep_matches_the_original_line",
            &TestOriginalSoundEffectCatalog::test_world_map_flight_sweep_matches_the_original_line);
        c.test(
            "test_shared_combat_subroutine_decodes_noise_with_gate",
            &TestOriginalSoundEffectCatalog::test_shared_combat_subroutine_decodes_noise_with_gate);
        c.test(
            "test_dragon_melody_note_decodes_to_a_musical_pitch",
            &TestOriginalSoundEffectCatalog::test_dragon_melody_note_decodes_to_a_musical_pitch);
        c.test(
            "test_every_sweep_carries_a_measured_duration", &TestOriginalSoundEffectCatalog::test_every_sweep_carries_a_measured_duration);
        c.test("test_no_sweep_body_is_left_unmeasured", &TestOriginalSoundEffectCatalog::test_no_sweep_body_is_left_unmeasured);
        c.test("test_variable_lookup_effect_is_quantified", &TestOriginalSoundEffectCatalog::test_variable_lookup_effect_is_quantified);
        c.test(
            "test_catalog_records_the_order_of_pokes_within_a_line",
            &TestOriginalSoundEffectCatalog::test_catalog_records_the_order_of_pokes_within_a_line);
        c.test(
            "test_sweep_body_keeps_sound_and_flash_interleaved",
            &TestOriginalSoundEffectCatalog::test_sweep_body_keeps_sound_and_flash_interleaved);
        c.test(
            "test_dot_shorthand_is_decoded_as_colour_zero", &TestOriginalSoundEffectCatalog::test_dot_shorthand_is_decoded_as_colour_zero);
        c.test(
            "test_the_wall_bump_records_that_it_falls_through",
            &TestOriginalSoundEffectCatalog::test_the_wall_bump_records_that_it_falls_through);
        c.test(
            "test_fallthrough_and_sequence_never_describe_the_same_pair",
            &TestOriginalSoundEffectCatalog::test_fallthrough_and_sequence_never_describe_the_same_pair);
        c.test(
            "test_every_fallthrough_points_forward_within_its_own_driver",
            &TestOriginalSoundEffectCatalog::test_every_fallthrough_points_forward_within_its_own_driver);
    });

}  // namespace ddd
