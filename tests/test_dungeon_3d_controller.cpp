// Uebersetzt aus tests/test_dungeon_3d_controller.gd
#include "tests/suite.h"

#include "game/core/game_state.h"
#include "game/core/typed_ahead_keys.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"

namespace ddd {

// Stufe 16: Tests fuer Dungeon3DController, insbesondere die
// Eingabe-Warteschlange waehrend laufender Kamera-Animationen (siehe
// docs/dungeon3d_camera_and_movement.md Abschnitt "Eingabepufferung").
//
// Regressionstest fuer einen live gefundenen Fehler: eine fruehere
// Puffertiefe-1-Fassung ("letzte Taste gewinnt") fuehrte bei 3x
// aufeinanderfolgendem Drehen zu nur 2 tatsaechlichen Drehungen (falsche
// Endausrichtung). Diese Tests treiben die Kamera-Animation manuell per
// direktem `_on_animation_finished()`-Aufruf voran (kein echtes Warten auf
// einen Tween noetig, da McpTestSuite-Testmethoden nicht auf Coroutinen
// warten) und pruefen ausschliesslich den ECHTEN, in der Szene
// verdrahteten Controller.
class TestDungeon3dController : public McpTestSuite {
    DDD_CLASS(TestDungeon3dController, McpTestSuite)
public:
    // Nenner, bei dem `randi_range(1, n) == 1` praktisch nie eintritt. Siehe
    // `_silence_random_events()`.
    static constexpr Int NO_RANDOM_EVENT_DENOMINATOR = Int(1) << 30;

    Ref<GameStateData> _created_game_state;
    Ref<Node> _created_scene;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<Node> _load_dungeon_scene();
    void _silence_random_events(Ref<Node> ctrl);
    void teardown() override;
    void _finish_camera_animation(Ref<Node> ctrl);
    void _send_key(Ref<Node> ctrl, Int keycode);
    void test_three_rapid_turn_right_presses_apply_all_three_turns_not_two();
    void test_three_rapid_turn_left_presses_apply_all_three_turns();
    void test_queue_preserves_press_order_for_mixed_actions();
    void test_queue_has_upper_bound_against_key_mashing();
    void test_f3_debug_overlay_contains_all_required_fields();
    void test_f3_debug_overlay_hidden_produces_no_update();
    void test_f3_debug_overlay_reflects_transition_kind_on_exit();
    void test_queue_is_cleared_when_leaving_dungeon();
};

String TestDungeon3dController::suite_name() {
    return "dungeon_3d_controller"_s;
}

Ref<SceneTree> TestDungeon3dController::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestDungeon3dController::_game_state() {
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

// Instanziiert die echte Dungeon-Szene. WICHTIG: `_ready()` ueberspringt
// `_load_and_start()`, solange `Engine.is_editor_hint()` wahr ist -- und
// Tests laufen innerhalb des Editors, nicht in einer gespielten Szene
// (siehe dungeon_3d_controller.gd `_ready()`). Deshalb wird
// `_load_and_start()` hier explizit nachgeholt, sonst bleiben
// `dungeon_runtime_state`/`_map_data` null und jede Eingabe wird
// wirkungslos ignoriert (nicht gepuffert, da die Kamera dann nie "busy" wird).
Ref<Node> TestDungeon3dController::_load_dungeon_scene() {
    Ref<PackedScene> packed =
        cast<PackedScene>(ResourceLoader::load("res://scenes/dungeon3d/schatzhoehle.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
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
    invoke(scene, "_load_and_start"_s);
    _silence_random_events(scene);
    return scene;
}

// Legt die Zufallsereignisse dieser Szeneninstanz still -- ohne das war
// diese Suite jahrelang flaky (Diagnose 2026-08-06).
//
// Der echte Controller würfelt bei JEDER Aktion eine Zufallsbegegnung,
// auch bei einer reinen Drehung (dungeon_turn_processor.gd Z. 108-124 ->
// `_process_encounter_only()`), und in der Schatzhöhle mit `FNR(4)`, also
// 25 % pro Tastendruck. Löst sie aus, leitet `_begin_encounter()` jede
// weitere Eingabe in den Kampfpfad um (dungeon_3d_controller.gd Z. 172-175)
// -- die Warteschlange wird dann weder gefüllt noch abgearbeitet, und die
// Asserts dieser Suite scheitern scheinbar zufällig ("Expected 1, got 3",
// "beide spaeteren Druecke ..."). Dasselbe gilt für den Fallenwurf
// (Z. 213), der bei Tod `_is_transitioning` setzt und die Warteschlange
// leert. `_rng` ist dabei unseeded: `RandomNumberGenerator.new()` startet
// in Godot 4 mit zufälligem Seed, und `_ready()` erreicht sein
// `randomize()` in Tests gar nicht erst (früher Editor-Hint-Ausstieg).
//
// Diese Suite testet die Eingabepufferung, nicht die Zufallsereignisse --
// beides wird deshalb hier stillgelegt. Doppelte Absicherung mit Absicht:
// der feste Seed macht den Ablauf überhaupt reproduzierbar, die
// hochgesetzten Nenner halten ihn auch dann ereignisfrei, wenn sich die
// Anzahl der RNG-Ziehungen später verschiebt. `DungeonCatalog` liefert pro
// Aufruf eine frische `DungeonMapData` (kein Cache), die Nenner-Änderung
// bleibt also auf diese Szeneninstanz beschränkt.
void TestDungeon3dController::_silence_random_events(Ref<Node> ctrl) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260806);
    set_prop(ctrl, "_rng"_s, rng);
    // Feldzugriff statt get_map_data(): `ctrl` ist statisch als Node
    // typisiert, und GDScript prueft Methodenaufrufe darauf streng
    // (Feldzugriffe wie ctrl._rng/_dungeon_view dagegen dynamisch).
    Ref<DungeonMapData> map_data = prop(ctrl, "_map_data"_s).to<DungeonMapData>();
    assert_true(map_data != nullptr, "Kartendaten muessen nach _load_and_start() vorliegen"_s);
    map_data->encounter_chance_denominator = NO_RANDOM_EVENT_DENOMINATOR;
    map_data->trap_chance_denominator = NO_RANDOM_EVENT_DENOMINATOR;
}

void TestDungeon3dController::teardown() {
    if (_created_scene != nullptr) {
        _created_scene->queue_free();
        _created_scene = nullptr;
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

// Simuliert "die Kamera-Animation ist fertig", ohne auf einen echten Tween
// zu warten -- ruft denselben internen Callback auf, den der reguläre
// Tween-Abschluss ausloesen wuerde.
void TestDungeon3dController::_finish_camera_animation(Ref<Node> ctrl) {
    invoke(prop(prop(ctrl, "_dungeon_view"_s), "camera_controller"_s), "_on_animation_finished"_s);
}

void TestDungeon3dController::_send_key(Ref<Node> ctrl, Int keycode) {
    Ref<InputEventKey> ev = make<InputEventKey>();
    ev->physical_keycode = keycode;
    ev->pressed = true;
    ctrl->_unhandled_input(ev);
}

void TestDungeon3dController::test_three_rapid_turn_right_presses_apply_all_three_turns_not_two() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    Ref<Node> ctrl = _load_dungeon_scene();
    Ref<DungeonRuntimeState> state = gs->dungeon_runtime_state;
    assert_true(state != nullptr, "dungeon_runtime_state wurde beim Laden der Szene nicht gesetzt"_s);
    Int start_facing = state->facing;
    _send_key(ctrl, KEY_RIGHT);  // sofort ausgefuehrt, startet Animation 1
    _send_key(ctrl, KEY_RIGHT);  // waehrend Animation 1 busy -> in Warteschlange
    _send_key(ctrl, KEY_RIGHT);  // waehrend Animation 1 busy -> in Warteschlange
    assert_eq(invoke(prop(ctrl, "_typed_keys"_s), "size"_s), 2, "beide spaeteren Druecke muessen beide in der Warteschlange landen"_s);
    assert_eq(state->facing, DungeonRuntimeState::turn_right(start_facing), "erste Drehung muss sofort wirken"_s);
    _finish_camera_animation(ctrl);  // Warteschlange: Aktion 2 wird nachgeholt
    assert_eq(state->facing, DungeonRuntimeState::turn_right(DungeonRuntimeState::turn_right(start_facing)));
    assert_eq(invoke(prop(ctrl, "_typed_keys"_s), "size"_s), 1);
    _finish_camera_animation(ctrl);  // Warteschlange: Aktion 3 wird nachgeholt
    Int expected_facing = DungeonRuntimeState::turn_right(DungeonRuntimeState::turn_right(DungeonRuntimeState::turn_right(start_facing)));
    assert_eq(state->facing, expected_facing, "nach 3 Tastendruecken muessen exakt 3 Drehungen gewirkt haben"_s);
    assert_true(invoke(prop(ctrl, "_typed_keys"_s), "is_empty"_s).to<bool>());
    _finish_camera_animation(ctrl);  // keine weitere Aktion in der Warteschlange -> No-Op
    assert_eq(state->facing, expected_facing);
}

void TestDungeon3dController::test_three_rapid_turn_left_presses_apply_all_three_turns() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    Ref<Node> ctrl = _load_dungeon_scene();
    Ref<DungeonRuntimeState> state = gs->dungeon_runtime_state;
    Int start_facing = state->facing;
    _send_key(ctrl, KEY_LEFT);
    _send_key(ctrl, KEY_LEFT);
    _send_key(ctrl, KEY_LEFT);
    _finish_camera_animation(ctrl);
    _finish_camera_animation(ctrl);
    Int expected_facing = DungeonRuntimeState::turn_left(DungeonRuntimeState::turn_left(DungeonRuntimeState::turn_left(start_facing)));
    assert_eq(state->facing, expected_facing);
    assert_true(invoke(prop(ctrl, "_typed_keys"_s), "is_empty"_s).to<bool>());
}

void TestDungeon3dController::test_queue_preserves_press_order_for_mixed_actions() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    Ref<Node> ctrl = _load_dungeon_scene();
    Ref<DungeonRuntimeState> state = gs->dungeon_runtime_state;
    Int start_facing = state->facing;
    _send_key(ctrl, KEY_RIGHT);      // sofort: 1x rechts
    _send_key(ctrl, KEY_LEFT);       // Warteschlange Position 1
    _send_key(ctrl, KEY_LEFT);       // Warteschlange Position 2
    _finish_camera_animation(ctrl);  // wendet "links" an
    Int after_second = DungeonRuntimeState::turn_left(DungeonRuntimeState::turn_right(start_facing));
    assert_eq(state->facing, after_second);
    _finish_camera_animation(ctrl);  // wendet zweites "links" an
    Int expected = DungeonRuntimeState::turn_left(after_second);
    assert_eq(state->facing, expected);
    // Netto: rechts, links, links == einmal links vom Start aus.
    assert_eq(state->facing, DungeonRuntimeState::turn_left(start_facing));
}

void TestDungeon3dController::test_queue_has_upper_bound_against_key_mashing() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    Ref<Node> ctrl = _load_dungeon_scene();
    _send_key(ctrl, KEY_RIGHT);  // sofort ausgefuehrt, macht Kamera busy
    for (Int i = 0; i < 20; ++i) {
        _send_key(ctrl, KEY_RIGHT);
    }
    assert_eq(invoke(prop(ctrl, "_typed_keys"_s), "size"_s), TypedAheadKeys::CAPACITY);
}

// Stufe 19: F3-Debugoverlay muss die vollstaendige, wortgetreue Feldliste
// der Auftragsvorgabe enthalten (siehe dungeon_3d_controller.gd
// _update_debug_text()).
void TestDungeon3dController::test_f3_debug_overlay_contains_all_required_fields() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    Ref<Node> ctrl = _load_dungeon_scene();
    invoke(prop(ctrl, "_ingame_screen"_s), "set_debug_visible"_s, true);
    invoke(ctrl, "_update_debug_text"_s);
    String text = invoke(prop(ctrl, "_ingame_screen"_s), "get_debug_text"_s).to<String>();
    Array required_fields =
        array({"dungeon_id"_s,      "level_id"_s,        "grid_x"_s,          "grid_y"_s,        "facing"_s,          "camera_position"_s,
               "camera_rotation"_s, "current_cell"_s,    "wall_north"_s,      "wall_east"_s,     "wall_south"_s,      "wall_west"_s,
               "movement_state"_s,  "blocked_reason"_s,  "door_state"_s,      "light_active"_s,  "light_remaining"_s, "transition_id"_s,
               "encounter_state"_s, "return_location"_s, "return_position"_s, "source_version"_s});
    for (Variant field : required_fields) {
        assert_true(text.find(field.to<String>()) != -1, "F3-Overlay fehlt Feld: %s"_s % field);
    }
}

void TestDungeon3dController::test_f3_debug_overlay_hidden_produces_no_update() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    Ref<Node> ctrl = _load_dungeon_scene();
    invoke(prop(ctrl, "_ingame_screen"_s), "set_debug_visible"_s, false);
    invoke(prop(ctrl, "_ingame_screen"_s), "set_debug_text"_s, ""_s);
    invoke(ctrl, "_update_debug_text"_s);
    assert_eq(
        invoke(prop(ctrl, "_ingame_screen"_s), "get_debug_text"_s), ""_s,
        "bei ausgeblendetem Overlay darf kein Text gesetzt werden (keine vollstaendige Karte im normalen Spielbild)"_s);
}

void TestDungeon3dController::test_f3_debug_overlay_reflects_transition_kind_on_exit() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    Ref<Node> ctrl = _load_dungeon_scene();
    invoke(prop(ctrl, "_ingame_screen"_s), "set_debug_visible"_s, true);
    set_prop(ctrl, "_is_transitioning"_s, false);
    set_prop(ctrl, "_transition_kind"_s, "none"_s);
    invoke(ctrl, "_update_debug_text"_s);
    assert_true(invoke(invoke(prop(ctrl, "_ingame_screen"_s), "get_debug_text"_s), "find"_s, "transition_id: none"_s) != -1);
}

void TestDungeon3dController::test_queue_is_cleared_when_leaving_dungeon() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    Ref<Node> ctrl = _load_dungeon_scene();
    _send_key(ctrl, KEY_RIGHT);
    _send_key(ctrl, KEY_RIGHT);
    assert_false(invoke(prop(ctrl, "_typed_keys"_s), "is_empty"_s).to<bool>());
    set_prop(ctrl, "_is_transitioning"_s, true);
    _finish_camera_animation(ctrl);
    assert_true(invoke(prop(ctrl, "_typed_keys"_s), "is_empty"_s).to<bool>());
}

static const ClassBinder<TestDungeon3dController> binder_TestDungeon3dController(
    "TestDungeon3dController", "res://tests/test_dungeon_3d_controller.gd", [](ClassInfo& c) {
        c.test(
            "test_three_rapid_turn_right_presses_apply_all_three_turns_not_two",
            &TestDungeon3dController::test_three_rapid_turn_right_presses_apply_all_three_turns_not_two);
        c.test(
            "test_three_rapid_turn_left_presses_apply_all_three_turns",
            &TestDungeon3dController::test_three_rapid_turn_left_presses_apply_all_three_turns);
        c.test(
            "test_queue_preserves_press_order_for_mixed_actions",
            &TestDungeon3dController::test_queue_preserves_press_order_for_mixed_actions);
        c.test("test_queue_has_upper_bound_against_key_mashing", &TestDungeon3dController::test_queue_has_upper_bound_against_key_mashing);
        c.test(
            "test_f3_debug_overlay_contains_all_required_fields",
            &TestDungeon3dController::test_f3_debug_overlay_contains_all_required_fields);
        c.test(
            "test_f3_debug_overlay_hidden_produces_no_update", &TestDungeon3dController::test_f3_debug_overlay_hidden_produces_no_update);
        c.test(
            "test_f3_debug_overlay_reflects_transition_kind_on_exit",
            &TestDungeon3dController::test_f3_debug_overlay_reflects_transition_kind_on_exit);
        c.test("test_queue_is_cleared_when_leaving_dungeon", &TestDungeon3dController::test_queue_is_cleared_when_leaving_dungeon);
    });

}  // namespace ddd
