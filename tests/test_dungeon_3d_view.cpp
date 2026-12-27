// Uebersetzt aus tests/test_dungeon_3d_view.gd
#include "tests/suite.h"

#include "game/dungeon3d/dungeon_3d_view.h"
#include "game/dungeon3d/dungeon_camera_motion_controller.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/dungeon_stamp_renderer.h"

namespace ddd {

// Stufe 16: Tests fuer Dungeon3DView (reine Darstellung, siehe
// docs/dungeon3d_architecture.md Abschnitt 3).
class TestDungeon3dView : public McpTestSuite {
    DDD_CLASS(TestDungeon3dView, McpTestSuite)
public:
    Ref<Dungeon3DView> _created_view;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<Dungeon3DView> _make_view();
    void teardown() override;
    Ref<DungeonLevelData> _one_cell_level(Int tile_code = DungeonCellData::FREE);
    void test_render_level_builds_geometry_under_geometry_root();
    void test_render_level_is_a_noop_for_the_same_level_index();
    void test_render_level_rebuilds_when_level_index_changes();
    void test_render_level_ignores_null_level();
    void test_set_geometry_visible_toggles_geometry_root_visibility();
    void test_is_camera_busy_reflects_camera_controller_state();
    void test_update_camera_snaps_when_not_animating();
    Ref<Dungeon3DView> _make_view_with_stamp();
    Ref<DungeonLevelData> _level_with_locked_cell_ahead();
    Ref<DungeonRuntimeState> _state_looking_at_the_locked_cell();
    void test_the_arch_is_drawn_from_the_reveal_state_not_the_pass_flag();
    void test_the_view_passes_the_keyhole_state_through();
};

String TestDungeon3dView::suite_name() {
    return "dungeon_3d_view"_s;
}

Ref<SceneTree> TestDungeon3dView::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<Dungeon3DView> TestDungeon3dView::_make_view() {
    Ref<Dungeon3DView> view = make<Dungeon3DView>();
    Ref<Node3D> geometry_root = make<Node3D>();
    geometry_root->name = "GeometryRoot"_s;
    view->add_child(geometry_root);
    Ref<DungeonCameraMotionController> camera_controller = make<DungeonCameraMotionController>();
    camera_controller->name = "DungeonCameraMotionController"_s;
    camera_controller->instant = true;
    Ref<Camera3D> camera = make<Camera3D>();
    camera->name = "Camera3D"_s;
    camera_controller->add_child(camera);
    view->add_child(camera_controller);
    _scene_tree()->root->add_child(view);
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
    _created_view = view;
    return view;
}

void TestDungeon3dView::teardown() {
    if (_created_view != nullptr) {
        _created_view->queue_free();
        _created_view = nullptr;
    }
}

Ref<DungeonLevelData> TestDungeon3dView::_one_cell_level(Int tile_code) {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 1, 1, 1);
    level->cells = array_of<Ref<DungeonCellData>>({make<DungeonCellData>(tile_code, 0, 0)});
    return level;
}

void TestDungeon3dView::test_render_level_builds_geometry_under_geometry_root() {
    Ref<Dungeon3DView> view = _make_view();
    view->render_level(_one_cell_level());
    assert_true(view->get_node("GeometryRoot"_s)->get_child_count() > 0);
}

void TestDungeon3dView::test_render_level_is_a_noop_for_the_same_level_index() {
    Ref<Dungeon3DView> view = _make_view();
    Ref<DungeonLevelData> level = _one_cell_level();
    view->render_level(level);
    Ref<Node> geometry_root = view->get_node("GeometryRoot"_s);
    Ref<Node> first_child = geometry_root->get_child(0);
    view->render_level(level);  // gleicher level_index -> billige No-Op
    assert_eq(geometry_root->get_child(0), first_child, "Geometrie darf bei unveraendertem Ebenenindex nicht neu aufgebaut werden"_s);
}

void TestDungeon3dView::test_render_level_rebuilds_when_level_index_changes() {
    Ref<Dungeon3DView> view = _make_view();
    view->render_level(_one_cell_level());
    Ref<Node> first_child = view->get_node("GeometryRoot"_s)->get_child(0);
    Ref<DungeonLevelData> other_level = make<DungeonLevelData>(1, 2, 1, 1);
    other_level->cells = array_of<Ref<DungeonCellData>>({make<DungeonCellData>(DungeonCellData::FREE, 0, 0)});
    view->render_level(other_level);
    assert_ne(view->get_node("GeometryRoot"_s)->get_child(0), first_child);
}

void TestDungeon3dView::test_render_level_ignores_null_level() {
    Ref<Dungeon3DView> view = _make_view();
    view->render_level(nullptr);
    assert_eq(view->get_node("GeometryRoot"_s)->get_child_count(), 0);
}

void TestDungeon3dView::test_set_geometry_visible_toggles_geometry_root_visibility() {
    Ref<Dungeon3DView> view = _make_view();
    view->set_geometry_visible(false);
    assert_false(prop(view->get_node("GeometryRoot"_s), "visible"_s).to<bool>());
    view->set_geometry_visible(true);
    assert_true(prop(view->get_node("GeometryRoot"_s), "visible"_s).to<bool>());
}

void TestDungeon3dView::test_is_camera_busy_reflects_camera_controller_state() {
    Ref<Dungeon3DView> view = _make_view();
    assert_false(view->is_camera_busy());
    view->camera_controller->is_busy = true;
    assert_true(view->is_camera_busy());
}

void TestDungeon3dView::test_update_camera_snaps_when_not_animating() {
    Ref<Dungeon3DView> view = _make_view();
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 4;
    state->col = 5;
    state->facing = DungeonRuntimeState::Facing::EAST;
    view->update_camera(state, false, false);
    Vector3 expected = DungeonCameraMotionController::grid_to_world(4, 5);
    assert_true(view->camera_controller->camera->position.is_equal_approx(expected));
}

// **Nr. 300 -- die Verdrahtung der View war die ungedeckte Haelfte.**
//
// `update_stamp_view()` gab bis zum 2026-09-12 `state.door_pass_flag` als
// "Torbogen zeichnen" weiter. Kein Test hat diese Zeile je gelesen: die
// Zellvergleiche in `test_dungeon_viewport_matches_original.gd` rufen den
// Renderer direkt und geben ihm das Flag selbst mit. So bleibt ein Fehler
// im letzten Meter unsichtbar -- deshalb steht dieser Test an der View.
//
// **Die erste Fassung dieses Tests war wertlos** und hat es selbst
// gezeigt: sie hing `StampView` erst NACH der READY-Zustellung ein, also
// blieb `_stamp_view` null, `update_stamp_view()` kehrte sofort zurueck,
// und gelesen wurde das statische `_last_char_grid` der Vormessung. Ein
// Rasterleser muss deshalb immer zusammen mit der Frage gebaut werden,
// ob ueberhaupt gezeichnet wurde -- `assert_true(view._stamp_view != null)`.
Ref<Dungeon3DView> TestDungeon3dView::_make_view_with_stamp() {
    Ref<Dungeon3DView> view = make<Dungeon3DView>();
    Ref<Node3D> geometry_root = make<Node3D>();
    geometry_root->name = "GeometryRoot"_s;
    view->add_child(geometry_root);
    Ref<DungeonCameraMotionController> camera_controller = make<DungeonCameraMotionController>();
    camera_controller->name = "DungeonCameraMotionController"_s;
    camera_controller->instant = true;
    Ref<Camera3D> camera = make<Camera3D>();
    camera->name = "Camera3D"_s;
    camera_controller->add_child(camera);
    view->add_child(camera_controller);
    // Vor der READY-Zustellung -- `_ready()` sucht den Knoten genau einmal.
    Ref<TextureRect> stamp = make<TextureRect>();
    stamp->name = "StampView"_s;
    view->add_child(stamp);
    _scene_tree()->root->add_child(view);
    if (!view->is_node_ready()) {
        view->propagate_notification(Node::NOTIFICATION_READY);
    }
    _created_view = view;
    assert_true(view->_stamp_view != nullptr, "StampView wurde nicht gefunden"_s);
    return view;
}

// 2 x 1: der Spieler auf (0,0) blickt nach OSTEN auf eine LOCKED-Zelle.
Ref<DungeonLevelData> TestDungeon3dView::_level_with_locked_cell_ahead() {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 2, 2, 1);
    level->cells = array_of<Ref<DungeonCellData>>(
        {make<DungeonCellData>(DungeonCellData::FREE, 0, 0), make<DungeonCellData>(DungeonCellData::LOCKED, 0, 1)});
    return level;
}

Ref<DungeonRuntimeState> TestDungeon3dView::_state_looking_at_the_locked_cell() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::EAST;
    return state;
}

// Der Bogen haengt am Fund (`door_arch_state`), nicht am Passierschein:
// `twnm` Z. 6220 nimmt den Schein zurueck und laesst den Bogen stehen.
void TestDungeon3dView::test_the_arch_is_drawn_from_the_reveal_state_not_the_pass_flag() {
    Ref<Dungeon3DView> view = _make_view_with_stamp();
    view->set_geometry_visible(true);
    Ref<DungeonLevelData> level = _level_with_locked_cell_ahead();
    Ref<DungeonRuntimeState> state = _state_looking_at_the_locked_cell();
    state->door_pass_flag = false;
    state->door_arch_state = DungeonStampRenderer::ARCH_CLOSED;
    view->update_stamp_view(level, state);
    assert_eq(
        to_int(DungeonStampRenderer::get_last_char_grid()[7][5]), 0x59,
        "mit ARCH_CLOSED muss der breite Bogen stehen, auch ohne Passierschein"_s);
    state->door_pass_flag = true;
    state->door_arch_state = DungeonStampRenderer::ARCH_NONE;
    view->update_stamp_view(level, state);
    assert_ne(to_int(DungeonStampRenderer::get_last_char_grid()[7][5]), 0x59, "ein Passierschein ohne Fund zeichnet keinen Bogen"_s);
    teardown();
}

// Und das Schluesselloch muss die View mitgeben -- sonst bleibt Z. 6220
// auf halbem Weg stehen.
void TestDungeon3dView::test_the_view_passes_the_keyhole_state_through() {
    Ref<Dungeon3DView> view = _make_view_with_stamp();
    view->set_geometry_visible(true);
    Ref<DungeonLevelData> level = _level_with_locked_cell_ahead();
    Ref<DungeonRuntimeState> state = _state_looking_at_the_locked_cell();
    state->door_arch_state = DungeonStampRenderer::ARCH_CLOSED;
    state->door_arch_state = DungeonStampRenderer::ARCH_CLOSED;
    view->update_stamp_view(level, state);
    assert_ne(to_int(DungeonStampRenderer::get_last_char_grid()[13][13]), 0xA3, "ohne die Ruestungsreaktion kein Schluesselloch"_s);
    state->door_arch_state = DungeonStampRenderer::ARCH_KEYHOLE;
    view->update_stamp_view(level, state);
    assert_eq(to_int(DungeonStampRenderer::get_last_char_grid()[13][13]), 0xA3, "twnm Z. 6220 POKE1598,163 -- das vierte Zeichen"_s);
    teardown();
}

static const ClassBinder<TestDungeon3dView> binder_TestDungeon3dView(
    "TestDungeon3dView", "res://tests/test_dungeon_3d_view.gd", [](ClassInfo& c) {
        c.test(
            "test_render_level_builds_geometry_under_geometry_root",
            &TestDungeon3dView::test_render_level_builds_geometry_under_geometry_root);
        c.test(
            "test_render_level_is_a_noop_for_the_same_level_index",
            &TestDungeon3dView::test_render_level_is_a_noop_for_the_same_level_index);
        c.test(
            "test_render_level_rebuilds_when_level_index_changes", &TestDungeon3dView::test_render_level_rebuilds_when_level_index_changes);
        c.test("test_render_level_ignores_null_level", &TestDungeon3dView::test_render_level_ignores_null_level);
        c.test(
            "test_set_geometry_visible_toggles_geometry_root_visibility",
            &TestDungeon3dView::test_set_geometry_visible_toggles_geometry_root_visibility);
        c.test(
            "test_is_camera_busy_reflects_camera_controller_state",
            &TestDungeon3dView::test_is_camera_busy_reflects_camera_controller_state);
        c.test("test_update_camera_snaps_when_not_animating", &TestDungeon3dView::test_update_camera_snaps_when_not_animating);
        c.test(
            "test_the_arch_is_drawn_from_the_reveal_state_not_the_pass_flag",
            &TestDungeon3dView::test_the_arch_is_drawn_from_the_reveal_state_not_the_pass_flag);
        c.test("test_the_view_passes_the_keyhole_state_through", &TestDungeon3dView::test_the_view_passes_the_keyhole_state_through);
    });

}  // namespace ddd
