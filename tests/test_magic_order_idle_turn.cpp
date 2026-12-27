// Uebersetzt aus tests/test_magic_order_idle_turn.gd
#include "tests/suite.h"

#include "game/core/game_state.h"
#include "game/magic_orders/magic_order_controller.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"
#include "game/world/turn_counter_state.h"

namespace ddd {

// Der Leerlaufzähler und die drei zugkostenden Antworten der Magierorden
// (`ddd.twnk.prg`/`ddd.twnl.prg`, Abweichung Nr. 97):
//
//     100 POKE2,X:POKE182,Y:SYS6052:SYS4482:SYS4537:SYS4361:SYS5440:SYS5681
//     105 PRINT"{05}@{C7}{9D}";:Z=0:IFY=37GOTO3300
//     110 Z=Z+1:IFZ>299GOTO200
//     120 GETU$:IFU$=""GOTO110
//     122 IFU$=" "GOTO200
//     190 PRINT"WIE BITTE..?{13}":GOTO100
//     191 SYS5681:PRINT"MACH DAS":SYS5681:PRINT"DRAUSSEN!{13}":GOTO100
//     200 PRINT"WARTEN...{13}":GOTO100
//
// Wortgleich mit den Städten und der Druidenhütte. Im Port fehlte hier
// beides: der Zeitablauf ganz, und die drei `GOTO100`-Antworten zogen
// keinen Zug (`SYS5440` steht in Z. 100).
class TestMagicOrderIdleTurn : public McpTestSuite {
    DDD_CLASS(TestMagicOrderIdleTurn, McpTestSuite)
public:
    inline static const String SCENE_PATH = "res://scenes/magic_orders/white_circle_temple.tscn"_s;

    Ref<GameStateData> _created_game_state;
    Ref<Node> _created_scene;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    Ref<Node> _load_temple();
    void teardown() override;
    void _press(Ref<Node> scene, Int keycode);
    String _message_text(Ref<Node> scene);
    void test_the_idle_timer_waits_by_itself();
    void test_the_idle_timer_does_not_fire_early();
    void test_the_space_key_waits_and_costs_a_turn();
    void test_an_unknown_key_costs_a_turn();
    void test_the_blocked_equipment_keys_cost_a_turn();
    void test_the_talk_direction_never_times_out();
};

String TestMagicOrderIdleTurn::suite_name() {
    return "magic_order_idle_turn"_s;
}

Ref<SceneTree> TestMagicOrderIdleTurn::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestMagicOrderIdleTurn::_game_state() {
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

Ref<GameStateData> TestMagicOrderIdleTurn::_reset_state() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    return state;
}

// CACHE_MODE_IGNORE_DEEP: sonst misst die Suite die Vorgängerfassung des
// Controllers (siehe test_city_unknown_key.gd, gleiche Begründung).
Ref<Node> TestMagicOrderIdleTurn::_load_temple() {
    Ref<PackedScene> packed = cast<PackedScene>(ResourceLoader::load(SCENE_PATH, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "white_circle_temple.tscn konnte nicht geladen werden"_s);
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
    _created_scene = scene;
    return scene;
}

void TestMagicOrderIdleTurn::teardown() {
    if (_created_scene != nullptr) {
        _created_scene->queue_free();
        _created_scene = nullptr;
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

void TestMagicOrderIdleTurn::_press(Ref<Node> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    scene->_unhandled_input(event);
}

String TestMagicOrderIdleTurn::_message_text(Ref<Node> scene) {
    Ref<IngameScreen> screen = invoke(scene, "get_ingame_screen"_s).to<IngameScreen>();
    assert_true(screen != nullptr, "IngameScreen fehlt"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    assert_true(label != nullptr, "MessageLabel fehlt"_s);
    return label->text.replace("\n"_s, ""_s);
}

// Z. 110 -> 200: der Zeitablauf schreibt dieselbe Zeile wie die Leertaste.
void TestMagicOrderIdleTurn::test_the_idle_timer_waits_by_itself() {
    Ref<GameStateData> state = _reset_state();
    Ref<Node> scene = _load_temple();
    Int turn_before = state->turn_counter_state->turns;
    invoke(scene, "_advance_round_timer"_s, 0.0);
    invoke(scene, "_advance_round_timer"_s, MagicOrderController::IDLE_WAIT_SECONDS + 0.1);
    assert_true(_message_text(scene).contains("WARTEN..."_s), "Z. 200"_s);
    assert_eq(state->turn_counter_state->turns, turn_before + 1, "Z. 200 endet auf GOTO100"_s);
}

// Bewegliches Prüfmaß: kurz vor Ablauf passiert nichts.
void TestMagicOrderIdleTurn::test_the_idle_timer_does_not_fire_early() {
    Ref<GameStateData> state = _reset_state();
    Ref<Node> scene = _load_temple();
    Int turn_before = state->turn_counter_state->turns;
    invoke(scene, "_advance_round_timer"_s, 0.0);
    invoke(scene, "_advance_round_timer"_s, MagicOrderController::IDLE_WAIT_SECONDS - 0.5);
    assert_false(_message_text(scene).contains("WARTEN..."_s), "vor Ablauf keine Meldung"_s);
    assert_eq(state->turn_counter_state->turns, turn_before, "und kein Zug"_s);
}

// Z. 122 -> 200: die Leertaste nimmt denselben Weg.
void TestMagicOrderIdleTurn::test_the_space_key_waits_and_costs_a_turn() {
    Ref<GameStateData> state = _reset_state();
    Ref<Node> scene = _load_temple();
    Int turn_before = state->turn_counter_state->turns;
    _press(scene, KEY_SPACE);
    assert_true(_message_text(scene).contains("WARTEN..."_s));
    assert_eq(state->turn_counter_state->turns, turn_before + 1);
}

// Z. 190 -> GOTO100.
void TestMagicOrderIdleTurn::test_an_unknown_key_costs_a_turn() {
    Ref<GameStateData> state = _reset_state();
    Ref<Node> scene = _load_temple();
    Int turn_before = state->turn_counter_state->turns;
    _press(scene, KEY_X);
    assert_true(_message_text(scene).contains("WIE BITTE..?"_s));
    assert_eq(state->turn_counter_state->turns, turn_before + 1, "Z. 190 springt auf den Rundenkopf"_s);
}

// Z. 129-131 -> 191 -> GOTO100.
void TestMagicOrderIdleTurn::test_the_blocked_equipment_keys_cost_a_turn() {
    Dictionary expected = dict({{KEY_W, "WAFFE"_s}, {KEY_R, "RÜSTUNG"_s}, {KEY_I, "INVENTUR"_s}});
    for (Variant keycode : expected.keys()) {
        Ref<GameStateData> state = _reset_state();
        Ref<Node> scene = _load_temple();
        Int turn_before = state->turn_counter_state->turns;
        _press(scene, to_int(keycode));
        String text = _message_text(scene);
        assert_true(text.contains(to_string(expected[keycode])), "Z. 129-131 nennen die Aktion"_s);
        assert_true(text.contains("MACH DAS"_s), "Z. 191 lehnt sie ab"_s);
        assert_eq(state->turn_counter_state->turns, turn_before + 1, "Z. 191 endet auf GOTO100"_s);
        scene->queue_free();
        _created_scene = nullptr;
    }
}

// Die Richtungsabfrage hinter `K` zählt NICHT mit -- Z. 252 springt auf
// sich selbst, `Z>499` ist unerreichbar (dieselbe Bauform wie in den
// Städten, siehe test_city_unknown_key.gd).
void TestMagicOrderIdleTurn::test_the_talk_direction_never_times_out() {
    Ref<GameStateData> state = _reset_state();
    Ref<Node> scene = _load_temple();
    _press(scene, KEY_K);
    assert_eq(invoke(scene, "get_input_mode"_s), MagicOrderController::InputMode::AWAITING_TALK_DIRECTION);
    Int turn_before = state->turn_counter_state->turns;
    invoke(scene, "_advance_round_timer"_s, 0.0);
    for (Int _i = 0; _i < 20; ++_i) {
        invoke(scene, "_advance_round_timer"_s, MagicOrderController::IDLE_WAIT_SECONDS);
    }
    assert_eq(invoke(scene, "get_input_mode"_s), MagicOrderController::InputMode::AWAITING_TALK_DIRECTION, "die Abfrage steht weiterhin"_s);
    assert_eq(state->turn_counter_state->turns, turn_before, "ohne Taste vergeht kein Zug"_s);
}

static const ClassBinder<TestMagicOrderIdleTurn> binder_TestMagicOrderIdleTurn(
    "TestMagicOrderIdleTurn", "res://tests/test_magic_order_idle_turn.gd", [](ClassInfo& c) {
        c.test("test_the_idle_timer_waits_by_itself", &TestMagicOrderIdleTurn::test_the_idle_timer_waits_by_itself);
        c.test("test_the_idle_timer_does_not_fire_early", &TestMagicOrderIdleTurn::test_the_idle_timer_does_not_fire_early);
        c.test("test_the_space_key_waits_and_costs_a_turn", &TestMagicOrderIdleTurn::test_the_space_key_waits_and_costs_a_turn);
        c.test("test_an_unknown_key_costs_a_turn", &TestMagicOrderIdleTurn::test_an_unknown_key_costs_a_turn);
        c.test("test_the_blocked_equipment_keys_cost_a_turn", &TestMagicOrderIdleTurn::test_the_blocked_equipment_keys_cost_a_turn);
        c.test("test_the_talk_direction_never_times_out", &TestMagicOrderIdleTurn::test_the_talk_direction_never_times_out);
    });

}  // namespace ddd
