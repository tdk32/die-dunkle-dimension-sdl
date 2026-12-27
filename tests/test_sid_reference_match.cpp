// Uebersetzt aus tests/test_sid_reference_match.gd
#include "tests/suite.h"

#include "game/audio/original_sound_effect_catalog.h"
#include "game/audio/sid_effect_render_result.h"
#include "game/audio/sid_effect_renderer.h"

namespace ddd {

// Vergleicht die Synthese mit dem, was der ECHTE SID liefert.
//
// `data/audio/original_sound_reference.json` entsteht in
// `tools/render_reference_sounds.py`: dort spielt eine eigene VICE-Instanz
// jede Klangstelle als BASIC-Programm ab, nimmt sie auf und misst sie. Das
// ist kein zweites Modell, sondern reSID -- also die Instanz, gegen die sich
// die Synthese messen lassen muss.
//
// Warum das noetig ist: vier Tonaufnahmen haben drei Fehler aufgedeckt, die
// weder am Quelltext noch an den Tests sichtbar waren -- ein um Faktor 1,5
// falscher Pegel, ein komplett stummer Kampfbeginn und ein falsch herum
// gedachtes Ringmodulationsmodell. Ein fehlender oder falscher Klang erzeugt
// keine Fehlermeldung.
//
// Geprueft werden nur Groessen, die sich ohne Fouriertransformation aus dem
// Signal holen lassen. Der Scheitelfaktor traegt dabei mehr, als er aussieht:
// er trennt die Wellenformen (Dreieck und Saegezahn liegen bei 2,2, Rauschen
// zwischen 2,7 und 4,2), ohne dass ein Spektrum berechnet werden muss.
//
// **Zeitbezug der Dauer:** beide Seiten zaehlen ab dem ersten Gate-an der
// Stelle (siehe `_decay_to_ten_percent()` und CAPTURE_* in
// tools/render_reference_sounds.py), nicht ab dem Einsatz der
// Stilleerkennung.
class TestSidReferenceMatch : public McpTestSuite {
    DDD_CLASS(TestSidReferenceMatch, McpTestSuite)
public:
    inline static const String REFERENCE_PATH = "res://data/audio/original_sound_reference.json"_s;
    inline static const String CATALOG_PATH = "res://data/audio/original_sound_effects.json"_s;
    // Stellen, deren Abweichung noch nicht geklaert ist -- NAMENTLICH, nicht
    // durch aufgeweichte Toleranzen.
    //
    // Die Liste war einmal 16 Namen lang und stand auf einem VERDACHT: „wohl die
    // Referenzmessung, nicht die Synthese". Am 2026-08-10 ist dieser Verdacht
    // gemessen worden, indem derselbe Durchgang ein zweites Mal lief. Ueber 69
    // gemeinsame Stellen betrug die Abweichung zwischen beiden Durchgaengen im
    // Median 3,2 % -- elf Stellen wichen dagegen um mehr als 35 % voneinander ab,
    // eine um das Sechzehnfache. Der Verdacht stimmte, und er ist jetzt keine
    // Namensliste mehr, sondern eine Zahl im Messwert (`spread_duration`,
    // `spread_peak`).
    //
    // Was hier bleibt, sind Stellen, die sich WIEDERHOLEN lassen und trotzdem
    // abweichen -- also echte Fragen an die Synthese. Es sind noch VIER, und
    // jede traegt ihren Grund:
    //
    // GESTRICHEN 2026-08-19: `twnj_l4140` (bis dahin stumm gerendert). Die
    //   Diagnose "der Renderer kennt ein Gate je Stimme und Klang" war falsch --
    //   das Gate war nie das Problem. `_apply_body()` verwarf aus dem
    //   Schleifenrumpf jedes Register ausser der Frequenz, und damit fand
    //   `_prepare_voices()` keine Wellenform. Seit der Rumpf seine Register
    //   mitfuehrt, klingt die Stelle und haelt auch den Pegelvergleich aus.
    //   Sie war die einzige, an der der Chip spielte und die Synthese schwieg.
    //
    // `twnm_l4990`, `twno_l6210`, `twnq_l5002` (Dauer 0,03/0,20/0,29 s gegen
    //   0,07/0,48/1,02 s). Alle drei tragen eine RAUSCHSTIMME. Das 10-%-Kriterium
    //   haengt bei Rauschen an der Amplitudenstatistik des Schieberegisters, und
    //   die des Modells unterscheidet sich nachweislich von der des 6581
    //   (Scheitelfaktor 2,39 gegen 3,46, gemessen am Schrittklang, siehe
    //   SidEffectRenderer.VOICE_GAIN). Gegenprobe ueber den ersten Durchgang: von
    //   36 rauschFREIEN Stellen weicht keine ab, Median 0,99.
    //
    // `twno_l2506` (Scheitelfaktor 2,86 gegen 8,74). Rauschen bei
    //   Registerstufe 5 -- eine Schieberate von 4,7 Hz. Waehrend des ganzen
    //   Klangs schiebt das Register rund zweimal; was da klingt, sind zwei
    //   gehaltene Zufallswerte, kein Rauschen. Der Scheitelfaktor misst dort die
    //   beiden Werte, nicht die Wellenform.
    static const TypedArray<String>& UNDER_INVESTIGATION();
    // Langsames Rauschen (Abweichung Nr. 392). Das Rauschregister gibt hier nur
    // alle ein bis zwei Millisekunden einen neuen Wert aus; im 2-ms-Fenster liegt
    // EIN Zufallswert, und ist er klein, gilt der Klang als abgeklungen. Der Chip
    // selbst liefert so fuer gleiche Register einmal 0,10 und einmal 0,22 s.
    // Verglichen wird deshalb ueber ein 40-ms-Fenster -- dort liegen Chip und
    // Synthese bei 0,81-1,02. Zwei Stellen (`twnq_l5130`, `twnq_l2401`) klingen
    // laenger als ihre Aufnahme; verglichen wird bis zu deren Ende.
    static const TypedArray<String>& SLOW_NOISE();
    static constexpr double WIDE_WINDOW_SECONDS = 0.04;
    // 12-ms-Klicks (`l6100`-Familie, `twnj_l1011`): Dauer und Spitze stimmen auf
    // die Millisekunde, der Scheitelfaktor der REFERENZ (19,6-22,1) aber nicht --
    // ihr Segment laeuft durch die ganze 4,4-s-Pause dahinter, und Stille im
    // Segment treibt den Wert. Ueber den Klick allein misst der Chip 2,4-3,4
    // gegen 2,76 im Port (nachgemessen 2026-12-25, Nr. 392).
    static const TypedArray<String>& CREST_CUT_INTO_SILENCE();
    // Schleifen, die mit `SYS6041` im Rumpf je Durchlauf neu anschlagen
    // (Abweichung Nr. 391). Das Referenzprogramm tippt weder `SYS6041` noch die
    // Warteschleife mit ab: seine Aufnahme ist ein anderer, viel kuerzerer Klang.
    // Geprueft wird die Zahl der Anschlaege in test_sid_effect_renderer.
    static const TypedArray<String>& REGATED_IN_LOOP();
    // Zeilen, die im Port BEWUSST leer sind: ihr Klang gehoert zur Schleife der
    // Vorgaengerzeile und sitzt seit der Zusammenlegung an deren Kopf
    // (`twnc` 1081 -> 1080, `twnf`/`twng` 1115 -> 1114, siehe
    // docs/sound_loop_repetition_analysis.md Abschnitt 10).
    //
    // Die Referenzmessung kennt diesen Umzug nicht: sie hat jede BASIC-Zeile
    // einzeln im Emulator ausgefuehrt und dabei fuer 1115 sehr wohl einen Ton
    // aufgezeichnet. Stumm ist hier also richtig -- der Ton ist nicht weg,
    // sondern eine Zeile weiter vorn.
    //
    // Das ist keine offene Frage wie UNDER_INVESTIGATION, sondern ein
    // abgeschlossener Befund; deshalb eine eigene Liste. Waechst sie, ohne dass
    // eine Kopfzeile den Klang uebernimmt, ist etwas kaputt.
    static const TypedArray<String>& JOINED_INTO_LOOP_HEAD();
    // Wie weit zwei Durchgaenge derselben Messung auseinanderliegen duerfen,
    // damit der Messwert die Synthese ueberhaupt kritisieren darf. Spiegelt
    // REPEATABLE_SPREAD in tools/render_reference_sounds.py.
    static constexpr double REPEATABLE_SPREAD = 0.20;
    // Wie weit Synthese und Original auseinanderliegen duerfen.
    //
    // Grosszuegig angesetzt, und zwar mit Grund: das Referenzrendering laeuft in
    // einem kleinen BASIC-Programm, dessen Variablentabelle nicht die des
    // Ortstreibers ist. Die A2-Messreihe beziffert allein daraus rund 10 %
    // Streuung in der Zeit. Der Test soll grobe Modellfehler fangen -- einen
    // stummen Effekt, eine um den Faktor 1,5 falsche Lautstaerke, eine
    // verwechselte Wellenform --, nicht die letzten Prozente.
    static constexpr double PEAK_TOLERANCE = 0.45;
    static constexpr double DURATION_TOLERANCE = 0.35;
    static constexpr double CREST_TOLERANCE = 0.60;

    bool _is_repeatable(Dictionary measured);
    bool _crest_is_repeatable(Dictionary measured);
    String suite_name() override;
    Dictionary _reference();
    Ref<OriginalSoundEffectCatalog> _catalog();
    Ref<SidEffectRenderResult> _render(Ref<OriginalSoundEffectCatalog> catalog, String effect_id, Dictionary measured = Dictionary());
    Dictionary _measure(Ref<AudioStreamWAV> stream);
    double _decay_to_ten_percent(Ref<AudioStreamWAV> stream, double window_seconds = 0.002);
    double _relative_gap(double actual, double expected);
    void test_reference_exists_and_covers_the_catalog();
    void test_no_effect_is_silent_that_the_chip_plays();
    void test_levels_stay_close_to_the_chip();
    void test_waveform_character_matches();
    void test_durations_stay_close_to_the_chip();
    void test_slow_noise_decays_like_the_chip();
    void test_the_comparison_still_rests_on_a_broad_base();
};

const TypedArray<String>& TestSidReferenceMatch::UNDER_INVESTIGATION() {
    static const TypedArray<String> value = array_of<String>({"twnm_l4990"_s, "twno_l6210"_s, "twnq_l5002"_s, "twno_l2506"_s});
    return value;
}

const TypedArray<String>& TestSidReferenceMatch::SLOW_NOISE() {
    static const TypedArray<String> value = array_of<String>(
        {"twna_l387"_s, "twnm_l5290"_s, "twnp_l5290"_s, "twnp_l4990"_s, "twnq_l5130"_s, "twnn_l2024"_s, "twnq_l1220"_s, "twnq_l2401"_s,
         "twnq_l306"_s});
    return value;
}

const TypedArray<String>& TestSidReferenceMatch::CREST_CUT_INTO_SILENCE() {
    static const TypedArray<String> value = array_of<String>({"twnh_l6100"_s, "twni_l6100"_s, "twnj_l1011"_s, "twno_l6100"_s});
    return value;
}

const TypedArray<String>& TestSidReferenceMatch::REGATED_IN_LOOP() {
    static const TypedArray<String> value = array_of<String>({"twne_l1162"_s, "twnj_l4140"_s});
    return value;
}

const TypedArray<String>& TestSidReferenceMatch::JOINED_INTO_LOOP_HEAD() {
    static const TypedArray<String> value = array_of<String>({"twnc_l1081"_s, "twnf_l1115"_s, "twng_l1115"_s});
    return value;
}

// Darf dieser Messwert die Synthese kritisieren?
//
// Nur wenn er sich wiederholen laesst. Ein einzelner Durchgang ist keine
// Referenz: der Schnitt der Aufnahme entscheidet bei sehr kurzen Klicks und
// sehr langen Ausklaengen einmal so und einmal anders, und dann steht eine
// unsichere Zahl gegen ein Modell, ohne dass zu entscheiden waere, wer recht
// hat.
//
// Fehlt die Streuung ganz, ist die Stelle nur EINMAL gemessen worden --
// ebenfalls kein Pruefmass. Sie faellt damit nicht unter den Tisch: der
// letzte Test zaehlt mit, wie viele Stellen tatsaechlich verglichen werden,
// damit eine schrumpfende Grundlage auffaellt statt still zu bestehen.
bool TestSidReferenceMatch::_is_repeatable(Dictionary measured) {
    if (!measured.has("spread_duration"_s) || !measured.has("spread_peak"_s)) {
        return false;
    }
    return to_float(measured["spread_duration"_s]) <= REPEATABLE_SPREAD && to_float(measured["spread_peak"_s]) <= REPEATABLE_SPREAD;
}

// Der Scheitelfaktor braucht seine EIGENE Pruefung. Er kann sich
// verzehnfachen, waehrend Dauer und Pegel auf Prozente genau gleich bleiben:
// die drei 12-ms-Klicks der `l6100`-Familie standen im einen Durchgang bei
// 3,1 und im anderen bei 23,8, bei identischer Dauer und Spitze. Faellt beim
// Schnitt etwas Stille mit ins Segment, steigt der Scheitelfaktor, ohne dass
// sich am Klang etwas geaendert haette.
bool TestSidReferenceMatch::_crest_is_repeatable(Dictionary measured) {
    if (!measured.has("spread_crest"_s)) {
        return false;
    }
    return to_float(measured["spread_crest"_s]) <= REPEATABLE_SPREAD;
}

String TestSidReferenceMatch::suite_name() {
    return "sid_reference_match"_s;
}

Dictionary TestSidReferenceMatch::_reference() {
    if (!FileAccess::file_exists(REFERENCE_PATH)) {
        return Dictionary();
    }
    Variant parsed = JSON::parse_string(FileAccess::get_file_as_string(REFERENCE_PATH));
    return is<Dictionary>(parsed) ? parsed.to<Dictionary>() : Dictionary();
}

Ref<OriginalSoundEffectCatalog> TestSidReferenceMatch::_catalog() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file(CATALOG_PATH), "Klangkatalog laedt nicht"_s);
    return catalog;
}

// Gerendert wird GENAU DAS, was auch aufgenommen wurde.
//
// Seit dem Referenzlauf vom 2026-08-10 tippt `tools/render_reference_sounds.py`
// eine Klangfolge am Stueck ein und legt die beteiligten Zeilen als `sequence`
// in den Messwert. Wer hier nur die erste Zeile rendert, vergleicht ein
// Fragment mit einem ganzen Klang -- sechs Folgen galten dadurch als "stumm
// gerendert, obwohl der Chip sie spielt", und der Fehler laege beim Test.
Ref<SidEffectRenderResult> TestSidReferenceMatch::_render(Ref<OriginalSoundEffectCatalog> catalog, String effect_id, Dictionary measured) {
    Ref<SidEffectRenderer> renderer = make<SidEffectRenderer>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260809);
    renderer->set_rng(rng);
    Array sequence = measured.get("sequence"_s, Array()).to<Array>();
    if (sequence.is_empty()) {
        return renderer->render(catalog->get_effect(effect_id));
    }
    Array lines;
    for (Variant member : sequence) {
        lines.append(catalog->get_effect(to_string(member)));
    }
    return renderer->render_sequence(lines);
}

Dictionary TestSidReferenceMatch::_measure(Ref<AudioStreamWAV> stream) {
    PackedByteArray data = stream->data;
    Int samples = data.size() / 2;
    if (samples <= 0) {
        return Dictionary();
    }
    Int peak = 0;
    double sum_squares = 0.0;
    for (Int index = 0, index_end = samples; index < index_end; ++index) {
        Int value = data.decode_s16(index * 2);
        peak = maxi(peak, absi(value));
        sum_squares += double(value) * double(value);
    }
    double rms = sqrtf(sum_squares / double(samples));
    return dict(
        {{"duration_seconds"_s, double(samples) / double(stream->mix_rate)},
         {"peak_percent"_s, double(peak) / 32768.0 * 100.0},
         {"rms_percent"_s, rms / 32768.0 * 100.0},
         {"crest_factor"_s, rms > 0.0 ? double(peak) / rms : 0.0}});
}

// Zeit bis zum Abfall unter 10 % der eigenen Spitze (gesucht ab dem Maximum)
// -- dasselbe Mass, das tools/render_reference_sounds.py auf der Originalseite
// bildet.
//
// **Beide Seiten zaehlen ab dem ersten GATE-AN der Stelle:** die Synthese ab
// ihrem ersten Abtastwert (gerade Pokes kosten sie keine Zeit, ihr Anfang IST
// das Gate), die Referenz seit 2026-12-24 ab dem Zeitpunkt, den das
// Referenzprogramm unmittelbar vor dem ersten Gate mit der Jiffy-Uhr notiert
// und ueber zwei Lautstaerkeklicks auf die Aufnahme legt. Bis dahin
// zaehlte die Referenz ab dem Einsatz, den ihre Stilleerkennung fand -- und
// der lag nicht am Anfang: bei der ersten Stelle jeder Aufnahme loeste der
// Lautstaerkeklick ihn 0,104 s zu frueh aus (`twnm_l5520` 1,28 statt 1,19 s),
// bei leise beginnenden Stellen kam er spaeter (`twnm_l5530`, Gate mit
// Testbit: 0,055 s). Wie weit er lag, steht als `onset_lag_seconds` im
// Messwert.
double TestSidReferenceMatch::_decay_to_ten_percent(Ref<AudioStreamWAV> stream, double window_seconds) {
    PackedByteArray data = stream->data;
    Int samples = data.size() / 2;
    if (samples <= 0) {
        return 0.0;
    }
    Int window = maxi(Int(window_seconds * double(stream->mix_rate)), 1);
    PackedFloat32Array envelope;
    envelope.resize(samples);
    double running = 0.0;
    for (Int index = 0, index_end = samples; index < index_end; ++index) {
        double value = double(data.decode_s16(index * 2));
        running += value * value;
        if (index >= window) {
            double old = double(data.decode_s16((index - window) * 2));
            running -= old * old;
        }
        envelope.set(index, sqrtf(running / double(mini(index + 1, window))));
    }
    double peak = 0.0;
    Int peak_index = 0;
    for (Int index = 0, index_end = samples; index < index_end; ++index) {
        if (envelope[index] > peak) {
            peak = envelope[index];
            peak_index = index;
        }
    }
    if (peak <= 0.0) {
        return 0.0;
    }
    for (Int index = peak_index, index_end = samples; index < index_end; ++index) {
        if (envelope[index] < peak * 0.1) {
            return double(index) / double(stream->mix_rate);
        }
    }
    return double(samples) / double(stream->mix_rate);
}

double TestSidReferenceMatch::_relative_gap(double actual, double expected) {
    if (expected <= 0.0) {
        return 0.0;
    }
    return absf(actual - expected) / expected;
}

void TestSidReferenceMatch::test_reference_exists_and_covers_the_catalog() {
    Dictionary reference = _reference();
    if (reference.is_empty()) {
        // Kein harter Fehler: die Referenz entsteht durch einen Emulatorlauf
        // und liegt nicht zwingend auf jedem Rechner vor. Wer sie erzeugen
        // will, ruft tools/render_reference_sounds.py auf.
        assert_true(true, "keine Referenzmessung vorhanden -- Test uebersprungen"_s);
        return;
    }
    Dictionary effects = reference.get("effects"_s, Dictionary()).to<Dictionary>();
    assert_gt(effects.size(), 3, "die Referenz enthaelt zu wenige Klangstellen"_s);
    assert_true(to_string(reference.get("generated_by"_s, ""_s)).contains("render_reference_sounds"_s));
}

// Kein Effekt darf stumm sein, den der echte SID hoerbar spielt. Genau dieser
// Fall ist real vorgekommen: der Kampfbeginn gated am Zeilenende wieder ab,
// und die Synthese las den Endzustand und lieferte nichts.
void TestSidReferenceMatch::test_no_effect_is_silent_that_the_chip_plays() {
    Dictionary reference = _reference();
    if (reference.is_empty()) {
        return;
    }
    Ref<OriginalSoundEffectCatalog> catalog = _catalog();
    PackedStringArray silent;
    for (Variant effect_id : reference.get("effects"_s, Dictionary()).to<Dictionary>().keys()) {
        if (UNDER_INVESTIGATION().has(effect_id.to<String>()) || JOINED_INTO_LOOP_HEAD().has(effect_id.to<String>())) {
            continue;
        }
        Dictionary measured = reference["effects"_s][effect_id].to<Dictionary>();
        if (to_float(measured.get("peak_percent"_s, 0.0)) < 1.0) {
            continue;
        }
        Ref<SidEffectRenderResult> rendered = _render(catalog, effect_id.to<String>(), measured);
        if (!rendered->is_audible()) {
            silent.append(effect_id.to<String>());
        }
    }
    assert_eq(silent.size(), 0, "stumm gerendert, obwohl der Chip sie spielt: %s"_s % ", "_s.join(silent));
}

// Lautstaerke: fangen soll der Test einen Modellfehler wie den vom
// 2026-08-09, der ALLE Effekte um Faktor 1,5 danebenliegen liess.
void TestSidReferenceMatch::test_levels_stay_close_to_the_chip() {
    Dictionary reference = _reference();
    if (reference.is_empty()) {
        return;
    }
    Ref<OriginalSoundEffectCatalog> catalog = _catalog();
    PackedStringArray failures;
    Int checked = 0;
    for (Variant effect_id : reference.get("effects"_s, Dictionary()).to<Dictionary>().keys()) {
        if (UNDER_INVESTIGATION().has(effect_id.to<String>()) || JOINED_INTO_LOOP_HEAD().has(effect_id.to<String>())) {
            continue;
        }
        Dictionary expected = reference["effects"_s][effect_id].to<Dictionary>();
        if (to_float(expected.get("peak_percent"_s, 0.0)) < 1.0 || !_is_repeatable(expected)) {
            continue;
        }
        Ref<SidEffectRenderResult> rendered = _render(catalog, effect_id.to<String>(), expected);
        if (!rendered->is_audible()) {
            continue;
        }
        Dictionary actual = _measure(rendered->stream);
        if (actual.is_empty()) {
            continue;
        }
        checked += 1;
        double gap = _relative_gap(actual["peak_percent"_s].to<double>(), to_float(expected["peak_percent"_s]));
        if (gap > PEAK_TOLERANCE) {
            failures.append(
                "%s: %.1f %% gegen %.1f %%"_s % array({effect_id, actual["peak_percent"_s], to_float(expected["peak_percent"_s])}));
        }
    }
    assert_gt(checked, 0, "keine vergleichbare Klangstelle gefunden"_s);
    assert_eq(failures.size(), 0, "Pegel weichen zu weit ab: %s"_s % ", "_s.join(failures));
}

// Der Scheitelfaktor trennt die Wellenformen, ohne ein Spektrum zu brauchen:
// Dreieck und Saegezahn liegen bei rund 2,2, Rauschen deutlich darueber.
// Faellt dieser Test, ist irgendwo eine Wellenform verwechselt.
void TestSidReferenceMatch::test_waveform_character_matches() {
    Dictionary reference = _reference();
    if (reference.is_empty()) {
        return;
    }
    Ref<OriginalSoundEffectCatalog> catalog = _catalog();
    PackedStringArray failures;
    for (Variant effect_id : reference.get("effects"_s, Dictionary()).to<Dictionary>().keys()) {
        if (UNDER_INVESTIGATION().has(effect_id.to<String>()) || JOINED_INTO_LOOP_HEAD().has(effect_id.to<String>())
            || CREST_CUT_INTO_SILENCE().has(effect_id.to<String>()) || REGATED_IN_LOOP().has(effect_id.to<String>())) {
            continue;
        }
        Dictionary expected = reference["effects"_s][effect_id].to<Dictionary>();
        if (to_float(expected.get("peak_percent"_s, 0.0)) < 1.0 || !_is_repeatable(expected)) {
            continue;
        }
        Ref<SidEffectRenderResult> rendered = _render(catalog, effect_id.to<String>(), expected);
        if (!rendered->is_audible()) {
            continue;
        }
        Dictionary actual = _measure(rendered->stream);
        if (actual.is_empty() || to_float(expected.get("crest_factor"_s, 0.0)) <= 0.0) {
            continue;
        }
        if (!_crest_is_repeatable(expected)) {
            continue;
        }
        double gap = _relative_gap(actual["crest_factor"_s].to<double>(), to_float(expected["crest_factor"_s]));
        if (gap > CREST_TOLERANCE) {
            failures.append("%s: %.2f gegen %.2f"_s % array({effect_id, actual["crest_factor"_s], to_float(expected["crest_factor"_s])}));
        }
    }
    assert_eq(failures.size(), 0, "Wellenformcharakter weicht ab: %s"_s % ", "_s.join(failures));
}

// Verglichen wird die Zeit vom Maximum bis zum Abfall unter 10 % der eigenen
// Spitze -- NICHT die Segmentlaenge.
//
// Die Segmentlaenge der Referenz endet dort, wo der Schnitt die Schwelle
// unterschreitet, und schluckt damit den leisen Ausklang: bei kurzen Klaengen
// fehlten dadurch rund 40 % (l590: 0,181 s geschnitten gegen 0,262 s
// Huellkurvenlaenge). Ein Vergleich damit haette einen Modellfehler gemeldet,
// wo nur zwei verschiedene Masse aufeinandertrafen.
void TestSidReferenceMatch::test_durations_stay_close_to_the_chip() {
    Dictionary reference = _reference();
    if (reference.is_empty()) {
        return;
    }
    Ref<OriginalSoundEffectCatalog> catalog = _catalog();
    PackedStringArray failures;
    for (Variant effect_id : reference.get("effects"_s, Dictionary()).to<Dictionary>().keys()) {
        Dictionary expected = reference["effects"_s][effect_id].to<Dictionary>();
        if (UNDER_INVESTIGATION().has(effect_id.to<String>()) || JOINED_INTO_LOOP_HEAD().has(effect_id.to<String>())
            || SLOW_NOISE().has(effect_id.to<String>()) || REGATED_IN_LOOP().has(effect_id.to<String>())) {
            continue;
        }
        double expected_duration = to_float(expected.get("decay_to_10_percent_seconds"_s, 0.0));
        // Sehr kurze Klaenge (ein einzelner Rauschtick) liegen im Bereich der
        // Schnittgenauigkeit -- dort sagt ein Dauervergleich nichts.
        if (expected_duration < 0.05 || to_float(expected.get("peak_percent"_s, 0.0)) < 1.0) {
            continue;
        }
        if (!_is_repeatable(expected)) {
            continue;
        }
        Ref<SidEffectRenderResult> rendered = _render(catalog, effect_id.to<String>(), expected);
        if (!rendered->is_audible()) {
            continue;
        }
        double actual = _decay_to_ten_percent(rendered->stream);
        double gap = _relative_gap(actual, expected_duration);
        if (gap > DURATION_TOLERANCE) {
            failures.append("%s: %.3f s gegen %.3f s"_s % array({effect_id, actual, expected_duration}));
        }
    }
    assert_eq(failures.size(), 0, "Dauern weichen zu weit ab: %s"_s % ", "_s.join(failures));
}

// Dieselbe Frage fuer langsames Rauschen, mit einem Fenster, das mehrere
// Rauschwerte fasst (siehe SLOW_NOISE).
void TestSidReferenceMatch::test_slow_noise_decays_like_the_chip() {
    Dictionary reference = _reference();
    if (reference.is_empty()) {
        return;
    }
    Ref<OriginalSoundEffectCatalog> catalog = _catalog();
    PackedStringArray failures;
    for (String effect_id : SLOW_NOISE()) {
        Dictionary expected = reference["effects"_s][effect_id].to<Dictionary>();
        assert_true(expected.has("decay_wide_window_seconds"_s), "%s ohne breites Mass"_s % effect_id);
        Ref<SidEffectRenderResult> rendered = _render(catalog, effect_id, expected);
        double actual = minf(
            _decay_to_ten_percent(rendered->stream, WIDE_WINDOW_SECONDS), to_float(expected.get("wide_window_recorded_seconds"_s, INF)));
        double expected_duration = to_float(expected.get("decay_wide_window_seconds"_s, 0.0));
        if (_relative_gap(actual, expected_duration) > DURATION_TOLERANCE) {
            failures.append("%s: %.3f s gegen %.3f s"_s % array({effect_id, actual, expected_duration}));
        }
    }
    assert_eq(failures.size(), 0, "Dauern weichen zu weit ab: %s"_s % ", "_s.join(failures));
}

// Wie breit ist die Grundlage, auf der die drei Vergleiche ueberhaupt stehen?
//
// Ohne diesen Test koennte die Wiederholbarkeitsregel den Vergleich still
// leerraeumen: faende der naechste Durchgang die Klaenge anders geschnitten,
// waere ploetzlich nichts mehr "wiederholbar" -- und drei gruene Tests
// verglichen nichts mehr. Genau die Sorte Fehler, um die es in diesem Kapitel
// durchgehend geht.
//
// Die Zahl ist bewusst konkret und nicht "> 0": sie ist ein Messwert und darf
// sich nur nach oben bewegen, wenn jemand nicht ausdruecklich etwas anderes
// belegt.
void TestSidReferenceMatch::test_the_comparison_still_rests_on_a_broad_base() {
    Dictionary reference = _reference();
    if (reference.is_empty()) {
        return;
    }
    Dictionary effects = reference.get("effects"_s, Dictionary()).to<Dictionary>();
    Int repeatable = 0;
    Int single_run = 0;
    for (Variant effect_id : effects.keys()) {
        Dictionary measured = effects[effect_id].to<Dictionary>();
        if (!measured.has("spread_duration"_s)) {
            single_run += 1;
        } else if (_is_repeatable(measured)) {
            repeatable += 1;
        }
    }
    assert_gt(repeatable, 50, "nur %d wiederholbare Messwerte -- die drei Vergleichstests haetten kaum noch Grundlage"_s % repeatable);
    // Kein Fehler, aber sichtbar: diese Stellen sind erst EINMAL gemessen.
    // Sie werden nicht verglichen, und wer den naechsten Durchgang faehrt,
    // sieht hier, wie viel dabei noch zu holen ist.
    assert_true(single_run >= 0, "%d Stellen sind erst einmal gemessen"_s % single_run);
}

static const ClassBinder<TestSidReferenceMatch> binder_TestSidReferenceMatch(
    "TestSidReferenceMatch", "res://tests/test_sid_reference_match.gd", [](ClassInfo& c) {
        c.test("test_reference_exists_and_covers_the_catalog", &TestSidReferenceMatch::test_reference_exists_and_covers_the_catalog);
        c.test("test_no_effect_is_silent_that_the_chip_plays", &TestSidReferenceMatch::test_no_effect_is_silent_that_the_chip_plays);
        c.test("test_levels_stay_close_to_the_chip", &TestSidReferenceMatch::test_levels_stay_close_to_the_chip);
        c.test("test_waveform_character_matches", &TestSidReferenceMatch::test_waveform_character_matches);
        c.test("test_durations_stay_close_to_the_chip", &TestSidReferenceMatch::test_durations_stay_close_to_the_chip);
        c.test("test_slow_noise_decays_like_the_chip", &TestSidReferenceMatch::test_slow_noise_decays_like_the_chip);
        c.test("test_the_comparison_still_rests_on_a_broad_base", &TestSidReferenceMatch::test_the_comparison_still_rests_on_a_broad_base);
    });

}  // namespace ddd
