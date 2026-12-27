// Uebersetzt aus tests/test_starvation_death_flow.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/death/death_cause_data.h"
#include "game/death/death_state.h"
#include "game/map/world_map_view.h"
#include "game/map/world_player.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_turn_processor.h"
#include "game/world/world_turn_result.h"

namespace ddd {

// Prueft den Hungertod-Ablauf ueber WorldMapView -> WorldTurnProcessor ->
// GameStateData.request_death() (siehe docs/world_death_integration.md).
class TestStarvationDeathFlow : public McpTestSuite {
    DDD_CLASS(TestStarvationDeathFlow, McpTestSuite)
public:
    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup_created_state();
    Ref<WorldMapView> _load_world_scene();
    void _press_key(Ref<WorldMapView> scene, Int keycode);
    Int _find_starvation_death_seed();
    void test_starvation_death_sets_central_death_state_exactly_once();
    void test_starvation_death_locks_movement_and_entry();
};

String TestStarvationDeathFlow::suite_name() {
    return "starvation_death_flow"_s;
}

Ref<SceneTree> TestStarvationDeathFlow::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestStarvationDeathFlow::_game_state() {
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

Ref<GameStateData> TestStarvationDeathFlow::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    return state;
}

void TestStarvationDeathFlow::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<WorldMapView> TestStarvationDeathFlow::_load_world_scene() {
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

void TestStarvationDeathFlow::_press_key(Ref<WorldMapView> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

Int TestStarvationDeathFlow::_find_starvation_death_seed() {
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<WorldTurnProcessor> probe = make<WorldTurnProcessor>();
        probe->rng->set_seed(seed_value);
        Ref<CharacterData> probe_character = make<CharacterData>();
        probe_character->vitality = 1;
        probe_character->vitality_max = 99;
        probe_character->poison_level = 0;
        probe_character->food = 0;
        Ref<WorldTurnResult> result = probe->process_turn(probe_character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
        if (result->is_dead) {
            assert_eq(result->death_cause, WorldTurnResult::DeathCause::STARVATION);
            return seed_value;
        }
    }
    assert_true(false, "kein toedlicher Hungerseed innerhalb von 300 Versuchen gefunden"_s);
    return -1;
}

void TestStarvationDeathFlow::test_starvation_death_sets_central_death_state_exactly_once() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->level = 1;
    state->character->vitality = 99;
    state->character->vitality_max = 99;
    state->character->poison_level = 0;
    state->character->food = 50;
    state->player_map_position = Vector2i(65, 89);
    Ref<WorldMapView> scene = _load_world_scene();
    // Nr. 79.4: das Laden der Weltkarte laeuft in den Rundenkopf (twna Z. 3
    // faellt auf Z. 4 durch) -- ein Charakter mit 1 Vitalitaet stuerbe also
    // schon beim Aufbau der Szene, und zwar WUERFELND (Z. 262
    // `IFFNR(3)>1THENRETURN`). Genau daran ist dieser Test zeitweise
    // zufaellig gruen geblieben. Er misst den Tod DURCH DEN SCHRITT, deshalb
    // erst hinter dem Aufbau scharf stellen.
    state->character->vitality = 1;
    state->character->food = 0;
    Int seed_value = _find_starvation_death_seed();
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>();
    processor->rng->set_seed(seed_value);
    scene->set_turn_processor(processor);
    Array received = array({0});
    Callable handler = lambda(this, [=, this](Variant _result) mutable -> void { received.set(0, received[0] + 1); });
    state->death_triggered.connect(handler);
    _press_key(scene, KEY_RIGHT);
    state->death_triggered.disconnect(handler);
    assert_true(scene->is_player_dead());
    assert_true(state->death_state->is_dead());
    assert_eq(state->death_state->cause, DeathCauseData::Cause::STARVATION);
    assert_eq(received[0], 1, "genau ein Death-Signal erwartet"_s);
    scene->queue_free();
    _cleanup_created_state();
}

void TestStarvationDeathFlow::test_starvation_death_locks_movement_and_entry() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->level = 1;
    state->character->vitality = 99;
    state->character->vitality_max = 99;
    state->character->poison_level = 0;
    state->character->food = 50;
    state->player_map_position = Vector2i(65, 89);
    Ref<WorldMapView> scene = _load_world_scene();
    // Nr. 79.4: das Laden der Weltkarte laeuft in den Rundenkopf (twna Z. 3
    // faellt auf Z. 4 durch) -- ein Charakter mit 1 Vitalitaet stuerbe also
    // schon beim Aufbau der Szene, und zwar WUERFELND (Z. 262
    // `IFFNR(3)>1THENRETURN`). Genau daran ist dieser Test zeitweise
    // zufaellig gruen geblieben. Er misst den Tod DURCH DEN SCHRITT, deshalb
    // erst hinter dem Aufbau scharf stellen.
    state->character->vitality = 1;
    state->character->food = 0;
    Int seed_value = _find_starvation_death_seed();
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>();
    processor->rng->set_seed(seed_value);
    scene->set_turn_processor(processor);
    _press_key(scene, KEY_RIGHT);
    assert_true(scene->is_player_dead());
    Vector2i position_after_death = scene->get_player()->map_position;
    _press_key(scene, KEY_B);  // "Ort betreten" -- muss ENTER_RESULT_PLAYER_DEAD liefern
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_PLAYER_DEAD);
    _press_key(scene, KEY_LEFT);
    assert_eq(scene->get_player()->map_position, position_after_death, "keine Bewegung nach Tod"_s);
    scene->queue_free();
    _cleanup_created_state();
}

static const ClassBinder<TestStarvationDeathFlow> binder_TestStarvationDeathFlow(
    "TestStarvationDeathFlow", "res://tests/test_starvation_death_flow.gd", [](ClassInfo& c) {
        c.test(
            "test_starvation_death_sets_central_death_state_exactly_once",
            &TestStarvationDeathFlow::test_starvation_death_sets_central_death_state_exactly_once);
        c.test("test_starvation_death_locks_movement_and_entry", &TestStarvationDeathFlow::test_starvation_death_locks_movement_and_entry);
    });

}  // namespace ddd
