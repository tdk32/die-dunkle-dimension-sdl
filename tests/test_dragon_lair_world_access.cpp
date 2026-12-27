// Uebersetzt aus tests/test_dragon_lair_world_access.gd
#include "tests/suite.h"

#include "game/core/game_state.h"
#include "game/locations/location_registry.h"
#include "game/map/world_map_view.h"
#include "game/map/world_player.h"
#include "game/map/world_tile_types.h"
#include "game/world/travel_state.h"

namespace ddd {

// Weltkarten-Zugang zum Drachenhort (Weltfeld 130,99, Area 13/N).
//
// KORREKTUR 2026-08-07 (frueher "dragon_lair_requires_flight"): Das
// Original verlangt zum BETRETEN keinen Flugmodus. Z. 408 prueft keinen
// Transportmodus, und Z. 389 (`J=PEEK(49157):IFJ>1GOTO417`) leitet jeden
// `B`-Druck mit J>1 ins Absteigen um -- ein Ortszugang ist damit immer
// "zu Fuss". Der Flug ist die Bedingung, die Kachel zu ERREICHEN (Gebirge
// der Wueste Oed), nicht sie zu betreten. Siehe
// docs/ship_boarding_implementation.md Abschnitt 5.
// Muster uebernommen von test_game_state.gd (`_load_world_scene()`/
// `_press_key()`).
class TestDragonLairWorldAccess : public McpTestSuite {
    DDD_CLASS(TestDragonLairWorldAccess, McpTestSuite)
public:
    static constexpr Vector2i DRAGON_LAIR_WORLD_POSITION = Vector2i(130, 99);

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _reset_state();
    void _cleanup_created_state();
    Ref<WorldMapView> _load_world_scene();
    void _press_key(Ref<WorldMapView> scene, Int keycode);
    void teardown() override;
    void test_dragon_lair_tile_resolves_without_a_travel_mode_requirement();
    void test_entry_on_foot_succeeds();
    void test_dismounting_on_the_lair_tile_toggles_instead_of_entering();
    void test_landing_next_to_the_lair_and_walking_in_enters_it();
};

String TestDragonLairWorldAccess::suite_name() {
    return "dragon_lair_world_access"_s;
}

Ref<SceneTree> TestDragonLairWorldAccess::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestDragonLairWorldAccess::_reset_state() {
    Ref<SceneTree> tree = _scene_tree();
    Ref<GameStateData> existing = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    Ref<GameStateData> state;
    if (existing != nullptr) {
        state = existing;
    } else {
        state = make<GameStateData>();
        state->name = "GameState"_s;
        tree->root->add_child(state);
        _created_game_state = state;
    }
    state->reset_for_tests();
    return state;
}

void TestDragonLairWorldAccess::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<WorldMapView> TestDragonLairWorldAccess::_load_world_scene() {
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

void TestDragonLairWorldAccess::_press_key(Ref<WorldMapView> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

void TestDragonLairWorldAccess::teardown() {
    _cleanup_created_state();
}

void TestDragonLairWorldAccess::test_dragon_lair_tile_resolves_without_a_travel_mode_requirement() {
    Ref<LocationRegistry::LookupResult> lookup = LocationRegistry::lookup(19, DRAGON_LAIR_WORLD_POSITION);
    assert_true(lookup->is_location_tile);
    assert_eq(lookup->area_id, GameStateData::AREA_DRAGON_LAIR);
    assert_eq(lookup->required_travel_mode, -1, "Das Original kennt keine Modusbedingung fuer den Ortszugang"_s);
}

// Wer auf der Kachel steht und zu Fuss ist, betritt den Hort -- genau wie
// jeder andere Ort auch (Z. 391 ff.).
void TestDragonLairWorldAccess::test_entry_on_foot_succeeds() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = DRAGON_LAIR_WORLD_POSITION;
    state->set_travel_mode(WorldTileTypes::TravelMode::FOOT);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_B);
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_ENTERED);
    assert_eq(state->current_area_id, GameStateData::AREA_DRAGON_LAIR);
    scene->queue_free();
}

// Z. 389 + 390: auf der Hortkachel selbst abzusteigen fuehrt in eine
// Schleife -- das Flugtier liegt danach genau hier, und der naechste
// `B`-Druck findet es (Z. 390) und steigt wieder auf. Das ist kein
// Portfehler, sondern folgt zwingend aus der Reihenfolge im Original.
void TestDragonLairWorldAccess::test_dismounting_on_the_lair_tile_toggles_instead_of_entering() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = DRAGON_LAIR_WORLD_POSITION;
    state->set_travel_mode(WorldTileTypes::TravelMode::FLIGHT);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_B);
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_DISEMBARKED);
    assert_eq(
        state->travel_state->vehicle_positions[TravelState::Mode::FLYING_MOUNT], DRAGON_LAIR_WORLD_POSITION,
        "Z. 418: das Flugtier bleibt auf der Spielerposition liegen"_s);
    _press_key(scene, KEY_B);
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_BOARDED);
    assert_true(state->is_in_overworld());
    scene->queue_free();
}

// Der gangbare Weg: auf dem Huegel suedlich des Horts landen, hinueber
// gehen, dann `B`. Der Hort selbst ist zu Fuss nur von dort erreichbar --
// ein Fussweg von der Startposition existiert nicht (Gebirge der Wueste
// Oed), deshalb bleibt der Flug die Bedingung, die KACHEL zu erreichen.
void TestDragonLairWorldAccess::test_landing_next_to_the_lair_and_walking_in_enters_it() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = DRAGON_LAIR_WORLD_POSITION + Vector2i::DOWN;
    state->set_travel_mode(WorldTileTypes::TravelMode::FLIGHT);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_B);
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_DISEMBARKED);
    assert_eq(scene->get_player()->try_move(Vector2i::UP), WorldPlayer::RESULT_MOVED);
    scene->_update_game_state_after_move();
    _press_key(scene, KEY_B);
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_ENTERED);
    assert_eq(state->current_area_id, GameStateData::AREA_DRAGON_LAIR);
    scene->queue_free();
}

static const ClassBinder<TestDragonLairWorldAccess> binder_TestDragonLairWorldAccess(
    "TestDragonLairWorldAccess", "res://tests/test_dragon_lair_world_access.gd", [](ClassInfo& c) {
        c.test(
            "test_dragon_lair_tile_resolves_without_a_travel_mode_requirement",
            &TestDragonLairWorldAccess::test_dragon_lair_tile_resolves_without_a_travel_mode_requirement);
        c.test("test_entry_on_foot_succeeds", &TestDragonLairWorldAccess::test_entry_on_foot_succeeds);
        c.test(
            "test_dismounting_on_the_lair_tile_toggles_instead_of_entering",
            &TestDragonLairWorldAccess::test_dismounting_on_the_lair_tile_toggles_instead_of_entering);
        c.test(
            "test_landing_next_to_the_lair_and_walking_in_enters_it",
            &TestDragonLairWorldAccess::test_landing_next_to_the_lair_and_walking_in_enters_it);
    });

}  // namespace ddd
