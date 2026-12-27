// Uebersetzt aus tests/test_world_position_reading.gd
#include "tests/suite.h"

#include "game/core/game_state.h"
#include "game/map/world_map_view.h"
#include "game/map/world_player.h"
#include "game/quests/game_flag_state.h"
#include "game/savegame/save_game_operation_result.h"
#include "game/savegame/save_game_repository.h"
#include "game/savegame/save_load_controller.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"
#include "game/world/world_encounter_roller.h"
#include "game/world/world_position_reading.h"
#include "game/world/world_turn_processor.h"

namespace ddd {

// Positionsbestimmung mit dem Sextanten (Original-Taste `P`,
// DDD-Quellcode.bas Z. 28 und 424-425).
//
// Das Original nennt die Koordinate nicht in Zahlen, sondern als
// "<Buchstabe>° <Buchstabe>'": auf den Rohwert kommen 12, das Ergebnis
// wird durch 16 geteilt, Quotient und Rest werden als Buchstaben ab `A`
// ausgegeben.
class TestWorldPositionReading : public McpTestSuite {
    DDD_CLASS(TestWorldPositionReading, McpTestSuite)
public:
    static const String& SEXTANT_FLAG();

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup(Ref<WorldMapView> scene = nullptr);
    Ref<WorldMapView> _load_world_scene();
    void _press_key(Ref<WorldMapView> scene, Int keycode);
    String _message_text(Ref<WorldMapView> scene);
    void test_axis_formula_matches_the_original();
    void test_the_x_axis_is_converted_to_the_original_peek_value();
    void test_the_eastern_edge_reads_like_the_original_ring();
    void test_formula_stays_within_the_alphabet();
    void test_four_lines_in_original_order();
    void test_p_without_the_sextant_says_wie_bitte();
    void test_p_with_the_sextant_shows_the_position();
    void test_p_costs_a_turn_but_does_not_move();
    void test_sextant_flag_survives_a_save_load_cycle();
    void test_p_lines_hang_on_the_cursor_and_the_axes_are_cyan();
    void test_p_without_the_sextant_hangs_wie_bitte_on_the_cursor();
};

const String& TestWorldPositionReading::SEXTANT_FLAG() {
    static const String value = WorldPositionReading::SEXTANT_FLAG;
    return value;
}

String TestWorldPositionReading::suite_name() {
    return "world_position_reading"_s;
}

Ref<SceneTree> TestWorldPositionReading::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestWorldPositionReading::_game_state() {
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

Ref<GameStateData> TestWorldPositionReading::_reset_state() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    return state;
}

void TestWorldPositionReading::_cleanup(Ref<WorldMapView> scene) {
    if (scene != nullptr) {
        scene->queue_free();
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<WorldMapView> TestWorldPositionReading::_load_world_scene() {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/map/world_map.tscn"_s));
    Ref<WorldMapView> scene = cast<WorldMapView>(packed_scene->instantiate());
    assert_true(scene != nullptr, "world_map.tscn hat kein WorldMapView-Skript"_s);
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
    // Seit jeder Tastendruck eine Runde zieht (siehe
    // test_world_turn_per_keypress), wuerfeln auch Menuetasten Begegnungen
    // und Gegnerbewegungen. Beide Wuerfel werden hier stillgelegt, sonst
    // haengt die Suite am Zufall (siehe
    // [[feedback_dungeon_suite_flake_in_full_run]]).
    Ref<WorldEncounterRoller> roller = make<WorldEncounterRoller>();
    Ref<RandomNumberGenerator> roller_rng = make<RandomNumberGenerator>();
    roller_rng->set_seed(7);
    roller->rng = roller_rng;
    scene->set_encounter_roller(roller);
    Ref<RandomNumberGenerator> monster_rng = make<RandomNumberGenerator>();
    monster_rng->set_seed(1);
    scene->set_monster_rng(monster_rng);
    return scene;
}

void TestWorldPositionReading::_press_key(Ref<WorldMapView> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

String TestWorldPositionReading::_message_text(Ref<WorldMapView> scene) {
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    return label->text.replace("\n"_s, " "_s);
}

// Z. 425 an der Startposition (64|89): X -> 64+12=76, 76/16=4 Rest 12
// ergibt "E° M'"; Y -> 89+12=101, 101/16=6 Rest 5 ergibt "G° F'".
void TestWorldPositionReading::test_axis_formula_matches_the_original() {
    assert_eq(WorldPositionReading::format_axis(64), "E° M'"_s);
    assert_eq(WorldPositionReading::format_axis(89), "G° F'"_s);
}

// Das bewegliche Pruefmass zu Nr. 191: dieselbe Rasterspalte muss
// dieselbe Anzeige ergeben wie der um drei groessere PEEK-Wert des
// Originals -- und eine Anzeige, die den Versatz ignoriert, muss auffallen.
// Rasterspalte 49 ist der Grenzfall, an dem sogar das Grad springt.
void TestWorldPositionReading::test_the_x_axis_is_converted_to_the_original_peek_value() {
    assert_eq(
        WorldPositionReading::format_lines(Vector2i(61, 89))[2], " LÄNGE: %s"_s % WorldPositionReading::format_axis(64),
        "Rasterspalte 61 ist im Original PEEK 64"_s);
    assert_eq(
        WorldPositionReading::format_lines(Vector2i(49, 0))[2], " LÄNGE: E° A'"_s,
        "Rasterspalte 49 = PEEK 52: hier springt das Grad, nicht nur die Minute"_s);
    assert_false(
        WorldPositionReading::format_lines(Vector2i(49, 0))[2].contains("D°"_s), "ohne Umrechnung stuende hier D° N' -- der alte Fehler"_s);
    // Die Breite hat KEINEN Versatz (`json_y = peek_y`).
    assert_eq(WorldPositionReading::format_lines(Vector2i(61, 89))[3], "BREITE: %s"_s % WorldPositionReading::format_axis(89));
}

// Nr. 526: `$C002` laeuft im Ring 0-155 -- die drei oestlichsten Portspalten
// tragen im Original die Werte 0, 1 und 2.
void TestWorldPositionReading::test_the_eastern_edge_reads_like_the_original_ring() {
    assert_eq(WorldPositionReading::format_lines(Vector2i(152, 80))[2], " LÄNGE: K° H'"_s);
    assert_eq(WorldPositionReading::format_lines(Vector2i(153, 80))[2], " LÄNGE: A° M'"_s);
    assert_eq(WorldPositionReading::format_lines(Vector2i(155, 80))[2], " LÄNGE: A° O'"_s);
    assert_eq(WorldPositionReading::format_lines(Vector2i(0, 80))[2], " LÄNGE: A° P'"_s);
}

// Der kleinste und der groesste Kartenwert bleiben im Buchstabenbereich.
void TestWorldPositionReading::test_formula_stays_within_the_alphabet() {
    assert_eq(WorldPositionReading::format_axis(0), "A° M'"_s);
    String highest = WorldPositionReading::format_axis(155);
    assert_false(highest.contains("?"_s), "Kein Ueberlauf am Kartenrand: %s"_s % highest);
}

// Z. 425 druckt vier Zeilen, die dritte mit fuehrendem Leerzeichen.
//
// **Achtung, das war bis zum 2026-08-25 der Fehler (Nr. 191):** hier stand
// `Vector2i(64, 89)` -- der Original-PEEK-Wert. `format_lines()` bekommt
// von der Aufrufstelle aber die RASTERkoordinate des Ports, und die ist um
// drei Spalten kleiner. Der Test war grün, weil er die Formel mit dem
// Originalwert fuetterte und die Verdrahtung nie beruehrte.
// Der Spielstart liegt im Raster auf (61|89) und im Original auf (64|89).
void TestWorldPositionReading::test_four_lines_in_original_order() {
    TypedArray<String> lines = WorldPositionReading::format_lines(Vector2i(61, 89));
    assert_eq(lines.size(), 4);
    assert_eq(lines[0], "POSITION"_s);
    assert_eq(lines[1], "BESTIMMEN"_s);
    assert_eq(lines[2], " LÄNGE: E° M'"_s);
    assert_eq(lines[3], "BREITE: G° F'"_s);
}

// Z. 424 `IFPEEK(49347)=.GOTO33`.
void TestWorldPositionReading::test_p_without_the_sextant_says_wie_bitte() {
    Ref<GameStateData> state = _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_P);
    assert_contains(_message_text(scene), "WIE BITTE..?"_s);
    assert_false(_message_text(scene).contains("POSITION"_s));
    _cleanup(scene);
}

// Die Position ist die RASTERkoordinate (61|89) -- der Spielstart. Im
// Original steht der Spieler dort auf PEEK 64/89, und genau das muss
// die Anzeige nennen (Nr. 191). Bis zum 2026-08-25 stand hier 64, also
// der PEEK-Wert im Rasterfeld: dadurch hob sich der fehlende Versatz
// in der Verdrahtung gegen den falschen Testwert auf, und die Suite
// war gruen, obwohl der Port drei Minuten falsch anzeigte.
void TestWorldPositionReading::test_p_with_the_sextant_shows_the_position() {
    Ref<GameStateData> state = _reset_state();
    state->game_flag_state->set_flag(SEXTANT_FLAG(), true);
    state->player_map_position = Vector2i(61, 89);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_P);
    String text = _message_text(scene);
    assert_contains(text, "POSITION"_s);
    assert_contains(text, "BESTIMMEN"_s);
    assert_contains(text, "LÄNGE: E° M'"_s);
    assert_contains(text, "BREITE: G° F'"_s);
    _cleanup(scene);
}

// KORRIGIERT 2026-08-11: hier stand "Z. 425 endet auf `GOTO4`: die Abfrage
// kostet keinen Zug". Die Zeilennummer stimmt, der Schluss war verkehrt
// herum -- `GOTO4` IST der Zug. Z. 4-8 zaehlt den Zaehler hoch (`SYS5440`)
// und wuerfelt Gift (Z. 4), Astral und Hunger (Z. 5), Nahrungsverbrauch
// (Z. 7) und Sumpfgas (Z. 8). Die Abfrage kostet also sehr wohl einen Zug --
// sie bewegt nur nicht.
void TestWorldPositionReading::test_p_costs_a_turn_but_does_not_move() {
    Ref<GameStateData> state = _reset_state();
    state->game_flag_state->set_flag(SEXTANT_FLAG(), true);
    Ref<WorldMapView> scene = _load_world_scene();
    Int turns_before = scene->get_turn_processor()->get_turn_count();
    Vector2i position_before = scene->get_player()->map_position;
    _press_key(scene, KEY_P);
    assert_eq(scene->get_turn_processor()->get_turn_count(), turns_before + 1);
    assert_eq(scene->get_player()->map_position, position_before);
    _cleanup(scene);
}

// Der Sextant gehoert in den Spielstand (Original: Teil der 209
// gespeicherten Bytes ab $C000).
void TestWorldPositionReading::test_sextant_flag_survives_a_save_load_cycle() {
    Ref<SaveLoadController> controller = make<SaveLoadController>();
    controller->repository = make<SaveGameRepository>("user://savegames_sextant_test"_s);
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->game_flag_state->set_flag(SEXTANT_FLAG(), true);
    assert_true(controller->save_game(state, "world"_s)->success);
    Ref<GameStateData> fresh_state = make<GameStateData>();
    fresh_state->begin_new_game();
    Ref<SaveLoadController> fresh_controller = make<SaveLoadController>();
    fresh_controller->repository = make<SaveGameRepository>("user://savegames_sextant_test"_s);
    assert_true(fresh_controller->load_game_into(fresh_state)->success);
    assert_true(WorldPositionReading::has_sextant(fresh_state->game_flag_state));
    state->free();
    fresh_state->free();
}

// Nr. 308b, am Original (G64) gemessen:
//
//   ▶POSITION          weiss
//   BESTIMMEN          weiss
//    LÄNGE: C& O'      cyan  (`{9F}`)
//   BREITE: J& F'      cyan
//
// Der Kopf haengt an der Cursorzeile (kein `SYS5681` vor Z. 425); der Port
// ersetzte sie und zeichnete beide Achsen weiss.
void TestWorldPositionReading::test_p_lines_hang_on_the_cursor_and_the_axes_are_cyan() {
    Ref<GameStateData> state = _reset_state();
    state->game_flag_state->set_flag(SEXTANT_FLAG(), true);
    state->player_map_position = Vector2i(61, 89);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_P);
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    TypedArray<String> lines = screen->_message_lines;
    Int at = lines.find(IngameScreen::MOVEMENT_CURSOR + "POSITION"_s);
    assert_true(at >= 0, "▶POSITION erwartet, war: %s"_s % array({lines}));
    assert_eq(lines[at + 1], "BESTIMMEN"_s, "war: %s"_s % array({lines}));
    assert_eq(
        screen->_message_line_colors[at + 2], IngameScreen::CYAN_MESSAGE_COLOR(),
        "LÄNGE cyan, war: %s"_s % array({screen->_message_line_colors[at + 2]}));
    assert_eq(
        screen->_message_line_colors[at + 3], IngameScreen::CYAN_MESSAGE_COLOR(),
        "BREITE cyan, war: %s"_s % array({screen->_message_line_colors[at + 3]}));
    _cleanup(scene);
}

// Nr. 308b, am Original gemessen: ohne Sextant `▶WIE BITTE..?` an der Cursorzeile.
void TestWorldPositionReading::test_p_without_the_sextant_hangs_wie_bitte_on_the_cursor() {
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_P);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    assert_true(
        lines.has(IngameScreen::MOVEMENT_CURSOR + WorldMapView::UNKNOWN_COMMAND_TEXT()),
        "▶WIE BITTE..? erwartet, war: %s"_s % array({lines}));
    _cleanup(scene);
}

static const ClassBinder<TestWorldPositionReading> binder_TestWorldPositionReading(
    "TestWorldPositionReading", "res://tests/test_world_position_reading.gd", [](ClassInfo& c) {
        c.test("test_axis_formula_matches_the_original", &TestWorldPositionReading::test_axis_formula_matches_the_original);
        c.test(
            "test_the_x_axis_is_converted_to_the_original_peek_value",
            &TestWorldPositionReading::test_the_x_axis_is_converted_to_the_original_peek_value);
        c.test(
            "test_the_eastern_edge_reads_like_the_original_ring",
            &TestWorldPositionReading::test_the_eastern_edge_reads_like_the_original_ring);
        c.test("test_formula_stays_within_the_alphabet", &TestWorldPositionReading::test_formula_stays_within_the_alphabet);
        c.test("test_four_lines_in_original_order", &TestWorldPositionReading::test_four_lines_in_original_order);
        c.test("test_p_without_the_sextant_says_wie_bitte", &TestWorldPositionReading::test_p_without_the_sextant_says_wie_bitte);
        c.test("test_p_with_the_sextant_shows_the_position", &TestWorldPositionReading::test_p_with_the_sextant_shows_the_position);
        c.test("test_p_costs_a_turn_but_does_not_move", &TestWorldPositionReading::test_p_costs_a_turn_but_does_not_move);
        c.test("test_sextant_flag_survives_a_save_load_cycle", &TestWorldPositionReading::test_sextant_flag_survives_a_save_load_cycle);
        c.test(
            "test_p_lines_hang_on_the_cursor_and_the_axes_are_cyan",
            &TestWorldPositionReading::test_p_lines_hang_on_the_cursor_and_the_axes_are_cyan);
        c.test(
            "test_p_without_the_sextant_hangs_wie_bitte_on_the_cursor",
            &TestWorldPositionReading::test_p_without_the_sextant_hangs_wie_bitte_on_the_cursor);
    });

}  // namespace ddd
