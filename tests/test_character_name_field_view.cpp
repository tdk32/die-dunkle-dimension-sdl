// Uebersetzt aus tests/test_character_name_field_view.gd
#include "tests/suite.h"

#include "game/boot/start_menu_cursor.h"
#include "game/character/character_name_field_view.h"
#include "game/ui/c64_palette.h"

namespace ddd {

// Prueft das pixelgenaue Namenseingabefeld (siehe
// docs/character_creation_analysis.md Abschnitt 2.1 und
// docs/assets/character_creation/character_creation_screen_state.json).
// Das Cursorzeichen ist der cyanfarbene Stern der G64-Auflage
// (ddd.prep Z. 4010), uebernommen auf Nutzerentscheidung; Feldbreite,
// Bindestrichfarbe und Blinkdauer bleiben die unserer Auflage.
class TestCharacterNameFieldView : public McpTestSuite {
    DDD_CLASS(TestCharacterNameFieldView, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterNameFieldView> _make_view();
    void test_starts_with_cursor_active_at_first_slot();
    void test_cursor_slot_follows_typed_text_length();
    void test_cursor_hidden_when_field_is_full();
    void test_cursor_hidden_when_input_inactive();
    void test_advance_blink_toggles_state_and_cursor_visibility();
    void test_process_advances_blink_after_measured_duration();
    void test_cursor_is_a_cyan_star_over_a_yellow_dash();
    void test_the_field_keeps_the_thirteen_slots_of_our_edition();
    void test_the_field_has_no_animated_cursor_child();
};

String TestCharacterNameFieldView::suite_name() {
    return "character_name_field_view"_s;
}

Ref<CharacterNameFieldView> TestCharacterNameFieldView::_make_view() {
    Ref<CharacterNameFieldView> view = make<CharacterNameFieldView>();
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(view);
    // NOTIFICATION_READY von Hand: `add_child()` stellt sie nicht selbst zu.
    // Godot tut das im naechsten Frame, und der headless-Ersatzlaeufer
    // arbeitet alle Suiten in `_initialize()` ab, ohne einen einzigen
    // Frame -- jedes `@onready`-Feld der Szene bliebe null (2026-09-07
    // gemessen). Im EDITOR stellt `add_child()` READY dagegen SOFORT zu --
    // dort liefe `_ready()` sonst ein zweites Mal (am 2026-09-07 gemessen:
    // `is_node_ready()` ist direkt hinter `add_child()` schon wahr). Daher
    // die Abfrage davor.
    if (!view->is_node_ready()) {
        view->propagate_notification(Node::NOTIFICATION_READY);
    }
    return view;
}

void TestCharacterNameFieldView::test_starts_with_cursor_active_at_first_slot() {
    Ref<CharacterNameFieldView> view = _make_view();
    assert_true(view->is_cursor_on());
    assert_true(view->is_cursor_visible());
    assert_eq(view->get_cursor_column(), CharacterNameFieldView::FIELD_START_COLUMN);
    view->queue_free();
}

void TestCharacterNameFieldView::test_cursor_slot_follows_typed_text_length() {
    Ref<CharacterNameFieldView> view = _make_view();
    view->set_typed_text("AB"_s);
    assert_eq(view->get_cursor_column(), CharacterNameFieldView::FIELD_START_COLUMN + 2);
    view->queue_free();
}

void TestCharacterNameFieldView::test_cursor_hidden_when_field_is_full() {
    Ref<CharacterNameFieldView> view = _make_view();
    view->set_typed_text("ABCDEFGHIJKLM"_s);
    assert_eq(view->typed_text.length(), CharacterNameFieldView::MAX_LENGTH);
    assert_false(view->is_cursor_visible());
    view->queue_free();
}

void TestCharacterNameFieldView::test_cursor_hidden_when_input_inactive() {
    Ref<CharacterNameFieldView> view = _make_view();
    view->set_typed_text("AB"_s);
    view->set_input_active(false);
    assert_false(view->is_cursor_visible());
    view->queue_free();
}

void TestCharacterNameFieldView::test_advance_blink_toggles_state_and_cursor_visibility() {
    Ref<CharacterNameFieldView> view = _make_view();
    assert_true(view->is_cursor_on());
    view->advance_blink();
    assert_false(view->is_cursor_on());
    assert_false(view->is_cursor_visible());
    view->advance_blink();
    assert_true(view->is_cursor_on());
    assert_true(view->is_cursor_visible());
    view->queue_free();
}

void TestCharacterNameFieldView::test_process_advances_blink_after_measured_duration() {
    Ref<CharacterNameFieldView> view = _make_view();
    assert_true(view->is_cursor_on());
    view->_process(0.5);
    assert_false(view->is_cursor_on());
    view->queue_free();
}

// Der Stern ist cyan (ddd.prep Z. 4010 `{9F}*`), der Ruheplatz gelb
// (Z. 1050 `{9E}-`) -- zwei verschiedene Farben, nicht dieselbe.
void TestCharacterNameFieldView::test_cursor_is_a_cyan_star_over_a_yellow_dash() {
    assert_eq(CharacterNameFieldView::CURSOR_CHARACTER, "*"_s);
    assert_eq(CharacterNameFieldView::CURSOR_COLOR, C64Palette::color(3));
    assert_eq(CharacterNameFieldView::IDLE_CHARACTER, "-"_s);
    assert_eq(CharacterNameFieldView::IDLE_COLOR, C64Palette::color(7));
}

// Uebernommen ist nur das Zeichen: die G64 hat zwoelf Plaetze, unsere
// Auflage dreizehn (ddd.prep Z. 1050 gegen Z. 4000).
void TestCharacterNameFieldView::test_the_field_keeps_the_thirteen_slots_of_our_edition() {
    assert_eq(CharacterNameFieldView::MAX_LENGTH, 13);
}

// Der Sprite-Cursor des Startmenues ist hier fort -- das Feld zeichnet den
// Stern selbst, es haengt kein StartMenuCursor mehr darunter.
void TestCharacterNameFieldView::test_the_field_has_no_animated_cursor_child() {
    Ref<CharacterNameFieldView> view = _make_view();
    assert_eq(view->get_child_count(), 0);
    for (Ref<Node> child : view->get_children()) {
        assert_false(is<StartMenuCursor>(child));
    }
    view->queue_free();
}

static const ClassBinder<TestCharacterNameFieldView> binder_TestCharacterNameFieldView(
    "TestCharacterNameFieldView", "res://tests/test_character_name_field_view.gd", [](ClassInfo& c) {
        c.test("test_starts_with_cursor_active_at_first_slot", &TestCharacterNameFieldView::test_starts_with_cursor_active_at_first_slot);
        c.test("test_cursor_slot_follows_typed_text_length", &TestCharacterNameFieldView::test_cursor_slot_follows_typed_text_length);
        c.test("test_cursor_hidden_when_field_is_full", &TestCharacterNameFieldView::test_cursor_hidden_when_field_is_full);
        c.test("test_cursor_hidden_when_input_inactive", &TestCharacterNameFieldView::test_cursor_hidden_when_input_inactive);
        c.test(
            "test_advance_blink_toggles_state_and_cursor_visibility",
            &TestCharacterNameFieldView::test_advance_blink_toggles_state_and_cursor_visibility);
        c.test(
            "test_process_advances_blink_after_measured_duration",
            &TestCharacterNameFieldView::test_process_advances_blink_after_measured_duration);
        c.test("test_cursor_is_a_cyan_star_over_a_yellow_dash", &TestCharacterNameFieldView::test_cursor_is_a_cyan_star_over_a_yellow_dash);
        c.test(
            "test_the_field_keeps_the_thirteen_slots_of_our_edition",
            &TestCharacterNameFieldView::test_the_field_keeps_the_thirteen_slots_of_our_edition);
        c.test("test_the_field_has_no_animated_cursor_child", &TestCharacterNameFieldView::test_the_field_has_no_animated_cursor_child);
    });

}  // namespace ddd
