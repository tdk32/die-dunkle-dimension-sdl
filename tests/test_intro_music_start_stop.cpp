// Uebersetzt aus tests/test_intro_music_start_stop.gd
#include "tests/suite.h"

#include "game/audio/original_audio_catalog.h"
#include "game/audio/original_audio_controller.h"
#include "game/audio/original_music_state.h"

namespace ddd {

// Prueft OriginalAudioController: Doppelschutz, sauberer Stop, Verhalten
// bei fehlendem Audioasset.
//
// **Geaendert 2026-09-04 (Nr. 252).** Bis dahin pruefte
// test_play_music_with_missing_asset_updates_state_without_crashing() den
// Fehlerpfad mit `title_theme` -- weil dessen Datei noch nicht existierte.
// Seit die drei Musikstuecke aufgenommen sind, prueft dieser Test den
// Fehlerpfad mit einer Kennung, deren Datei es wirklich nicht gibt, und
// ein zweiter Test haelt fest, dass `title_theme` jetzt **spielt**. Der
// alte Test war ein Beispiel dafuer, wie ein Pruefmass einen
// Uebergangszustand festschreibt: er waere gruen geblieben, solange die
// Datei fehlt, und rot in dem Moment, in dem die Aufgabe erledigt ist.
class TestIntroMusicStartStop : public McpTestSuite {
    DDD_CLASS(TestIntroMusicStartStop, McpTestSuite)
public:
    String suite_name() override;
    Ref<OriginalAudioController> _controller();
    void test_play_music_with_missing_asset_updates_state_without_crashing();
    void test_the_title_theme_now_actually_plays();
    void test_both_g64_intro_themes_play();
    void test_unknown_audio_id_is_rejected_safely();
    void test_stop_music_resets_playing_state();
    void test_is_music_playing_checks_specific_audio_id();
};

String TestIntroMusicStartStop::suite_name() {
    return "intro_music_start_stop"_s;
}

Ref<OriginalAudioController> TestIntroMusicStartStop::_controller() {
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

void TestIntroMusicStartStop::test_play_music_with_missing_asset_updates_state_without_crashing() {
    Ref<OriginalAudioController> controller = _controller();
    // Ein Ersatzmanifest mit einem Eintrag, dessen Datei es wirklich nicht
    // gibt. So bleibt der Fehlerpfad geprueft, ohne dass eine echte,
    // vorhandene Datei dafuer herhalten muss.
    String pfad = "user://test_audio_manifest_ohne_datei.json"_s;
    Ref<FileAccess> datei = FileAccess::open(pfad, FileAccess::WRITE);
    datei->store_string(
        JSON::stringify(dict(
            {{"events"_s, array({dict(
                              {{"audio_id"_s, "fehlt_absichtlich"_s},
                               {"type"_s, "music"_s},
                               {"stream_path"_s, "res://assets/audio/original/gibt_es_nicht.ogg"_s},
                               {"loop"_s, true},
                               {"volume_db"_s, 0.0}})})}})));
    datei->close();
    assert_true(controller->catalog->load_from_file(pfad), controller->catalog->last_error);
    bool result = controller->play_music("fehlt_absichtlich"_s);
    assert_false(result, "fehlendes Asset muss false liefern, nicht abstuerzen"_s);
    assert_eq(controller->music_state->current_audio_id, "fehlt_absichtlich"_s);
    assert_false(controller->music_state->is_playing);
    assert_false(controller->last_warning.is_empty());
    DirAccess::remove_absolute(ProjectSettings::globalize_path(pfad));
    controller->queue_free();
}

// Die Gegenprobe zum Test darueber, und der eigentliche Zweck von Nr. 252:
// `title_theme` ist seit dem 2026-09-04 vorhanden und spielt.
void TestIntroMusicStartStop::test_the_title_theme_now_actually_plays() {
    Ref<OriginalAudioController> controller = _controller();
    bool result = controller->play_music("title_theme"_s);
    assert_true(result, "title_theme ist aufgenommen und muss spielen: %s"_s % controller->last_warning);
    assert_true(controller->is_music_playing("title_theme"_s));
    controller->stop_music();
    controller->queue_free();
}

// Und beide G64-Stuecke ebenso -- sie sind zwei verschiedene Dateien und
// duerfen sich nicht gegenseitig ersetzen.
void TestIntroMusicStartStop::test_both_g64_intro_themes_play() {
    Ref<OriginalAudioController> controller = _controller();
    for (String audio_id : array_of<String>({"g64_intro_theme_dsnd"_s, "g64_intro_theme_dtun"_s})) {
        assert_true(controller->play_music(audio_id), "%s: %s"_s % array({audio_id, controller->last_warning}));
        assert_true(controller->is_music_playing(audio_id));
    }
    controller->stop_music();
    controller->queue_free();
}

void TestIntroMusicStartStop::test_unknown_audio_id_is_rejected_safely() {
    Ref<OriginalAudioController> controller = _controller();
    bool result = controller->play_music("does_not_exist"_s);
    assert_false(result);
    assert_false(controller->music_state->is_playing);
    controller->queue_free();
}

void TestIntroMusicStartStop::test_stop_music_resets_playing_state() {
    Ref<OriginalAudioController> controller = _controller();
    controller->play_music("title_theme"_s);
    controller->stop_music();
    assert_false(controller->music_state->is_playing);
    controller->queue_free();
}

void TestIntroMusicStartStop::test_is_music_playing_checks_specific_audio_id() {
    Ref<OriginalAudioController> controller = _controller();
    assert_false(controller->is_music_playing());
    assert_false(controller->is_music_playing("title_theme"_s));
    controller->queue_free();
}

static const ClassBinder<TestIntroMusicStartStop> binder_TestIntroMusicStartStop(
    "TestIntroMusicStartStop", "res://tests/test_intro_music_start_stop.gd", [](ClassInfo& c) {
        c.test(
            "test_play_music_with_missing_asset_updates_state_without_crashing",
            &TestIntroMusicStartStop::test_play_music_with_missing_asset_updates_state_without_crashing);
        c.test("test_the_title_theme_now_actually_plays", &TestIntroMusicStartStop::test_the_title_theme_now_actually_plays);
        c.test("test_both_g64_intro_themes_play", &TestIntroMusicStartStop::test_both_g64_intro_themes_play);
        c.test("test_unknown_audio_id_is_rejected_safely", &TestIntroMusicStartStop::test_unknown_audio_id_is_rejected_safely);
        c.test("test_stop_music_resets_playing_state", &TestIntroMusicStartStop::test_stop_music_resets_playing_state);
        c.test("test_is_music_playing_checks_specific_audio_id", &TestIntroMusicStartStop::test_is_music_playing_checks_specific_audio_id);
    });

}  // namespace ddd
