// Uebersetzt aus tests/test_key_release_is_not_a_keypress.gd
#include "tests/suite.h"

#include "game/core/game_state.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"
#include "game/world/turn_counter_state.h"

namespace ddd {

// Ein Loslass-Ereignis ist kein Tastendruck (Abweichung Nr. 225).
//
// Gemeldet vom Auftraggeber am 2026-08-28: "in der huette vom druiden hat
// jede bewegung mit cursor noch die ausgabe 'wie bitte?' ausgeloest. glaub
// in anderen staedten auch."
//
// Ursache: `_unhandled_input()` bekommt zu JEDEM Tastendruck ZWEI
// Ereignisse -- `pressed = true` und `pressed = false`. Die einzelnen
// Pruefungen (`_is_talk_input()`, `_is_wait_input()`,
// `_direction_from_input()`) verwerfen das Loslassen korrekt, aber der
// Verteiler hatte keinen eigenen Waechter. Also fiel das Loslassen durch
// alle Zweige hindurch in die Sammelantwort von Z. 190.
//
// Das Original kann diesen Fall gar nicht kennen: `GETU$` (Z. 120) liest
// einen Tastaturpuffer, kein Ereignis. Es gibt dort nur den Druck.
//
// **Der Zugverbrauch macht daraus mehr als eine Meldung.** In den Staedten
// und den Magierorden zieht die Sammelantwort einen Zug (Z. 190
// `GOTO100`, Rundenkopf). Jeder Tastendruck kostete deshalb ZWEI Zuege:
// die NPCs zogen doppelt, der Zugzaehler lief doppelt, und Gift, Hunger
// und Begegnungswuerfe kamen doppelt so oft wie im Original.
//
// `WorldMapView` hatte den Waechter von Anfang an, mit genau dieser
// Begruendung im Kommentar ("Mausereignisse und Loslass-Ereignisse
// erreichen die Original-Schleife gar nicht"). Dieselbe Originalregel war
// also an einer Stelle richtig und an dreien falsch umgesetzt -- die
// Gattung aus [[feedback_two_implementations_of_one_original_rule_drift_apart]].
//
// Diese Suite prueft alle drei Orte gemeinsam, damit ein vierter Ort den
// Fehler nicht neu erfinden kann. Die Szenen werden mit
// `CACHE_MODE_IGNORE_DEEP` geladen (siehe test_city_unknown_key.gd).
class TestKeyReleaseIsNotAKeypress : public McpTestSuite {
    DDD_CLASS(TestKeyReleaseIsNotAKeypress, McpTestSuite)
public:
    static const Dictionary& SCENES();

    Ref<GameStateData> _created_game_state;
    TypedArray<Ref<Node>> _created_scenes;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<Node> _load(String path);
    void teardown() override;
    void _release(Ref<Node> scene, Int keycode);
    void _mouse_motion(Ref<Node> scene);
    String _message_text(Ref<Node> scene);
    void test_releasing_a_direction_key_says_nothing();
    void test_releasing_any_key_says_nothing();
    void test_releasing_a_key_costs_no_turn();
    void test_mouse_motion_says_nothing_and_costs_no_turn();
    void test_a_real_keypress_still_answers();
};

const Dictionary& TestKeyReleaseIsNotAKeypress::SCENES() {
    static const Dictionary value = dict(
        {{"Stadt (Trisdic)"_s, "res://scenes/cities/trisdic.tscn"_s},
         {"Druidenhuette"_s, "res://scenes/locations/druid_cottage.tscn"_s},
         {"Magierorden (Weisser Zirkel)"_s, "res://scenes/magic_orders/white_circle_temple.tscn"_s}});
    return value;
}

String TestKeyReleaseIsNotAKeypress::suite_name() {
    return "key_release_is_not_a_keypress"_s;
}

Ref<SceneTree> TestKeyReleaseIsNotAKeypress::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestKeyReleaseIsNotAKeypress::_game_state() {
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

Ref<Node> TestKeyReleaseIsNotAKeypress::_load(String path) {
    Ref<PackedScene> packed = cast<PackedScene>(ResourceLoader::load(path, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "%s konnte nicht geladen werden"_s % path);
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
    _created_scenes.append(scene);
    return scene;
}

void TestKeyReleaseIsNotAKeypress::teardown() {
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

void TestKeyReleaseIsNotAKeypress::_release(Ref<Node> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = false;
    scene->_unhandled_input(event);
}

void TestKeyReleaseIsNotAKeypress::_mouse_motion(Ref<Node> scene) {
    scene->_unhandled_input(make<InputEventMouseMotion>());
}

String TestKeyReleaseIsNotAKeypress::_message_text(Ref<Node> scene) {
    Ref<IngameScreen> screen = invoke(scene, "get_ingame_screen"_s).to<IngameScreen>();
    assert_true(screen != nullptr, "IngameScreen fehlt"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    assert_true(label != nullptr, "MessageLabel fehlt"_s);
    return label->text.replace("\n"_s, ""_s);
}

// Der gemeldete Fall: die vier Richtungstasten. Beim Loslassen darf keine
// Sammelantwort erscheinen.
void TestKeyReleaseIsNotAKeypress::test_releasing_a_direction_key_says_nothing() {
    for (String label : each<String>(SCENES().keys())) {
        Ref<GameStateData> state = _game_state();
        state->reset_for_tests();
        state->begin_new_game();
        Ref<Node> scene = _load(SCENES()[label].to<String>());
        for (Int keycode : array_of<Int>({KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT})) {
            _release(scene, keycode);
        }
        assert_false(_message_text(scene).contains("WIE BITTE"_s), "%s: das Loslassen einer Richtungstaste hat geantwortet"_s % label);
    }
}

// Und auch keine andere Taste -- der Fehler haengt nicht an der Richtung,
// sondern am fehlenden Waechter.
void TestKeyReleaseIsNotAKeypress::test_releasing_any_key_says_nothing() {
    for (String label : each<String>(SCENES().keys())) {
        Ref<GameStateData> state = _game_state();
        state->reset_for_tests();
        state->begin_new_game();
        Ref<Node> scene = _load(SCENES()[label].to<String>());
        for (Int keycode : array_of<Int>({KEY_X, KEY_K, KEY_SPACE, KEY_I})) {
            _release(scene, keycode);
        }
        assert_false(_message_text(scene).contains("WIE BITTE"_s), "%s: das Loslassen einer beliebigen Taste hat geantwortet"_s % label);
    }
}

// Der eigentliche Schaden: die Sammelantwort zieht einen Zug. Ein
// Loslassen darf keinen ziehen, sonst kostet jeder Tastendruck zwei.
void TestKeyReleaseIsNotAKeypress::test_releasing_a_key_costs_no_turn() {
    for (String label : each<String>(SCENES().keys())) {
        Ref<GameStateData> state = _game_state();
        state->reset_for_tests();
        state->begin_new_game();
        Ref<Node> scene = _load(SCENES()[label].to<String>());
        Int turns_before = state->turn_counter_state->turns;
        for (Int keycode : array_of<Int>({KEY_UP, KEY_X, KEY_K})) {
            _release(scene, keycode);
        }
        assert_eq(state->turn_counter_state->turns, turns_before, "%s: ein Loslassen hat einen Zug gezogen"_s % label);
    }
}

// Mausbewegungen erreichen `_unhandled_input()` genauso. Das Original
// liest einen Tastaturpuffer und kann sie gar nicht sehen.
void TestKeyReleaseIsNotAKeypress::test_mouse_motion_says_nothing_and_costs_no_turn() {
    for (String label : each<String>(SCENES().keys())) {
        Ref<GameStateData> state = _game_state();
        state->reset_for_tests();
        state->begin_new_game();
        Ref<Node> scene = _load(SCENES()[label].to<String>());
        Int turns_before = state->turn_counter_state->turns;
        _mouse_motion(scene);
        _mouse_motion(scene);
        assert_false(_message_text(scene).contains("WIE BITTE"_s), "%s: eine Mausbewegung hat geantwortet"_s % label);
        assert_eq(state->turn_counter_state->turns, turns_before, "%s: eine Mausbewegung hat einen Zug gezogen"_s % label);
    }
}

// Das bewegliche Prüfmaß: der Druck muss weiterhin antworten. Ohne diesen
// Test bliebe die Suite auch dann gruen, wenn jemand die Sammelantwort
// ganz entfernt.
void TestKeyReleaseIsNotAKeypress::test_a_real_keypress_still_answers() {
    for (String label : each<String>(SCENES().keys())) {
        Ref<GameStateData> state = _game_state();
        state->reset_for_tests();
        state->begin_new_game();
        Ref<Node> scene = _load(SCENES()[label].to<String>());
        Ref<InputEventKey> event = make<InputEventKey>();
        event->keycode = KEY_X;
        event->physical_keycode = KEY_X;
        event->pressed = true;
        scene->_unhandled_input(event);
        assert_true(_message_text(scene).contains("WIE BITTE"_s), "%s: der echte Tastendruck antwortet nicht mehr"_s % label);
    }
}

static const ClassBinder<TestKeyReleaseIsNotAKeypress> binder_TestKeyReleaseIsNotAKeypress(
    "TestKeyReleaseIsNotAKeypress", "res://tests/test_key_release_is_not_a_keypress.gd", [](ClassInfo& c) {
        c.test("test_releasing_a_direction_key_says_nothing", &TestKeyReleaseIsNotAKeypress::test_releasing_a_direction_key_says_nothing);
        c.test("test_releasing_any_key_says_nothing", &TestKeyReleaseIsNotAKeypress::test_releasing_any_key_says_nothing);
        c.test("test_releasing_a_key_costs_no_turn", &TestKeyReleaseIsNotAKeypress::test_releasing_a_key_costs_no_turn);
        c.test(
            "test_mouse_motion_says_nothing_and_costs_no_turn",
            &TestKeyReleaseIsNotAKeypress::test_mouse_motion_says_nothing_and_costs_no_turn);
        c.test("test_a_real_keypress_still_answers", &TestKeyReleaseIsNotAKeypress::test_a_real_keypress_still_answers);
    });

}  // namespace ddd
