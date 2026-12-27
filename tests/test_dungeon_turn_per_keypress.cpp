// Uebersetzt aus tests/test_dungeon_turn_per_keypress.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_turn_processor.h"
#include "game/world/world_turn_processor.h"

namespace ddd {

// Im 3D-Dungeon endet -- genau wie auf der Weltkarte -- **jeder**
// Tastendruck der Hauptschleife auf einem Ruecksprung zum Rundenkopf
// (`GOTO100` statt `GOTO4`). Belege aus `ddd.twnm.prg`/`ddd.twnp.prg`:
//
//   Z. 136 W  GOSUB3000  Waffe        Z. 143 K  GOTO900   Klettern
//   Z. 137 E  GOTO800    Fackel       Z. 144 B  GOTO5300  BENUTZE
//   Z. 138 R  GOSUB3100  Ruestung     Z. 148 S  GOTO6000  SUCHEN
//   Z. 140 Z  GOSUB4000  Zauber       Z. 199    "WIE BITTE..?"
//   Z. 142 I  GOSUB14000 Inventur     Z. 200    "WARTEN..."
//
// Alle diese Ziele enden auf `GOTO100` (z. B. Z. 812, Z. 6099, Z. 5626,
// Z. 5212/5224/5233), ebenso die Bewegung selbst (Z. 250).
//
// Gezaehlt wird `WorldTurnProcessor.turn_count`, den der Rundenkopf bei
// jedem Durchlauf erhoeht.
class TestDungeonTurnPerKeypress : public McpTestSuite {
    DDD_CLASS(TestDungeonTurnPerKeypress, McpTestSuite)
public:
    static constexpr Int NO_RANDOM_EVENT_DENOMINATOR = Int(1) << 30;

    Ref<GameStateData> _created_game_state;
    Ref<Node> _created_scene;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<Node> _load_scene();
    void teardown() override;
    Int _turn_count(Ref<Node> ctrl);
    void _send_key(Ref<Node> ctrl, Int keycode);
    Ref<Node> _prepare();
    void _assert_one_turn(Int keycode, String label);
    void test_an_unknown_key_draws_a_turn();
    void test_the_torch_key_draws_a_turn();
    void test_waiting_draws_a_turn();
    void test_the_inventory_costs_exactly_one_turn_however_long_it_was_open();
    void test_a_turn_in_place_draws_exactly_one_turn();
    void test_the_weapon_key_draws_its_turn_only_after_the_letter();
    void test_the_armor_key_draws_its_turn_only_after_the_letter();
    void test_the_search_key_draws_a_turn();
};

String TestDungeonTurnPerKeypress::suite_name() {
    return "dungeon_turn_per_keypress"_s;
}

Ref<SceneTree> TestDungeonTurnPerKeypress::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestDungeonTurnPerKeypress::_game_state() {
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

// Wie in test_dungeon_3d_controller: `_ready()` ueberspringt
// `_load_and_start()` im Editor, deshalb explizit nachholen. Begegnungs- und
// Fallenwuerfel werden stillgelegt -- diese Suite zaehlt Zuege, sie prueft
// keine Zufallsereignisse (siehe [[feedback_dungeon_suite_flake_in_full_run]]).
Ref<Node> TestDungeonTurnPerKeypress::_load_scene() {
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
    invoke(scene, "_load_and_start"_s);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260811);
    set_prop(scene, "_rng"_s, rng);
    Ref<DungeonMapData> map_data = prop(scene, "_map_data"_s).to<DungeonMapData>();
    assert_true(map_data != nullptr, "Kartendaten muessen nach _load_and_start() vorliegen"_s);
    map_data->encounter_chance_denominator = NO_RANDOM_EVENT_DENOMINATOR;
    map_data->trap_chance_denominator = NO_RANDOM_EVENT_DENOMINATOR;
    return scene;
}

void TestDungeonTurnPerKeypress::teardown() {
    if (_created_scene != nullptr) {
        _created_scene->queue_free();
        _created_scene = nullptr;
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Int TestDungeonTurnPerKeypress::_turn_count(Ref<Node> ctrl) {
    Ref<DungeonTurnProcessor> processor = prop(ctrl, "_turn_processor"_s).to<DungeonTurnProcessor>();
    return processor->_world_turn_processor->get_turn_count();
}

void TestDungeonTurnPerKeypress::_send_key(Ref<Node> ctrl, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->physical_keycode = keycode;
    event->pressed = true;
    ctrl->_unhandled_input(event);
}

Ref<Node> TestDungeonTurnPerKeypress::_prepare() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    Ref<Node> ctrl = _load_scene();
    // Ein satter, ungiftiger Charakter -- sonst wuerfeln Gift und Hunger in
    // die Zaehlung hinein (siehe [[feedback_the_default_character_starves]]).
    gs->character->food = 99;
    gs->character->poison_level = 0;
    gs->character->vitality = gs->character->vitality_max;
    return ctrl;
}

void TestDungeonTurnPerKeypress::_assert_one_turn(Int keycode, String label) {
    Ref<Node> ctrl = _prepare();
    Int before = _turn_count(ctrl);
    _send_key(ctrl, keycode);
    assert_eq(_turn_count(ctrl), before + 1, "%s muss genau eine Runde ziehen"_s % label);
    teardown();
}

// Z. 199 `PRINT"WIE BITTE..?":GOTO100`.
void TestDungeonTurnPerKeypress::test_an_unknown_key_draws_a_turn() {
    _assert_one_turn(KEY_X, "Eine unbekannte Taste"_s);
}

// Z. 137 -> Z. 812 `GOSUB300:GOTO100`.
void TestDungeonTurnPerKeypress::test_the_torch_key_draws_a_turn() {
    _assert_one_turn(KEY_E, "Die Fackeltaste"_s);
}

// Z. 200, der bereits vorher richtige Fall -- als Gegenprobe, dass die
// Zaehlung ueberhaupt misst.
void TestDungeonTurnPerKeypress::test_waiting_draws_a_turn() {
    _assert_one_turn(KEY_SPACE, "Die Wartetaste"_s);
}

// Z. 142 -> Z. 14182 `GOTO11110` -> Rundenkopf. Wie auf der Weltkarte kostet
// das Blaettern nichts und das Schliessen genau eine Runde.
void TestDungeonTurnPerKeypress::test_the_inventory_costs_exactly_one_turn_however_long_it_was_open() {
    Ref<Node> ctrl = _prepare();
    Int before = _turn_count(ctrl);
    _send_key(ctrl, KEY_I);
    Int pages = 0;
    while (prop(ctrl, "_inventory_overview_menu"_s) != nullptr && truthy(prop(prop(ctrl, "_inventory_overview_menu"_s), "is_open"_s))) {
        assert_eq(_turn_count(ctrl), before, "das offene Inventar zieht keine Runde"_s);
        _send_key(ctrl, KEY_I);
        pages += 1;
    }
    assert_true(pages > 1, "der Test muss wirklich mehrere Seiten durchblaettern"_s);
    assert_eq(_turn_count(ctrl), before + 1);
    teardown();
}

// Gegenprobe zur Bewegung: sie zog schon vorher eine Runde, und zwar genau
// eine (Z. 250).
void TestDungeonTurnPerKeypress::test_a_turn_in_place_draws_exactly_one_turn() {
    _assert_one_turn(KEY_LEFT, "Eine Drehung"_s);
}

// Z. 136 `IFU$="W"THENGOSUB3000:GOTO100` -- das Unterprogramm wartet auf
// seinen Buchstaben (Z. 3010), die Runde faellt erst nach dem RETURN an.
void TestDungeonTurnPerKeypress::test_the_weapon_key_draws_its_turn_only_after_the_letter() {
    Ref<Node> ctrl = _prepare();
    Int before = _turn_count(ctrl);
    _send_key(ctrl, KEY_W);
    assert_eq(_turn_count(ctrl), before, "der offene Waffenprompt zieht noch keine Runde"_s);
    _send_key(ctrl, KEY_A);
    assert_eq(_turn_count(ctrl), before + 1, "der Waffenwechsel zieht genau eine Runde"_s);
    teardown();
}

// Z. 138 `IFU$="R"THENGOSUB3100:GOTO100`, gleiche Bauform.
void TestDungeonTurnPerKeypress::test_the_armor_key_draws_its_turn_only_after_the_letter() {
    Ref<Node> ctrl = _prepare();
    Int before = _turn_count(ctrl);
    _send_key(ctrl, KEY_R);
    assert_eq(_turn_count(ctrl), before, "der offene Ruestungsprompt zieht noch keine Runde"_s);
    _send_key(ctrl, KEY_A);
    assert_eq(_turn_count(ctrl), before + 1, "der Ruestungswechsel zieht genau eine Runde"_s);
    teardown();
}

// Z. 148 `IFU$="S"GOTO6000` -- SUCHEN hat seit dem 2026-08-11 wieder seine
// Originaltaste (vorher war `S` die 180-Grad-Drehung der WASD-Belegung).
void TestDungeonTurnPerKeypress::test_the_search_key_draws_a_turn() {
    _assert_one_turn(KEY_S, "Die Suchtaste"_s);
}

static const ClassBinder<TestDungeonTurnPerKeypress> binder_TestDungeonTurnPerKeypress(
    "TestDungeonTurnPerKeypress", "res://tests/test_dungeon_turn_per_keypress.gd", [](ClassInfo& c) {
        c.test("test_an_unknown_key_draws_a_turn", &TestDungeonTurnPerKeypress::test_an_unknown_key_draws_a_turn);
        c.test("test_the_torch_key_draws_a_turn", &TestDungeonTurnPerKeypress::test_the_torch_key_draws_a_turn);
        c.test("test_waiting_draws_a_turn", &TestDungeonTurnPerKeypress::test_waiting_draws_a_turn);
        c.test(
            "test_the_inventory_costs_exactly_one_turn_however_long_it_was_open",
            &TestDungeonTurnPerKeypress::test_the_inventory_costs_exactly_one_turn_however_long_it_was_open);
        c.test("test_a_turn_in_place_draws_exactly_one_turn", &TestDungeonTurnPerKeypress::test_a_turn_in_place_draws_exactly_one_turn);
        c.test(
            "test_the_weapon_key_draws_its_turn_only_after_the_letter",
            &TestDungeonTurnPerKeypress::test_the_weapon_key_draws_its_turn_only_after_the_letter);
        c.test(
            "test_the_armor_key_draws_its_turn_only_after_the_letter",
            &TestDungeonTurnPerKeypress::test_the_armor_key_draws_its_turn_only_after_the_letter);
        c.test("test_the_search_key_draws_a_turn", &TestDungeonTurnPerKeypress::test_the_search_key_draws_a_turn);
    });

}  // namespace ddd
