// Uebersetzt aus tests/test_combat_return_to_world.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_field_controller.h"
#include "game/combat/combat_state.h"
#include "game/core/game_state.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Prueft die Rueckkehr zur Weltkarte nach Kampfabschluss ueber
// CombatState.return_scene/WorldEncounterData.return_scene (Stufe "normale
// Kampfarten": Weltkarten-Zufallskampf).
//
// Das fruehere Gegenstueck `test_combat_return_to_dungeon.gd` ist am
// 2026-12-23 geloescht (Auftraggeberentscheidung, Abweichung Nr. 322): es
// pruefte eine Rueckkehr aus dem Kampffeld in die Dungeonszene, die es im
// Spiel nicht gibt -- Dungeonkaempfe laufen ueber `DungeonCombatState` in
// `Dungeon3DController`, ohne Szenenwechsel. `return_scene` wird im Spiel
// nur von der Weltkarte gesetzt (`world_map_view.gd`).
class TestCombatReturnToWorld : public McpTestSuite {
    DDD_CLASS(TestCombatReturnToWorld, McpTestSuite)
public:
    inline static const String WORLD_MAP_SCENE_PATH = "res://scenes/map/world_map.tscn"_s;
    inline static const String COMBAT_FIELD_SCENE_PATH = "res://scenes/combat/combat_field.tscn"_s;

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup_created_state();
    Ref<WorldEncounterData> _bridge_encounter();
    void test_return_scene_defaults_to_world_map_when_encounter_leaves_it_empty();
    void test_return_scene_uses_explicit_world_map_path_from_encounter();
    Ref<CombatFieldController> _load_combat_field(Int rng_seed = 1);
    void _attack_right(Ref<CombatFieldController> scene);
    Ref<CombatFieldController> _victorious_world_map_scene(Ref<GameStateData> state);
    void test_victory_from_world_map_origin_returns_to_world_map();
};

String TestCombatReturnToWorld::suite_name() {
    return "combat_return_to_world"_s;
}

Ref<SceneTree> TestCombatReturnToWorld::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestCombatReturnToWorld::_game_state() {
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

Ref<GameStateData> TestCombatReturnToWorld::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    return state;
}

void TestCombatReturnToWorld::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<WorldEncounterData> TestCombatReturnToWorld::_bridge_encounter() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("return_to_world_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(58, 84);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

// --- Reine CombatState-Logik (keine Szene) ---

void TestCombatReturnToWorld::test_return_scene_defaults_to_world_map_when_encounter_leaves_it_empty() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<WorldEncounterData> encounter = _bridge_encounter();
    assert_eq(encounter->return_scene, ""_s, "Fixture setzt return_scene bewusst nicht"_s);
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(encounter, rng);
    assert_eq(combat->return_scene, WORLD_MAP_SCENE_PATH);
}

void TestCombatReturnToWorld::test_return_scene_uses_explicit_world_map_path_from_encounter() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<WorldEncounterData> encounter = _bridge_encounter();
    encounter->return_scene = WORLD_MAP_SCENE_PATH;
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(encounter, rng);
    assert_eq(combat->return_scene, WORLD_MAP_SCENE_PATH);
}

// --- Controller-Ebene (echte Eingabekette, wie world_map_view.gd sie ausloest) ---

Ref<CombatFieldController> TestCombatReturnToWorld::_load_combat_field(Int rng_seed) {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load(COMBAT_FIELD_SCENE_PATH));
    assert_true(packed_scene != nullptr, "combat_field.tscn konnte nicht geladen werden"_s);
    Ref<CombatFieldController> scene = cast<CombatFieldController>(packed_scene->instantiate());
    assert_true(scene != nullptr, "combat_field.tscn hat kein CombatFieldController-Skript"_s);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(rng_seed);
    scene->set_rng(rng);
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

void TestCombatReturnToWorld::_attack_right(Ref<CombatFieldController> scene) {
    Ref<InputEventKey> attack_event = make<InputEventKey>();
    attack_event->physical_keycode = KEY_A;
    attack_event->pressed = true;
    scene->_unhandled_input(attack_event);
    Ref<InputEventKey> direction_event = make<InputEventKey>();
    direction_event->keycode = KEY_RIGHT;
    direction_event->physical_keycode = KEY_RIGHT;
    direction_event->pressed = true;
    scene->_unhandled_input(direction_event);
}

// Toetet den einzigen Gegner ueber die volle Eingabekette, mit
// return_scene == Weltkarte (wie world_map_view.gd es tatsaechlich setzt).
Ref<CombatFieldController> TestCombatReturnToWorld::_victorious_world_map_scene(Ref<GameStateData> state) {
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        state->reset_for_tests();
        state->begin_new_game();
        state->character->attack = 20;
        state->character->defense = 0;
        state->player_map_position = Vector2i(58, 84);
        Ref<WorldEncounterData> encounter = _bridge_encounter();
        encounter->return_scene = WORLD_MAP_SCENE_PATH;
        state->begin_encounter(encounter);
        Ref<CombatFieldController> scene = _load_combat_field(seed_value);
        Ref<CombatState> combat = state->active_combat;
        combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i::RIGHT;
        combat->enemy_actors[0]->current_vitality = 1;
        _attack_right(scene);
        // Nr. 262: der Abschluss laeuft ohne Tastendruck -- erkennbar am
        // Uebergang statt an einem Wartezustand.
        if (scene->is_transitioning_to_overworld()) {
            return scene;
        }
        scene->queue_free();
    }
    return nullptr;
}

void TestCombatReturnToWorld::test_victory_from_world_map_origin_returns_to_world_map() {
    Ref<GameStateData> state = _reset_state();
    Ref<CombatFieldController> scene = _victorious_world_map_scene(state);
    assert_true(scene != nullptr, "innerhalb von 300 Seeds muss ein toedlicher Treffer auftreten"_s);
    assert_eq(scene->get_pending_return_scene(), WORLD_MAP_SCENE_PATH);
    assert_true(scene->is_transitioning_to_overworld());
    scene->queue_free();
    _cleanup_created_state();
}

static const ClassBinder<TestCombatReturnToWorld> binder_TestCombatReturnToWorld(
    "TestCombatReturnToWorld", "res://tests/test_combat_return_to_world.gd", [](ClassInfo& c) {
        c.test(
            "test_return_scene_defaults_to_world_map_when_encounter_leaves_it_empty",
            &TestCombatReturnToWorld::test_return_scene_defaults_to_world_map_when_encounter_leaves_it_empty);
        c.test(
            "test_return_scene_uses_explicit_world_map_path_from_encounter",
            &TestCombatReturnToWorld::test_return_scene_uses_explicit_world_map_path_from_encounter);
        c.test(
            "test_victory_from_world_map_origin_returns_to_world_map",
            &TestCombatReturnToWorld::test_victory_from_world_map_origin_returns_to_world_map);
    });

}  // namespace ddd
