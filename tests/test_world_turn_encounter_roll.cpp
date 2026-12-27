// Uebersetzt aus tests/test_world_turn_encounter_roll.gd
#include "tests/suite.h"

#include "game/character/character_creation_rules.h"
#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/map/world_map_view.h"
#include "game/map/world_player.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_roller.h"

namespace ddd {

// Der Begegnungswurf der Weltkarte haengt am RUNDENKOPF, nicht am Schritt
// (`ddd.twna.prg`, Abweichung Nr. 93):
//
//   4  SYS5966:SYS5440:WH=PEEK(49157):KP=. ...
//   9  Z=0:SYS5681:PRINT"{05}@{C7}{9D}";:IFPEEK(892)>31GOTO57
//  10  IFPEEK(2)=6THENIFRND(TI)<.1GOTO493
//  11  IFPEEK(2)=11THENIFRND(TI)<.2GOTO490
//  12  IFPEEK(2)=5THENIFRND(TI)<.05GOTO492
//  34  PRINT"WARTEN...{13}":GOTO4
//  39  SYS5681:PRINT"{96}BLOCKIERT!{13}":SYS5681:GOTO4
//
// Jedes `GOTO4` laeuft durch Z. 9-12. Wer auf einem Sumpffeld wartet oder
// gegen ein Gebirge laeuft, wird also mit denselben 10 % ueberfallen wie
// einer, der gerade auf den Sumpf getreten ist. Der Port wuerfelte bis zum
// 2026-08-20 nur nach `WorldPlayer.RESULT_MOVED`.
class TestWorldTurnEncounterRoll : public McpTestSuite {
    DDD_CLASS(TestWorldTurnEncounterRoll, McpTestSuite)
public:
    // (58|84) ist Sumpf, (58|83) daneben Grasland -- dieselben Felder, die
    // test_game_state.gd fuer den Sumpfkampf benutzt.
    static constexpr Vector2i SWAMP_CELL = Vector2i(58, 84);
    static constexpr Vector2i GRASS_CELL = Vector2i(58, 83);
    // Sumpf mit tiefem Wasser (Kachel 2) im Westen -- ein Schritt dorthin ist
    // zu Fuss BLOCKIERT.
    static constexpr Vector2i BLOCKED_EDGE_SWAMP_CELL = Vector2i(91, 26);

    class NoEncounterRoller : public WorldEncounterRoller {
        DDD_CLASS(TestWorldTurnEncounterRoll::NoEncounterRoller, WorldEncounterRoller)
    public:
        Ref<WorldEncounterData> roll(Vector2i _world_position, Int _terrain_id, Ref<CharacterData> _character, Int _travel_mode) override;
    };

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state(Vector2i position);
    void _cleanup_created_state();
    Ref<WorldMapView> _load_world_scene();
    void _press_key(Ref<WorldMapView> scene, Int keycode);
    Int _trigger_seed(Ref<CharacterData> character, Int terrain_id, Vector2i position);
    Ref<WorldEncounterRoller> _seeded_roller(Int seed_value);
    void test_waiting_on_swamp_rolls_an_encounter();
    void test_blocked_step_rolls_an_encounter();
    void test_waiting_on_grassland_rolls_nothing();
};

String TestWorldTurnEncounterRoll::suite_name() {
    return "world_turn_encounter_roll"_s;
}

Ref<SceneTree> TestWorldTurnEncounterRoll::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestWorldTurnEncounterRoll::_game_state() {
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

Ref<GameStateData> TestWorldTurnEncounterRoll::_reset_state(Vector2i position) {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    state->begin_new_game();
    // Der Platzhaltercharakter hat level 0 und food 0 -- beides legt
    // Fremdregeln in diese Suite (Kandidatenfilter bzw. "DU HUNGERST!").
    state->character->level = 1;
    state->character->food = CharacterCreationRules::START_FOOD;
    state->player_map_position = position;
    return state;
}

void TestWorldTurnEncounterRoll::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<WorldMapView> TestWorldTurnEncounterRoll::_load_world_scene() {
    // CACHE_MODE_IGNORE_DEEP, nicht load(): sonst misst die Suite in einer
    // langlaufenden Editorsitzung die Vorgaengerfassung von WorldMapView
    // (siehe feedback_godot_editor_script_cache_staleness).
    Ref<PackedScene> packed_scene =
        cast<PackedScene>(ResourceLoader::load("res://scenes/map/world_map.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed_scene != nullptr, "world_map.tscn konnte nicht geladen werden"_s);
    Ref<WorldMapView> scene = cast<WorldMapView>(packed_scene->instantiate());
    assert_true(scene != nullptr, "world_map.tscn hat kein WorldMapView-Skript"_s);
    scene->set_encounter_roller(make<TestWorldTurnEncounterRoll::NoEncounterRoller>());
    // Ein Entstehungsversuch ueberschreibt das Gelaende des Zuges (`$02`,
    // Nr. 422) -- ohne feste Saat faellt der Sumpf hier ab und zu aus.
    Ref<RandomNumberGenerator> monster_rng = make<RandomNumberGenerator>();
    monster_rng->set_seed(2);
    scene->set_monster_rng(monster_rng);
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

void TestWorldTurnEncounterRoll::_press_key(Ref<WorldMapView> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

// Seed, unter dem der Wurf auf dem angegebenen Feld ausloest.
Int TestWorldTurnEncounterRoll::_trigger_seed(Ref<CharacterData> character, Int terrain_id, Vector2i position) {
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<WorldEncounterRoller> probe = make<WorldEncounterRoller>();
        probe->rng->set_seed(seed_value);
        if (probe->roll(position, terrain_id, character, WorldTileTypes::TravelMode::FOOT) != nullptr) {
            return seed_value;
        }
    }
    assert_true(false, "kein ausloesender Seed innerhalb von 300 Versuchen gefunden"_s);
    return -1;
}

Ref<WorldEncounterRoller> TestWorldTurnEncounterRoll::_seeded_roller(Int seed_value) {
    Ref<WorldEncounterRoller> roller = make<WorldEncounterRoller>();
    roller->rng->set_seed(seed_value);
    return roller;
}

// Z. 34 `PRINT"WARTEN...":GOTO4`.
void TestWorldTurnEncounterRoll::test_waiting_on_swamp_rolls_an_encounter() {
    Ref<GameStateData> state = _reset_state(SWAMP_CELL);
    Ref<WorldMapView> scene = _load_world_scene();
    Int seed_value = _trigger_seed(state->character, WorldTileTypes::Id::TERRAIN_SWAMP, SWAMP_CELL);
    scene->set_encounter_roller(_seeded_roller(seed_value));
    _press_key(scene, KEY_SPACE);
    assert_true(state->has_pending_encounter(), "WARTEN auf Sumpf muss den Begegnungswurf aus Z. 10 ausloesen"_s);
    assert_eq(scene->get_player()->map_position, SWAMP_CELL, "Warten bewegt den Spieler nicht"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Z. 39 `PRINT"BLOCKIERT!":GOTO4` -- ein abgewiesener Schritt ist ein Zug.
// (91|26) ist Sumpf mit tiefem Wasser im Westen, das WorldPlayer zu Fuss
// abweist.
void TestWorldTurnEncounterRoll::test_blocked_step_rolls_an_encounter() {
    Ref<GameStateData> state = _reset_state(BLOCKED_EDGE_SWAMP_CELL);
    Ref<WorldMapView> scene = _load_world_scene();
    Int seed_value = _trigger_seed(state->character, WorldTileTypes::Id::TERRAIN_SWAMP, BLOCKED_EDGE_SWAMP_CELL);
    scene->set_encounter_roller(_seeded_roller(seed_value));
    _press_key(scene, KEY_LEFT);
    assert_eq(
        scene->get_player()->last_move_result, WorldPlayer::RESULT_BLOCKED,
        "Aufbau taugt nicht: der Schritt nach Westen war nicht blockiert"_s);
    assert_eq(scene->get_player()->map_position, BLOCKED_EDGE_SWAMP_CELL, "der Schritt muss abgewiesen worden sein"_s);
    assert_true(state->has_pending_encounter(), "BLOCKIERT! endet auf GOTO4 und wuerfelt deshalb mit"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Bewegliches Pruefmass: derselbe Aufbau auf Grasland darf NICHT ausloesen.
// Ohne diesen Gegenfall wuerde ein Wuerfel, der immer ausloest, die beiden
// Tests oben ebenfalls gruen faerben.
void TestWorldTurnEncounterRoll::test_waiting_on_grassland_rolls_nothing() {
    Ref<GameStateData> state = _reset_state(GRASS_CELL);
    Ref<WorldMapView> scene = _load_world_scene();
    Int seed_value = _trigger_seed(state->character, WorldTileTypes::Id::TERRAIN_SWAMP, SWAMP_CELL);
    scene->set_encounter_roller(_seeded_roller(seed_value));
    _press_key(scene, KEY_SPACE);
    assert_false(state->has_pending_encounter(), "Grasland steht in keiner der drei Zeilen 10-12"_s);
    scene->queue_free();
    _cleanup_created_state();
}

static const ClassBinder<TestWorldTurnEncounterRoll> binder_TestWorldTurnEncounterRoll(
    "TestWorldTurnEncounterRoll", "res://tests/test_world_turn_encounter_roll.gd", [](ClassInfo& c) {
        c.test("test_waiting_on_swamp_rolls_an_encounter", &TestWorldTurnEncounterRoll::test_waiting_on_swamp_rolls_an_encounter);
        c.test("test_blocked_step_rolls_an_encounter", &TestWorldTurnEncounterRoll::test_blocked_step_rolls_an_encounter);
        c.test("test_waiting_on_grassland_rolls_nothing", &TestWorldTurnEncounterRoll::test_waiting_on_grassland_rolls_nothing);
    });

Ref<WorldEncounterData> TestWorldTurnEncounterRoll::NoEncounterRoller::roll(
    Vector2i _world_position, Int _terrain_id, Ref<CharacterData> _character, Int _travel_mode) {
    return nullptr;
}

static const ClassBinder<TestWorldTurnEncounterRoll::NoEncounterRoller> binder_TestWorldTurnEncounterRoll_NoEncounterRoller(
    "TestWorldTurnEncounterRoll::NoEncounterRoller", "", [](ClassInfo&) {

    });

}  // namespace ddd
