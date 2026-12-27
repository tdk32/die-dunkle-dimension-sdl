// Uebersetzt aus tests/test_world_map_boarding.gd
#include "tests/suite.h"

#include "game/character/character_creation_rules.h"
#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/map/world_map_view.h"
#include "game/map/world_player.h"
#include "game/map/world_tile_types.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"
#include "game/world/travel_state.h"
#include "game/world/world_turn_processor.h"

namespace ddd {

// Taste `B` auf der Weltkarte, Dreifachverzweigung des Originals
// (DDD-Quellcode.bas Z. 389-423, siehe docs/ship_system_analysis.md
// Abschnitt 1.1): absteigen -> aufsteigen -> Ort betreten.
//
// Die reine Zustandslogik steckt in TravelState und wird dort geprueft
// (tests/test_travel_state.gd) -- hier geht es ausschliesslich um die
// Verdrahtung in WorldMapView: welcher Zweig greift, was steht danach im
// Meldungsfenster, und wie verhaelt sich die Bewegung zum abgestellten
// Fahrzeug.
class TestWorldMapBoarding : public McpTestSuite {
    DDD_CLASS(TestWorldMapBoarding, McpTestSuite)
public:
    // Wasserfeld noerdlich von Thorwal, der Ankerplatz des gekauften Schiffs
    // (`ddd.twne.prg` Z. 1180, im Kartenraster des Ports -- siehe den Versatz-
    // Kommentar an TravelState.SHIP_ANCHOR_POSITION).
    static constexpr Vector2i SHIP_ANCHOR = TravelState::SHIP_ANCHOR_POSITION;
    static constexpr Vector2i LAND_NEXT_TO_ANCHOR = Vector2i(45, 36);

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup(Ref<WorldMapView> scene);
    Ref<WorldMapView> _load_world_scene();
    void _press_b(Ref<WorldMapView> scene);
    String _message_text(Ref<WorldMapView> scene);
    void test_b_boards_ship_lying_on_the_current_field();
    void test_b_disembarks_ship_and_leaves_it_behind();
    void test_b_on_a_location_tile_disembarks_instead_of_entering();
    void test_b_without_vehicle_still_enters_the_location();
    void test_boarding_a_flying_mount_names_it();
    void test_disembarking_a_mount_replaces_the_ship_wording();
    void test_walking_onto_the_parked_ship_is_allowed_despite_water();
    void test_walking_onto_water_without_a_ship_stays_blocked();
    void test_boarding_consumes_a_world_turn();
};

String TestWorldMapBoarding::suite_name() {
    return "world_map_boarding"_s;
}

Ref<SceneTree> TestWorldMapBoarding::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestWorldMapBoarding::_game_state() {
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

Ref<GameStateData> TestWorldMapBoarding::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    state->begin_new_game();
    // Seit Nr. 58.7 zieht jedes `B` ohne Ortswechsel eine Runde. Der
    // Platzhaltercharakter aus `_create_default_character()` hat `food = 0`
    // und wuerfelte damit in JEDEM dieser Zuege "DU HUNGERST!" zwischen die
    // hier geprueften Zeilen (siehe [[feedback_the_default_character_starves]]).
    state->character->food = CharacterCreationRules::START_FOOD;
    return state;
}

void TestWorldMapBoarding::_cleanup(Ref<WorldMapView> scene) {
    if (scene != nullptr) {
        scene->queue_free();
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<WorldMapView> TestWorldMapBoarding::_load_world_scene() {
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
    return scene;
}

void TestWorldMapBoarding::_press_b(Ref<WorldMapView> scene) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = KEY_B;
    event->physical_keycode = KEY_B;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

String TestWorldMapBoarding::_message_text(Ref<WorldMapView> scene) {
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    return label->text;
}

// Z. 390 + 419: der Spieler steht auf dem Feld, auf dem das Schiff liegt.
void TestWorldMapBoarding::test_b_boards_ship_lying_on_the_current_field() {
    Ref<GameStateData> state = _reset_state();
    state->travel_state->acquire_vehicle(TravelState::Mode::SHIP, SHIP_ANCHOR);
    state->player_map_position = SHIP_ANCHOR;
    Ref<WorldMapView> scene = _load_world_scene();
    _press_b(scene);
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_BOARDED);
    assert_eq(state->travel_state->mode, TravelState::Mode::SHIP);
    assert_eq(state->get_travel_mode(), WorldTileTypes::TravelMode::SHIP);
    assert_eq(
        state->travel_state->vehicle_positions[TravelState::Mode::SHIP], TravelState::STOWED,
        "Z. 423: der belegte Slot steht auf 255/255"_s);
    assert_contains(_message_text(scene).replace("\n"_s, ""_s), "AN BORD"_s);
    _cleanup(scene);
}

// Z. 389 + 417-418: wer auf etwas sitzt, steigt ab -- das Fahrzeug bleibt
// auf der Position liegen, auf der der Spieler gerade steht.
void TestWorldMapBoarding::test_b_disembarks_ship_and_leaves_it_behind() {
    Ref<GameStateData> state = _reset_state();
    state->travel_state->acquire_vehicle(TravelState::Mode::SHIP, SHIP_ANCHOR);
    state->travel_state->board(TravelState::Mode::SHIP);
    state->player_map_position = SHIP_ANCHOR;
    Ref<WorldMapView> scene = _load_world_scene();
    _press_b(scene);
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_DISEMBARKED);
    assert_eq(state->travel_state->mode, TravelState::Mode::ON_FOOT);
    assert_eq(state->get_travel_mode(), WorldTileTypes::TravelMode::FOOT);
    assert_eq(state->travel_state->vehicle_positions[TravelState::Mode::SHIP], SHIP_ANCHOR);
    assert_contains(_message_text(scene).replace("\n"_s, ""_s), "VON BORD"_s);
    _cleanup(scene);
}

// Z. 389: das Absteigen hat Vorrang -- wer auf dem Schiff sitzt, betritt mit
// `B` KEINEN Ort, auch wenn er auf einer Ortskachel steht.
void TestWorldMapBoarding::test_b_on_a_location_tile_disembarks_instead_of_entering() {
    Ref<GameStateData> state = _reset_state();
    state->travel_state->acquire_vehicle(TravelState::Mode::SHIP, SHIP_ANCHOR);
    state->travel_state->board(TravelState::Mode::SHIP);
    // Druidenhuette (Kachel 14), im Port als Ort implementiert.
    state->player_map_position = Vector2i(64, 89);
    Ref<WorldMapView> scene = _load_world_scene();
    Int area_before = state->current_area_id;
    _press_b(scene);
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_DISEMBARKED);
    assert_eq(state->current_area_id, area_before, "Ein Ortswechsel darf nicht stattgefunden haben"_s);
    _cleanup(scene);
}

// Z. 391: ohne Fahrzeug auf dem Feld bleibt `B` der gewohnte Ortszugang.
void TestWorldMapBoarding::test_b_without_vehicle_still_enters_the_location() {
    Ref<GameStateData> state = _reset_state();
    state->player_map_position = Vector2i(64, 89);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_b(scene);
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_ENTERED);
    _cleanup(scene);
}

// Z. 419-422: das Reittier meldet `BESTEIGE` und -- nach `SYS5681`, also auf
// einer eigenen Zeile -- seinen Namen. M$(7) ist die FEUERECHSE (Z. 472
// liest das Array 0-basiert).
void TestWorldMapBoarding::test_boarding_a_flying_mount_names_it() {
    Ref<GameStateData> state = _reset_state();
    state->travel_state->acquire_vehicle(TravelState::Mode::FLYING_MOUNT, Vector2i(64, 89));
    state->player_map_position = Vector2i(64, 89);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_b(scene);
    assert_eq(state->get_travel_mode(), WorldTileTypes::TravelMode::FLIGHT);
    String text = _message_text(scene).replace("\n"_s, ""_s);
    assert_contains(text, "BESTEIGE"_s);
    assert_contains(text, "FEUERECHSE"_s);
    _cleanup(scene);
}

// Z. 417 `PRINT"VON BORD";:IFJ<>4THENPRINT"{9D}x8ABSTEIGEN{13}` -- die acht
// `{9D}` (CRSR LEFT) sind genau die Laenge von "VON BORD" und loeschen es
// wieder. Beim Reittier bleibt allein "ABSTEIGEN" stehen; "VON BORD" ist nur
// beim Schiff das Endergebnis (Korrektur 2026-08-14, byte-genau aus
// `ddd.twna.prg`).
void TestWorldMapBoarding::test_disembarking_a_mount_replaces_the_ship_wording() {
    Ref<GameStateData> state = _reset_state();
    state->travel_state->acquire_vehicle(TravelState::Mode::FLYING_MOUNT, Vector2i(64, 89));
    state->travel_state->board(TravelState::Mode::FLYING_MOUNT);
    state->player_map_position = Vector2i(64, 89);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_b(scene);
    String text = _message_text(scene).replace("\n"_s, ""_s);
    assert_contains(text, "ABSTEIGEN"_s);
    assert_true(!text.contains("VON BORD"_s), "Z. 417 loescht 'VON BORD' wieder"_s);
    _cleanup(scene);
}

// Z. 35-38: das Feld mit dem abgestellten Fahrzeug ist betretbar, obwohl
// Wasser fuer Fussgaenger gesperrt ist -- sonst kaeme man nie an Bord.
void TestWorldMapBoarding::test_walking_onto_the_parked_ship_is_allowed_despite_water() {
    Ref<GameStateData> state = _reset_state();
    state->travel_state->acquire_vehicle(TravelState::Mode::SHIP, SHIP_ANCHOR);
    state->player_map_position = LAND_NEXT_TO_ANCHOR;
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<WorldPlayer> player = scene->get_player();
    String result = player->try_move(Vector2i::UP);
    assert_eq(result, WorldPlayer::RESULT_MOVED);
    assert_eq(player->map_position, SHIP_ANCHOR);
    _cleanup(scene);
}

// Gegenprobe zur Ausnahme oben: dasselbe Wasserfeld OHNE Schiff bleibt
// gesperrt.
void TestWorldMapBoarding::test_walking_onto_water_without_a_ship_stays_blocked() {
    Ref<GameStateData> state = _reset_state();
    state->player_map_position = LAND_NEXT_TO_ANCHOR;
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<WorldPlayer> player = scene->get_player();
    String result = player->try_move(Vector2i::UP);
    assert_eq(result, WorldPlayer::RESULT_BLOCKED);
    assert_eq(player->map_position, LAND_NEXT_TO_ANCHOR);
    _cleanup(scene);
}

// KORREKTUR 2026-08-14 (Nr. 58.7): hier stand das Gegenteil -- "Z. 418/423
// enden auf `GOTO4`, nicht auf der Zug-Subroutine". Genau umgekehrt: `GOTO4`
// IST der Zug, Z. 4-8 sind der Rundenkopf mit Gift, Hunger, Nahrung, Sumpfgas
// und den wandernden Gegnern (siehe
// [[feedback_a_jump_target_is_the_turn]]). Die Zugzaehlung fuer alle drei
// `B`-Ausgaenge steht in test_world_turn_per_keypress; hier bleibt die
// Gegenprobe, dass die Verdrahtung in dieser Suite dieselbe ist.
void TestWorldMapBoarding::test_boarding_consumes_a_world_turn() {
    Ref<GameStateData> state = _reset_state();
    state->character->food = CharacterCreationRules::START_FOOD;
    state->travel_state->acquire_vehicle(TravelState::Mode::SHIP, SHIP_ANCHOR);
    state->player_map_position = SHIP_ANCHOR;
    Ref<WorldMapView> scene = _load_world_scene();
    Int turns_before = scene->get_turn_processor()->get_turn_count();
    _press_b(scene);
    assert_eq(scene->get_turn_processor()->get_turn_count(), turns_before + 1);
    _cleanup(scene);
}

static const ClassBinder<TestWorldMapBoarding> binder_TestWorldMapBoarding(
    "TestWorldMapBoarding", "res://tests/test_world_map_boarding.gd", [](ClassInfo& c) {
        c.test("test_b_boards_ship_lying_on_the_current_field", &TestWorldMapBoarding::test_b_boards_ship_lying_on_the_current_field);
        c.test("test_b_disembarks_ship_and_leaves_it_behind", &TestWorldMapBoarding::test_b_disembarks_ship_and_leaves_it_behind);
        c.test(
            "test_b_on_a_location_tile_disembarks_instead_of_entering",
            &TestWorldMapBoarding::test_b_on_a_location_tile_disembarks_instead_of_entering);
        c.test("test_b_without_vehicle_still_enters_the_location", &TestWorldMapBoarding::test_b_without_vehicle_still_enters_the_location);
        c.test("test_boarding_a_flying_mount_names_it", &TestWorldMapBoarding::test_boarding_a_flying_mount_names_it);
        c.test(
            "test_disembarking_a_mount_replaces_the_ship_wording",
            &TestWorldMapBoarding::test_disembarking_a_mount_replaces_the_ship_wording);
        c.test(
            "test_walking_onto_the_parked_ship_is_allowed_despite_water",
            &TestWorldMapBoarding::test_walking_onto_the_parked_ship_is_allowed_despite_water);
        c.test(
            "test_walking_onto_water_without_a_ship_stays_blocked",
            &TestWorldMapBoarding::test_walking_onto_water_without_a_ship_stays_blocked);
        c.test("test_boarding_consumes_a_world_turn", &TestWorldMapBoarding::test_boarding_consumes_a_world_turn);
    });

}  // namespace ddd
