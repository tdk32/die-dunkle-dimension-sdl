// Uebersetzt aus tests/test_typed_ahead_keys.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/core/typed_ahead_keys.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/ui/ingame_screen.h"
#include "game/world/turn_counter_state.h"

namespace ddd {

// Vorausgetippte Tasten gehen nicht verloren (Abweichung Nr. 537).
//
// Der KERNAL sammelt Tasten, waehrend der Treiber galoppiert, sucht oder
// malt; das naechste `GETU$` liest sie. Gefunden mit
// `tools/original_core/hast.py`.
class TestTypedAheadKeys : public McpTestSuite {
    DDD_CLASS(TestTypedAheadKeys, McpTestSuite)
public:
    static const Dictionary& SCENES();

    Ref<GameStateData> _created_game_state;
    TypedArray<Ref<Node>> _created_scenes;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<Node> _load(String place);
    void teardown() override;
    Ref<InputEventKey> _key(Int keycode, bool echo = false);
    String _heads(Ref<Node> scene);
    void test_the_buffer_keeps_ten_presses_in_order_and_no_repeats();
    void test_keys_typed_during_the_gallop_run_afterwards();
    void test_an_ambush_empties_the_buffer();
    void test_keys_typed_during_a_town_search_run_afterwards();
    void test_a_wait_does_not_hold_up_the_dungeon_queue();
};

const Dictionary& TestTypedAheadKeys::SCENES() {
    static const Dictionary value = dict(
        {{"world"_s, "res://scenes/map/world_map.tscn"_s},
         {"trisdic"_s, "res://scenes/cities/trisdic.tscn"_s},
         {"schatzhoehle"_s, "res://scenes/dungeon3d/schatzhoehle.tscn"_s}});
    return value;
}

String TestTypedAheadKeys::suite_name() {
    return "typed_ahead_keys"_s;
}

Ref<SceneTree> TestTypedAheadKeys::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestTypedAheadKeys::_game_state() {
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

Ref<Node> TestTypedAheadKeys::_load(String place) {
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
    return scene;
}

void TestTypedAheadKeys::teardown() {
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

Ref<InputEventKey> TestTypedAheadKeys::_key(Int keycode, bool echo) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = echo;
    return event;
}

// Die Ortszeile je Befehl, in der Reihenfolge des Fensters.
String TestTypedAheadKeys::_heads(Ref<Node> scene) {
    TypedArray<String> heads;
    for (Variant line : each<Variant>(prop(invoke(scene, "get_ingame_screen"_s), "_message_lines"_s))) {
        if (to_string(line).begins_with(IngameScreen::MOVEMENT_CURSOR) && to_string(line).length() > 1) {
            heads.append(to_string(line).substr(1).strip_edges());
        }
    }
    return " "_s.join(PackedStringArray(heads));
}

void TestTypedAheadKeys::test_the_buffer_keeps_ten_presses_in_order_and_no_repeats() {
    Ref<TypedAheadKeys> keys = make<TypedAheadKeys>();
    keys->push(_key(KEY_UP, true));
    assert_true(keys->is_empty(), "eine Wiederholung ist kein Tastendruck"_s);
    for (Int i = 0; i < 12; ++i) {
        keys->push(_key(KEY_A + i));
    }
    assert_eq(keys->size(), TypedAheadKeys::CAPACITY);
    assert_eq(keys->take()->keycode, KEY_A);
    assert_eq(keys->take()->keycode, KEY_B);
}

void TestTypedAheadKeys::test_keys_typed_during_the_gallop_run_afterwards() {
    Ref<Node> scene = _load("world"_s);
    set_prop(scene, "search_dot_delay_scale"_s, 0.0);
    Int turns = _game_state()->turn_counter_state->turns;
    set_prop(scene, "_is_galloping"_s, true);
    scene->_unhandled_input(_key(KEY_X));
    scene->_unhandled_input(_key(KEY_SPACE));
    assert_eq(_game_state()->turn_counter_state->turns, turns, "waehrend des Galopps geschieht nichts"_s);
    set_prop(scene, "_is_galloping"_s, false);
    invoke(scene, "_replay_typed_keys"_s);
    assert_eq(_game_state()->turn_counter_state->turns, turns + 2, "beide Tasten wirken danach"_s);
    assert_eq(_heads(scene), "WIE BITTE..? WARTEN..."_s, "in der getippten Reihenfolge"_s);
}

// Z. 58 `POKE198,0`.
void TestTypedAheadKeys::test_an_ambush_empties_the_buffer() {
    Ref<Node> scene = _load("world"_s);
    set_prop(scene, "_is_searching"_s, true);
    scene->_unhandled_input(_key(KEY_X));
    set_prop(scene, "_is_searching"_s, false);
    set_prop(scene, "_is_transitioning"_s, true);
    invoke(scene, "_replay_typed_keys"_s);
    assert_true(invoke(prop(scene, "_typed_keys"_s), "is_empty"_s).to<bool>());
}

void TestTypedAheadKeys::test_keys_typed_during_a_town_search_run_afterwards() {
    Ref<Node> scene = _load("trisdic"_s);
    set_prop(scene, "search_dot_delay_seconds"_s, 0.0);
    set_prop(scene, "_is_searching"_s, true);
    scene->_unhandled_input(_key(KEY_X));
    assert_eq(_heads(scene), ""_s, "waehrend der Suchpunkte geschieht nichts"_s);
    set_prop(scene, "_is_searching"_s, false);
    invoke(scene, "_perform_search"_s);
    [&] {
        const bool part1 = _heads(scene).ends_with("WIE BITTE..?"_s);
        const String part2 = "danach wirkt die Taste: %s"_s % _heads(scene);
        return assert_true(part1, part2);
    }();
}

// Ein Befehl ohne Kamerafahrt (WARTEN) hielt den Rest der Schlange auf.
void TestTypedAheadKeys::test_a_wait_does_not_hold_up_the_dungeon_queue() {
    Ref<Node> scene = _load("schatzhoehle"_s);
    invoke(scene, "_load_and_start"_s);
    set_prop(prop(scene, "_map_data"_s), "encounter_chance_denominator"_s, 1000000);
    Ref<DungeonRuntimeState> state = _game_state()->dungeon_runtime_state;
    Int facing = state->facing;
    for (Int keycode : array_of<Int>({KEY_RIGHT, KEY_SPACE, KEY_RIGHT})) {
        scene->_unhandled_input(_key(keycode));
    }
    assert_eq(invoke(prop(scene, "_typed_keys"_s), "size"_s), 2);
    invoke(prop(prop(scene, "_dungeon_view"_s), "camera_controller"_s), "_on_animation_finished"_s);
    assert_eq(state->facing, DungeonRuntimeState::turn_right(DungeonRuntimeState::turn_right(facing)));
    assert_true(invoke(prop(scene, "_typed_keys"_s), "is_empty"_s).to<bool>());
}

static const ClassBinder<TestTypedAheadKeys> binder_TestTypedAheadKeys(
    "TestTypedAheadKeys", "res://tests/test_typed_ahead_keys.gd", [](ClassInfo& c) {
        c.test(
            "test_the_buffer_keeps_ten_presses_in_order_and_no_repeats",
            &TestTypedAheadKeys::test_the_buffer_keeps_ten_presses_in_order_and_no_repeats);
        c.test("test_keys_typed_during_the_gallop_run_afterwards", &TestTypedAheadKeys::test_keys_typed_during_the_gallop_run_afterwards);
        c.test("test_an_ambush_empties_the_buffer", &TestTypedAheadKeys::test_an_ambush_empties_the_buffer);
        c.test(
            "test_keys_typed_during_a_town_search_run_afterwards",
            &TestTypedAheadKeys::test_keys_typed_during_a_town_search_run_afterwards);
        c.test("test_a_wait_does_not_hold_up_the_dungeon_queue", &TestTypedAheadKeys::test_a_wait_does_not_hold_up_the_dungeon_queue);
    });

}  // namespace ddd
