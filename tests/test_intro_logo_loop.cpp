// Uebersetzt aus tests/test_intro_logo_loop.gd
#include "tests/suite.h"

#include "game/boot/original_intro_controller.h"
#include "game/boot/original_intro_ring_logo.h"
#include "game/boot/original_intro_twinkle_star.h"

namespace ddd {

// Der Aufbau des GDG-Schirms (Abweichung Nr. 555): Kugeln aus der Mitte,
// Reihenfolge der Farben, freie Zellen des wandernden Sterns.
class TestIntroLogoLoop : public McpTestSuite {
    DDD_CLASS(TestIntroLogoLoop, McpTestSuite)
public:
    String suite_name() override;
    Ref<OriginalIntroController> _load_intro();
    TypedArray<Int> _row_colors(Ref<OriginalIntroRingLogo> rings);
    void test_the_rings_grow_from_their_middle_row();
    void test_the_ring_colours_repeat_after_32_steps();
    void test_the_triangle_stands_at_once_and_the_loop_moves_everything_together();
    void test_the_wandering_star_takes_empty_cells_only();
};

String TestIntroLogoLoop::suite_name() {
    return "intro_logo_loop"_s;
}

Ref<OriginalIntroController> TestIntroLogoLoop::_load_intro() {
    Ref<OriginalIntroController> intro =
        cast<OriginalIntroController>(cast<PackedScene>(load("res://scenes/boot/original_intro.tscn"_s))->instantiate());
    intro->change_scene_on_finish = false;
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(intro);
    if (!intro->is_node_ready()) {
        intro->propagate_notification(Node::NOTIFICATION_READY);
    }
    return intro;
}

TypedArray<Int> TestIntroLogoLoop::_row_colors(Ref<OriginalIntroRingLogo> rings) {
    TypedArray<Int> colors;
    for (Int row = 0; row < OriginalIntroRingLogo::ROWS; ++row) {
        colors.append(rings->color_index_at(row));
    }
    return colors;
}

void TestIntroLogoLoop::test_the_rings_grow_from_their_middle_row() {
    Ref<OriginalIntroRingLogo> rings = make<OriginalIntroRingLogo>();
    assert_eq(_row_colors(rings), array_of<Int>({-1, -1, -1, -1, -1, -1, -1, -1, -1}), "schwarz auf schwarz"_s);
    rings->advance();
    assert_eq(_row_colors(rings), array_of<Int>({-1, -1, -1, -1, 11, -1, -1, -1, -1}), "erst die mittlere Zeile"_s);
    for (Int _step = 0; _step < 3; ++_step) {
        rings->advance();
    }
    assert_eq(_row_colors(rings), array_of<Int>({-1, 11, 11, 11, 12, 11, 11, 11, -1}), "die Tabelle laeuft rueckwaerts"_s);
    rings->free();
}

void TestIntroLogoLoop::test_the_ring_colours_repeat_after_32_steps() {
    Ref<OriginalIntroRingLogo> rings = make<OriginalIntroRingLogo>();
    for (Int _step = 0; _step < 10; ++_step) {
        rings->advance();
    }
    TypedArray<Int> before = _row_colors(rings);
    for (Int _step = 0; _step < 31; ++_step) {
        rings->advance();
    }
    assert_ne(_row_colors(rings), before, "31 Schritte sind einer zu wenig"_s);
    rings->advance();
    assert_eq(_row_colors(rings), before);
    rings->free();
}

void TestIntroLogoLoop::test_the_triangle_stands_at_once_and_the_loop_moves_everything_together() {
    Ref<OriginalIntroController> intro = _load_intro();
    Ref<TextureRect> triangle = cast<TextureRect>(intro->get_node("OverlayGraphic"_s));
    Ref<OriginalIntroRingLogo> rings = cast<OriginalIntroRingLogo>(intro->get_node("RingLogo"_s));
    assert_true(triangle->visible, "`$39E0` zeigt das Dreieck sofort"_s);
    assert_false(rings->visible, "die Kugeln warten auf die Hauptschleife"_s);
    assert_true(cast<Timer>(intro->get_node("OverlayCycleTimer"_s))->is_stopped(), "auch der Farbwechsel"_s);
    Ref<Texture2D> first = triangle->texture;
    intro->_on_stage2_timer_timeout();
    assert_eq(rings->color_index_at(OriginalIntroRingLogo::MIDDLE_ROW), 11, "der erste Durchlauf faerbt schon"_s);
    assert_eq(intro->get_box_reveal_step(), 1, "und oeffnet den Kasten um eine Zelle je Seite"_s);
    assert_ne(triangle->texture, first, "und dreht das Dreieck weiter"_s);
    intro->queue_free();
}

void TestIntroLogoLoop::test_the_wandering_star_takes_empty_cells_only() {
    Ref<OriginalIntroTwinkleStar> star = make<OriginalIntroTwinkleStar>();
    star->_free_rows = OriginalIntroTwinkleStar::load_free_rows();
    assert_true(star->try_cell(0), "links oben ist frei"_s);
    assert_false(star->try_cell(Int(4) * 40 + 10), "mitten in der ersten Kugel nicht"_s);
    assert_false(star->try_cell(Int(14) * 40 + 16), "in PRAESENTIERT nicht"_s);
    assert_false(star->try_cell(Int(24) * 40 + 5), "in der Laufschrift nicht"_s);
    assert_false(star->try_cell(1010), "und hinter dem Schirm bleibt es dunkel"_s);
    star->free();
}

static const ClassBinder<TestIntroLogoLoop> binder_TestIntroLogoLoop(
    "TestIntroLogoLoop", "res://tests/test_intro_logo_loop.gd", [](ClassInfo& c) {
        c.test("test_the_rings_grow_from_their_middle_row", &TestIntroLogoLoop::test_the_rings_grow_from_their_middle_row);
        c.test("test_the_ring_colours_repeat_after_32_steps", &TestIntroLogoLoop::test_the_ring_colours_repeat_after_32_steps);
        c.test(
            "test_the_triangle_stands_at_once_and_the_loop_moves_everything_together",
            &TestIntroLogoLoop::test_the_triangle_stands_at_once_and_the_loop_moves_everything_together);
        c.test("test_the_wandering_star_takes_empty_cells_only", &TestIntroLogoLoop::test_the_wandering_star_takes_empty_cells_only);
    });

}  // namespace ddd
