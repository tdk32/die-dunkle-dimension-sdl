// Uebersetzt aus tests/test_original_intro_skip_input.gd
#include "tests/suite.h"

#include "game/boot/original_intro_catalog.h"
#include "game/boot/original_intro_controller.h"
#include "game/boot/original_intro_dissolve.h"
#include "game/boot/original_intro_phase.h"
#include "game/boot/original_intro_scroller.h"
#include "game/boot/original_intro_sparkle_star.h"

namespace ddd {

// Prueft den zentralen Eingabegate von OriginalIntroController (Stufe 18):
// nur belegte Tasten werden akzeptiert, Echo-Events (Key-Repeat) duerfen
// keine Phase ueberspringen, Eingabe wird konsumiert.
class TestOriginalIntroSkipInput : public McpTestSuite {
    DDD_CLASS(TestOriginalIntroSkipInput, McpTestSuite)
public:
    String suite_name() override;
    Ref<OriginalIntroController> _load_intro();
    Ref<InputEventKey> _key_event(Int keycode, bool echo = false, bool pressed = true);
    void test_any_character_key_advances();
    void test_modifier_and_window_keys_do_not_advance();
    void _advance_to(Ref<OriginalIntroController> intro, String phase_id);
    void test_shift_holds_the_g64_scroll_text_only();
    void test_a_key_during_the_hold_waits_until_shift_is_released();
    void test_echo_event_does_not_advance();
    void test_key_release_does_not_advance();
    void test_space_is_accepted_like_return();
    void test_single_keypress_advances_exactly_one_phase();
};

String TestOriginalIntroSkipInput::suite_name() {
    return "original_intro_skip_input"_s;
}

Ref<OriginalIntroController> TestOriginalIntroSkipInput::_load_intro() {
    Ref<PackedScene> packed = cast<PackedScene>(load("res://scenes/boot/original_intro.tscn"_s));
    Ref<OriginalIntroController> intro = cast<OriginalIntroController>(packed->instantiate());
    intro->change_scene_on_finish = false;
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(intro);
    return intro;
}

Ref<InputEventKey> TestOriginalIntroSkipInput::_key_event(Int keycode, bool echo, bool pressed) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = pressed;
    event->echo = echo;
    return event;
}

// Beide Introengines warten auf `$C6`, also auf irgendein Zeichen im
// Tastaturpuffer (Abweichung Nr. 553).
void TestOriginalIntroSkipInput::test_any_character_key_advances() {
    for (Int keycode : array_of<Int>({KEY_A, KEY_7, KEY_F1, KEY_DOWN, KEY_ESCAPE})) {
        Ref<OriginalIntroController> intro = _load_intro();
        String starting_phase = intro->get_current_phase()->phase_id;
        intro->_unhandled_input(_key_event(keycode));
        assert_ne(intro->get_current_phase()->phase_id, starting_phase, OS::get_keycode_string(keycode));
        intro->queue_free();
    }
}

void TestOriginalIntroSkipInput::test_modifier_and_window_keys_do_not_advance() {
    Ref<OriginalIntroController> intro = _load_intro();
    String starting_phase = intro->get_current_phase()->phase_id;
    for (Int keycode : array_of<Int>({KEY_SHIFT, KEY_CTRL, KEY_ALT, KEY_F11})) {
        intro->_unhandled_input(_key_event(keycode));
        assert_eq(intro->get_current_phase()->phase_id, starting_phase, OS::get_keycode_string(keycode));
    }
    intro->queue_free();
}

void TestOriginalIntroSkipInput::_advance_to(Ref<OriginalIntroController> intro, String phase_id) {
    while (intro->get_current_phase()->phase_id != phase_id) {
        intro->_advance();
    }
}

// `$132B`: SHIFT haelt die Schrift an, der Stern flackert weiter.
void TestOriginalIntroSkipInput::test_shift_holds_the_g64_scroll_text_only() {
    Ref<OriginalIntroController> intro = _load_intro();
    Ref<OriginalIntroScroller> scroller = cast<OriginalIntroScroller>(intro->get_node("Scroller"_s));
    intro->hold_scroll_text(true);
    assert_false(scroller->frozen, "die Golden Disk fragt SHIFT nicht ab"_s);
    _advance_to(intro, OriginalIntroCatalog::PHASE_G64_TITLE_PICTURE);
    intro->hold_scroll_text(true);
    assert_true(scroller->frozen, "die Laufschrift kuendigt es selbst an"_s);
    assert_true(cast<OriginalIntroSparkleStar>(intro->get_node("SparkleStar"_s))->flickering, "der Stern laeuft weiter"_s);
    intro->hold_scroll_text(false);
    assert_false(scroller->frozen, "losgelassen laeuft sie weiter"_s);
    intro->queue_free();
}

void TestOriginalIntroSkipInput::test_a_key_during_the_hold_waits_until_shift_is_released() {
    Ref<OriginalIntroController> intro = _load_intro();
    _advance_to(intro, OriginalIntroCatalog::PHASE_G64_TITLE_PICTURE);
    Ref<OriginalIntroDissolve> dissolve = cast<OriginalIntroDissolve>(intro->get_node("Dissolve"_s));
    dissolve->complete();
    intro->hold_scroll_text(true);
    intro->_unhandled_input(_key_event(KEY_A));
    assert_false(dissolve->is_running(), "noch nicht"_s);
    intro->hold_scroll_text(false);
    assert_true(dissolve->is_running(), "jetzt loest sich das Bild auf"_s);
    intro->queue_free();
}

void TestOriginalIntroSkipInput::test_echo_event_does_not_advance() {
    Ref<OriginalIntroController> intro = _load_intro();
    String starting_phase = intro->get_current_phase()->phase_id;
    intro->_unhandled_input(_key_event(KEY_ENTER, true));
    assert_eq(intro->get_current_phase()->phase_id, starting_phase, "Key-Repeat (echo) darf keine Phase ueberspringen"_s);
    intro->queue_free();
}

void TestOriginalIntroSkipInput::test_key_release_does_not_advance() {
    Ref<OriginalIntroController> intro = _load_intro();
    String starting_phase = intro->get_current_phase()->phase_id;
    intro->_unhandled_input(_key_event(KEY_ENTER, false, false));
    assert_eq(intro->get_current_phase()->phase_id, starting_phase);
    intro->queue_free();
}

void TestOriginalIntroSkipInput::test_space_is_accepted_like_return() {
    Ref<OriginalIntroController> intro = _load_intro();
    String starting_phase = intro->get_current_phase()->phase_id;
    intro->_unhandled_input(_key_event(KEY_SPACE));
    assert_ne(intro->get_current_phase()->phase_id, starting_phase);
    intro->queue_free();
}

void TestOriginalIntroSkipInput::test_single_keypress_advances_exactly_one_phase() {
    Ref<OriginalIntroController> intro = _load_intro();
    intro->_unhandled_input(_key_event(KEY_ENTER));
    assert_eq(intro->get_current_phase()->phase_id, OriginalIntroCatalog::PHASE_GDG_LOGO_ALONE);
    intro->queue_free();
}

static const ClassBinder<TestOriginalIntroSkipInput> binder_TestOriginalIntroSkipInput(
    "TestOriginalIntroSkipInput", "res://tests/test_original_intro_skip_input.gd", [](ClassInfo& c) {
        c.test("test_any_character_key_advances", &TestOriginalIntroSkipInput::test_any_character_key_advances);
        c.test("test_modifier_and_window_keys_do_not_advance", &TestOriginalIntroSkipInput::test_modifier_and_window_keys_do_not_advance);
        c.test("test_shift_holds_the_g64_scroll_text_only", &TestOriginalIntroSkipInput::test_shift_holds_the_g64_scroll_text_only);
        c.test(
            "test_a_key_during_the_hold_waits_until_shift_is_released",
            &TestOriginalIntroSkipInput::test_a_key_during_the_hold_waits_until_shift_is_released);
        c.test("test_echo_event_does_not_advance", &TestOriginalIntroSkipInput::test_echo_event_does_not_advance);
        c.test("test_key_release_does_not_advance", &TestOriginalIntroSkipInput::test_key_release_does_not_advance);
        c.test("test_space_is_accepted_like_return", &TestOriginalIntroSkipInput::test_space_is_accepted_like_return);
        c.test(
            "test_single_keypress_advances_exactly_one_phase",
            &TestOriginalIntroSkipInput::test_single_keypress_advances_exactly_one_phase);
    });

}  // namespace ddd
