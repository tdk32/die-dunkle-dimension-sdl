// Uebersetzt aus tests/test_world_death_flow.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/death/death_cause_data.h"
#include "game/death/death_result.h"
#include "game/death/death_state.h"
#include "game/map/world_map_view.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_turn_processor.h"
#include "game/world/world_turn_result.h"

namespace ddd {

// Prueft den allgemeinen Welt-Todesablauf (siehe
// docs/world_death_integration.md): kein Encounter nach Tod, kein weiterer
// WorldTurn, kein Szenenwechsel, genau ein Death-Signal, sowie die
// Abbruch-Diagnosefelder (combat_aborted/conversation_aborted/
// world_turn_aborted, Aufgabenstufe 6) fuer Tod ausserhalb des Kampfes.
class TestWorldDeathFlow : public McpTestSuite {
    DDD_CLASS(TestWorldDeathFlow, McpTestSuite)
public:
    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup_created_state();
    Ref<WorldMapView> _load_world_scene();
    void _press_key(Ref<WorldMapView> scene, Int keycode);
    Int _find_poison_death_seed();
    void test_no_encounter_no_further_turn_no_scene_change_after_death();
    void test_death_inside_location_marks_conversation_aborted();
    void test_death_outside_location_marks_world_turn_aborted();
};

String TestWorldDeathFlow::suite_name() {
    return "world_death_flow"_s;
}

Ref<SceneTree> TestWorldDeathFlow::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestWorldDeathFlow::_game_state() {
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

Ref<GameStateData> TestWorldDeathFlow::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    return state;
}

void TestWorldDeathFlow::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<WorldMapView> TestWorldDeathFlow::_load_world_scene() {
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

void TestWorldDeathFlow::_press_key(Ref<WorldMapView> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

Int TestWorldDeathFlow::_find_poison_death_seed() {
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<WorldTurnProcessor> probe = make<WorldTurnProcessor>();
        probe->rng->set_seed(seed_value);
        Ref<CharacterData> probe_character = make<CharacterData>();
        probe_character->vitality = 1;
        probe_character->vitality_max = 99;
        probe_character->poison_level = 9;
        probe_character->food = 50;
        Ref<WorldTurnResult> result = probe->process_turn(probe_character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
        if (result->is_dead) {
            return seed_value;
        }
    }
    assert_true(false, "kein toedlicher Giftseed innerhalb von 300 Versuchen gefunden"_s);
    return -1;
}

void TestWorldDeathFlow::test_no_encounter_no_further_turn_no_scene_change_after_death() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->level = 1;
    state->character->vitality = 99;
    state->character->vitality_max = 99;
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
    state->character->poison_level = 9;
    Int seed_value = _find_poison_death_seed();
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>();
    processor->rng->set_seed(seed_value);
    scene->set_turn_processor(processor);
    Array received = array({0});
    Callable handler = lambda(this, [=, this](Variant _result) mutable -> void { received.set(0, received[0] + 1); });
    state->death_triggered.connect(handler);
    _press_key(scene, KEY_RIGHT);
    state->death_triggered.disconnect(handler);
    assert_true(scene->is_player_dead());
    assert_eq(received[0], 1, "genau ein Death-Signal"_s);
    for (Int i = 0; i < 10; ++i) {
        _press_key(scene, KEY_RIGHT);
        _press_key(scene, KEY_LEFT);
        _press_key(scene, KEY_DOWN);
        _press_key(scene, KEY_UP);
    }
    assert_false(state->has_pending_encounter(), "kein Encounter nach Tod"_s);
    assert_false(scene->is_transitioning_to_location(), "kein Szenenwechsel nach Tod"_s);
    assert_eq(received[0], 1, "auch nach weiteren Eingabeversuchen weiterhin genau ein Death-Signal"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Diagnosefelder (Aufgabenstufe 6): Tod ausserhalb des Kampfes waehrend
// sich der Spieler in einem Ort befindet (z.B. waehrend eines aktiven
// Haendler-/Zauberlern-/Save-Dialogs) markiert conversation_aborted, nicht
// combat_aborted/world_turn_aborted.
void TestWorldDeathFlow::test_death_inside_location_marks_conversation_aborted() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->vitality = 5;
    state->is_inside_location = true;
    state->character->vitality = 0;
    Ref<DeathResult> result = state->request_death(DeathCauseData::Cause::POISON, ""_s, "world_turn"_s);
    assert_true(result->triggered);
    assert_true(state->death_state->conversation_aborted);
    assert_false(state->death_state->combat_aborted);
    _cleanup_created_state();
}

void TestWorldDeathFlow::test_death_outside_location_marks_world_turn_aborted() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->is_inside_location = false;
    state->character->vitality = 0;
    Ref<DeathResult> result = state->request_death(DeathCauseData::Cause::STARVATION, ""_s, "world_turn"_s);
    assert_true(result->triggered);
    assert_true(state->death_state->world_turn_aborted);
    assert_false(state->death_state->combat_aborted);
    assert_false(state->death_state->conversation_aborted);
    _cleanup_created_state();
}

static const ClassBinder<TestWorldDeathFlow> binder_TestWorldDeathFlow(
    "TestWorldDeathFlow", "res://tests/test_world_death_flow.gd", [](ClassInfo& c) {
        c.test(
            "test_no_encounter_no_further_turn_no_scene_change_after_death",
            &TestWorldDeathFlow::test_no_encounter_no_further_turn_no_scene_change_after_death);
        c.test(
            "test_death_inside_location_marks_conversation_aborted",
            &TestWorldDeathFlow::test_death_inside_location_marks_conversation_aborted);
        c.test(
            "test_death_outside_location_marks_world_turn_aborted",
            &TestWorldDeathFlow::test_death_outside_location_marks_world_turn_aborted);
    });

}  // namespace ddd
