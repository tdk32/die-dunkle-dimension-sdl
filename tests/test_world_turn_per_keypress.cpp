// Uebersetzt aus tests/test_world_turn_per_keypress.gd
#include "tests/suite.h"

#include "game/character/character_creation_rules.h"
#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/map/world_map_view.h"
#include "game/map/world_player.h"
#include "game/world/travel_state.h"
#include "game/world/world_encounter_roller.h"
#include "game/world/world_turn_processor.h"
#include "game/world/world_turn_result.h"

namespace ddd {

// Im Original endet **jeder** Tastendruck der Weltkarten-Hauptschleife auf
// `GOTO4` -- und Z. 4-8 ist der Zug (Gift, Hunger, Nahrungsverbrauch,
// Sumpfgas, wandernde Gegner). Der Port hat einen Zug frueher nur nach
// Schritt, "WARTEN..." und Zauber verarbeitet.
//
// Belege aus `ddd.twna.prg`, alle mit `GOTO4` am Ende:
//
//   Z. 23  W  GOSUB232   Waffe        Z. 31  _  GOSUB457   Pause
//   Z. 24  R  GOSUB247   Ruestung     Z. 33     "WIE BITTE..?"
//   Z. 25  Z  GOSUB291   Zauber       Z. 34     "WARTEN..."
//   Z. 26  I  GOSUB540   Inventur     Z. 39     "BLOCKIERT!"
//   Z. 41/42  H          Galopp       Z. 425 P  Sextant
//   Z. 439 S  Suchen                  Z. 465 Q  Speichern
//   Z. 400 B  Fehlanzeige (-> 33)     Z. 418 B  absteigen
//   Z. 423 B  aufsteigen
//
// Diese Suite zaehlt Zuege, nicht Meldungen -- der Text steht in
// test_world_turn_messages.
class TestWorldTurnPerKeypress : public McpTestSuite {
    DDD_CLASS(TestWorldTurnPerKeypress, McpTestSuite)
public:
    class CountingTurnProcessor : public WorldTurnProcessor {
        DDD_CLASS(TestWorldTurnPerKeypress::CountingTurnProcessor, WorldTurnProcessor)
    public:
        Int calls = 0;

        Ref<WorldTurnResult> process_turn(Ref<CharacterData> _character, Int _terrain_id, bool _burns_on_lava = false) override;
    };

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    void _cleanup();
    Ref<GameStateData> _reset_state();
    Array _scene();
    void _press(Ref<WorldMapView> scene, Int keycode);
    void _assert_one_turn(Int keycode, String label);
    void test_an_unknown_key_draws_a_turn();
    void test_the_gallop_key_draws_a_turn();
    void test_the_position_key_draws_a_turn();
    void test_the_catapult_key_draws_a_turn_without_a_ship();
    void test_the_takeoff_key_draws_a_turn_without_a_mount();
    void test_waiting_draws_a_turn();
    void test_a_blocked_step_draws_a_turn();
    void test_the_b_key_draws_a_turn_without_a_location();
    void test_boarding_draws_a_turn();
    void test_disembarking_draws_a_turn();
    void test_entering_a_location_draws_no_turn();
    void test_a_blocked_step_rolls_no_encounter();
};

// Zaehlt nur mit und wuerfelt nichts. Ein echter Zugprozessor wuerde
// Hunger und Gift dazwischenwerfen und die Zaehlung verrauschen (siehe
// [[feedback_dungeon_suite_flake_in_full_run]]).

String TestWorldTurnPerKeypress::suite_name() {
    return "world_turn_per_keypress"_s;
}

Ref<SceneTree> TestWorldTurnPerKeypress::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestWorldTurnPerKeypress::_game_state() {
    Ref<SceneTree> tree = _scene_tree();
    if (tree == nullptr) {
        return nullptr;
    }
    Ref<GameStateData> existing = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        return existing;
    }
    _created_game_state = make<GameStateData>();
    _created_game_state->name = "GameState"_s;
    tree->root->add_child(_created_game_state);
    return _created_game_state;
}

void TestWorldTurnPerKeypress::_cleanup() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<GameStateData> TestWorldTurnPerKeypress::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    state->begin_new_game();
    // Grasland westlich der Druidenhuette -- ringsum begehbar, kein Sumpf,
    // keine Lava.
    state->player_map_position = Vector2i(65, 89);
    state->character->food = CharacterCreationRules::START_FOOD;
    return state;
}

Array TestWorldTurnPerKeypress::_scene() {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/map/world_map.tscn"_s));
    assert_true(packed_scene != nullptr, "world_map.tscn konnte nicht geladen werden"_s);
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
    Ref<TestWorldTurnPerKeypress::CountingTurnProcessor> counter = make<TestWorldTurnPerKeypress::CountingTurnProcessor>();
    scene->set_turn_processor(counter);
    Ref<WorldEncounterRoller> roller = make<WorldEncounterRoller>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(7);
    roller->rng = rng;
    scene->set_encounter_roller(roller);
    Ref<RandomNumberGenerator> monster_rng = make<RandomNumberGenerator>();
    monster_rng->set_seed(1);
    scene->set_monster_rng(monster_rng);
    return array({scene, counter});
}

void TestWorldTurnPerKeypress::_press(Ref<WorldMapView> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

// Ein Tastendruck, eine Runde -- fuer jede Taste, die auf der Weltkarte
// bleibt.
void TestWorldTurnPerKeypress::_assert_one_turn(Int keycode, String label) {
    _reset_state();
    Array parts = _scene();
    Ref<WorldMapView> scene = parts[0].to<WorldMapView>();
    Ref<TestWorldTurnPerKeypress::CountingTurnProcessor> counter = parts[1].to<TestWorldTurnPerKeypress::CountingTurnProcessor>();
    counter->calls = 0;
    _press(scene, keycode);
    assert_eq(counter->calls, 1, "%s muss genau eine Runde ziehen"_s % label);
    scene->queue_free();
    _cleanup();
}

void TestWorldTurnPerKeypress::test_an_unknown_key_draws_a_turn() {
    // Z. 33 `PRINT"WIE BITTE..?":GOTO4`.
    _assert_one_turn(KEY_X, "Eine unbekannte Taste"_s);
}

void TestWorldTurnPerKeypress::test_the_gallop_key_draws_a_turn() {
    // Z. 40-42. Zu Fuss faellt sie in Z. 33 -- auch das ist eine Runde.
    _assert_one_turn(KEY_H, "Die Galopptaste"_s);
}

void TestWorldTurnPerKeypress::test_the_position_key_draws_a_turn() {
    // Z. 424/425. Ohne Sextant ueber Z. 33, mit Sextant direkt.
    _assert_one_turn(KEY_P, "Die Sextanttaste"_s);
}

void TestWorldTurnPerKeypress::test_the_catapult_key_draws_a_turn_without_a_ship() {
    // Z. 440 springt ohne Schiff nach Z. 33.
    _assert_one_turn(KEY_K, "Die Katapulttaste ohne Schiff"_s);
}

void TestWorldTurnPerKeypress::test_the_takeoff_key_draws_a_turn_without_a_mount() {
    // Z. 43 springt ohne Feuerechse nach Z. 33.
    _assert_one_turn(KEY_L, "Die Abflugtaste ohne Reittier"_s);
}

void TestWorldTurnPerKeypress::test_waiting_draws_a_turn() {
    // Z. 20 -> 34, der bereits vorher richtige Fall -- als Gegenprobe, dass
    // die Zaehlung ueberhaupt misst.
    _assert_one_turn(KEY_SPACE, "Die Wartetaste"_s);
}

// Z. 19 -> 35 -> 39: ein blockierter Schritt meldet "BLOCKIERT!" und endet
// auf demselben `GOTO4`. Vorher zog der Port dafuer keine Runde.
void TestWorldTurnPerKeypress::test_a_blocked_step_draws_a_turn() {
    Ref<GameStateData> state = _reset_state();
    // Ein Feld, dessen westlicher Nachbar Wasser ist -- zu Fuss gesperrt.
    state->player_map_position = Vector2i(62, 89);
    Array parts = _scene();
    Ref<WorldMapView> scene = parts[0].to<WorldMapView>();
    Ref<TestWorldTurnPerKeypress::CountingTurnProcessor> counter = parts[1].to<TestWorldTurnPerKeypress::CountingTurnProcessor>();
    counter->calls = 0;
    _press(scene, KEY_LEFT);
    assert_eq(scene->get_player()->last_move_result, WorldPlayer::RESULT_BLOCKED, "der Testaufbau muss wirklich blockieren"_s);
    assert_eq(counter->calls, 1, "auch ein blockierter Schritt zieht die Runde"_s);
    scene->queue_free();
    _cleanup();
}

// Z. 400 `PRINT"{9D}x8";:GOTO33`: ein `B` neben jeder Ortskachel loescht das
// angefangene "BETRETE " wieder und faellt in die Sammelantwort -- also
// dieselbe Runde wie jede unbekannte Taste.
void TestWorldTurnPerKeypress::test_the_b_key_draws_a_turn_without_a_location() {
    _assert_one_turn(KEY_B, "Die Ortstaste ohne Ort"_s);
}

// Z. 419-423: aufsteigen endet auf `GOTO4`.
void TestWorldTurnPerKeypress::test_boarding_draws_a_turn() {
    Ref<GameStateData> state = _reset_state();
    state->travel_state->acquire_vehicle(TravelState::Mode::HORSE, state->player_map_position);
    Array parts = _scene();
    Ref<WorldMapView> scene = parts[0].to<WorldMapView>();
    Ref<TestWorldTurnPerKeypress::CountingTurnProcessor> counter = parts[1].to<TestWorldTurnPerKeypress::CountingTurnProcessor>();
    counter->calls = 0;
    _press(scene, KEY_B);
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_BOARDED, "der Testaufbau muss wirklich aufsteigen"_s);
    assert_eq(counter->calls, 1, "Aufsteigen zieht eine Runde"_s);
    scene->queue_free();
    _cleanup();
}

// Z. 417-418: absteigen ebenso.
void TestWorldTurnPerKeypress::test_disembarking_draws_a_turn() {
    Ref<GameStateData> state = _reset_state();
    state->travel_state->acquire_vehicle(TravelState::Mode::HORSE, state->player_map_position);
    state->travel_state->board(TravelState::Mode::HORSE);
    Array parts = _scene();
    Ref<WorldMapView> scene = parts[0].to<WorldMapView>();
    Ref<TestWorldTurnPerKeypress::CountingTurnProcessor> counter = parts[1].to<TestWorldTurnPerKeypress::CountingTurnProcessor>();
    counter->calls = 0;
    _press(scene, KEY_B);
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_DISEMBARKED, "der Testaufbau muss wirklich absteigen"_s);
    assert_eq(counter->calls, 1, "Absteigen zieht eine Runde"_s);
    scene->queue_free();
    _cleanup();
}

// Gegenprobe und einzige Ausnahme: das Betreten selbst zieht KEINE Runde.
// Z. 402 wartet und laedt den Ortstreiber nach (`L"DDD.KONJ",8:`), die
// Hauptschleife wird nie wieder erreicht.
void TestWorldTurnPerKeypress::test_entering_a_location_draws_no_turn() {
    Ref<GameStateData> state = _reset_state();
    // Druidenhuette (Kachel 14), im Port als Ort implementiert.
    state->player_map_position = Vector2i(64, 89);
    Array parts = _scene();
    Ref<WorldMapView> scene = parts[0].to<WorldMapView>();
    Ref<TestWorldTurnPerKeypress::CountingTurnProcessor> counter = parts[1].to<TestWorldTurnPerKeypress::CountingTurnProcessor>();
    counter->calls = 0;
    _press(scene, KEY_B);
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_ENTERED, "der Testaufbau muss wirklich betreten"_s);
    assert_eq(counter->calls, 0, "das Betreten kehrt nie in die Hauptschleife zurueck"_s);
    scene->queue_free();
    _cleanup();
}

// Gegenprobe: ein blockierter Schritt zieht die Runde, wuerfelt aber KEINE
// Begegnung -- der Wurf haengt im Original am Schritt (Z. 583), nicht an der
// Runde.
void TestWorldTurnPerKeypress::test_a_blocked_step_rolls_no_encounter() {
    Ref<GameStateData> state = _reset_state();
    state->player_map_position = Vector2i(62, 89);
    Array parts = _scene();
    Ref<WorldMapView> scene = parts[0].to<WorldMapView>();
    _press(scene, KEY_LEFT);
    assert_false(state->has_pending_encounter(), "ohne Schritt darf kein Begegnungswurf fallen"_s);
    scene->queue_free();
    _cleanup();
}

static const ClassBinder<TestWorldTurnPerKeypress> binder_TestWorldTurnPerKeypress(
    "TestWorldTurnPerKeypress", "res://tests/test_world_turn_per_keypress.gd", [](ClassInfo& c) {
        c.test("test_an_unknown_key_draws_a_turn", &TestWorldTurnPerKeypress::test_an_unknown_key_draws_a_turn);
        c.test("test_the_gallop_key_draws_a_turn", &TestWorldTurnPerKeypress::test_the_gallop_key_draws_a_turn);
        c.test("test_the_position_key_draws_a_turn", &TestWorldTurnPerKeypress::test_the_position_key_draws_a_turn);
        c.test(
            "test_the_catapult_key_draws_a_turn_without_a_ship",
            &TestWorldTurnPerKeypress::test_the_catapult_key_draws_a_turn_without_a_ship);
        c.test(
            "test_the_takeoff_key_draws_a_turn_without_a_mount",
            &TestWorldTurnPerKeypress::test_the_takeoff_key_draws_a_turn_without_a_mount);
        c.test("test_waiting_draws_a_turn", &TestWorldTurnPerKeypress::test_waiting_draws_a_turn);
        c.test("test_a_blocked_step_draws_a_turn", &TestWorldTurnPerKeypress::test_a_blocked_step_draws_a_turn);
        c.test("test_the_b_key_draws_a_turn_without_a_location", &TestWorldTurnPerKeypress::test_the_b_key_draws_a_turn_without_a_location);
        c.test("test_boarding_draws_a_turn", &TestWorldTurnPerKeypress::test_boarding_draws_a_turn);
        c.test("test_disembarking_draws_a_turn", &TestWorldTurnPerKeypress::test_disembarking_draws_a_turn);
        c.test("test_entering_a_location_draws_no_turn", &TestWorldTurnPerKeypress::test_entering_a_location_draws_no_turn);
        c.test("test_a_blocked_step_rolls_no_encounter", &TestWorldTurnPerKeypress::test_a_blocked_step_rolls_no_encounter);
    });

Ref<WorldTurnResult> TestWorldTurnPerKeypress::CountingTurnProcessor::process_turn(
    Ref<CharacterData> _character, Int _terrain_id, bool _burns_on_lava) {
    calls += 1;
    set_turn_count(get_turn_count() + 1);
    return make<WorldTurnResult>();
}

static const ClassBinder<TestWorldTurnPerKeypress::CountingTurnProcessor> binder_TestWorldTurnPerKeypress_CountingTurnProcessor(
    "TestWorldTurnPerKeypress::CountingTurnProcessor", "",
    [](ClassInfo& c) { c.field("calls", &TestWorldTurnPerKeypress::CountingTurnProcessor::calls); });

}  // namespace ddd
