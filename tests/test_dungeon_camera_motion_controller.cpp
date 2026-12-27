// Uebersetzt aus tests/test_dungeon_camera_motion_controller.gd
#include "tests/suite.h"

#include "game/dungeon3d/dungeon_camera_motion_controller.h"
#include "game/dungeon3d/dungeon_runtime_state.h"

namespace ddd {

// Stufe 16: Tests fuer DungeonCameraMotionController (siehe
// docs/dungeon3d_camera_and_movement.md). Nutzt `instant = true`, damit
// keine echte Tween-Wartezeit noetig ist.
class TestDungeonCameraMotionController : public McpTestSuite {
    DDD_CLASS(TestDungeonCameraMotionController, McpTestSuite)
public:
    Ref<DungeonCameraMotionController> _created_controller;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<DungeonCameraMotionController> _make_controller();
    void teardown() override;
    void test_snap_to_sets_exact_grid_position();
    void test_snap_to_facing_east_looks_along_positive_x();
    void test_animate_to_with_instant_lands_on_exact_grid_position_no_drift();
    void test_all_four_facings_yield_axis_aligned_90_degree_rotations();
    void test_grid_to_world_uses_fixed_eye_height();
    void test_regular_animation_completion_emits_animation_finished_signal();
    void test_snap_to_emits_signal_only_when_it_actually_interrupts_a_busy_animation();
    void test_watchdog_forces_completion_and_emits_signal_when_tween_never_finishes();
    void test_watchdog_is_noop_if_animation_already_completed_normally();
    void test_stale_watchdog_from_superseded_animation_is_ignored();
};

String TestDungeonCameraMotionController::suite_name() {
    return "dungeon_camera_motion_controller"_s;
}

Ref<SceneTree> TestDungeonCameraMotionController::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<DungeonCameraMotionController> TestDungeonCameraMotionController::_make_controller() {
    Ref<DungeonCameraMotionController> controller = make<DungeonCameraMotionController>();
    Ref<Camera3D> camera = make<Camera3D>();
    camera->name = "Camera3D"_s;
    controller->add_child(camera);
    controller->instant = true;
    _scene_tree()->root->add_child(controller);
    // NOTIFICATION_READY von Hand: `add_child()` stellt sie nicht selbst zu.
    // Godot tut das im naechsten Frame, und der headless-Ersatzlaeufer
    // arbeitet alle Suiten in `_initialize()` ab, ohne einen einzigen
    // Frame -- jedes `@onready`-Feld der Szene bliebe null (2026-09-07
    // gemessen). Im EDITOR stellt `add_child()` READY dagegen SOFORT zu --
    // dort liefe `_ready()` sonst ein zweites Mal (am 2026-09-07 gemessen:
    // `is_node_ready()` ist direkt hinter `add_child()` schon wahr). Daher
    // die Abfrage davor.
    if (!controller->is_node_ready()) {
        controller->propagate_notification(Node::NOTIFICATION_READY);
    }
    _created_controller = controller;
    return controller;
}

void TestDungeonCameraMotionController::teardown() {
    if (_created_controller != nullptr) {
        _created_controller->queue_free();
        _created_controller = nullptr;
    }
}

void TestDungeonCameraMotionController::test_snap_to_sets_exact_grid_position() {
    Ref<DungeonCameraMotionController> controller = _make_controller();
    controller->snap_to(2, 3, DungeonRuntimeState::Facing::NORTH);
    Vector3 expected = DungeonCameraMotionController::grid_to_world(2, 3);
    assert_true(controller->camera->position.is_equal_approx(expected));
    assert_false(controller->is_busy);
}

void TestDungeonCameraMotionController::test_snap_to_facing_east_looks_along_positive_x() {
    Ref<DungeonCameraMotionController> controller = _make_controller();
    controller->snap_to(0, 0, DungeonRuntimeState::Facing::EAST);
    Vector3 forward = -controller->camera->get_global_transform().basis.z;
    assert_true(forward.is_equal_approx(Vector3(1.0, 0.0, 0.0)));
}

void TestDungeonCameraMotionController::test_animate_to_with_instant_lands_on_exact_grid_position_no_drift() {
    Ref<DungeonCameraMotionController> controller = _make_controller();
    controller->snap_to(0, 0, DungeonRuntimeState::Facing::NORTH);
    controller->animate_to(5, 5, DungeonRuntimeState::Facing::SOUTH, false);
    Vector3 expected = DungeonCameraMotionController::grid_to_world(5, 5);
    assert_true(controller->camera->position.is_equal_approx(expected));
    assert_false(controller->is_busy);  // instant-Modus setzt sofort, keine Animation "busy"
}

void TestDungeonCameraMotionController::test_all_four_facings_yield_axis_aligned_90_degree_rotations() {
    Ref<DungeonCameraMotionController> controller = _make_controller();
    for (Int facing : array_of<Int>(
             {DungeonRuntimeState::Facing::NORTH, DungeonRuntimeState::Facing::EAST, DungeonRuntimeState::Facing::SOUTH,
              DungeonRuntimeState::Facing::WEST})) {
        controller->snap_to(0, 0, facing);
        Vector3 forward = -controller->camera->get_global_transform().basis.z;
        Vector3 expected = DungeonRuntimeState::forward_vector(facing);
        assert_true(forward.is_equal_approx(expected), "facing=%d"_s % facing);
    }
}

void TestDungeonCameraMotionController::test_grid_to_world_uses_fixed_eye_height() {
    Vector3 world = DungeonCameraMotionController::grid_to_world(0, 0);
    assert_eq(world.y, DungeonCameraMotionController::EYE_HEIGHT);
}

// Regressionstest fuer die Eingabepufferung (siehe
// docs/dungeon3d_camera_and_movement.md Abschnitt "Eingabepufferung"):
// dungeon_3d_controller.gd verlaesst sich auf `animation_finished`, um eine
// waehrend der Sperre zwischengespeicherte Eingabe nachzuholen. Ohne dieses
// Signal blieben schnell aufeinanderfolgende Tastendruecke (z. B. 3x rechts
// drehen) manchmal wirkungslos verloren.
void TestDungeonCameraMotionController::test_regular_animation_completion_emits_animation_finished_signal() {
    Ref<DungeonCameraMotionController> controller = _make_controller();
    Array emitted = array({false});
    controller->animation_finished.connect(lambda(this, [=, this]() mutable -> void { emitted.set(0, true); }));
    controller->is_busy = true;  // Zustand einer laufenden (nicht-instant) Animation nachstellen.
    controller->_on_animation_finished();
    assert_true(emitted[0].to<bool>());
    assert_false(controller->is_busy);
}

void TestDungeonCameraMotionController::test_snap_to_emits_signal_only_when_it_actually_interrupts_a_busy_animation() {
    Ref<DungeonCameraMotionController> controller = _make_controller();
    Array emit_count = array({0});
    controller->animation_finished.connect(lambda(this, [=, this]() mutable -> void { emit_count.set(0, emit_count[0] + 1); }));
    controller->snap_to(0, 0, DungeonRuntimeState::Facing::NORTH);
    assert_eq(emit_count[0], 0, "snap_to im bereits ruhigen Zustand darf nicht emittieren"_s);
    controller->is_busy = true;
    controller->snap_to(1, 1, DungeonRuntimeState::Facing::EAST);
    assert_eq(emit_count[0], 1, "snap_to waehrend einer Sperre muss genau einmal emittieren"_s);
}

// Der Watchdog (siehe dungeon_camera_motion_controller.gd) ist das
// Sicherheitsnetz fuer den Fall, dass die Engine-Hauptschleife voruebergehend
// einfriert (siehe .claude/skills/ddd-reverse-engineering/SKILL.md
// Abschnitt 8) und das reguläre Tween-`finished`-Signal deshalb nie feuert --
// auch er muss `animation_finished` senden, sonst bliebe die Eingabesperre
// trotz Watchdog dauerhaft aktiv.
void TestDungeonCameraMotionController::test_watchdog_forces_completion_and_emits_signal_when_tween_never_finishes() {
    Ref<DungeonCameraMotionController> controller = _make_controller();
    Array emitted = array({false});
    controller->animation_finished.connect(lambda(this, [=, this]() mutable -> void { emitted.set(0, true); }));
    controller->is_busy = true;
    Vector3 target_position = DungeonCameraMotionController::grid_to_world(3, 4);
    Quaternion target_quaternion =
        Basis::looking_at(DungeonRuntimeState::forward_vector(DungeonRuntimeState::Facing::SOUTH), Vector3::UP).get_rotation_quaternion();
    controller->_on_watchdog_timeout(controller->_animation_generation, target_position, target_quaternion);
    assert_true(emitted[0].to<bool>());
    assert_false(controller->is_busy);
    assert_true(controller->camera->position.is_equal_approx(target_position));
}

void TestDungeonCameraMotionController::test_watchdog_is_noop_if_animation_already_completed_normally() {
    Ref<DungeonCameraMotionController> controller = _make_controller();
    Array emit_count = array({0});
    controller->animation_finished.connect(lambda(this, [=, this]() mutable -> void { emit_count.set(0, emit_count[0] + 1); }));
    controller->is_busy = false;  // bereits regulaer fertig, bevor der Watchdog feuert
    controller->_on_watchdog_timeout(controller->_animation_generation, Vector3::ZERO, Quaternion::IDENTITY);
    assert_eq(emit_count[0], 0, "Watchdog darf nach regulaerem Abschluss nichts mehr tun"_s);
}

// Regressionstest fuer den live gefundenen Fehler "nach Vorwaertsschritt
// springt die Anzeige auf ein altes Feld zurueck": ein Watchdog aus einem
// FRUEHEREN `animate_to()`-Aufruf durfte nicht mehr wirken, wenn er
// verspaetet feuert, nachdem laengst eine NEUERE Animation begonnen hat --
// selbst wenn `is_busy` zu diesem Zeitpunkt zufaellig wieder true ist (naemlich
// wegen der neueren Animation). Der reine `is_busy`-Check allein reichte
// dafuer nicht aus (siehe docs/dungeon3d_camera_and_movement.md).
void TestDungeonCameraMotionController::test_stale_watchdog_from_superseded_animation_is_ignored() {
    Ref<DungeonCameraMotionController> controller = _make_controller();
    Array emit_count = array({0});
    controller->animation_finished.connect(lambda(this, [=, this]() mutable -> void { emit_count.set(0, emit_count[0] + 1); }));
    // Erste (veraltete) Animation: Generation 1, Ziel (1,1).
    Int stale_generation = controller->_animation_generation + 1;
    Vector3 stale_position = DungeonCameraMotionController::grid_to_world(1, 1);
    Quaternion stale_quaternion = controller->camera->quaternion;
    // Zwischenzeitlich ist die ECHTE, neuere Animation zu Feld (9,9) im Gange.
    controller->_animation_generation = stale_generation + 1;  // neuere Generation aktiv
    controller->is_busy = true;
    Vector3 current_position = DungeonCameraMotionController::grid_to_world(9, 9);
    controller->camera->position = current_position;
    // Der laengst ueberholte Watchdog der ersten Animation feuert jetzt verspaetet.
    controller->_on_watchdog_timeout(stale_generation, stale_position, stale_quaternion);
    assert_eq(emit_count[0], 0, "veralteter Watchdog darf nicht emittieren"_s);
    assert_true(controller->is_busy, "die tatsaechlich laufende (neuere) Animation darf nicht abgebrochen werden"_s);
    assert_true(
        controller->camera->position.is_equal_approx(current_position),
        "Kamera darf nicht auf die alte Position des veralteten Watchdogs zurueckspringen"_s);
}

static const ClassBinder<TestDungeonCameraMotionController> binder_TestDungeonCameraMotionController(
    "TestDungeonCameraMotionController", "res://tests/test_dungeon_camera_motion_controller.gd", [](ClassInfo& c) {
        c.test("test_snap_to_sets_exact_grid_position", &TestDungeonCameraMotionController::test_snap_to_sets_exact_grid_position);
        c.test(
            "test_snap_to_facing_east_looks_along_positive_x",
            &TestDungeonCameraMotionController::test_snap_to_facing_east_looks_along_positive_x);
        c.test(
            "test_animate_to_with_instant_lands_on_exact_grid_position_no_drift",
            &TestDungeonCameraMotionController::test_animate_to_with_instant_lands_on_exact_grid_position_no_drift);
        c.test(
            "test_all_four_facings_yield_axis_aligned_90_degree_rotations",
            &TestDungeonCameraMotionController::test_all_four_facings_yield_axis_aligned_90_degree_rotations);
        c.test("test_grid_to_world_uses_fixed_eye_height", &TestDungeonCameraMotionController::test_grid_to_world_uses_fixed_eye_height);
        c.test(
            "test_regular_animation_completion_emits_animation_finished_signal",
            &TestDungeonCameraMotionController::test_regular_animation_completion_emits_animation_finished_signal);
        c.test(
            "test_snap_to_emits_signal_only_when_it_actually_interrupts_a_busy_animation",
            &TestDungeonCameraMotionController::test_snap_to_emits_signal_only_when_it_actually_interrupts_a_busy_animation);
        c.test(
            "test_watchdog_forces_completion_and_emits_signal_when_tween_never_finishes",
            &TestDungeonCameraMotionController::test_watchdog_forces_completion_and_emits_signal_when_tween_never_finishes);
        c.test(
            "test_watchdog_is_noop_if_animation_already_completed_normally",
            &TestDungeonCameraMotionController::test_watchdog_is_noop_if_animation_already_completed_normally);
        c.test(
            "test_stale_watchdog_from_superseded_animation_is_ignored",
            &TestDungeonCameraMotionController::test_stale_watchdog_from_superseded_animation_is_ignored);
    });

}  // namespace ddd
