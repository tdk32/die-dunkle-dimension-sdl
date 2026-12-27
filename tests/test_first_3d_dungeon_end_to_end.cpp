// Uebersetzt aus tests/test_first_3d_dungeon_end_to_end.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/death/death_state.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/savegame/save_game_restore_service.h"
#include "game/savegame/save_game_snapshot_service.h"

namespace ddd {

// Ende-zu-Ende-Test fuer den ersten Ego-3D-Test-Dungeon (Schatzhoehle):
// Eintritt -> Bewegung -> Speichern/Laden mitten in der Sitzung -> Ausgang
// zur Weltkarte. Nutzt die ECHTEN, aus dem Original extrahierten Kartendaten
// (data/dungeons/schatzhoehle.json) statt synthetischer Testebenen, um den
// gesamten Stapel (Katalog -> Datenmodell -> Services -> Controller ->
// Save/Restore) mit realem Inhalt abzudecken.
class TestFirst3dDungeonEndToEnd : public McpTestSuite {
    DDD_CLASS(TestFirst3dDungeonEndToEnd, McpTestSuite)
public:
    // Siehe `_silence_random_events()`.
    static constexpr Int NO_RANDOM_EVENT_DENOMINATOR = Int(1) << 30;

    Ref<GameStateData> _created_game_state;
    Ref<Node> _created_scene;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<Node> _load_dungeon_scene();
    void _silence_random_events(Ref<Node> ctrl);
    void teardown() override;
    void _send_key(Ref<Node> ctrl, Int keycode);
    void test_entering_the_dungeon_spawns_on_the_verified_original_start_position();
    void test_moving_forward_twice_advances_two_cells_north();
    void test_turning_about_and_returning_reaches_the_original_start_cell_again();
    void test_climbing_from_the_start_ladder_exits_to_the_overworld();
    void test_save_and_restore_mid_session_preserves_progress();
};

String TestFirst3dDungeonEndToEnd::suite_name() {
    return "first_3d_dungeon_end_to_end"_s;
}

Ref<SceneTree> TestFirst3dDungeonEndToEnd::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestFirst3dDungeonEndToEnd::_game_state() {
    Ref<SceneTree> tree = _scene_tree();
    Ref<GameStateData> existing = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        return existing;
    }
    _created_game_state = make<GameStateData>();
    _created_game_state->name = "GameState"_s;
    tree->root->add_child(_created_game_state);
    return _created_game_state;
}

Ref<Node> TestFirst3dDungeonEndToEnd::_load_dungeon_scene() {
    Ref<PackedScene> packed = cast<PackedScene>(load("res://scenes/dungeon3d/schatzhoehle.tscn"_s));
    assert_true(packed != nullptr, "schatzhoehle.tscn konnte nicht geladen werden"_s);
    Ref<Node> scene = packed->instantiate();
    _scene_tree()->root->add_child(scene);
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
    _scene_tree()->current_scene = scene;
    _created_scene = scene;
    invoke(scene, "_load_and_start"_s);  // siehe test_dungeon_3d_controller.gd: noetig, da Engine.is_editor_hint() in Tests wahr ist
    _silence_random_events(scene);
    return scene;
}

// Begegnungs- und Fallenwurf dieser Szeneninstanz stilllegen -- Ursache des
// Flakes `test_moving_forward_twice_advances_two_cells_north`
// ("Expected 1, got 2": der zweite Schritt wirkte nicht, weil der erste eine
// Zufallsbegegnung ausgelöst hatte und die nächste Taste damit in den
// Kampfpfad lief). Vollständige Begründung im gleichnamigen Helfer in
// test_dungeon_3d_controller.gd. Der bereits vorhandene `vitality = 999`
// in den Bewegungstests härtete nur gegen Fallen-SCHADEN, nicht gegen die
// Umleitung der Eingabe durch eine Begegnung.
//
// Dieser Ende-zu-Ende-Test prüft Bewegung, Speichern/Laden und Ausgang --
// Zufallsbegegnungen sind ausdrücklich Gegenstand eigener Suiten
// (`dungeon_encounter_*`), nicht dieser.
void TestFirst3dDungeonEndToEnd::_silence_random_events(Ref<Node> ctrl) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260806);
    set_prop(ctrl, "_rng"_s, rng);
    // Feldzugriff statt get_map_data(), siehe test_dungeon_3d_controller.gd.
    Ref<DungeonMapData> map_data = prop(ctrl, "_map_data"_s).to<DungeonMapData>();
    assert_true(map_data != nullptr, "Kartendaten muessen nach _load_and_start() vorliegen"_s);
    map_data->encounter_chance_denominator = NO_RANDOM_EVENT_DENOMINATOR;
    map_data->trap_chance_denominator = NO_RANDOM_EVENT_DENOMINATOR;
}

void TestFirst3dDungeonEndToEnd::teardown() {
    if (_created_scene != nullptr) {
        _created_scene->queue_free();
        _created_scene = nullptr;
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

// Sendet eine Taste und schliesst die dadurch ausgeloeste (nicht-instant)
// Kamera-Animation sofort synchron ab, ohne auf einen echten Tween zu
// warten -- siehe test_dungeon_3d_controller.gd fuer dasselbe Muster.
// Noetig, weil die reale Schatzhoehle-Szene (anders als die synthetischen
// Controller-Tests) `instant=false` verwendet: ohne diesen Abschluss bliebe
// die Kamera nach dem ersten Schritt "busy" und jede weitere Taste wuerde
// nur in die Eingabewarteschlange gepuffert statt sofort ausgefuehrt.
void TestFirst3dDungeonEndToEnd::_send_key(Ref<Node> ctrl, Int keycode) {
    Ref<InputEventKey> ev = make<InputEventKey>();
    ev->physical_keycode = keycode;
    ev->pressed = true;
    ctrl->_unhandled_input(ev);
    if (prop(ctrl, "_dungeon_view"_s) != nullptr && truthy(invoke(prop(ctrl, "_dungeon_view"_s), "is_camera_busy"_s))) {
        invoke(prop(prop(ctrl, "_dungeon_view"_s), "camera_controller"_s), "_on_animation_finished"_s);
    }
}

void TestFirst3dDungeonEndToEnd::test_entering_the_dungeon_spawns_on_the_verified_original_start_position() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->character->food = 99;  // kein Hungereinfluss auf diesen Test
    Ref<Node> ctrl = _load_dungeon_scene();
    Ref<DungeonRuntimeState> state = gs->dungeon_runtime_state;
    assert_true(state != nullptr);
    assert_eq(state->dungeon_id, "schatzhoehle"_s);
    assert_eq(state->level_index, 0);
    assert_eq(state->row, 3);
    assert_eq(state->col, 2);
    assert_eq(state->facing, DungeonRuntimeState::Facing::NORTH);
    assert_eq(invoke(invoke(ctrl, "get_map_data"_s), "level_count"_s), 9);
}

// Original-Gewoelbe 1 (Ebene 0), verifiziert gegen
// docs/original_3d_dungeon_inventory.md: von der Startzelle (3,2) aus sind
// Zeile 2 und Zeile 1 an Spalte 2 frei begehbar (Tile 0).
void TestFirst3dDungeonEndToEnd::test_moving_forward_twice_advances_two_cells_north() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->character->food = 99;
    gs->character->vitality = 999;  // gegen zufaellige Fallenschaeden in diesem Bewegungstest robust
    Ref<Node> ctrl = _load_dungeon_scene();
    Ref<DungeonRuntimeState> state = gs->dungeon_runtime_state;
    _send_key(ctrl, KEY_UP);
    assert_eq(state->row, 2);
    assert_eq(state->col, 2);
    _send_key(ctrl, KEY_UP);
    assert_eq(state->row, 1);
    assert_eq(state->col, 2);
}

void TestFirst3dDungeonEndToEnd::test_turning_about_and_returning_reaches_the_original_start_cell_again() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->character->food = 99;
    gs->character->vitality = 999;
    Ref<Node> ctrl = _load_dungeon_scene();
    Ref<DungeonRuntimeState> state = gs->dungeon_runtime_state;
    _send_key(ctrl, KEY_UP);
    _send_key(ctrl, KEY_UP);
    assert_eq(state->row, 1);
    _send_key(ctrl, KEY_DOWN);  // umdrehen (180 Grad), siehe Tastaturbelegung
    assert_eq(state->facing, DungeonRuntimeState::Facing::SOUTH);
    _send_key(ctrl, KEY_UP);
    _send_key(ctrl, KEY_UP);
    assert_eq(state->row, 3);
    assert_eq(state->col, 2);
    assert_eq(state->facing, DungeonRuntimeState::Facing::SOUTH);
}

// Start liegt exakt auf der Ausgangsleiter (siehe
// docs/original_3d_dungeon_inventory.md Abschnitt 2.2) -- ein einzelnes
// Klettern von dort fuehrt direkt zum Ausgang zur Weltkarte.
void TestFirst3dDungeonEndToEnd::test_climbing_from_the_start_ladder_exits_to_the_overworld() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->character->food = 99;
    gs->is_inside_location = true;
    gs->saved_world_position = Vector2i(31, 137);
    Ref<Node> ctrl = _load_dungeon_scene();
    _send_key(ctrl, KEY_K);
    assert_true(invoke(ctrl, "is_transitioning"_s).to<bool>());
    assert_false(gs->is_inside_location, "leave_location() muss die Aussenweltposition wiederherstellen"_s);
    assert_true(gs->dungeon_runtime_state == nullptr, "der Dungeon-Laufzeitzustand wird beim Verlassen aufgegeben"_s);
}

// Speichern/Laden MITTEN in einer Dungeon-Sitzung (Stufe 17) ueber die
// echten zentralen Dienste, verifiziert am tatsaechlich bewegten Zustand
// dieses Ende-zu-Ende-Laufs (nicht nur an einem synthetischen Zustand wie
// in test_dungeon_3d_save_restore.gd).
void TestFirst3dDungeonEndToEnd::test_save_and_restore_mid_session_preserves_progress() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->character->food = 99;
    gs->character->vitality = 999;
    Ref<Node> ctrl = _load_dungeon_scene();
    _send_key(ctrl, KEY_UP);
    _send_key(ctrl, KEY_RIGHT);
    Ref<DungeonRuntimeState> state_before = gs->dungeon_runtime_state;
    Ref<SaveGameSnapshotService> snapshot_service = make<SaveGameSnapshotService>();
    Ref<SaveGameData> save = snapshot_service->create_snapshot(gs, gs->character);
    Ref<SaveGameRestoreService> restore_service = make<SaveGameRestoreService>();
    Ref<GameStateData> restored = restore_service->restore_to_new_state(save);
    assert_true(restored != nullptr);
    assert_true(restored->dungeon_runtime_state != nullptr);
    assert_eq(restored->dungeon_runtime_state->row, state_before->row);
    assert_eq(restored->dungeon_runtime_state->col, state_before->col);
    assert_eq(restored->dungeon_runtime_state->facing, state_before->facing);
    assert_eq(restored->dungeon_runtime_state->level_index, state_before->level_index);
    assert_false(restored->death_state->is_dead());
}

static const ClassBinder<TestFirst3dDungeonEndToEnd> binder_TestFirst3dDungeonEndToEnd(
    "TestFirst3dDungeonEndToEnd", "res://tests/test_first_3d_dungeon_end_to_end.gd", [](ClassInfo& c) {
        c.test(
            "test_entering_the_dungeon_spawns_on_the_verified_original_start_position",
            &TestFirst3dDungeonEndToEnd::test_entering_the_dungeon_spawns_on_the_verified_original_start_position);
        c.test(
            "test_moving_forward_twice_advances_two_cells_north",
            &TestFirst3dDungeonEndToEnd::test_moving_forward_twice_advances_two_cells_north);
        c.test(
            "test_turning_about_and_returning_reaches_the_original_start_cell_again",
            &TestFirst3dDungeonEndToEnd::test_turning_about_and_returning_reaches_the_original_start_cell_again);
        c.test(
            "test_climbing_from_the_start_ladder_exits_to_the_overworld",
            &TestFirst3dDungeonEndToEnd::test_climbing_from_the_start_ladder_exits_to_the_overworld);
        c.test(
            "test_save_and_restore_mid_session_preserves_progress",
            &TestFirst3dDungeonEndToEnd::test_save_and_restore_mid_session_preserves_progress);
    });

}  // namespace ddd
