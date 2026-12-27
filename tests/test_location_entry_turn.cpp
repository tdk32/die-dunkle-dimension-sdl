// Uebersetzt aus tests/test_location_entry_turn.gd
#include "tests/suite.h"

#include "game/character/character_creation_rules.h"
#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/locations/skull_keep_controller.h"
#include "game/map/map_tileset_builder.h"
#include "game/map/world_tile_types.h"
#include "game/world/turn_counter_state.h"
#include "game/world/world_turn_processor.h"
#include "game/world/world_turn_result.h"

namespace ddd {

// Der Rundenkopf beim BETRETEN eines Ortes.
//
// Die Initialisierung jedes Ortstreibers endet nicht in der
// Eingabeschleife, sondern in Z. 100 -- dem Rundenkopf:
//
//     twnc-twnj   30 GOTO100:P(0)=40137:...   (der Rest der Zeile ist tot)
//     twnb        30 GOSUB10000               -> faellt auf Z. 100 durch
//     twnk/twnl   25 X=17:Y=36:...GOSUB10000  -> faellt auf Z. 100 durch
//     twno        25 X=17:Y=36:Q=11:GOSUB10000 -> faellt auf Z. 100 durch
//     twnq        25 X=17:Y=36:GOSUB10000:... -> faellt auf Z. 100 durch
//     twnn        5347/5350 GOTO100           (Ende der Ankunftsdemo)
//
// Z. 100 laeuft damit EINMAL, bevor die erste Taste gelesen wird. Erst
// Z. 105 druckt den Eingabecursor. Zwei Dinge passieren dabei:
//
// - `SYS5440` (`$1540`, "inc $C038") erhoeht den Zugzaehler -- in allen
//   acht Orten. Ein Ortsbesuch kostet also einen Zug mehr, als seine Tasten
//   zaehlen.
// - `GOSUB7` bzw. `GOSUB300` zieht die NPCs -- in Staedten, Schloss,
//   Feuerburg und Druidenhuette. Die Wachen und Katzen stehen beim ersten
//   sichtbaren Bild deshalb NICHT mehr auf ihren DATA-Positionen.
//
// Der Port begann bis 2026-08-17 direkt mit der Eingabe. Siehe
// docs/port_vs_original_deviations.md Nr. 79 und
// docs/original_key_inventory.md Block F.4.
class TestLocationEntryTurn : public McpTestSuite {
    DDD_CLASS(TestLocationEntryTurn, McpTestSuite)
public:
    inline static const String CITY_SCENE_PATH = "res://scenes/cities/trisdic.tscn"_s;
    inline static const String CASTLE_SCENE_PATH = "res://scenes/cities/castle.tscn"_s;
    inline static const String COTTAGE_SCENE_PATH = "res://scenes/locations/druid_cottage.tscn"_s;
    inline static const String TEMPLE_SCENE_PATH = "res://scenes/magic_orders/white_circle_temple.tscn"_s;
    inline static const String FIRE_CASTLE_SCENE_PATH = "res://scenes/locations/fire_castle.tscn"_s;
    inline static const String SKULL_KEEP_SCENE_PATH = "res://scenes/locations/skull_keep.tscn"_s;
    // --- Nr. 79.4: Weltkarte und 3D-Dungeon haben denselben Eintrittszug -----

    // `twna` Z. 3 faellt auf Z. 4 durch, `twnm`/`twnp` Z. 99 auf Z. 100. Der
    // Rundenkopf laeuft dort also genauso einmal vor der ersten Taste wie in den
    // acht Ortstreibern -- nur enthaelt er Gift/Astral/Hunger/Nahrung statt der
    // NPC-Bewegung, samt Todespruefungen.
    inline static const String WORLD_MAP_SCENE_PATH = "res://scenes/map/world_map.tscn"_s;
    inline static const String DUNGEON_SCENE_PATH = "res://scenes/dungeon3d/schatzhoehle.tscn"_s;

    Ref<GameStateData> _created_game_state;
    Ref<Node> _created_scene;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _enter(String scene_path);
    void teardown() override;
    void test_entering_a_city_costs_a_turn();
    void test_entering_the_castle_costs_a_turn();
    void test_entering_the_druid_cottage_costs_a_turn();
    void test_entering_a_magic_order_costs_a_turn();
    void test_entering_the_fire_castle_costs_a_turn();
    void test_entering_the_skull_keep_costs_a_turn();
    void _assert_animated_tiles(String scene_path);
    void test_the_temple_plays_the_water_frames();
    void test_the_fire_castle_plays_the_lava_frames();
    void test_the_skull_keep_plays_the_lava_frames();
    void test_the_entry_turn_comes_on_top_of_the_key_turns();
    void test_entering_the_skull_keep_starts_no_combat();
    void test_entering_the_world_map_costs_a_turn();
    Ref<GameStateData> _enter_dungeon();
    Ref<GameStateData> _start_loaded_dungeon(Ref<GameStateData> state);
    void test_entering_the_dungeon_costs_a_turn();
    void test_returning_from_combat_costs_a_turn();
    void test_entering_the_dungeon_rolls_no_poison();
    Int _find_deadly_entry_seed();
    Ref<Node> _enter_world_map_with_seed(Int seed_value);
    void test_the_world_entry_turn_can_kill();
    void test_the_world_entry_turn_spares_a_healthy_character();
};

String TestLocationEntryTurn::suite_name() {
    return "location_entry_turn"_s;
}

Ref<SceneTree> TestLocationEntryTurn::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestLocationEntryTurn::_game_state() {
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

// Frischer GameState mit Zugzaehler auf 0, dann die Szene laden. Das Laden
// loest `_ready()` und damit den Eintritts-Rundenkopf aus.
Ref<GameStateData> TestLocationEntryTurn::_enter(String scene_path) {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    state->turn_counter_state->reset();
    Ref<PackedScene> packed = cast<PackedScene>(ResourceLoader::load(scene_path, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "%s konnte nicht geladen werden"_s % scene_path);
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
    _created_scene = scene;
    return state;
}

void TestLocationEntryTurn::teardown() {
    if (_created_scene != nullptr) {
        _created_scene->queue_free();
        _created_scene = nullptr;
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

// --- Der Zugzaehler laeuft in allen sechs geprueften Orten ---------------

void TestLocationEntryTurn::test_entering_a_city_costs_a_turn() {
    Ref<GameStateData> state = _enter(CITY_SCENE_PATH);
    assert_eq(state->turn_counter_state->turns, 1, "twnd Z. 30 `GOTO100`"_s);
}

void TestLocationEntryTurn::test_entering_the_castle_costs_a_turn() {
    Ref<GameStateData> state = _enter(CASTLE_SCENE_PATH);
    assert_eq(state->turn_counter_state->turns, 1, "twnc Z. 30 `GOTO100`"_s);
}

void TestLocationEntryTurn::test_entering_the_druid_cottage_costs_a_turn() {
    Ref<GameStateData> state = _enter(COTTAGE_SCENE_PATH);
    assert_eq(state->turn_counter_state->turns, 1, "twnb Z. 30 faellt auf Z. 100 durch"_s);
}

void TestLocationEntryTurn::test_entering_a_magic_order_costs_a_turn() {
    Ref<GameStateData> state = _enter(TEMPLE_SCENE_PATH);
    assert_eq(state->turn_counter_state->turns, 1, "twnk Z. 25 faellt auf Z. 100 durch"_s);
}

void TestLocationEntryTurn::test_entering_the_fire_castle_costs_a_turn() {
    Ref<GameStateData> state = _enter(FIRE_CASTLE_SCENE_PATH);
    assert_eq(state->turn_counter_state->turns, 1, "twno Z. 25 faellt auf Z. 100 durch"_s);
}

void TestLocationEntryTurn::test_entering_the_skull_keep_costs_a_turn() {
    Ref<GameStateData> state = _enter(SKULL_KEEP_SCENE_PATH);
    assert_eq(state->turn_counter_state->turns, 1, "twnq Z. 25 faellt auf Z. 100 durch"_s);
}

// --- Wasser, Lava und Zaubermauer laufen auch hier (Nr. 378) --------------

void TestLocationEntryTurn::_assert_animated_tiles(String scene_path) {
    _enter(scene_path);
    Ref<TileMapLayer> layer = cast<TileMapLayer>(_created_scene->get("_tile_layer"_s));
    assert_true(layer != nullptr && layer->tile_set != nullptr, scene_path);
    if (layer == nullptr || layer->tile_set == nullptr) {
        return;
    }
    Ref<TileSetAtlasSource> source = cast<TileSetAtlasSource>(layer->tile_set->get_source(layer->tile_set->get_source_id(0)));
    for (Int tile_id : each<Int>(MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS().keys())) {
        assert_eq(
            source->get_tile_animation_frames_count(Vector2i(tile_id, 0)),
            MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS()[tile_id].to<Int>(), "%s, Kachel %d"_s % array({scene_path, tile_id}));
    }
}

void TestLocationEntryTurn::test_the_temple_plays_the_water_frames() {
    _assert_animated_tiles(TEMPLE_SCENE_PATH);
}

void TestLocationEntryTurn::test_the_fire_castle_plays_the_lava_frames() {
    _assert_animated_tiles(FIRE_CASTLE_SCENE_PATH);
}

void TestLocationEntryTurn::test_the_skull_keep_plays_the_lava_frames() {
    _assert_animated_tiles(SKULL_KEEP_SCENE_PATH);
}

// --- Und die erste Taste zaehlt zusaetzlich ------------------------------

// Der eigentliche Punkt: n Tastendruecke ergeben n+1 Zuege, weil der
// Rundenkopf einmal vor der Schleife laeuft. Ein Ortsbesuch mit drei
// Aktionen kostet vier Zuege, nicht drei.
void TestLocationEntryTurn::test_the_entry_turn_comes_on_top_of_the_key_turns() {
    Ref<GameStateData> state = _enter(CITY_SCENE_PATH);
    assert_eq(state->turn_counter_state->turns, 1);
    for (Int keycode : array_of<Int>({KEY_X, KEY_X, KEY_X})) {
        Ref<InputEventKey> event = make<InputEventKey>();
        event->keycode = keycode;
        event->physical_keycode = keycode;
        event->pressed = true;
        _created_scene->_unhandled_input(event);
    }
    assert_eq(state->turn_counter_state->turns, 4, "drei Tasten plus der Eintrittszug"_s);
}

// --- Der NPC-Zyklus laeuft mit --------------------------------------------

// `twnq` hat kein `GOSUB7` in Z. 100 -- die Schaedelfeste hat keine
// wandernden Bewohner, ihre Waechter entstehen erst im Hinterhalt. Der
// Zaehler laeuft trotzdem (Test oben). Die beiden Ereigniszeilen dahinter
// (Z. 101 `IFY<9ANDQ0=10`, Z. 102 Waechterwurf auf Gangkacheln) koennen am
// Eingang nicht greifen: er liegt bei Y=36 und auf keiner Gangkachel.
// Deshalb ist der Eintritts-Rundenkopf dort wuerfelfrei.
void TestLocationEntryTurn::test_entering_the_skull_keep_starts_no_combat() {
    _enter(SKULL_KEEP_SCENE_PATH);
    assert_false(invoke(_created_scene, "is_in_combat"_s).to<bool>(), "am Eingang liegt keine Gangkachel"_s);
    assert_eq(invoke(_created_scene, "get_input_mode"_s), SkullKeepController::InputMode::MOVEMENT);
}

void TestLocationEntryTurn::test_entering_the_world_map_costs_a_turn() {
    Ref<GameStateData> state = _enter(WORLD_MAP_SCENE_PATH);
    assert_eq(state->turn_counter_state->turns, 1, "twna Z. 3 faellt auf Z. 4 durch"_s);
}

// `Dungeon3DController._ready()` ueberspringt `_load_and_start()`, solange
// `Engine.is_editor_hint()` wahr ist -- und der MCP-Testrunner laeuft im
// Editor. Deshalb wird der Ladeweg hier explizit nachgeholt, genau wie in
// der Suite `dungeon_3d_controller`. Im gespielten Spiel ruft ihn `_ready()`.
Ref<GameStateData> TestLocationEntryTurn::_enter_dungeon() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    state->turn_counter_state->reset();
    return _start_loaded_dungeon(state);
}

// Der zweite Teil von _enter_dungeon(), fuer Tests, die den Charakter vor
// dem Eintritt noch praeparieren muessen.
Ref<GameStateData> TestLocationEntryTurn::_start_loaded_dungeon(Ref<GameStateData> state) {
    Ref<PackedScene> packed = cast<PackedScene>(ResourceLoader::load(DUNGEON_SCENE_PATH, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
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
    _created_scene = scene;
    // Ausserhalb des Editors hat `_ready()` den Ort schon gestartet.
    if (prop(scene, "_map_data"_s) == nullptr) {
        invoke(scene, "_load_and_start"_s);
    }
    return state;
}

void TestLocationEntryTurn::test_entering_the_dungeon_costs_a_turn() {
    Ref<GameStateData> state = _enter_dungeon();
    assert_eq(state->turn_counter_state->turns, 1, "twnm Z. 99 faellt auf Z. 100 durch"_s);
}

// KORRIGIERT 2026-08-20 (Abweichung Nr. 94). Hier standen
// `test_returning_from_combat_costs_no_turn()` und
// `test_the_combat_suppression_lasts_exactly_one_entry()`. Beide prueften
// eine Ausnahme, die es im Original nicht gibt: `twna` Z. 151 (Flucht) und
// Z. 255/258 (Sieg) springen nach **Z. 3** -- genau die Zeile, aus deren
// Durchfallen auf Z. 4 diese Suite den Eintrittszug herleitet. Die
// Markierung `suppress_world_entry_turn` ist deshalb ersatzlos entfallen.
//
// Was stattdessen gilt: die Rueckkehr aus dem Weltkartenkampf KOSTET einen
// Zug, wie jeder andere Eintritt auch.
void TestLocationEntryTurn::test_returning_from_combat_costs_a_turn() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    // Ohne Rationen wuerfelt Z. 262 in jedem Zug "DU HUNGERST!" -- fuer die
    // Zaehlung egal, aber es haengt eine Fremdregel an den Aufbau.
    state->character->food = CharacterCreationRules::START_FOOD;
    state->turn_counter_state->reset();
    Ref<PackedScene> packed = cast<PackedScene>(ResourceLoader::load(WORLD_MAP_SCENE_PATH, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "world_map.tscn konnte nicht geladen werden"_s);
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
    _created_scene = scene;
    assert_eq(state->turn_counter_state->turns, 1, "Z. 255/258 springen nach Z. 3, und Z. 3 faellt auf Z. 4 durch"_s);
}

// Der Unterschied zwischen den beiden Treibern: `twna` Z. 4 wuerfelt Gift
// bedingungslos, `twnm`/`twnp` Z. 100 nur bei `U$="@"`. Beim `RUN` ist `U$`
// leer, weil `RUN` alle Variablen loescht -- der Dungeoneintritt kann also
// nicht vergiften. Die Regel selbst samt Positivfall steht in der Suite
// `dungeon_turn_head` (`test_idle_turn_ticks_hunger_but_never_poison`);
// hier wird nur belegt, dass der EINTRITT sie benutzt.
void TestLocationEntryTurn::test_entering_the_dungeon_rolls_no_poison() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    state->turn_counter_state->reset();
    Ref<CharacterData> character = state->character;
    character->poison_level = 9;
    // Nahrung auffuellen: sonst schlaegt beim Eintritt der Hungerschaden zu
    // und der Vitalitaetsvergleich unten misst die falsche Ursache.
    character->food = 99;
    Int vitality_before = character->vitality;
    _start_loaded_dungeon(state);
    assert_eq(state->turn_counter_state->turns, 1, "der Zug zaehlt trotzdem"_s);
    assert_eq(character->vitality, vitality_before, "U$ ist beim RUN leer -- kein Giftwurf"_s);
}

// Der eigentliche Grund, warum 79.4 eine eigene Runde war: der Rundenkopf
// enthaelt Todespruefungen. Wer vergiftet und mit einer Vitalitaet eine Stadt
// verlaesst, kann beim Betreten der Weltkarte sterben -- ohne eine Taste zu
// druecken.
//
// Gift und Hunger wuerfeln beide (`twna` Z. 4 `IFFNR(3)=1`, Z. 262
// `IFFNR(3)>1THENRETURN`), deshalb wird der Seed wie in `test_game_state`
// vorher gesucht. Der Prozessor laesst sich austauschen, BEVOR `_ready()`
// laeuft: `instantiate()` erzeugt den Knoten, `_ready()` kommt erst mit
// `add_child()`.
Int TestLocationEntryTurn::_find_deadly_entry_seed() {
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<WorldTurnProcessor> probe = make<WorldTurnProcessor>();
        probe->rng->set_seed(seed_value);
        Ref<CharacterData> probe_character = make<CharacterData>();
        probe_character->character_name = "PROBE"_s;
        probe_character->level = 1;
        probe_character->vitality = 1;
        probe_character->vitality_max = 99;
        probe_character->poison_level = 9;
        probe_character->food = 50;
        if (probe->process_turn(probe_character, WorldTileTypes::Id::TERRAIN_GRASSLAND)->is_dead) {
            return seed_value;
        }
    }
    assert_true(false, "kein toedlicher Seed innerhalb von 300 Versuchen gefunden"_s);
    return -1;
}

// Instanziiert die Weltkarte mit einem vorgegebenen Zufallsseed im
// Rundenkopf. Das `add_child()` ist der Moment, in dem `_ready()` und damit
// der Eintrittszug laeuft.
Ref<Node> TestLocationEntryTurn::_enter_world_map_with_seed(Int seed_value) {
    Ref<PackedScene> packed = cast<PackedScene>(ResourceLoader::load(WORLD_MAP_SCENE_PATH, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "world_map.tscn konnte nicht geladen werden"_s);
    Ref<Node> scene = packed->instantiate();
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>();
    processor->rng->set_seed(seed_value);
    invoke(scene, "set_turn_processor"_s, processor);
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
    _created_scene = scene;
    return scene;
}

void TestLocationEntryTurn::test_the_world_entry_turn_can_kill() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    state->turn_counter_state->reset();
    state->character->level = 1;
    state->character->vitality = 1;
    state->character->vitality_max = 99;
    state->character->poison_level = 9;
    state->character->food = 50;
    Ref<Node> scene = _enter_world_map_with_seed(_find_deadly_entry_seed());
    assert_true(invoke(scene, "is_player_dead"_s).to<bool>(), "der Eintritts-Rundenkopf toetet"_s);
}

// Das bewegliche Gegenstueck, gleicher Seed: ein gesunder Charakter
// ueberlebt denselben Eintritt. Ohne diesen Test saehe auch ein
// Eintrittszug gruen aus, der jeden umbringt.
void TestLocationEntryTurn::test_the_world_entry_turn_spares_a_healthy_character() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    state->turn_counter_state->reset();
    state->character->level = 1;
    state->character->vitality = 99;
    state->character->vitality_max = 99;
    state->character->poison_level = 9;
    state->character->food = 50;
    Ref<Node> scene = _enter_world_map_with_seed(_find_deadly_entry_seed());
    assert_false(invoke(scene, "is_player_dead"_s).to<bool>(), "99 Vitalitaet ueberstehen denselben Wurf"_s);
    assert_eq(state->turn_counter_state->turns, 1, "der Zug zaehlt trotzdem"_s);
}

static const ClassBinder<TestLocationEntryTurn> binder_TestLocationEntryTurn(
    "TestLocationEntryTurn", "res://tests/test_location_entry_turn.gd", [](ClassInfo& c) {
        c.test("test_entering_a_city_costs_a_turn", &TestLocationEntryTurn::test_entering_a_city_costs_a_turn);
        c.test("test_entering_the_castle_costs_a_turn", &TestLocationEntryTurn::test_entering_the_castle_costs_a_turn);
        c.test("test_entering_the_druid_cottage_costs_a_turn", &TestLocationEntryTurn::test_entering_the_druid_cottage_costs_a_turn);
        c.test("test_entering_a_magic_order_costs_a_turn", &TestLocationEntryTurn::test_entering_a_magic_order_costs_a_turn);
        c.test("test_entering_the_fire_castle_costs_a_turn", &TestLocationEntryTurn::test_entering_the_fire_castle_costs_a_turn);
        c.test("test_entering_the_skull_keep_costs_a_turn", &TestLocationEntryTurn::test_entering_the_skull_keep_costs_a_turn);
        c.test("test_the_temple_plays_the_water_frames", &TestLocationEntryTurn::test_the_temple_plays_the_water_frames);
        c.test("test_the_fire_castle_plays_the_lava_frames", &TestLocationEntryTurn::test_the_fire_castle_plays_the_lava_frames);
        c.test("test_the_skull_keep_plays_the_lava_frames", &TestLocationEntryTurn::test_the_skull_keep_plays_the_lava_frames);
        c.test(
            "test_the_entry_turn_comes_on_top_of_the_key_turns", &TestLocationEntryTurn::test_the_entry_turn_comes_on_top_of_the_key_turns);
        c.test("test_entering_the_skull_keep_starts_no_combat", &TestLocationEntryTurn::test_entering_the_skull_keep_starts_no_combat);
        c.test("test_entering_the_world_map_costs_a_turn", &TestLocationEntryTurn::test_entering_the_world_map_costs_a_turn);
        c.test("test_entering_the_dungeon_costs_a_turn", &TestLocationEntryTurn::test_entering_the_dungeon_costs_a_turn);
        c.test("test_returning_from_combat_costs_a_turn", &TestLocationEntryTurn::test_returning_from_combat_costs_a_turn);
        c.test("test_entering_the_dungeon_rolls_no_poison", &TestLocationEntryTurn::test_entering_the_dungeon_rolls_no_poison);
        c.test("test_the_world_entry_turn_can_kill", &TestLocationEntryTurn::test_the_world_entry_turn_can_kill);
        c.test(
            "test_the_world_entry_turn_spares_a_healthy_character",
            &TestLocationEntryTurn::test_the_world_entry_turn_spares_a_healthy_character);
    });

}  // namespace ddd
