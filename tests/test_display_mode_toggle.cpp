// Uebersetzt aus tests/test_display_mode_toggle.gd
#include "tests/suite.h"

#include "game/core/display_mode_toggle.h"

namespace ddd {

// Vollbild auf Tastendruck (Wunsch vom 2026-12-24): F11 oder Alt+Return,
// Vollbild in der Desktopaufloesung, das 320x200-Bild ganzzahlig
// vergroessert. Siehe DisplayModeToggle.
class TestDisplayModeToggle : public McpTestSuite {
    DDD_CLASS(TestDisplayModeToggle, McpTestSuite)
public:
    String suite_name() override;
    Ref<InputEventKey> _key(Int keycode, bool alt = false);
    void test_f11_and_alt_return_toggle();
    void test_plain_return_and_game_keys_stay_with_the_game();
    void test_the_mode_flips_between_window_and_desktop_fullscreen();
    void test_the_project_scales_the_picture_in_whole_steps();
};

String TestDisplayModeToggle::suite_name() {
    return "display_mode_toggle"_s;
}

Ref<InputEventKey> TestDisplayModeToggle::_key(Int keycode, bool alt) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->alt_pressed = alt;
    event->pressed = true;
    return event;
}

void TestDisplayModeToggle::test_f11_and_alt_return_toggle() {
    assert_true(DisplayModeToggle::is_toggle_event(_key(KEY_F11)), "F11"_s);
    assert_true(DisplayModeToggle::is_toggle_event(_key(KEY_ENTER, true)), "Alt+Return"_s);
    assert_true(DisplayModeToggle::is_toggle_event(_key(KEY_KP_ENTER, true)), "Alt+Enter am Ziffernblock"_s);
}

void TestDisplayModeToggle::test_plain_return_and_game_keys_stay_with_the_game() {
    assert_false(DisplayModeToggle::is_toggle_event(_key(KEY_ENTER)), "RETURN allein gehoert dem Spiel"_s);
    assert_false(DisplayModeToggle::is_toggle_event(_key(KEY_F)), "F ist eine Spieltaste"_s);
    Ref<InputEventKey> released = _key(KEY_F11);
    released->pressed = false;
    assert_false(DisplayModeToggle::is_toggle_event(released), "Loslassen schaltet nicht"_s);
    Ref<InputEventKey> echo = _key(KEY_F11);
    echo->echo = true;
    assert_false(DisplayModeToggle::is_toggle_event(echo), "Tastenwiederholung schaltet nicht"_s);
}

void TestDisplayModeToggle::test_the_mode_flips_between_window_and_desktop_fullscreen() {
    assert_eq(
        DisplayModeToggle::next_mode(DisplayServer::WINDOW_MODE_WINDOWED), DisplayServer::WINDOW_MODE_FULLSCREEN,
        "Fenster -> Vollbild in Desktopaufloesung"_s);
    assert_eq(DisplayModeToggle::next_mode(DisplayServer::WINDOW_MODE_MAXIMIZED), DisplayServer::WINDOW_MODE_FULLSCREEN);
    assert_eq(
        DisplayModeToggle::next_mode(DisplayServer::WINDOW_MODE_FULLSCREEN), DisplayServer::WINDOW_MODE_WINDOWED, "Vollbild -> Fenster"_s);
    assert_eq(DisplayModeToggle::next_mode(DisplayServer::WINDOW_MODE_EXCLUSIVE_FULLSCREEN), DisplayServer::WINDOW_MODE_WINDOWED);
}

void TestDisplayModeToggle::test_the_project_scales_the_picture_in_whole_steps() {
    Ref<ConfigFile> config = make<ConfigFile>();
    assert_eq(config->load("res://project.godot"_s), OK);
    assert_eq(
        to_string(config->get_value("display"_s, "window/stretch/mode"_s, ""_s)), "viewport"_s,
        "das 320x200-Bild wird als Ganzes vergroessert"_s);
    assert_eq(
        to_string(config->get_value("display"_s, "window/stretch/scale_mode"_s, ""_s)), "integer"_s,
        "ganzzahlig, damit jeder C64-Bildpunkt gleich breit bleibt"_s);
    assert_eq(
        to_string(config->get_value("autoload"_s, "DisplayMode"_s, ""_s)), "*res://scripts/core/display_mode_toggle.gd"_s,
        "die Taste wirkt in jeder Szene"_s);
}

static const ClassBinder<TestDisplayModeToggle> binder_TestDisplayModeToggle(
    "TestDisplayModeToggle", "res://tests/test_display_mode_toggle.gd", [](ClassInfo& c) {
        c.test("test_f11_and_alt_return_toggle", &TestDisplayModeToggle::test_f11_and_alt_return_toggle);
        c.test(
            "test_plain_return_and_game_keys_stay_with_the_game",
            &TestDisplayModeToggle::test_plain_return_and_game_keys_stay_with_the_game);
        c.test(
            "test_the_mode_flips_between_window_and_desktop_fullscreen",
            &TestDisplayModeToggle::test_the_mode_flips_between_window_and_desktop_fullscreen);
        c.test(
            "test_the_project_scales_the_picture_in_whole_steps",
            &TestDisplayModeToggle::test_the_project_scales_the_picture_in_whole_steps);
    });

}  // namespace ddd
