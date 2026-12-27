// Uebersetzt aus tests/test_world_lava_and_island_access.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/map/map_data.h"
#include "game/map/map_loader.h"
#include "game/map/world_map_view.h"
#include "game/map/world_player.h"
#include "game/map/world_tile_types.h"
#include "game/quests/game_flag_state.h"
#include "game/world/turn_counter_state.h"
#include "game/world/world_lava_result.h"
#include "game/world/world_lava_service.h"

namespace ddd {

// Lava auf der WELTKARTE (DDD-Quellcode.bas Z. 6 + 284-290) und der daran
// haengende Inselzugang zur Schaedelfeste.
//
// Die Weltkarten-Lava ist NICHT die Fulgar-Lava aus `LavaHazardService`:
// hier toetet sie tatsaechlich (Todesursache `K=4`, Z. 533 "VERBRANNT"),
// dort rettet der Feuerdaemon.
class TestWorldLavaAndIslandAccess : public McpTestSuite {
    DDD_CLASS(TestWorldLavaAndIslandAccess, McpTestSuite)
public:
    static const String& FIRE_RING_FLAG();
    // Die einzige Kachel 17 der Weltkarte, rundum von Lava umgeben.
    static constexpr Vector2i SKULL_KEEP = Vector2i(118, 138);
    // Lavafeld direkt suedlich davon, von dem aus man die Feste betritt.
    static constexpr Vector2i LAVA_SOUTH_OF_KEEP = Vector2i(118, 139);
    // Huegel am Rand des Lavarings -- der letzte Stand vor dem ersten Lavaschritt.
    static constexpr Vector2i HILL_BEFORE_LAVA = Vector2i(118, 141);

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup(Ref<WorldMapView> scene = nullptr);
    Ref<MapData> _map_data();
    Ref<WorldMapView> _load_world_scene();
    void _press_key(Ref<WorldMapView> scene, Int keycode);
    void test_lava_burns_for_30_and_pushes_back();
    void test_fire_ring_makes_lava_harmless();
    void test_lava_can_kill_with_cause_burned();
    void test_non_lava_tiles_do_nothing();
    void test_stepping_into_lava_pushes_the_player_back_on_the_map();
    void test_with_the_fire_ring_the_player_stays_on_the_lava();
    void test_skull_keep_is_reachable_only_by_ship_and_across_the_lava();
    void test_b_on_the_keep_tile_enters_it();
    bool _is_reachable(Ref<MapData> map_data, Array modes, bool with_fire_ring);
};

const String& TestWorldLavaAndIslandAccess::FIRE_RING_FLAG() {
    static const String value = WorldLavaService::FIRE_RING_FLAG;
    return value;
}

String TestWorldLavaAndIslandAccess::suite_name() {
    return "world_lava_and_island_access"_s;
}

Ref<SceneTree> TestWorldLavaAndIslandAccess::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestWorldLavaAndIslandAccess::_game_state() {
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

Ref<GameStateData> TestWorldLavaAndIslandAccess::_reset_state() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    state->character->vitality = 99;
    state->character->vitality_max = 99;
    // Ohne Nahrung wuerfelt WorldTurnProcessor je Zug auf einen Punkt
    // Hungerschaden -- das verfaelscht die exakten Vitalitaetspruefungen
    // unten und traf im Gesamtlauf sporadisch zu (siehe
    // docs/world_map_lava_and_island_access.md Abschnitt 6).
    state->character->food = 99;
    return state;
}

void TestWorldLavaAndIslandAccess::_cleanup(Ref<WorldMapView> scene) {
    if (scene != nullptr) {
        scene->queue_free();
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<MapData> TestWorldLavaAndIslandAccess::_map_data() {
    Ref<MapLoader> loader = make<MapLoader>();
    Ref<MapData> data = loader->load_from_file("res://data/maps/world_map.json"_s);
    assert_true(data != nullptr, loader->last_error);
    return data;
}

Ref<WorldMapView> TestWorldLavaAndIslandAccess::_load_world_scene() {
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
    // Ein Erscheinversuch eines Wandergegners ueberschreibt `$02` und damit
    // das Gelaende der Runde (Nr. 422) -- die Lava bliebe dann kalt.
    Ref<RandomNumberGenerator> monster_rng = make<RandomNumberGenerator>();
    monster_rng->set_seed(1);
    scene->set_monster_rng(monster_rng);
    return scene;
}

void TestWorldLavaAndIslandAccess::_press_key(Ref<WorldMapView> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

// Z. 285: 30 Schaden, und Z. 286-289 schieben zurueck, woher man kam.
void TestWorldLavaAndIslandAccess::test_lava_burns_for_30_and_pushes_back() {
    Ref<GameStateData> state = _reset_state();
    Ref<WorldLavaResult> result = WorldLavaService::evaluate(
        WorldTileTypes::Id::TERRAIN_LAVA, state->character, state->game_flag_state, LAVA_SOUTH_OF_KEEP, Vector2i::UP);
    assert_eq(result->outcome, WorldLavaResult::Outcome::BURNED);
    assert_eq(state->character->vitality, 69);
    assert_eq(result->position_after, LAVA_SOUTH_OF_KEEP + Vector2i::DOWN, "Zurueck in die Gegenrichtung"_s);
    assert_eq(result->messages(), array({"LAVA VERBRENNT"_s, "DICH!"_s}));
    _cleanup();
}

// Z. 284 `IFPEEK(49348)GOTO7`: mit dem Feuerring passiert gar nichts --
// weder Schaden noch Rueckschub noch Meldung.
void TestWorldLavaAndIslandAccess::test_fire_ring_makes_lava_harmless() {
    Ref<GameStateData> state = _reset_state();
    state->game_flag_state->set_flag(FIRE_RING_FLAG(), true);
    Ref<WorldLavaResult> result = WorldLavaService::evaluate(
        WorldTileTypes::Id::TERRAIN_LAVA, state->character, state->game_flag_state, LAVA_SOUTH_OF_KEEP, Vector2i::UP);
    assert_eq(result->outcome, WorldLavaResult::Outcome::PROTECTED);
    assert_eq(state->character->vitality, 99);
    assert_eq(result->position_after, LAVA_SOUTH_OF_KEEP, "Ohne Rueckschub bleibt man stehen"_s);
    assert_true(result->messages().is_empty());
    // Auch stumm: der Klang steht in Z. 285, der Feuerring springt in Z. 284
    // davor weg (Stufe A4, siehe
    // docs/sound_effect_event_mapping_implementation.md).
    assert_eq(result->sound_event_id, ""_s);
    _cleanup();
}

// Z. 285 `IFHP<1THENK=4:GOTO530` -- anders als in Burg Fulgar ist der Tod
// hier echt.
void TestWorldLavaAndIslandAccess::test_lava_can_kill_with_cause_burned() {
    Ref<GameStateData> state = _reset_state();
    state->character->vitality = 20;
    Ref<WorldLavaResult> result = WorldLavaService::evaluate(
        WorldTileTypes::Id::TERRAIN_LAVA, state->character, state->game_flag_state, LAVA_SOUTH_OF_KEEP, Vector2i::UP);
    assert_eq(result->outcome, WorldLavaResult::Outcome::DIED);
    assert_true(result->is_dead());
    assert_eq(state->character->vitality, 0);
    _cleanup();
}

void TestWorldLavaAndIslandAccess::test_non_lava_tiles_do_nothing() {
    Ref<GameStateData> state = _reset_state();
    Ref<WorldLavaResult> result = WorldLavaService::evaluate(
        WorldTileTypes::Id::TERRAIN_GRASSLAND, state->character, state->game_flag_state, Vector2i(64, 89), Vector2i::UP);
    assert_false(result->is_lava());
    assert_eq(state->character->vitality, 99);
    _cleanup();
}

// Verdrahtung: ein Schritt in die Lava kostet Vitalitaet und endet wieder
// auf dem Ausgangsfeld.
void TestWorldLavaAndIslandAccess::test_stepping_into_lava_pushes_the_player_back_on_the_map() {
    Ref<GameStateData> state = _reset_state();
    state->player_map_position = HILL_BEFORE_LAVA;
    Ref<WorldMapView> scene = _load_world_scene();
    // Zug 32 waere der Zug mit dem Essen: Z. 6 verlaesst die Runde vor Z. 7.
    state->turn_counter_state->set_turns(31);
    Int turns_before = state->turn_counter_state->turns;
    _press_key(scene, KEY_UP);
    assert_eq(state->character->food, 99, "auf der Lava wird nicht gegessen"_s);
    assert_eq(state->turn_counter_state->turns - turns_before, 2, "Z. 290 endet auf GOTO4: ein zweiter Zug (Nr. 486)"_s);
    assert_eq(
        scene->get_player()->last_move_result, WorldPlayer::RESULT_MOVED,
        "Der Schritt auf die Lava muss gelingen (Kachel 10 ist zu Fuss betretbar)"_s);
    assert_eq(state->character->vitality, 69);
    assert_eq(scene->get_player()->map_position, HILL_BEFORE_LAVA, "Z. 286-289 schieben zurueck"_s);
    assert_eq(
        scene->get_player()->get_current_tile_id(), WorldTileTypes::Id::TERRAIN_HILLS,
        "Nach dem Rueckschub muss auch das gemeldete Terrain wieder stimmen"_s);
    _cleanup(scene);
}

// Mit Feuerring bleibt der Spieler auf der Lava stehen -- nur so kommt man
// durch den Ring zur Schaedelfeste.
void TestWorldLavaAndIslandAccess::test_with_the_fire_ring_the_player_stays_on_the_lava() {
    Ref<GameStateData> state = _reset_state();
    state->game_flag_state->set_flag(FIRE_RING_FLAG(), true);
    state->player_map_position = HILL_BEFORE_LAVA;
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_UP);
    assert_eq(scene->get_player()->map_position, HILL_BEFORE_LAVA + Vector2i::UP);
    assert_eq(state->character->vitality, 99);
    _cleanup(scene);
}

// Der eigentliche Zweck des ganzen Schiffssystems: die Schaedelfeste ist
// erreichbar -- aber nur mit Schiff UND ueber den Lavaring.
void TestWorldLavaAndIslandAccess::test_skull_keep_is_reachable_only_by_ship_and_across_the_lava() {
    Ref<MapData> map_data = _map_data();
    assert_eq(map_data->get_tile_id(SKULL_KEEP), WorldTileTypes::Id::LOCATION_SKULL_KEEP);
    assert_false(
        _is_reachable(map_data, array({WorldTileTypes::TravelMode::FOOT}), false), "Zu Fuss allein darf die Feste nicht erreichbar sein"_s);
    assert_false(
        _is_reachable(map_data, array({WorldTileTypes::TravelMode::FOOT, WorldTileTypes::TravelMode::SHIP}), false),
        "Auch mit Schiff nicht -- ohne Feuerring blockiert der Lavaring"_s);
    assert_true(
        _is_reachable(map_data, array({WorldTileTypes::TravelMode::FOOT, WorldTileTypes::TravelMode::SHIP}), true),
        "Mit Schiff und Feuerring muss sie erreichbar sein"_s);
    _cleanup();
}

// Der Ortszugang selbst verlangt keinen Transportmodus (Z. 409 prueft
// keinen) -- wer auf der Kachel steht, betritt sie mit `B`.
void TestWorldLavaAndIslandAccess::test_b_on_the_keep_tile_enters_it() {
    Ref<GameStateData> state = _reset_state();
    state->player_map_position = SKULL_KEEP;
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_B);
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_ENTERED);
    assert_eq(state->current_area_id, 16);
    _cleanup(scene);
}

// Breitensuche ueber die Weltkarte. `modes` sind die verfuegbaren
// Fortbewegungsarten; der Wechsel zwischen ihnen ist an jedem Feld
// erlaubt, weil Z. 417-423 das Feld nicht pruefen (wer vom Schiff steigt,
// steht auf Wasser). `with_fire_ring` entscheidet, ob Lava passierbar ist.
bool TestWorldLavaAndIslandAccess::_is_reachable(Ref<MapData> map_data, Array modes, bool with_fire_ring) {
    Vector2i start = Vector2i(64, 89);
    Dictionary visited;
    TypedArray<Vector3i> queue;
    for (Variant mode : modes) {
        Vector3i state_key = Vector3i(start.x, start.y, to_int(mode));
        visited.set(state_key, true);
        queue.append(state_key);
    }
    while (!queue.is_empty()) {
        Vector3i current = queue.pop_front();
        Vector2i position = Vector2i(current.x, current.y);
        if (position == SKULL_KEEP) {
            return true;
        }
        TypedArray<Vector2i> directions = array_of<Vector2i>({Vector2i::UP, Vector2i::DOWN, Vector2i::LEFT, Vector2i::RIGHT});
        for (Vector2i direction : directions) {
            Vector2i next = position + direction;
            if (!map_data->is_in_bounds(next)) {
                continue;
            }
            Int tile_id = map_data->get_tile_id(next);
            if (tile_id == WorldTileTypes::Id::TERRAIN_LAVA && !with_fire_ring) {
                continue;
            }
            if (!WorldTileTypes::is_access_allowed(tile_id, current.z)) {
                continue;
            }
            Vector3i next_key = Vector3i(next.x, next.y, current.z);
            if (visited.has(next_key)) {
                continue;
            }
            visited.set(next_key, true);
            queue.append(next_key);
        }
        for (Variant mode : modes) {
            Vector3i switched = Vector3i(current.x, current.y, to_int(mode));
            if (!visited.has(switched)) {
                visited.set(switched, true);
                queue.append(switched);
            }
        }
    }
    return false;
}

static const ClassBinder<TestWorldLavaAndIslandAccess> binder_TestWorldLavaAndIslandAccess(
    "TestWorldLavaAndIslandAccess", "res://tests/test_world_lava_and_island_access.gd", [](ClassInfo& c) {
        c.test("test_lava_burns_for_30_and_pushes_back", &TestWorldLavaAndIslandAccess::test_lava_burns_for_30_and_pushes_back);
        c.test("test_fire_ring_makes_lava_harmless", &TestWorldLavaAndIslandAccess::test_fire_ring_makes_lava_harmless);
        c.test("test_lava_can_kill_with_cause_burned", &TestWorldLavaAndIslandAccess::test_lava_can_kill_with_cause_burned);
        c.test("test_non_lava_tiles_do_nothing", &TestWorldLavaAndIslandAccess::test_non_lava_tiles_do_nothing);
        c.test(
            "test_stepping_into_lava_pushes_the_player_back_on_the_map",
            &TestWorldLavaAndIslandAccess::test_stepping_into_lava_pushes_the_player_back_on_the_map);
        c.test(
            "test_with_the_fire_ring_the_player_stays_on_the_lava",
            &TestWorldLavaAndIslandAccess::test_with_the_fire_ring_the_player_stays_on_the_lava);
        c.test(
            "test_skull_keep_is_reachable_only_by_ship_and_across_the_lava",
            &TestWorldLavaAndIslandAccess::test_skull_keep_is_reachable_only_by_ship_and_across_the_lava);
        c.test("test_b_on_the_keep_tile_enters_it", &TestWorldLavaAndIslandAccess::test_b_on_the_keep_tile_enters_it);
    });

}  // namespace ddd
