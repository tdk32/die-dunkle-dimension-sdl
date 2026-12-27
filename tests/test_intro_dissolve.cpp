// Uebersetzt aus tests/test_intro_dissolve.gd
#include "tests/suite.h"

#include "game/audio/original_audio_controller.h"
#include "game/boot/original_intro_catalog.h"
#include "game/boot/original_intro_controller.h"
#include "game/boot/original_intro_dissolve.h"
#include "game/boot/original_intro_phase.h"

namespace ddd {

// Die Punktblende der G64-Introbilder (Abweichung Nr. 554).
class TestIntroDissolve : public McpTestSuite {
    DDD_CLASS(TestIntroDissolve, McpTestSuite)
public:
    String suite_name() override;
    Ref<OriginalIntroController> _load_intro();
    Ref<OriginalIntroDissolve> _dissolve_of(Ref<OriginalIntroController> intro);
    Int _pixel(Int x, Int y);
    void test_the_picture_builds_up_in_the_order_of_the_original_routine();
    void test_the_picture_clears_one_step_later_than_it_builds_up();
    void test_every_pixel_is_reached();
    void test_scroll_text_and_star_wait_for_the_finished_picture();
    void test_a_key_dissolves_the_picture_in_silence();
};

String TestIntroDissolve::suite_name() {
    return "intro_dissolve"_s;
}

Ref<OriginalIntroController> TestIntroDissolve::_load_intro() {
    Ref<OriginalIntroController> intro =
        cast<OriginalIntroController>(cast<PackedScene>(load("res://scenes/boot/original_intro.tscn"_s))->instantiate());
    intro->change_scene_on_finish = false;
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(intro);
    if (!intro->is_node_ready()) {
        intro->propagate_notification(Node::NOTIFICATION_READY);
    }
    while (intro->get_current_phase()->phase_id != OriginalIntroCatalog::PHASE_G64_TITLE_PICTURE) {
        intro->_advance();
    }
    return intro;
}

Ref<OriginalIntroDissolve> TestIntroDissolve::_dissolve_of(Ref<OriginalIntroController> intro) {
    return cast<OriginalIntroDissolve>(intro->get_node("Dissolve"_s));
}

Int TestIntroDissolve::_pixel(Int x, Int y) {
    return y * OriginalIntroDissolve::SIZE.x + x;
}

// `$1281`: erster Schritt Byte 0 mit Maske $03, der zweite Byte 57 mit $0C.
void TestIntroDissolve::test_the_picture_builds_up_in_the_order_of_the_original_routine() {
    PackedInt32Array steps = OriginalIntroDissolve::step_numbers(false);
    assert_eq(steps[_pixel(3, 0)], 0, "Byte 0, rechtes Pixelpaar"_s);
    assert_eq(steps[_pixel(Int(7) * 4 + 2, 1)], 1, "Byte 57 = Zelle 7, Zeile 1, Maske $0C"_s);
    assert_eq(steps[_pixel(Int(14) * 4 + 1, 2)], 2, "Byte 114, Maske $30"_s);
}

// `$12DE`: der erste Schritt des Abbaus hat die volle Maske und loescht nichts.
void TestIntroDissolve::test_the_picture_clears_one_step_later_than_it_builds_up() {
    PackedInt32Array steps = OriginalIntroDissolve::step_numbers(true);
    assert_eq(steps[_pixel(Int(7) * 4 + 3, 1)], 1, "Byte 57, Maske $FC"_s);
    assert_gt(steps[_pixel(3, 0)], 1, "Byte 0 kommt erst in einer spaeteren Runde"_s);
}

void TestIntroDissolve::test_every_pixel_is_reached() {
    for (bool leaving : array_of<bool>({false, true})) {
        assert_eq(OriginalIntroDissolve::step_numbers(leaving).count(-1), 0, "Pixel ohne Schritt"_s);
    }
}

void TestIntroDissolve::test_scroll_text_and_star_wait_for_the_finished_picture() {
    Ref<OriginalIntroController> intro = _load_intro();
    Ref<Control> scroller = cast<Control>(intro->get_node("Scroller"_s));
    Ref<Control> star = cast<Control>(intro->get_node("SparkleStar"_s));
    assert_true(_dissolve_of(intro)->is_running(), "das Bild baut sich auf"_s);
    assert_false(scroller->visible, "noch keine Laufschrift"_s);
    assert_false(star->visible, "noch kein Stern"_s);
    assert_true(intro->audio_controller->is_music_playing(), "die Musik laeuft schon (SYS52224 vor SYS4615)"_s);
    _dissolve_of(intro)->complete();
    assert_true(scroller->visible, "SYS4892 beginnt"_s);
    assert_true(star->visible, "mit dem Stern"_s);
    intro->queue_free();
}

void TestIntroDissolve::test_a_key_dissolves_the_picture_in_silence() {
    Ref<OriginalIntroController> intro = _load_intro();
    _dissolve_of(intro)->complete();
    intro->_leave_phase();
    assert_eq(intro->get_current_phase()->phase_id, OriginalIntroCatalog::PHASE_G64_TITLE_PICTURE, "das Bild loest sich erst auf"_s);
    assert_false(cast<Control>(intro->get_node("Scroller"_s))->visible, "POKE53269,0"_s);
    assert_false(intro->audio_controller->is_music_playing(), "SYS52232 schaltet das Stueck ab"_s);
    _dissolve_of(intro)->complete();
    assert_eq(intro->get_current_phase()->phase_id, OriginalIntroCatalog::PHASE_TITLE_PICTURE);
    assert_true(_dissolve_of(intro)->is_running(), "das Drachenbild baut sich genauso auf"_s);
    intro->queue_free();
}

static const ClassBinder<TestIntroDissolve> binder_TestIntroDissolve(
    "TestIntroDissolve", "res://tests/test_intro_dissolve.gd", [](ClassInfo& c) {
        c.test(
            "test_the_picture_builds_up_in_the_order_of_the_original_routine",
            &TestIntroDissolve::test_the_picture_builds_up_in_the_order_of_the_original_routine);
        c.test(
            "test_the_picture_clears_one_step_later_than_it_builds_up",
            &TestIntroDissolve::test_the_picture_clears_one_step_later_than_it_builds_up);
        c.test("test_every_pixel_is_reached", &TestIntroDissolve::test_every_pixel_is_reached);
        c.test(
            "test_scroll_text_and_star_wait_for_the_finished_picture",
            &TestIntroDissolve::test_scroll_text_and_star_wait_for_the_finished_picture);
        c.test("test_a_key_dissolves_the_picture_in_silence", &TestIntroDissolve::test_a_key_dissolves_the_picture_in_silence);
    });

}  // namespace ddd
