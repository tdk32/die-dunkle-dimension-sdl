// Uebersetzt aus tests/test_boot.gd
#include "tests/suite.h"

#include "game/core/boot.h"
#include "game/core/game_state.h"

namespace ddd {

// Original-Tastensemantik: `N` = Neues Spiel (ddd.prep.prg Zeile 120),
// fuehrt vom Startmenue direkt in die Charaktererstellung. Originalgetreue
// Reihenfolge (siehe docs/boot_state_order_correction.md): die
// Introsequenz laeuft nur einmal, VOR dem allerersten Startmenue.
class TestBoot : public McpTestSuite {
    DDD_CLASS(TestBoot, McpTestSuite)
public:
    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    void _mark_intro_already_shown();
    Ref<BootController> _load_boot_scene();
    void _press_key(Ref<BootController> scene, Int keycode);
    void test_boot_shows_start_hint();
    void test_pressing_n_requests_character_creation_scene();
    void test_other_keys_do_not_request_scene_change();
};

String TestBoot::suite_name() {
    return "boot"_s;
}

Ref<SceneTree> TestBoot::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

// Markiert das Intro als bereits gezeigt, BEVOR boot.tscn instanziiert
// wird -- Tests hier pruefen gezielt das Startmenue selbst, nicht den
// Intro-Vorlauf (der ist in tests/test_boot_restore_end_to_end.gd
// abgedeckt).
void TestBoot::_mark_intro_already_shown() {
    Ref<GameStateData> state = cast<GameStateData>(_scene_tree()->root->get_node_or_null("GameState"_s));
    if (state != nullptr) {
        state->has_shown_boot_intro = true;
    }
}

Ref<BootController> TestBoot::_load_boot_scene() {
    _mark_intro_already_shown();
    Ref<PackedScene> packed_scene =
        cast<PackedScene>(ResourceLoader::load("res://scenes/boot/boot.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed_scene != nullptr, "boot.tscn konnte nicht geladen werden"_s);
    Ref<BootController> scene = cast<BootController>(packed_scene->instantiate());
    assert_true(scene != nullptr, "boot.tscn konnte nicht instanziiert werden"_s);
    scene->change_scene_on_start = false;
    _scene_tree()->root->add_child(scene);
    // NOTIFICATION_READY von Hand: `add_child()` stellt sie nicht selbst zu.
    // Godot tut das im naechsten Frame, und der headless-Ersatzlaeufer
    // arbeitet alle Suiten in `_initialize()` ab, ohne einen einzigen
    // Frame -- jedes `@onready`-Feld der Szene bliebe null (2026-09-07
    // gemessen). Im EDITOR stellt `add_child()` READY dagegen SOFORT zu --
    // dort liefe `_ready()` sonst ein zweites Mal (am 2026-09-07 gemessen:
    // `is_node_ready()` ist direkt hinter `add_child()` schon wahr). Daher
    // die Abfrage davor.
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    return scene;
}

void TestBoot::_press_key(Ref<BootController> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

void TestBoot::test_boot_shows_start_hint() {
    Ref<BootController> scene = _load_boot_scene();
    Ref<TextureRect> background = cast<TextureRect>(scene->get_node("StartMenu/Background"_s));
    assert_true(background != nullptr && background->texture != nullptr);
    scene->queue_free();
}

void TestBoot::test_pressing_n_requests_character_creation_scene() {
    Ref<BootController> scene = _load_boot_scene();
    _press_key(scene, KEY_N);
    assert_eq(scene->requested_target_scene_path, BootController::CHARACTER_CREATION_SCENE_PATH);
    scene->queue_free();
}

void TestBoot::test_other_keys_do_not_request_scene_change() {
    Ref<BootController> scene = _load_boot_scene();
    _press_key(scene, KEY_I);
    _press_key(scene, KEY_SPACE);
    assert_eq(scene->requested_target_scene_path, ""_s);
    scene->queue_free();
}

static const ClassBinder<TestBoot> binder_TestBoot("TestBoot", "res://tests/test_boot.gd", [](ClassInfo& c) {
    c.test("test_boot_shows_start_hint", &TestBoot::test_boot_shows_start_hint);
    c.test("test_pressing_n_requests_character_creation_scene", &TestBoot::test_pressing_n_requests_character_creation_scene);
    c.test("test_other_keys_do_not_request_scene_change", &TestBoot::test_other_keys_do_not_request_scene_change);
});

}  // namespace ddd
