// Uebersetzt aus tests/test_original_effect_playback.gd
#include "tests/suite.h"

#include "game/audio/original_audio_controller.h"
#include "game/audio/original_sound_effect_catalog.h"
#include "game/audio/original_sound_effect_state.h"
#include "game/audio/sid_effect_render_result.h"

namespace ddd {

// Prueft den Anschluss der Effektsynthese an OriginalAudioController:
// Wiedergabe einer Original-Klangstelle, Zwischenspeicher, und vor allem die
// Kopplung von Ton und Bildschirmblitz.
//
// Die Kopplung ist der eigentliche Punkt. Im Original steht der Farbwechsel in
// derselben BASIC-Zeile wie die SID-Pokes (twna Z. 345:
// `POKES+1,I:POKE53281,3:POKE53280,3:POKES+1,153-I:POKE53281,0:POKE53280,0`).
// Ein Port, der Ton und Blitz getrennt startet, laesst beide auseinanderlaufen
// -- deshalb kommt der Blitz hier aus demselben Aufruf wie der Ton.
class TestOriginalEffectPlayback : public McpTestSuite {
    DDD_CLASS(TestOriginalEffectPlayback, McpTestSuite)
public:
    inline static const String HIT_EFFECT = "twna_l590"_s;
    // Zauber GEWANDTHEIT (Sprungtabelle twna Z. 342, Astralkosten 20).
    inline static const String SPELL_SWEEP = "twna_l345"_s;
    inline static const String FLASH_BEFORE_RAMP = "twna_l309"_s;
    // Eine Melodiezeile des Drachenlagers: sie setzt nur die Tonhoehen beider
    // Stimmen und ueberlaesst das Gate der gemeinsamen Anschlagroutine
    // (GOSUB5240). Weil sie ueber ein GOSUB dorthin geht, ist sie KEINE
    // Klangfolge im Sinne des Katalogs -- fuer sich allein bleibt sie tonlos.
    inline static const String CONTINUATION_LINE = "twnn_l5310"_s;
    // --- Kurze Rauschklaenge kommen NICHT aus dem Zwischenspeicher -----------------

    // Der Schrittklang der Weltkarte (twna Z. 584), 20 ms.
    inline static const String STEP_EFFECT = "twna_l584"_s;
    // Der Schiffsschritt (twna Z. 586), 2 s.
    inline static const String SHIP_STEP_EFFECT = "twna_l586"_s;
    // --- Gewuerfelte Tonhoehen werden bei JEDEM Anschlag neu gerollt ---------------

    // twna Z. 591: `POKES+5,8:POKES+1,40+FNR(50):POKES+4,21` -- die Parade.
    inline static const String ROLLED_TRIANGLE = "twna_l591"_s;
    // twna Z. 592: `POKES+5,41:POKES+1,20+FNR(20):POKES+4,129` -- der Treffer.
    inline static const String ROLLED_NOISE = "twna_l592"_s;

    String suite_name() override;
    Ref<OriginalAudioController> _controller();
    void test_catalog_is_loaded_on_ready();
    void test_playing_a_central_combat_subroutine_succeeds();
    void test_unknown_effect_id_is_rejected_safely();
    void test_continuation_line_reports_that_it_makes_no_sound();
    void test_a_line_that_belongs_to_a_sequence_does_make_a_sound();
    void test_rendered_effects_are_cached();
    void test_screen_flash_before_the_ramp_fires_together_with_the_sound();
    void test_flash_inside_the_loop_body_does_not_fire_at_zero();
    void test_effect_without_flashes_does_not_start_the_flash_loop();
    void test_flash_sequence_runs_to_the_end_and_reports_it();
    void test_a_short_noise_effect_is_rendered_again_for_every_play();
    void test_a_long_effect_stays_in_the_cache();
    Dictionary _rolled_pitches(Ref<OriginalAudioController> controller, String effect_id, Int rolls);
    void test_a_rolled_pitch_is_rolled_again_for_every_play();
    void test_a_fixed_pitch_effect_is_still_cached();
    void test_every_rolled_register_in_the_catalog_is_a_frequency();
    void test_a_rolled_sweep_body_is_rolled_again_for_every_play();
};

String TestOriginalEffectPlayback::suite_name() {
    return "original_effect_playback"_s;
}

Ref<OriginalAudioController> TestOriginalEffectPlayback::_controller() {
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
    return controller;
}

void TestOriginalEffectPlayback::test_catalog_is_loaded_on_ready() {
    Ref<OriginalAudioController> controller = _controller();
    // 249 seit Nr. 520. 245 seit 2026-08-19: `twnf_l1114` und `twng_l1114` sind
    // dazugekommen -- Schleifenkoepfe ohne eigene SID-Poke (siehe
    // docs/sound_loop_repetition_analysis.md Abschnitt 9.1).
    assert_eq(controller->effect_catalog->get_effect_count(), 249, "alle 249 Klangstellen muessen beim Start geladen sein"_s);
    controller->queue_free();
}

void TestOriginalEffectPlayback::test_playing_a_central_combat_subroutine_succeeds() {
    Ref<OriginalAudioController> controller = _controller();
    bool played = controller->play_original_effect(HIT_EFFECT);
    assert_true(played, "Trefferklang muss abspielbar sein: %s"_s % controller->last_warning);
    assert_eq(controller->effect_state->last_audio_id, HIT_EFFECT);
    controller->queue_free();
}

void TestOriginalEffectPlayback::test_unknown_effect_id_is_rejected_safely() {
    Ref<OriginalAudioController> controller = _controller();
    assert_false(controller->play_original_effect("gibt_es_nicht"_s));
    assert_true(controller->last_warning.contains("gibt_es_nicht"_s));
    controller->queue_free();
}

// Fortsetzungszeilen setzen nur Register und erzeugen keinen Ton -- das ist
// kein Fehler, muss aber als false zurueckkommen statt stumm zu "gelingen".
void TestOriginalEffectPlayback::test_continuation_line_reports_that_it_makes_no_sound() {
    Ref<OriginalAudioController> controller = _controller();
    assert_false(controller->play_original_effect(CONTINUATION_LINE));
    assert_true(controller->last_warning.contains("keinen Ton"_s));
    controller->queue_free();
}

// Gegenprobe seit render_sequence(): eine Fortsetzungszeile, die MIT ihrer
// Gruppe im Katalog steht, ist nicht mehr tonlos -- sie wird zusammen mit der
// Zeile gerendert, die das Gate setzt. `twnn_l5240` war bis 2026-08-10 der
// Beleg fuer "erzeugt keinen Ton" und ist jetzt der Beleg fuer das Gegenteil.
void TestOriginalEffectPlayback::test_a_line_that_belongs_to_a_sequence_does_make_a_sound() {
    Ref<OriginalAudioController> controller = _controller();
    assert_true(
        controller->play_original_effect("twnn_l5240"_s),
        "mit der Anschlagzeile Z. 5242 zusammen klingt es: %s"_s % controller->last_warning);
    controller->queue_free();
}

// Dieselben drei Kampfunterroutinen werden pro Kampf dutzendfach gerufen --
// das Signal darf nur einmal berechnet werden.
void TestOriginalEffectPlayback::test_rendered_effects_are_cached() {
    Ref<OriginalAudioController> controller = _controller();
    Ref<SidEffectRenderResult> first = controller->get_rendered_effect(HIT_EFFECT);
    Ref<SidEffectRenderResult> second = controller->get_rendered_effect(HIT_EFFECT);
    assert_true(first == second, "zweiter Aufruf muss dasselbe Ergebnisobjekt liefern"_s);
    controller->clear_rendered_effects();
    Ref<SidEffectRenderResult> third = controller->get_rendered_effect(HIT_EFFECT);
    assert_true(first != third, "nach clear_rendered_effects wird neu gerendert"_s);
    controller->queue_free();
}

// twna Z. 309 setzt die Bildschirmfarbe VOR der Rampe: der Blitz gehoert zum
// Anschlag des Tones und muss im selben Aufruf kommen, nicht erst im naechsten
// Frame.
//   SYS6041:POKES+5,10:POKE53281,13:POKE53281,13:POKES+4,17:
//   FORI=1TO66:POKES+1,I:NEXT:POKE53281,0:POKE53280,0
void TestOriginalEffectPlayback::test_screen_flash_before_the_ramp_fires_together_with_the_sound() {
    Ref<OriginalAudioController> controller = _controller();
    Array captured;
    controller->screen_flash_changed.connect(
        lambda(this, [=, this](Int register_, Int color_index) mutable -> void { captured.append(array({register_, color_index})); }));
    assert_true(controller->play_original_effect(FLASH_BEFORE_RAMP));
    assert_gt(captured.size(), 0, "der Blitz vor der Rampe muss sofort ausgeloest werden"_s);
    assert_eq(to_int(captured[0].to<Array>()[0]), 53281, "POKE53281 (Hintergrund)"_s);
    assert_eq(to_int(captured[0].to<Array>()[1]), 13, "POKE53281,13"_s);
    assert_true(controller->is_flashing());
    controller->queue_free();
}

// Und die Gegenprobe: in twna Z. 345 steht der erste Farbpoke IM Rumpf, hinter
// dem ersten Frequenzschritt. Dort darf bei 0 s noch nichts blitzen -- sonst
// waere die Reihenfolge im Rumpf verlorengegangen.
void TestOriginalEffectPlayback::test_flash_inside_the_loop_body_does_not_fire_at_zero() {
    Ref<OriginalAudioController> controller = _controller();
    Array captured;
    controller->screen_flash_changed.connect(
        lambda(this, [=, this](Int register_, Int color_index) mutable -> void { captured.append(array({register_, color_index})); }));
    assert_true(controller->play_original_effect(SPELL_SWEEP));
    assert_eq(captured.size(), 0, "der erste Poke des Rumpfes ist POKES+1,I, nicht der Blitz"_s);
    controller->_process(1.0 / 60.0);
    assert_gt(captured.size(), 0, "nach einem Frame muss der Blitz gekommen sein"_s);
    assert_eq(to_int(captured[0].to<Array>()[1]), 3, "POKE53281,3"_s);
    controller->queue_free();
}

// Ein Effekt ohne POKE53280/53281 darf keine Blitzsteuerung starten.
void TestOriginalEffectPlayback::test_effect_without_flashes_does_not_start_the_flash_loop() {
    Ref<OriginalAudioController> controller = _controller();
    assert_true(controller->play_original_effect(HIT_EFFECT));
    assert_false(controller->is_flashing(), "twna Z. 590 setzt keine Bildschirmfarbe"_s);
    controller->queue_free();
}

void TestOriginalEffectPlayback::test_flash_sequence_runs_to_the_end_and_reports_it() {
    Ref<OriginalAudioController> controller = _controller();
    Array finished = array({false});
    controller->screen_flash_finished.connect(lambda(this, [=, this]() mutable -> void { finished.set(0, true); }));
    Array captured;
    controller->screen_flash_changed.connect(
        lambda(this, [=, this](Int register_, Int color_index) mutable -> void { captured.append(array({register_, color_index})); }));
    Ref<SidEffectRenderResult> rendered = controller->get_rendered_effect(SPELL_SWEEP);
    assert_true(controller->play_original_effect(SPELL_SWEEP));
    // In Schritten von einem 60-Hz-Frame durch den ganzen Effekt fahren.
    double frame = 1.0 / 60.0;
    Int frames = Int(ceilf(rendered->duration_seconds / frame)) + 2;
    for (Int _index = 0, index_end = frames; _index < index_end; ++_index) {
        controller->_process(frame);
    }
    assert_true(finished[0].to<bool>(), "screen_flash_finished muss am Ende kommen"_s);
    assert_false(controller->is_flashing());
    assert_eq(captured.size(), 200, "50 Durchlaeufe zu je 4 Farbpokes muessen alle durchlaufen"_s);
    Array last = captured[captured.size() - 1].to<Array>();
    assert_eq(to_int(last[1]), 0, "der letzte Poke der Schleife schaltet auf Schwarz"_s);
    controller->queue_free();
}

// Das Rauschregister des SID laeuft ueber Effektgrenzen hinweg weiter (siehe
// SidEffectRenderer.noise_phase). Ein einmal gerenderter und ewig
// wiederverwendeter Stream friert das ein -- beim Schrittklang mit seinen rund
// 40 Registerschueben ist der Unterschied sofort hoerbar, beim Laufen ein
// mechanisch wiederholter Tick statt eines jedes Mal anderen Kratzens.
void TestOriginalEffectPlayback::test_a_short_noise_effect_is_rendered_again_for_every_play() {
    Ref<OriginalAudioController> controller = _controller();
    Ref<SidEffectRenderResult> first = controller->get_rendered_effect(STEP_EFFECT);
    Ref<SidEffectRenderResult> second = controller->get_rendered_effect(STEP_EFFECT);
    assert_true(first->duration_seconds <= OriginalAudioController::REPLAY_RENDER_MAX_SECONDS);
    assert_true(first != second, "der Schrittklang darf nicht aus dem Zwischenspeicher kommen"_s);
    assert_true(first->stream->data != second->stream->data, "und er muss dann auch tatsaechlich anders klingen"_s);
    controller->queue_free();
}

// Die Grenze ist gemessen, nicht gewaehlt: rund 55 ms Rechenzeit je Sekunde
// Signal, ein Bild bei 60 Hz hat 16,7 ms. Der zwei Sekunden lange
// Schiffsschritt liegt darueber und bleibt deshalb zwischengespeichert --
// sonst haette jeder achte Schiffsschritt einen Ruckler.
void TestOriginalEffectPlayback::test_a_long_effect_stays_in_the_cache() {
    Ref<OriginalAudioController> controller = _controller();
    Ref<SidEffectRenderResult> first = controller->get_rendered_effect(SHIP_STEP_EFFECT);
    assert_gt(first->duration_seconds, OriginalAudioController::REPLAY_RENDER_MAX_SECONDS);
    assert_true(first == controller->get_rendered_effect(SHIP_STEP_EFFECT), "lange Klaenge werden weiterhin nur einmal berechnet"_s);
    controller->queue_free();
}

Dictionary TestOriginalEffectPlayback::_rolled_pitches(Ref<OriginalAudioController> controller, String effect_id, Int rolls) {
    Dictionary seen;
    for (Int i = 0, i_end = rolls; i < i_end; ++i) {
        Ref<SidEffectRenderResult> rendered = controller->get_rendered_effect(effect_id);
        assert_gt(rendered->voices.size(), 0, "keine Stimme gerendert: %s"_s % effect_id);
        Dictionary voice = rendered->voices[0];
        seen.set(to_float(voice.get("frequency_hz"_s, 0.0)), true);
    }
    return seen;
}

// Im Original wuerfelt JEDER Treffer eine neue Tonhoehe. Der
// Zwischenspeicher hatte sie auf den ersten Wurf festgenagelt -- die Stelle
// klang danach fuer immer gleich.
//
// Die Laenge spielt hier bewusst KEINE Rolle: beide Stellen liegen ueber
// REPLAY_RENDER_MAX_SECONDS und werden trotzdem neu gerendert. Eine
// eingefrorene Tonhoehe waere hoerbar falsch, die 42 ms Rechenzeit im
// zugbasierten Kampf nicht.
void TestOriginalEffectPlayback::test_a_rolled_pitch_is_rolled_again_for_every_play() {
    Ref<OriginalAudioController> controller = _controller();
    for (String effect_id : array_of<String>({ROLLED_TRIANGLE, ROLLED_NOISE})) {
        Ref<SidEffectRenderResult> rendered = controller->get_rendered_effect(effect_id);
        assert_gt(
            rendered->duration_seconds, OriginalAudioController::REPLAY_RENDER_MAX_SECONDS,
            "%s ist laenger als die Rauschphasengrenze -- gerade das ist der Punkt"_s % effect_id);
        Dictionary pitches = _rolled_pitches(controller, effect_id, 30);
        assert_gt(
            pitches.size(), 1,
            "%s muss ueber 30 Anschlaege mehrere Tonhoehen zeigen (war: %s)"_s % array({effect_id, str(pitches.keys())}));
    }
    controller->queue_free();
}

// Gegenprobe: eine Stelle mit FESTEM Frequenzregister bleibt im
// Zwischenspeicher. twna Z. 590 schreibt `POKES+1,99` -- da gibt es nichts zu
// wuerfeln, und mit 0,262 s liegt sie ueber der Rauschphasengrenze.
void TestOriginalEffectPlayback::test_a_fixed_pitch_effect_is_still_cached() {
    Ref<OriginalAudioController> controller = _controller();
    Ref<SidEffectRenderResult> first = controller->get_rendered_effect(HIT_EFFECT);
    assert_true(first == controller->get_rendered_effect(HIT_EFFECT), "ohne gewuerfeltes Register bleibt es beim einmaligen Berechnen"_s);
    controller->queue_free();
}

// Alle gewuerfelten Stellen sind am Frequenzregister -- ein neuer Katalog mit
// einem gewuerfelten Huellkurvenwert waere ein Fall, den dieser Abspielweg so
// nicht abdeckt. Dieser Test faellt dann auf.
//
// ERWEITERT 2026-08-19: geprueft werden jetzt auch die SCHLEIFENRUEMPFE.
// Bis dahin sah der Test nur `static_pokes`, und als zwei gewuerfelte Pokes
// durch die Zusammenlegung der Trainingsschleifen in die Ruempfe wanderten,
// sank die Zahl von 21 auf 19 -- die Absicherung waere stillschweigend
// kleiner geworden, statt zu greifen.
void TestOriginalEffectPlayback::test_every_rolled_register_in_the_catalog_is_a_frequency() {
    Ref<OriginalSoundEffectCatalog> effects = make<OriginalSoundEffectCatalog>();
    assert_true(effects->load_from_file());
    Int rolled = 0;
    for (String effect_id : effects->get_effect_ids()) {
        Dictionary effect = effects->get_effect(effect_id);
        for (Variant entry : each<Variant>(effect.get("static_pokes"_s, Array()))) {
            Dictionary poke = entry.to<Dictionary>();
            if (!truthy(poke.get("randomized"_s, false))) {
                continue;
            }
            rolled += 1;
            assert_eq(
                to_string(poke.get("register"_s, ""_s)), "freq_hi"_s, "%s wuerfelt ein anderes Register als die Tonhoehe"_s % effect_id);
        }
        for (Variant sweep_entry : each<Variant>(effect.get("sweeps"_s, Array()))) {
            Dictionary sweep = sweep_entry.to<Dictionary>();
            for (Variant event_entry : each<Variant>(sweep.get("body_events"_s, Array()))) {
                Dictionary event = event_entry.to<Dictionary>();
                if (to_string(event.get("kind"_s, ""_s)) != "sid"_s) {
                    continue;
                }
                String expression = to_string(event.get("expression"_s, ""_s));
                if (!(expression.contains("RND"_s) || expression.contains("FNR"_s))) {
                    continue;
                }
                rolled += 1;
                assert_eq(
                    to_string(event.get("register"_s, ""_s)), "freq_hi"_s,
                    "%s wuerfelt im Schleifenrumpf ein anderes Register als die Tonhoehe"_s % effect_id);
            }
        }
    }
    assert_eq(rolled, 26, "26 Klangstellen wuerfeln ihre Tonhoehe"_s);
}

// Nr. 396: auch ein Wurf im Schleifenrumpf faellt bei jedem Anschlag neu --
// `twnf` Z. 1114 `POKES+1,FNR(20)+10` je Trainingsschlag.
void TestOriginalEffectPlayback::test_a_rolled_sweep_body_is_rolled_again_for_every_play() {
    Ref<OriginalAudioController> controller = _controller();
    Ref<SidEffectRenderResult> first = controller->get_rendered_effect("twnf_l1114"_s);
    Ref<SidEffectRenderResult> second = controller->get_rendered_effect("twnf_l1114"_s);
    assert_true(first != second, "die Trainingsschlaege duerfen nicht eingefroren sein"_s);
    assert_true(first->stream->data != second->stream->data);
    controller->queue_free();
}

static const ClassBinder<TestOriginalEffectPlayback> binder_TestOriginalEffectPlayback(
    "TestOriginalEffectPlayback", "res://tests/test_original_effect_playback.gd", [](ClassInfo& c) {
        c.test("test_catalog_is_loaded_on_ready", &TestOriginalEffectPlayback::test_catalog_is_loaded_on_ready);
        c.test(
            "test_playing_a_central_combat_subroutine_succeeds",
            &TestOriginalEffectPlayback::test_playing_a_central_combat_subroutine_succeeds);
        c.test("test_unknown_effect_id_is_rejected_safely", &TestOriginalEffectPlayback::test_unknown_effect_id_is_rejected_safely);
        c.test(
            "test_continuation_line_reports_that_it_makes_no_sound",
            &TestOriginalEffectPlayback::test_continuation_line_reports_that_it_makes_no_sound);
        c.test(
            "test_a_line_that_belongs_to_a_sequence_does_make_a_sound",
            &TestOriginalEffectPlayback::test_a_line_that_belongs_to_a_sequence_does_make_a_sound);
        c.test("test_rendered_effects_are_cached", &TestOriginalEffectPlayback::test_rendered_effects_are_cached);
        c.test(
            "test_screen_flash_before_the_ramp_fires_together_with_the_sound",
            &TestOriginalEffectPlayback::test_screen_flash_before_the_ramp_fires_together_with_the_sound);
        c.test(
            "test_flash_inside_the_loop_body_does_not_fire_at_zero",
            &TestOriginalEffectPlayback::test_flash_inside_the_loop_body_does_not_fire_at_zero);
        c.test(
            "test_effect_without_flashes_does_not_start_the_flash_loop",
            &TestOriginalEffectPlayback::test_effect_without_flashes_does_not_start_the_flash_loop);
        c.test(
            "test_flash_sequence_runs_to_the_end_and_reports_it",
            &TestOriginalEffectPlayback::test_flash_sequence_runs_to_the_end_and_reports_it);
        c.test(
            "test_a_short_noise_effect_is_rendered_again_for_every_play",
            &TestOriginalEffectPlayback::test_a_short_noise_effect_is_rendered_again_for_every_play);
        c.test("test_a_long_effect_stays_in_the_cache", &TestOriginalEffectPlayback::test_a_long_effect_stays_in_the_cache);
        c.test(
            "test_a_rolled_pitch_is_rolled_again_for_every_play",
            &TestOriginalEffectPlayback::test_a_rolled_pitch_is_rolled_again_for_every_play);
        c.test("test_a_fixed_pitch_effect_is_still_cached", &TestOriginalEffectPlayback::test_a_fixed_pitch_effect_is_still_cached);
        c.test(
            "test_every_rolled_register_in_the_catalog_is_a_frequency",
            &TestOriginalEffectPlayback::test_every_rolled_register_in_the_catalog_is_a_frequency);
        c.test(
            "test_a_rolled_sweep_body_is_rolled_again_for_every_play",
            &TestOriginalEffectPlayback::test_a_rolled_sweep_body_is_rolled_again_for_every_play);
    });

}  // namespace ddd
