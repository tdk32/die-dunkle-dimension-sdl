// Uebersetzt aus tests/test_no_fanremake_intro_path.gd
#include "tests/suite.h"

#include "game/boot/original_intro_controller.h"
#include "game/core/boot.h"

namespace ddd {

// Stellt sicher, dass BootController nicht mehr auf den Fanremake-
// basierten IntroController verweist (siehe
// docs/boot_intro_existing_implementation_audit.md).
//
// **Seit dem 2026-09-04 ist der Fanremake-Bestand geloescht** (Nr. 252,
// Entscheidung des Auftraggebers zur Sperrliste). Vorher stand hier: „Der
// alte `scripts/intro/intro_controller.gd` bleibt als Datei bestehen, wird
// aber produktiv nicht mehr erreicht." Das galt vierzehn Monate lang und
// hat die Dateien im Baum gehalten.
class TestNoFanremakeIntroPath : public McpTestSuite {
    DDD_CLASS(TestNoFanremakeIntroPath, McpTestSuite)
public:
    String suite_name() override;
    void test_boot_controller_points_to_the_original_intro_scene();
    void test_fanremake_intro_scene_is_not_the_configured_target();
    void test_original_intro_scene_uses_the_new_controller_script();
    void test_original_intro_does_not_load_the_fanremake_wav_asset();
    void test_the_fanremake_files_are_gone();
    void test_the_two_original_scroll_texts_survive();
};

String TestNoFanremakeIntroPath::suite_name() {
    return "no_fanremake_intro_path"_s;
}

void TestNoFanremakeIntroPath::test_boot_controller_points_to_the_original_intro_scene() {
    assert_eq(BootController::INTRO_SCENE_PATH, "res://scenes/boot/original_intro.tscn"_s);
}

void TestNoFanremakeIntroPath::test_fanremake_intro_scene_is_not_the_configured_target() {
    assert_ne(BootController::INTRO_SCENE_PATH, "res://scenes/intro/intro.tscn"_s);
}

void TestNoFanremakeIntroPath::test_original_intro_scene_uses_the_new_controller_script() {
    Ref<PackedScene> packed = cast<PackedScene>(load(BootController::INTRO_SCENE_PATH));
    assert_true(packed != nullptr);
    Ref<Node> instance = packed->instantiate();
    assert_true(
        is<OriginalIntroController>(instance),
        "Konfigurierte Introszene muss OriginalIntroController verwenden, nicht den Fanremake-Controller"_s);
    instance->queue_free();
}

void TestNoFanremakeIntroPath::test_original_intro_does_not_load_the_fanremake_wav_asset() {
    // Fanremake-Asset (siehe docs/intro_asset_manifest.md): darf im neuen
    // Controller nicht referenziert werden.
    Ref<Script> script = cast<Script>(load("res://scripts/boot/original_intro_controller.gd"_s));
    String source = script->source_code;
    assert_false(source.contains("dddtitel.wav"_s), "OriginalIntroController darf das Fanremake-WAV nicht referenzieren"_s);
    assert_false(source.contains("intro2k.bmp"_s), "OriginalIntroController darf das Fanremake-Titelbild nicht referenzieren"_s);
}

// Der Fanremake-Bestand ist geloescht (Nr. 252): Szene, Controller,
// Laufschrifttext, Titelbild und Titelmusik des PC-Remakes von 2003/04.
// Dieses Pruefmass ist ein Wachposten gegen die Wiederkehr -- ein
// Negativbefund, der ohne Test wieder einwandert (die Dateien standen
// bereits einmal „stillgelegt, aber vorhanden" im Baum).
void TestNoFanremakeIntroPath::test_the_fanremake_files_are_gone() {
    for (String path : array_of<String>(
             {"res://scenes/intro/intro.tscn"_s, "res://scripts/intro/intro_controller.gd"_s, "res://data/intro/intro_scroll_text.txt"_s,
              "res://assets/intro/images/intro2k.bmp"_s, "res://assets/intro/audio/dddtitel.wav"_s})) {
        assert_false(FileAccess::file_exists(path), "%s ist Fanremake-Bestand und darf nicht wieder im Baum liegen"_s % path);
    }
}

// Die Gegenprobe: die beiden ORIGINAL-Laufschriften muessen dabei stehen
// bleiben. Eine Loeschaktion, die zu weit greift, faellt hier auf.
void TestNoFanremakeIntroPath::test_the_two_original_scroll_texts_survive() {
    for (String path : array_of<String>(
             {"res://data/intro/gdg_logo_presents_scroll_text.json"_s, "res://data/intro/g64_title_picture_scroll_text.json"_s})) {
        assert_true(FileAccess::file_exists(path), "%s fehlt"_s % path);
    }
}

static const ClassBinder<TestNoFanremakeIntroPath> binder_TestNoFanremakeIntroPath(
    "TestNoFanremakeIntroPath", "res://tests/test_no_fanremake_intro_path.gd", [](ClassInfo& c) {
        c.test(
            "test_boot_controller_points_to_the_original_intro_scene",
            &TestNoFanremakeIntroPath::test_boot_controller_points_to_the_original_intro_scene);
        c.test(
            "test_fanremake_intro_scene_is_not_the_configured_target",
            &TestNoFanremakeIntroPath::test_fanremake_intro_scene_is_not_the_configured_target);
        c.test(
            "test_original_intro_scene_uses_the_new_controller_script",
            &TestNoFanremakeIntroPath::test_original_intro_scene_uses_the_new_controller_script);
        c.test(
            "test_original_intro_does_not_load_the_fanremake_wav_asset",
            &TestNoFanremakeIntroPath::test_original_intro_does_not_load_the_fanremake_wav_asset);
        c.test("test_the_fanremake_files_are_gone", &TestNoFanremakeIntroPath::test_the_fanremake_files_are_gone);
        c.test("test_the_two_original_scroll_texts_survive", &TestNoFanremakeIntroPath::test_the_two_original_scroll_texts_survive);
    });

}  // namespace ddd
