// Uebersetzt aus tests/test_original_audio_manifest.gd
#include "tests/suite.h"

#include "game/audio/original_audio_catalog.h"

namespace ddd {

// Prueft OriginalAudioCatalog gegen docs/original_boot_intro_audio_inventory.md.
class TestOriginalAudioManifest : public McpTestSuite {
    DDD_CLASS(TestOriginalAudioManifest, McpTestSuite)
public:
    String suite_name() override;
    void test_manifest_loads_successfully();
    void test_title_theme_event_is_registered();
    void test_unknown_event_id_returns_empty();
    void test_missing_manifest_file_fails_gracefully();
    void test_the_two_g64_intro_tunes_are_registered();
    void test_all_three_music_files_exist_and_are_loopable();
    void test_the_cut_length_matches_the_measured_loop_period();
};

String TestOriginalAudioManifest::suite_name() {
    return "original_audio_manifest"_s;
}

void TestOriginalAudioManifest::test_manifest_loads_successfully() {
    Ref<OriginalAudioCatalog> catalog = make<OriginalAudioCatalog>();
    assert_true(catalog->load_from_file(), catalog->last_error);
}

void TestOriginalAudioManifest::test_title_theme_event_is_registered() {
    Ref<OriginalAudioCatalog> catalog = make<OriginalAudioCatalog>();
    catalog->load_from_file();
    assert_true(catalog->has_event("title_theme"_s));
    Dictionary event = catalog->get_event("title_theme"_s);
    assert_eq(event.get("type"_s), "music"_s);
    assert_true(truthy(event.get("loop"_s)));
}

void TestOriginalAudioManifest::test_unknown_event_id_returns_empty() {
    Ref<OriginalAudioCatalog> catalog = make<OriginalAudioCatalog>();
    catalog->load_from_file();
    assert_false(catalog->has_event("does_not_exist"_s));
    assert_true(catalog->get_event("does_not_exist"_s).is_empty());
}

void TestOriginalAudioManifest::test_missing_manifest_file_fails_gracefully() {
    Ref<OriginalAudioCatalog> catalog = make<OriginalAudioCatalog>();
    assert_false(catalog->load_from_file("res://data/audio/does_not_exist.json"_s));
    assert_false(catalog->last_error.is_empty());
}

void TestOriginalAudioManifest::test_the_two_g64_intro_tunes_are_registered() {
    // Live belegt am 2026-08-20: beide G64-Introbilder tragen Musik, und es
    // sind zwei verschiedene Stuecke (ddd.dsnd / ddd.dtun).
    Ref<OriginalAudioCatalog> catalog = make<OriginalAudioCatalog>();
    catalog->load_from_file();
    for (String audio_id : array_of<String>({"g64_intro_theme_dsnd"_s, "g64_intro_theme_dtun"_s})) {
        assert_true(catalog->has_event(audio_id), "Manifesteintrag %s fehlt"_s % audio_id);
        Dictionary event = catalog->get_event(audio_id);
        assert_eq(event.get("type"_s), "music"_s);
        assert_true(truthy(event.get("loop"_s)));
        assert_eq(event.get("status"_s), "captured"_s, "aufgenommen am 2026-09-04, Nr. 252"_s);
    }
    assert_ne(
        catalog->get_event("g64_intro_theme_dsnd"_s).get("stream_path"_s),
        catalog->get_event("g64_intro_theme_dtun"_s).get("stream_path"_s), "zwei Stuecke, zwei Dateien"_s);
}

// Nr. 252 (2026-09-04): die drei Musikstuecke sind aufgenommen. Sie standen
// seit dem 2026-08-03 auf `pending_capture`, weil sie auf der Sperrliste
// lagen ("die muss ich selbst probehoeren"). Das Pruefmass haengt an der
// Datei, nicht an einer Zahl im Manifest -- ein `status: captured` ohne
// Datei waere genau die Art Behauptung, die dieses Projekt sonst jagt.
void TestOriginalAudioManifest::test_all_three_music_files_exist_and_are_loopable() {
    Ref<OriginalAudioCatalog> catalog = make<OriginalAudioCatalog>();
    catalog->load_from_file();
    for (String audio_id : array_of<String>({"title_theme"_s, "g64_intro_theme_dsnd"_s, "g64_intro_theme_dtun"_s})) {
        Dictionary event = catalog->get_event(audio_id);
        assert_eq(event.get("status"_s), "captured"_s, "%s ist nicht aufgenommen"_s % audio_id);
        String path = to_string(event.get("stream_path"_s, ""_s));
        assert_true(ResourceLoader::exists(path), "%s fehlt als Datei"_s % path);
        Ref<AudioStream> stream = cast<AudioStream>(load(path));
        assert_true(stream != nullptr, "%s laedt nicht"_s % path);
        // Ein Musikstueck ohne Schleife hoert nach einem Durchlauf auf --
        // der Originalbildschirm steht aber, bis eine Taste kommt.
        assert_true(truthy(event.get("loop"_s)), "%s muss im Manifest loopen"_s % audio_id);
        assert_true(
            is<AudioStreamOggVorbis>(stream) && cast<AudioStreamOggVorbis>(stream)->loop,
            "%s ist nicht als Schleife importiert"_s % audio_id);
    }
}

// Die Laenge ist EINE Loop-Periode plus der Vorlauf bis zum Ruecksprung, per Huellkurven-Autokorrelation
// aus dem Mitschnitt bestimmt. Sie steht als `loop_seconds` im Manifest --
// das Pruefmass haelt Datei und Manifest gegeneinander, damit ein neuer
// Schnitt nicht unbemerkt eine andere Periode einsetzt.
void TestOriginalAudioManifest::test_the_cut_length_matches_the_measured_loop_period() {
    Ref<OriginalAudioCatalog> catalog = make<OriginalAudioCatalog>();
    catalog->load_from_file();
    for (String audio_id : array_of<String>({"title_theme"_s, "g64_intro_theme_dsnd"_s, "g64_intro_theme_dtun"_s})) {
        Dictionary event = catalog->get_event(audio_id);
        double erwartet = to_float(event.get("loop_seconds"_s, 0.0));
        assert_true(erwartet > 1.0, "%s hat keine loop_seconds"_s % audio_id);
        erwartet += to_float(event.get("loop_offset_seconds"_s, 0.0));
        Ref<AudioStream> stream = cast<AudioStream>(load(to_string(event.get("stream_path"_s, ""_s))));
        assert_true(
            absf(stream->get_length() - erwartet) < 0.05,
            "%s: Datei %.3f s, Manifest %.3f s"_s % array({audio_id, stream->get_length(), erwartet}));
    }
}

static const ClassBinder<TestOriginalAudioManifest> binder_TestOriginalAudioManifest(
    "TestOriginalAudioManifest", "res://tests/test_original_audio_manifest.gd", [](ClassInfo& c) {
        c.test("test_manifest_loads_successfully", &TestOriginalAudioManifest::test_manifest_loads_successfully);
        c.test("test_title_theme_event_is_registered", &TestOriginalAudioManifest::test_title_theme_event_is_registered);
        c.test("test_unknown_event_id_returns_empty", &TestOriginalAudioManifest::test_unknown_event_id_returns_empty);
        c.test("test_missing_manifest_file_fails_gracefully", &TestOriginalAudioManifest::test_missing_manifest_file_fails_gracefully);
        c.test("test_the_two_g64_intro_tunes_are_registered", &TestOriginalAudioManifest::test_the_two_g64_intro_tunes_are_registered);
        c.test(
            "test_all_three_music_files_exist_and_are_loopable",
            &TestOriginalAudioManifest::test_all_three_music_files_exist_and_are_loopable);
        c.test(
            "test_the_cut_length_matches_the_measured_loop_period",
            &TestOriginalAudioManifest::test_the_cut_length_matches_the_measured_loop_period);
    });

}  // namespace ddd
