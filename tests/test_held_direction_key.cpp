// Uebersetzt aus tests/test_held_direction_key.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/core/held_step_pacer.h"
#include "game/dungeon3d/dungeon_camera_motion_controller.h"
#include "game/world/turn_counter_state.h"
#include "game/world/world_turn_processor.h"

namespace ddd {

// Gehaltene Richtungstaste laeuft weiter (Abweichung Nr. 536).
//
// `POKE650,255` steht in `ddd.prep` und fast jedem Ortstreiber: alle Tasten wiederholen sich.
// Der Port machte je Druck genau einen Schritt. Das Tempo ist je Ort
// gemessen (`tools/original_core/lauftempo.py`).
class TestHeldDirectionKey : public McpTestSuite {
    DDD_CLASS(TestHeldDirectionKey, McpTestSuite)
public:
    static const Dictionary& SCENES();
    static const TypedArray<String>& ALL_PLACES();
    static constexpr Int ECHO_MSEC = 33;

    Ref<GameStateData> _created_game_state;
    TypedArray<Ref<Node>> _created_scenes;
    Int _now = 1000;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<Node> _load(String place);
    void teardown() override;
    Ref<InputEventKey> _key(Int keycode, bool echo);
    Int _hold(Ref<Node> scene, Int keycode, Int msec);
    Int _step_msec(Ref<Node> scene);
    void test_every_place_has_a_measured_step_time();
    void test_a_held_direction_key_keeps_walking_at_the_original_pace();
    void test_an_early_repeat_does_nothing();
    void test_other_keys_do_not_repeat();
    void test_a_repeat_without_a_press_does_nothing();
    void test_a_held_key_does_not_answer_a_prompt();
    void test_dungeon_turns_repeat_faster_than_steps();
    void test_a_held_key_keeps_turning_in_the_dungeon();
};

const Dictionary& TestHeldDirectionKey::SCENES() {
    static const Dictionary value = dict(
        {{"world"_s, "res://scenes/map/world_map.tscn"_s},
         {"druid_cottage"_s, "res://scenes/locations/druid_cottage.tscn"_s},
         {"castle"_s, "res://scenes/cities/castle.tscn"_s},
         {"trisdic"_s, "res://scenes/cities/trisdic.tscn"_s},
         {"white_circle"_s, "res://scenes/magic_orders/white_circle_temple.tscn"_s},
         {"fire_castle"_s, "res://scenes/locations/fire_castle.tscn"_s},
         {"skull_keep"_s, "res://scenes/locations/skull_keep.tscn"_s}});
    return value;
}

const TypedArray<String>& TestHeldDirectionKey::ALL_PLACES() {
    static const TypedArray<String> value = array_of<String>(
        {"world"_s, "druid_cottage"_s, "castle"_s, "trisdic"_s, "worthal"_s, "gaht"_s, "ackbah"_s, "damraskan"_s, "muspel"_s, "mubrak"_s,
         "white_circle"_s, "black_tower"_s, "schatzhoehle"_s, "fire_castle"_s, "kroloc_castle"_s, "skull_keep"_s});
    return value;
}

String TestHeldDirectionKey::suite_name() {
    return "held_direction_key"_s;
}

Ref<SceneTree> TestHeldDirectionKey::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestHeldDirectionKey::_game_state() {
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

Ref<Node> TestHeldDirectionKey::_load(String place) {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    state->player_map_position = Vector2i(65, 89);
    state->character->food = 99;
    Ref<PackedScene> packed =
        cast<PackedScene>(ResourceLoader::load(SCENES()[place].to<String>(), ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    Ref<Node> scene = packed->instantiate();
    _scene_tree()->root->add_child(scene);
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    _created_scenes.append(scene);
    set_prop(prop(scene, "_held_step"_s), "clock"_s, lambda(this, [=, this]() mutable -> Int { return _now; }));
    return scene;
}

void TestHeldDirectionKey::teardown() {
    for (Ref<Node> scene : _created_scenes) {
        if (scene != nullptr) {
            scene->queue_free();
        }
    }
    _created_scenes.clear();
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<InputEventKey> TestHeldDirectionKey::_key(Int keycode, bool echo) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = echo;
    return event;
}

// Haelt die Taste `msec` lang und liefert die Zahl der Rundenkoepfe.
Int TestHeldDirectionKey::_hold(Ref<Node> scene, Int keycode, Int msec) {
    Int before = _game_state()->turn_counter_state->turns;
    scene->_unhandled_input(_key(keycode, false));
    Int end = _now + msec;
    while (_now + ECHO_MSEC <= end) {
        _now += ECHO_MSEC;
        scene->_unhandled_input(_key(keycode, true));
    }
    return _game_state()->turn_counter_state->turns - before;
}

Int TestHeldDirectionKey::_step_msec(Ref<Node> scene) {
    return roundi((invoke(prop(scene, "_held_step"_s), "step_seconds"_s, "ui_up"_s) * 1000.0).to<double>());
}

void TestHeldDirectionKey::test_every_place_has_a_measured_step_time() {
    for (String place : ALL_PLACES()) {
        double seconds = make<HeldStepPacer>(place)->step_seconds("ui_up"_s);
        assert_true(seconds > 0.2 && seconds < 0.7, "%s: %s s je Schritt"_s % array({place, seconds}));
    }
}

// Vier Schrittzeiten halten heisst: der Druck und vier weitere Schritte.
void TestHeldDirectionKey::test_a_held_direction_key_keeps_walking_at_the_original_pace() {
    for (String place : each<String>(SCENES().keys())) {
        Ref<Node> scene = _load(place);
        Int turns = _hold(scene, KEY_UP, _step_msec(scene) * 4 + ECHO_MSEC);
        assert_eq(turns, 5, "%s: Zuege in vier Schrittzeiten"_s % place);
    }
}

// Eine Wiederholung vor Ablauf der Schrittzeit verfaellt -- und sie darf
// keine Sammelantwort ausloesen.
void TestHeldDirectionKey::test_an_early_repeat_does_nothing() {
    for (String place : each<String>(SCENES().keys())) {
        Ref<Node> scene = _load(place);
        Int turns = _hold(scene, KEY_UP, _step_msec(scene) - ECHO_MSEC);
        assert_eq(turns, 1, "%s: zu frueher Schritt"_s % place);
    }
}

void TestHeldDirectionKey::test_other_keys_do_not_repeat() {
    for (String place : each<String>(SCENES().keys())) {
        Ref<Node> scene = _load(place);
        assert_eq(_hold(scene, KEY_SPACE, 3000), 1, "%s: Warten hat sich wiederholt"_s % place);
    }
}

// Eine Wiederholung ohne vorherigen Druck an diesem Ort (Taste seit dem
// vorigen Ort gehalten) loest keinen Schritt aus.
void TestHeldDirectionKey::test_a_repeat_without_a_press_does_nothing() {
    for (String place : each<String>(SCENES().keys())) {
        Ref<Node> scene = _load(place);
        Int before = _game_state()->turn_counter_state->turns;
        _now += 5000;
        scene->_unhandled_input(_key(KEY_UP, true));
        assert_eq(_game_state()->turn_counter_state->turns, before, "%s: Schritt ohne Druck"_s % place);
    }
}

// In einer Abfrage zaehlt nur der echte Druck: die gehaltene Taste
// beantwortet die Richtungsfrage nach `K` nicht.
void TestHeldDirectionKey::test_a_held_key_does_not_answer_a_prompt() {
    Ref<Node> scene = _load("trisdic"_s);
    scene->_unhandled_input(_key(KEY_UP, false));
    scene->_unhandled_input(_key(KEY_K, false));
    Int mode = prop(scene, "_input_mode"_s).to<Int>();
    _now += 5000;
    scene->_unhandled_input(_key(KEY_UP, true));
    assert_eq(prop(scene, "_input_mode"_s), mode, "Die Abfrage muss offen bleiben"_s);
}

// Im Dungeon dauert der Schritt vorwaerts laenger als die Drehung.
void TestHeldDirectionKey::test_dungeon_turns_repeat_faster_than_steps() {
    Ref<HeldStepPacer> pacer = make<HeldStepPacer>("schatzhoehle"_s);
    pacer->clock = lambda(this, [=, this]() mutable -> Int { return _now; });
    for (TypedArray<Int> case_ : array_of<TypedArray<Int>>({array_of<Int>({KEY_UP, 4}), array_of<Int>({KEY_RIGHT, 5})})) {
        Int presses = 1;
        pacer->filter(_key(case_[0], false));
        for (Int _i = 0; _i < 40; ++_i) {
            _now += ECHO_MSEC;
            if (pacer->filter(_key(case_[0], true)) != nullptr) {
                presses += 1;
            }
        }
        assert_eq(presses, case_[1], "Schritte in 1,32 s"_s);
    }
}

// Dieselbe Regel in der Dungeonszene: Drehen im Takt von 0,30 s, und die
// Wiederholungen waehrend der Kamerafahrt sammeln sich nicht an.
void TestHeldDirectionKey::test_a_held_key_keeps_turning_in_the_dungeon() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    state->character->food = 99;
    Ref<Node> scene = cast<PackedScene>(load("res://scenes/dungeon3d/schatzhoehle.tscn"_s))->instantiate();
    _scene_tree()->root->add_child(scene);
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    _created_scenes.append(scene);
    invoke(scene, "_load_and_start"_s);
    set_prop(prop(scene, "_held_step"_s), "clock"_s, lambda(this, [=, this]() mutable -> Int { return _now; }));
    set_prop(prop(scene, "_map_data"_s), "encounter_chance_denominator"_s, 1000000);
    set_prop(prop(scene, "_map_data"_s), "trap_chance_denominator"_s, 1000000);
    Ref<DungeonCameraMotionController> camera =
        prop(prop(scene, "_dungeon_view"_s), "camera_controller"_s).to<DungeonCameraMotionController>();
    Ref<WorldTurnProcessor> counter = prop(prop(scene, "_turn_processor"_s), "_world_turn_processor"_s).to<WorldTurnProcessor>();
    Int before = counter->get_turn_count();
    scene->_unhandled_input(_key(KEY_RIGHT, false));
    Int turned_at = _now;
    for (Int i = 0; i < 28; ++i) {
        _now += ECHO_MSEC;
        camera->is_busy = _now - turned_at < roundi(camera->turn_duration * 1000.0);
        Int turns = counter->get_turn_count();
        scene->_unhandled_input(_key(KEY_RIGHT, true));
        if (counter->get_turn_count() > turns) {
            turned_at = _now;
        }
    }
    assert_eq(counter->get_turn_count() - before, 4, "Drehungen in 0,92 s"_s);
    assert_eq(invoke(prop(scene, "_typed_keys"_s), "size"_s), 0, "Wiederholungen duerfen sich nicht ansammeln"_s);
}

static const ClassBinder<TestHeldDirectionKey> binder_TestHeldDirectionKey(
    "TestHeldDirectionKey", "res://tests/test_held_direction_key.gd", [](ClassInfo& c) {
        c.test("test_every_place_has_a_measured_step_time", &TestHeldDirectionKey::test_every_place_has_a_measured_step_time);
        c.test(
            "test_a_held_direction_key_keeps_walking_at_the_original_pace",
            &TestHeldDirectionKey::test_a_held_direction_key_keeps_walking_at_the_original_pace);
        c.test("test_an_early_repeat_does_nothing", &TestHeldDirectionKey::test_an_early_repeat_does_nothing);
        c.test("test_other_keys_do_not_repeat", &TestHeldDirectionKey::test_other_keys_do_not_repeat);
        c.test("test_a_repeat_without_a_press_does_nothing", &TestHeldDirectionKey::test_a_repeat_without_a_press_does_nothing);
        c.test("test_a_held_key_does_not_answer_a_prompt", &TestHeldDirectionKey::test_a_held_key_does_not_answer_a_prompt);
        c.test("test_dungeon_turns_repeat_faster_than_steps", &TestHeldDirectionKey::test_dungeon_turns_repeat_faster_than_steps);
        c.test("test_a_held_key_keeps_turning_in_the_dungeon", &TestHeldDirectionKey::test_a_held_key_keeps_turning_in_the_dungeon);
    });

}  // namespace ddd
