// Uebersetzt aus tests/test_original_intro_phase_order.gd
#include "tests/suite.h"

#include "game/audio/original_audio_catalog.h"
#include "game/audio/original_audio_controller.h"
#include "game/audio/original_music_state.h"
#include "game/boot/original_intro_catalog.h"
#include "game/boot/original_intro_controller.h"
#include "game/boot/original_intro_phase.h"

namespace ddd {

// Prueft den Ablauf von OriginalIntroController: Phasenreihenfolge,
// Eingabekonsum, Musikstart bei TITLE_SCREEN, sauberer Abschluss.
class TestOriginalIntroPhaseOrder : public McpTestSuite {
    DDD_CLASS(TestOriginalIntroPhaseOrder, McpTestSuite)
public:
    String suite_name() override;
    Ref<OriginalIntroController> _load_intro();
    void _press_return(Ref<OriginalIntroController> intro);
    void _press_once(Ref<OriginalIntroController> intro);
    void test_starts_at_first_phase();
    void test_return_advances_through_every_phase_in_order();
    void _advance_to(Ref<OriginalIntroController> intro, String phase_id);
    void test_finishing_the_last_phase_calls_finish_intro_exactly_once();
    String _expected_title_picture_music();
    void test_reaching_title_picture_starts_the_confirmed_music_event();
    void test_the_dragon_tune_ends_with_its_picture();
    void test_the_g64_tunes_loop_back_behind_their_first_note();
    void test_the_text_screen_plays_its_jingle_once_and_waits_for_it();
    void test_music_starts_no_earlier_than_the_first_picture_with_a_measured_tune();
    void test_the_second_g64_tune_replaces_the_first_at_the_dragon_picture();
};

String TestOriginalIntroPhaseOrder::suite_name() {
    return "original_intro_phase_order"_s;
}

Ref<OriginalIntroController> TestOriginalIntroPhaseOrder::_load_intro() {
    Ref<PackedScene> packed = cast<PackedScene>(load("res://scenes/boot/original_intro.tscn"_s));
    assert_true(packed != nullptr, "original_intro.tscn konnte nicht geladen werden"_s);
    Ref<OriginalIntroController> intro = cast<OriginalIntroController>(packed->instantiate());
    assert_true(intro != nullptr, "original_intro.tscn hat kein OriginalIntroController-Skript"_s);
    intro->change_scene_on_finish = false;
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(intro);
    return intro;
}

// Drueckt RETURN, bis die naechste Phase beginnt: auf den G64-Bildern beendet
// ein Druck den Aufbau, einer loest das Bild auf, einer beendet das Aufloesen.
void TestOriginalIntroPhaseOrder::_press_return(Ref<OriginalIntroController> intro) {
    Ref<OriginalIntroPhase> phase = intro->get_current_phase();
    for (Int _press = 0; _press < 3; ++_press) {
        _press_once(intro);
        if (intro->finish_started || intro->get_current_phase() != phase) {
            return;
        }
    }
}

void TestOriginalIntroPhaseOrder::_press_once(Ref<OriginalIntroController> intro) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = KEY_ENTER;
    event->physical_keycode = KEY_ENTER;
    event->pressed = true;
    event->echo = false;
    intro->_unhandled_input(event);
}

void TestOriginalIntroPhaseOrder::test_starts_at_first_phase() {
    Ref<OriginalIntroController> intro = _load_intro();
    // Nutzer-Korrektur (siehe Analyse-Dokument Abschnitt 16): GDG_LOGO_
    // PRESENTS ist die erste Phase, kein separater leerer Vorbildschirm.
    assert_eq(intro->get_current_phase()->phase_id, OriginalIntroCatalog::PHASE_GDG_LOGO_PRESENTS);
    intro->queue_free();
}

// Der Ablauf, den der Controller tatsaechlich zeigt -- mit den G64-Zutaten
// (OriginalIntroCatalog.INCLUDE_G64_ADDITIONS_BY_DEFAULT) also fuenf
// Phasen. Die Reihenfolge OHNE sie prueft
// tests/test_original_boot_phase_catalog.gd.
void TestOriginalIntroPhaseOrder::test_return_advances_through_every_phase_in_order() {
    Ref<OriginalIntroController> intro = _load_intro();
    TypedArray<String> expected_order;
    for (Ref<OriginalIntroPhase> phase : OriginalIntroCatalog::build_phases()) {
        expected_order.append(phase->phase_id);
    }
    assert_eq(expected_order.size(), OriginalIntroCatalog::INCLUDE_G64_ADDITIONS_BY_DEFAULT ? 5 : 4);
    for (Int i = 0, i_end = expected_order.size(); i < i_end; ++i) {
        assert_eq(intro->get_current_phase()->phase_id, expected_order[i]);
        if (i < expected_order.size() - 1) {
            _press_return(intro);
        }
    }
    intro->queue_free();
}

// Drueckt RETURN, bis die genannte Phase erreicht ist (die Zahl der
// Schritte haengt am G64-Flag, siehe build_phases()).
void TestOriginalIntroPhaseOrder::_advance_to(Ref<OriginalIntroController> intro, String phase_id) {
    for (Int _step = 0, step_end = OriginalIntroCatalog::build_phases().size(); _step < step_end; ++_step) {
        if (intro->get_current_phase()->phase_id == phase_id) {
            return;
        }
        _press_return(intro);
    }
    assert_eq(intro->get_current_phase()->phase_id, phase_id, "Phase nie erreicht"_s);
}

void TestOriginalIntroPhaseOrder::test_finishing_the_last_phase_calls_finish_intro_exactly_once() {
    Ref<OriginalIntroController> intro = _load_intro();
    _advance_to(intro, OriginalIntroCatalog::PHASE_TITLE_SCREEN);
    assert_eq(intro->get_current_phase()->phase_id, OriginalIntroCatalog::PHASE_TITLE_SCREEN);
    assert_false(intro->finish_started);
    _press_return(intro);
    assert_true(intro->finish_started);
    assert_eq(intro->finish_count, 1);
    // Originalgetreue Reihenfolge (siehe docs/boot_state_order_correction.md):
    // das Intro kehrt zu boot.tscn zurueck, nicht direkt zur
    // Charaktererstellung -- boot.tscn zeigt danach dank
    // GameStateData.has_shown_boot_intro sofort das Startmenue.
    assert_eq(intro->requested_target_scene_path, OriginalIntroController::BOOT_SCENE_PATH);
    // Doppelschutz: eine weitere Eingabe nach Abschluss darf finish_intro
    // nicht ein zweites Mal ausloesen.
    _press_return(intro);
    assert_eq(intro->finish_count, 1);
    intro->queue_free();
}

// Welches Stueck am Drachenbild laeuft, haengt an den G64-Uebernahmen:
// unsere Auflage spielt dort ihre Titelmusik (`ddd.musc`), die G64 ihr
// zweites eigenes Stueck (`ddd.dtun`).
String TestOriginalIntroPhaseOrder::_expected_title_picture_music() {
    if (OriginalIntroCatalog::INCLUDE_G64_ADDITIONS_BY_DEFAULT) {
        return OriginalIntroCatalog::MUSIC_G64_INTRO_THEME_DTUN;
    }
    return OriginalIntroCatalog::MUSIC_TITLE_THEME;
}

void TestOriginalIntroPhaseOrder::test_reaching_title_picture_starts_the_confirmed_music_event() {
    // Live bestaetigt (siehe docs/original_title_sequence_analysis.md
    // Abschnitt 1): die SID-Titelmusik laeuft bereits auf dem Titelbild
    // (Ritter/Drache), nicht erst auf dem nachfolgenden Textbildschirm.
    Ref<OriginalIntroController> intro = _load_intro();
    _advance_to(intro, OriginalIntroCatalog::PHASE_TITLE_PICTURE);
    assert_eq(intro->get_current_phase()->phase_id, OriginalIntroCatalog::PHASE_TITLE_PICTURE);
    assert_true(intro->audio_controller != nullptr);
    assert_eq(intro->audio_controller->music_state->current_audio_id, _expected_title_picture_music());
    intro->queue_free();
}

// `ddd.dbas` Z. 40: `SYS53129` schaltet das zweite Stueck ab, bevor sich das
// Drachenbild aufloest.
void TestOriginalIntroPhaseOrder::test_the_dragon_tune_ends_with_its_picture() {
    Ref<OriginalIntroController> intro = _load_intro();
    _advance_to(intro, OriginalIntroCatalog::PHASE_TITLE_SCREEN);
    assert_eq(intro->get_current_phase()->phase_id, OriginalIntroCatalog::PHASE_TITLE_SCREEN);
    assert_false(intro->audio_controller->is_music_playing(_expected_title_picture_music()));
    intro->queue_free();
}

// Nr. 557: beide Stuecke beginnen mit ihrem ersten Ton; die Schleife springt
// hinter ihn zurueck.
void TestOriginalIntroPhaseOrder::test_the_g64_tunes_loop_back_behind_their_first_note() {
    if (!OriginalIntroCatalog::INCLUDE_G64_ADDITIONS_BY_DEFAULT) {
        return;
    }
    Ref<OriginalIntroController> intro = _load_intro();
    for (String phase_id : array_of<String>({OriginalIntroCatalog::PHASE_G64_TITLE_PICTURE, OriginalIntroCatalog::PHASE_TITLE_PICTURE})) {
        _advance_to(intro, phase_id);
        Dictionary event = intro->audio_controller->catalog->get_event(intro->get_current_phase()->music_audio_id);
        Ref<AudioStreamOggVorbis> stream = cast<AudioStreamOggVorbis>(load(to_string(event.get("stream_path"_s, ""_s))));
        assert_true(stream->loop);
        assert_true(stream->loop_offset > 1.0, "ohne Ruecksprungziel klingt die Naht nach"_s);
        assert_true(is_equal_approx(stream->loop_offset, to_float(event.get("loop_offset_seconds"_s, 0.0))));
    }
    intro->queue_free();
}

// Nr. 556: `ddd.intr` Z. 515 spielt auf dem Schriftbild Stueck 1 von
// `ddd.musc` -- einmal, und das Bild steht, bis es ausgeklungen ist.
void TestOriginalIntroPhaseOrder::test_the_text_screen_plays_its_jingle_once_and_waits_for_it() {
    Ref<OriginalIntroController> intro = _load_intro();
    _advance_to(intro, OriginalIntroCatalog::PHASE_TITLE_SCREEN);
    assert_eq(intro->audio_controller->music_state->current_audio_id, OriginalIntroCatalog::MUSIC_TITLE_SCREEN_JINGLE);
    Dictionary event = intro->audio_controller->catalog->get_event(OriginalIntroCatalog::MUSIC_TITLE_SCREEN_JINGLE);
    Ref<AudioStreamOggVorbis> stream = cast<AudioStreamOggVorbis>(load(to_string(event.get("stream_path"_s, ""_s))));
    assert_true(stream != nullptr, "der Jingle fehlt als Datei"_s);
    if (stream != nullptr) {
        assert_false(stream->loop, "er laeuft einmal"_s);
        assert_true(absf(stream->get_length() - intro->get_current_phase()->auto_advance_delay_sec) < 0.05);
    }
    intro->queue_free();
}

void TestOriginalIntroPhaseOrder::test_music_starts_no_earlier_than_the_first_picture_with_a_measured_tune() {
    Ref<OriginalIntroController> intro = _load_intro();
    assert_eq(intro->audio_controller->music_state->current_audio_id, ""_s, "GDG_LOGO_PRESENTS ist laut Live-SID-Messung stumm"_s);
    _press_return(intro);
    assert_eq(intro->audio_controller->music_state->current_audio_id, ""_s, "GDG_LOGO_ALONE ist laut Live-SID-Messung stumm"_s);
    if (OriginalIntroCatalog::INCLUDE_G64_ADDITIONS_BY_DEFAULT) {
        _press_return(intro);
        assert_eq(intro->get_current_phase()->phase_id, OriginalIntroCatalog::PHASE_G64_TITLE_PICTURE);
        // Bis zum 2026-08-20 stand hier das Gegenteil ("fuer Musik auf dem
        // G64-Sternenfeldbild gibt es keinen Beleg") -- widerlegt durch die
        // Live-SID-Messung am Standbild selbst.
        assert_eq(
            intro->audio_controller->music_state->current_audio_id, OriginalIntroCatalog::MUSIC_G64_INTRO_THEME_DSND,
            "das Sternenfeldbild traegt Stueck 1 der G64-Introengine"_s);
    }
    intro->queue_free();
}

// Der Wechsel selbst: das Sternenfeldbild gibt sein Stueck am Drachenbild
// ab, wie im Original SYS52232 (Stueck 1 aus) vor SYS52992 (Stueck 2 an).
void TestOriginalIntroPhaseOrder::test_the_second_g64_tune_replaces_the_first_at_the_dragon_picture() {
    if (!OriginalIntroCatalog::INCLUDE_G64_ADDITIONS_BY_DEFAULT) {
        return;
    }
    Ref<OriginalIntroController> intro = _load_intro();
    _advance_to(intro, OriginalIntroCatalog::PHASE_G64_TITLE_PICTURE);
    assert_eq(intro->audio_controller->music_state->current_audio_id, OriginalIntroCatalog::MUSIC_G64_INTRO_THEME_DSND);
    _press_return(intro);
    assert_eq(intro->get_current_phase()->phase_id, OriginalIntroCatalog::PHASE_TITLE_PICTURE);
    assert_eq(intro->audio_controller->music_state->current_audio_id, OriginalIntroCatalog::MUSIC_G64_INTRO_THEME_DTUN);
    intro->queue_free();
}

static const ClassBinder<TestOriginalIntroPhaseOrder> binder_TestOriginalIntroPhaseOrder(
    "TestOriginalIntroPhaseOrder", "res://tests/test_original_intro_phase_order.gd", [](ClassInfo& c) {
        c.test("test_starts_at_first_phase", &TestOriginalIntroPhaseOrder::test_starts_at_first_phase);
        c.test(
            "test_return_advances_through_every_phase_in_order",
            &TestOriginalIntroPhaseOrder::test_return_advances_through_every_phase_in_order);
        c.test(
            "test_finishing_the_last_phase_calls_finish_intro_exactly_once",
            &TestOriginalIntroPhaseOrder::test_finishing_the_last_phase_calls_finish_intro_exactly_once);
        c.test(
            "test_reaching_title_picture_starts_the_confirmed_music_event",
            &TestOriginalIntroPhaseOrder::test_reaching_title_picture_starts_the_confirmed_music_event);
        c.test("test_the_dragon_tune_ends_with_its_picture", &TestOriginalIntroPhaseOrder::test_the_dragon_tune_ends_with_its_picture);
        c.test(
            "test_the_g64_tunes_loop_back_behind_their_first_note",
            &TestOriginalIntroPhaseOrder::test_the_g64_tunes_loop_back_behind_their_first_note);
        c.test(
            "test_the_text_screen_plays_its_jingle_once_and_waits_for_it",
            &TestOriginalIntroPhaseOrder::test_the_text_screen_plays_its_jingle_once_and_waits_for_it);
        c.test(
            "test_music_starts_no_earlier_than_the_first_picture_with_a_measured_tune",
            &TestOriginalIntroPhaseOrder::test_music_starts_no_earlier_than_the_first_picture_with_a_measured_tune);
        c.test(
            "test_the_second_g64_tune_replaces_the_first_at_the_dragon_picture",
            &TestOriginalIntroPhaseOrder::test_the_second_g64_tune_replaces_the_first_at_the_dragon_picture);
    });

}  // namespace ddd
