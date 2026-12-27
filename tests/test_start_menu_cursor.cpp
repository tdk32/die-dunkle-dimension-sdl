// Uebersetzt aus tests/test_start_menu_cursor.gd
#include "tests/suite.h"

#include "game/boot/start_menu_cursor.h"

namespace ddd {

class TestStartMenuCursor : public McpTestSuite {
    DDD_CLASS(TestStartMenuCursor, McpTestSuite)
public:
    String suite_name() override;
    Ref<StartMenuCursor> _make_cursor();
    void test_starts_at_frame_zero();
    void test_advance_frame_wraps_after_full_cycle();
    void test_atlas_region_matches_current_frame();
    void test_process_advances_frame_after_duration();
};

String TestStartMenuCursor::suite_name() {
    return "start_menu_cursor"_s;
}

Ref<StartMenuCursor> TestStartMenuCursor::_make_cursor() {
    Ref<StartMenuCursor> cursor = make<StartMenuCursor>();
    cursor->set_frame_texture(cast<Texture2D>(load("res://assets/boot/start_menu/start_menu_cursor.png"_s)));
    cursor->set_frame_count(8);
    cursor->set_frame_size(Vector2i(8, 8));
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(cursor);
    return cursor;
}

void TestStartMenuCursor::test_starts_at_frame_zero() {
    Ref<StartMenuCursor> cursor = _make_cursor();
    assert_eq(cursor->get_frame_index(), 0);
    cursor->queue_free();
}

void TestStartMenuCursor::test_advance_frame_wraps_after_full_cycle() {
    Ref<StartMenuCursor> cursor = _make_cursor();
    for (Int i = 0; i < 8; ++i) {
        assert_eq(cursor->get_frame_index(), i);
        cursor->advance_frame();
    }
    assert_eq(cursor->get_frame_index(), 0);
    cursor->queue_free();
}

void TestStartMenuCursor::test_atlas_region_matches_current_frame() {
    Ref<StartMenuCursor> cursor = _make_cursor();
    cursor->advance_frame();
    cursor->advance_frame();
    Ref<AtlasTexture> atlas = cast<AtlasTexture>(cursor->texture);
    assert_true(atlas != nullptr);
    assert_eq(atlas->region, Rect2(0.0, 16.0, 8.0, 8.0));
    cursor->queue_free();
}

void TestStartMenuCursor::test_process_advances_frame_after_duration() {
    Ref<StartMenuCursor> cursor = _make_cursor();
    cursor->frame_duration_seconds = 0.1;
    cursor->_process(0.25);
    assert_eq(cursor->get_frame_index(), 2);
    cursor->queue_free();
}

static const ClassBinder<TestStartMenuCursor> binder_TestStartMenuCursor(
    "TestStartMenuCursor", "res://tests/test_start_menu_cursor.gd", [](ClassInfo& c) {
        c.test("test_starts_at_frame_zero", &TestStartMenuCursor::test_starts_at_frame_zero);
        c.test("test_advance_frame_wraps_after_full_cycle", &TestStartMenuCursor::test_advance_frame_wraps_after_full_cycle);
        c.test("test_atlas_region_matches_current_frame", &TestStartMenuCursor::test_atlas_region_matches_current_frame);
        c.test("test_process_advances_frame_after_duration", &TestStartMenuCursor::test_process_advances_frame_after_duration);
    });

}  // namespace ddd
