// Uebersetzt aus tests/test_message_window_prompt_width.gd
#include "tests/suite.h"

#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Prueft die Zeilenbreite MIT Dreieck-Praefix (Stufe 11): eine Zeile, die
// mit dem Cursor "▶" beginnt (show_idle_cursor() + append_movement_result()),
// hat genau eine Zeichenzelle weniger nutzbaren Textplatz als eine Zeile
// ohne Dreieck (siehe IngameScreen.MESSAGE_LOG_LINE_WIDTH_WITH_TRIANGLE).
class TestMessageWindowPromptWidth : public McpTestSuite {
    DDD_CLASS(TestMessageWindowPromptWidth, McpTestSuite)
public:
    String suite_name() override;
    Ref<IngameScreen> _load_screen();
    Array _lines(Ref<IngameScreen> screen);
    void test_triangle_budget_is_exactly_one_less_than_plain_budget();
    void test_max_text_length_helper_matches_the_two_constants();
    void test_exact_triangle_budget_fits_on_the_cursor_line();
    void test_triangle_budget_plus_one_wraps_to_a_new_line();
    void test_replacing_the_cursor_line_with_show_message_restores_full_width();
};

String TestMessageWindowPromptWidth::suite_name() {
    return "message_window_prompt_width"_s;
}

Ref<IngameScreen> TestMessageWindowPromptWidth::_load_screen() {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/ui/ingame_screen.tscn"_s));
    assert_true(packed_scene != nullptr, "ingame_screen.tscn konnte nicht geladen werden"_s);
    Ref<IngameScreen> scene = cast<IngameScreen>(packed_scene->instantiate());
    assert_true(scene != nullptr, "ingame_screen.tscn hat kein IngameScreen-Skript"_s);
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(scene);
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

Array TestMessageWindowPromptWidth::_lines(Ref<IngameScreen> screen) {
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    return Array(label->text.split("\n"_s));
}

void TestMessageWindowPromptWidth::test_triangle_budget_is_exactly_one_less_than_plain_budget() {
    assert_eq(IngameScreen::MESSAGE_LOG_LINE_WIDTH_WITH_TRIANGLE, IngameScreen::MESSAGE_LOG_LINE_WIDTH - 1);
}

void TestMessageWindowPromptWidth::test_max_text_length_helper_matches_the_two_constants() {
    Ref<IngameScreen> screen = _load_screen();
    assert_eq(screen->max_text_length_for_line(false), IngameScreen::MESSAGE_LOG_LINE_WIDTH);
    assert_eq(screen->max_text_length_for_line(true), IngameScreen::MESSAGE_LOG_LINE_WIDTH_WITH_TRIANGLE);
    screen->queue_free();
}

void TestMessageWindowPromptWidth::test_exact_triangle_budget_fits_on_the_cursor_line() {
    Ref<IngameScreen> screen = _load_screen();
    screen->show_idle_cursor();
    String text = "A"_s.repeat(IngameScreen::MESSAGE_LOG_LINE_WIDTH_WITH_TRIANGLE);
    screen->append_movement_result(text);
    Array lines = _lines(screen);
    String last = lines[lines.size() - 1].to<String>();
    assert_true(last.begins_with(IngameScreen::MOVEMENT_CURSOR));
    // Gesamtzeile (Dreieck + Text)  darf die volle Spaltenbreite nicht
    // ueberschreiten: 1 (Dreidaseck) + MESSAGE_LOG_LINE_WIDTH_WITH_TRIANGLE.
    assert_eq(last.length(), 1 + IngameScreen::MESSAGE_LOG_LINE_WIDTH_WITH_TRIANGLE);
    assert_eq(last.length(), IngameScreen::MESSAGE_LOG_LINE_WIDTH);
    screen->queue_free();
}

void TestMessageWindowPromptWidth::test_triangle_budget_plus_one_wraps_to_a_new_line() {
    Ref<IngameScreen> screen = _load_screen();
    screen->show_idle_cursor();
    String text = "A"_s.repeat(IngameScreen::MESSAGE_LOG_LINE_WIDTH_WITH_TRIANGLE + 1);
    screen->append_movement_result(text);
    Array lines = _lines(screen);
    String second_last = lines[lines.size() - 2].to<String>();
    String last = lines[lines.size() - 1].to<String>();
    assert_eq(
        second_last.length(), IngameScreen::MESSAGE_LOG_LINE_WIDTH,
        "Dreieck+Text muessen zusammen genau MESSAGE_LOG_LINE_WIDTH ausfuellen, bevor umgebrochen wird"_s);
    assert_eq(last, "A"_s);
    screen->queue_free();
}

void TestMessageWindowPromptWidth::test_replacing_the_cursor_line_with_show_message_restores_full_width() {
    // show_message() ERSETZT die Zeile (kein Dreieck mehr sichtbar) --
    // danach gilt wieder die volle Breite ohne Abzug.
    Ref<IngameScreen> screen = _load_screen();
    screen->show_idle_cursor();
    String text = "A"_s.repeat(IngameScreen::MESSAGE_LOG_LINE_WIDTH);
    screen->show_message(text);
    Array lines = _lines(screen);
    assert_eq(lines[lines.size() - 1], text);
    screen->queue_free();
}

static const ClassBinder<TestMessageWindowPromptWidth> binder_TestMessageWindowPromptWidth(
    "TestMessageWindowPromptWidth", "res://tests/test_message_window_prompt_width.gd", [](ClassInfo& c) {
        c.test(
            "test_triangle_budget_is_exactly_one_less_than_plain_budget",
            &TestMessageWindowPromptWidth::test_triangle_budget_is_exactly_one_less_than_plain_budget);
        c.test(
            "test_max_text_length_helper_matches_the_two_constants",
            &TestMessageWindowPromptWidth::test_max_text_length_helper_matches_the_two_constants);
        c.test(
            "test_exact_triangle_budget_fits_on_the_cursor_line",
            &TestMessageWindowPromptWidth::test_exact_triangle_budget_fits_on_the_cursor_line);
        c.test(
            "test_triangle_budget_plus_one_wraps_to_a_new_line",
            &TestMessageWindowPromptWidth::test_triangle_budget_plus_one_wraps_to_a_new_line);
        c.test(
            "test_replacing_the_cursor_line_with_show_message_restores_full_width",
            &TestMessageWindowPromptWidth::test_replacing_the_cursor_line_with_show_message_restores_full_width);
    });

}  // namespace ddd
