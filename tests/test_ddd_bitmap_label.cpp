// Uebersetzt aus tests/test_ddd_bitmap_label.gd
#include "tests/suite.h"

#include "game/ui/ddd_bitmap_label.h"

namespace ddd {

// Prueft die Bitmap-Textkomponente DddBitmapLabel (siehe
// docs/ingame_font_implementation.md).
class TestDddBitmapLabel : public McpTestSuite {
    DDD_CLASS(TestDddBitmapLabel, McpTestSuite)
public:
    String suite_name() override;
    Ref<DddBitmapLabel> _load_label();
    void test_uses_nearest_texture_filter();
    void test_single_line_rendered_size_matches_glyph_grid();
    void test_multi_line_rendered_size_uses_longest_line();
    void test_max_columns_wraps_deterministically();
    void test_setting_text_is_idempotent_for_rendered_size();
    void test_font_color_and_inverted_are_settable();
    void test_shared_font_instance_can_be_injected();
    void test_animated_cursor_is_off_by_default();
    void test_cursor_frame_texture_exists_and_holds_eight_phases();
    void test_cursor_frame_duration_matches_the_original();
    void test_cursor_frame_can_be_pinned_and_released();
    void test_two_labels_show_the_same_cursor_phase();
    void test_cursor_asset_is_the_one_the_start_menu_uses();
};

String TestDddBitmapLabel::suite_name() {
    return "ddd_bitmap_label"_s;
}

Ref<DddBitmapLabel> TestDddBitmapLabel::_load_label() {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/ui/ddd_bitmap_label.tscn"_s));
    assert_true(packed_scene != nullptr, "ddd_bitmap_label.tscn konnte nicht geladen werden"_s);
    Ref<DddBitmapLabel> scene = cast<DddBitmapLabel>(packed_scene->instantiate());
    assert_true(scene != nullptr, "ddd_bitmap_label.tscn hat kein DddBitmapLabel-Skript"_s);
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

void TestDddBitmapLabel::test_uses_nearest_texture_filter() {
    Ref<DddBitmapLabel> label = _load_label();
    assert_eq(label->texture_filter, CanvasItem::TEXTURE_FILTER_NEAREST);
    label->queue_free();
}

void TestDddBitmapLabel::test_single_line_rendered_size_matches_glyph_grid() {
    Ref<DddBitmapLabel> label = _load_label();
    label->set_text("VITAL."_s);
    Vector2i glyph_size = label->get_glyph_size();
    assert_eq(label->get_rendered_size(), Vector2i(6 * glyph_size.x, glyph_size.y));
    label->queue_free();
}

void TestDddBitmapLabel::test_multi_line_rendered_size_uses_longest_line() {
    Ref<DddBitmapLabel> label = _load_label();
    label->set_text("AB\nABCDE"_s);
    Vector2i glyph_size = label->get_glyph_size();
    assert_eq(label->get_rendered_size(), Vector2i(5 * glyph_size.x, 2 * glyph_size.y));
    label->queue_free();
}

void TestDddBitmapLabel::test_max_columns_wraps_deterministically() {
    Ref<DddBitmapLabel> label = _load_label();
    label->set_max_columns(3);
    label->set_text("ABCDEFG"_s);
    Vector2i glyph_size = label->get_glyph_size();
    // "ABC" + "DEF" + "G" = 3 Zeilen, laengste Zeile 3 Zeichen.
    assert_eq(label->get_rendered_size(), Vector2i(3 * glyph_size.x, 3 * glyph_size.y));
    label->queue_free();
}

void TestDddBitmapLabel::test_setting_text_is_idempotent_for_rendered_size() {
    Ref<DddBitmapLabel> label = _load_label();
    label->set_text("STR.: 10"_s);
    Vector2i first_size = label->get_rendered_size();
    label->set_text("STR.: 10"_s);
    Vector2i second_size = label->get_rendered_size();
    assert_eq(first_size, second_size);
    label->queue_free();
}

void TestDddBitmapLabel::test_font_color_and_inverted_are_settable() {
    Ref<DddBitmapLabel> label = _load_label();
    label->set_font_color(Color(0.6, 0.82, 0.52, 1.0));
    label->set_inverted(true);
    assert_eq(label->font_color, Color(0.6, 0.82, 0.52, 1.0));
    assert_true(label->inverted);
    label->queue_free();
}

void TestDddBitmapLabel::test_shared_font_instance_can_be_injected() {
    Ref<DddBitmapLabel> label_a = _load_label();
    Ref<DddBitmapLabel> label_b = _load_label();
    label_a->set_text("X"_s);
    Ref<DddBitmapFont> shared_font = label_a->get_font();
    label_b->set_font(shared_font);
    assert_eq(label_b->get_font(), shared_font);
    label_a->queue_free();
    label_b->queue_free();
}

// --- Animierter Eingabecursor -------------------------------------------
// Siehe docs/animated_input_cursor_reverse_engineering.md: ein Zeichen an
// fester Zeichensatzadresse, dessen acht Bitmapzeilen rotiert werden --
// kein Blinken.

void TestDddBitmapLabel::test_animated_cursor_is_off_by_default() {
    Ref<DddBitmapLabel> label = _load_label();
    assert_eq(label->animated_cursor_codepoint, 0);
    label->queue_free();
}

void TestDddBitmapLabel::test_cursor_frame_texture_exists_and_holds_eight_phases() {
    Ref<DddBitmapLabel> label = _load_label();
    assert_true(ResourceLoader::exists(DddBitmapLabel::CURSOR_FRAME_TEXTURE_PATH));
    Ref<Texture2D> texture = cast<Texture2D>(load(DddBitmapLabel::CURSOR_FRAME_TEXTURE_PATH));
    assert_true(texture != nullptr);
    assert_eq(texture->get_width(), 8);
    assert_eq(texture->get_height(), 8 * DddBitmapLabel::CURSOR_FRAME_COUNT);
    label->queue_free();
}

// Dieselbe Phasendauer wie im Startmenue und bei der Wasseranimation:
// 12 KERNAL-IRQs. Die IRQ-Kette laeuft auch auf PAL bei 60 Hz, nicht im
// Bildtakt -- siehe docs/original_irq_rate_measurement.md.
void TestDddBitmapLabel::test_cursor_frame_duration_matches_the_original() {
    Ref<DddBitmapLabel> label = _load_label();
    assert_true(is_equal_approx(DddBitmapLabel::CURSOR_FRAME_DURATION_SECONDS, 12.0 / 60.0));
    label->queue_free();
}

void TestDddBitmapLabel::test_cursor_frame_can_be_pinned_and_released() {
    Ref<DddBitmapLabel> label = _load_label();
    label->set_cursor_frame_override(3);
    assert_eq(label->get_cursor_frame(), 3);
    label->set_cursor_frame_override(DddBitmapLabel::CURSOR_FRAME_COUNT + 2);
    assert_eq(label->get_cursor_frame(), 2, "Phasen laufen zyklisch"_s);
    label->set_cursor_frame_override(-1);
    assert_true(label->get_cursor_frame() >= 0);
    assert_true(label->get_cursor_frame() < DddBitmapLabel::CURSOR_FRAME_COUNT);
    label->queue_free();
}

// Zwei Labels teilen sich keine Zustandsvariable, laufen aber trotzdem im
// Gleichtakt -- im Original treibt ein IRQ ein einziges Zeichen.
void TestDddBitmapLabel::test_two_labels_show_the_same_cursor_phase() {
    Ref<DddBitmapLabel> label_a = _load_label();
    Ref<DddBitmapLabel> label_b = _load_label();
    assert_eq(label_a->get_cursor_frame(), label_b->get_cursor_frame());
    label_a->queue_free();
    label_b->queue_free();
}

// Der Cursor ist derselbe wie im Startmenue -- dieselbe Bilddatei, nicht
// zwei aehnliche. Verglichen wird gegen den Pfad, den scenes/boot/start_menu.tscn
// an seinen StartMenuCursor bindet. (Bis 2026-08-19 stand hier
// CharacterNameFieldView.CURSOR_FRAME_TEXTURE_PATH; das Namensfeld zeichnet
// seinen Cursor seither als Stern und haelt die Konstante nicht mehr.)
void TestDddBitmapLabel::test_cursor_asset_is_the_one_the_start_menu_uses() {
    Ref<DddBitmapLabel> label = _load_label();
    assert_eq(DddBitmapLabel::CURSOR_FRAME_TEXTURE_PATH, "res://assets/boot/start_menu/start_menu_cursor.png"_s);
    String scene_text = FileAccess::get_file_as_string("res://scenes/boot/start_menu.tscn"_s);
    assert_true(scene_text.contains(DddBitmapLabel::CURSOR_FRAME_TEXTURE_PATH));
    label->queue_free();
}

static const ClassBinder<TestDddBitmapLabel> binder_TestDddBitmapLabel(
    "TestDddBitmapLabel", "res://tests/test_ddd_bitmap_label.gd", [](ClassInfo& c) {
        c.test("test_uses_nearest_texture_filter", &TestDddBitmapLabel::test_uses_nearest_texture_filter);
        c.test("test_single_line_rendered_size_matches_glyph_grid", &TestDddBitmapLabel::test_single_line_rendered_size_matches_glyph_grid);
        c.test("test_multi_line_rendered_size_uses_longest_line", &TestDddBitmapLabel::test_multi_line_rendered_size_uses_longest_line);
        c.test("test_max_columns_wraps_deterministically", &TestDddBitmapLabel::test_max_columns_wraps_deterministically);
        c.test("test_setting_text_is_idempotent_for_rendered_size", &TestDddBitmapLabel::test_setting_text_is_idempotent_for_rendered_size);
        c.test("test_font_color_and_inverted_are_settable", &TestDddBitmapLabel::test_font_color_and_inverted_are_settable);
        c.test("test_shared_font_instance_can_be_injected", &TestDddBitmapLabel::test_shared_font_instance_can_be_injected);
        c.test("test_animated_cursor_is_off_by_default", &TestDddBitmapLabel::test_animated_cursor_is_off_by_default);
        c.test(
            "test_cursor_frame_texture_exists_and_holds_eight_phases",
            &TestDddBitmapLabel::test_cursor_frame_texture_exists_and_holds_eight_phases);
        c.test("test_cursor_frame_duration_matches_the_original", &TestDddBitmapLabel::test_cursor_frame_duration_matches_the_original);
        c.test("test_cursor_frame_can_be_pinned_and_released", &TestDddBitmapLabel::test_cursor_frame_can_be_pinned_and_released);
        c.test("test_two_labels_show_the_same_cursor_phase", &TestDddBitmapLabel::test_two_labels_show_the_same_cursor_phase);
        c.test("test_cursor_asset_is_the_one_the_start_menu_uses", &TestDddBitmapLabel::test_cursor_asset_is_the_one_the_start_menu_uses);
    });

}  // namespace ddd
