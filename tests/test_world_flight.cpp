// Uebersetzt aus tests/test_world_flight.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/map/map_data.h"
#include "game/map/map_tileset_builder.h"
#include "game/map/world_map_view.h"
#include "game/map/world_player.h"
#include "game/map/world_tile_types.h"
#include "game/ui/ingame_screen.h"
#include "game/vision/viewport_visibility_service.h"
#include "game/world/travel_state.h"
#include "game/world/world_encounter_roller.h"
#include "game/world/world_flight_service.h"
#include "game/world/world_turn_processor.h"

namespace ddd {

// Der Flug auf der Feuerechse (`ddd.twna.prg` Z. 22 -> 43-56).
// Analyse: docs/world_flight_analysis.md.
//
// Der Kern ist nicht die Taste, sondern dass die Schleife OHNE Eingabe
// weiterlaeuft: Z. 45 ist kein `IFU$=""GOTO45`, jeder Durchlauf fliegt ein
// Feld weiter. Die Tests fahren die Schleife deshalb mit
// `flight_step_delay_seconds = 0.0` und rufen die Schritte einzeln auf.
class TestWorldFlight : public McpTestSuite {
    DDD_CLASS(TestWorldFlight, McpTestSuite)
public:
    class NoEncounterRoller : public WorldEncounterRoller {
        DDD_CLASS(TestWorldFlight::NoEncounterRoller, WorldEncounterRoller)
    public:
        Ref<WorldEncounterData> roll(Vector2i _world_position, Int _terrain_id, Ref<CharacterData> _character, Int _travel_mode) override;
    };

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    void _cleanup_created_state();
    Ref<GameStateData> _reset_state();
    Ref<WorldMapView> _load_world_scene();
    void _press_key(Ref<WorldMapView> scene, Int keycode);
    void test_takeoff_needs_the_fire_lizard();
    void test_only_four_tiles_are_landable();
    void test_forest_is_the_surprising_exception();
    void test_wing_beat_falls_on_every_eighth_step();
    void test_initial_direction_is_north();
    void test_turn_counter_advances_without_processing_a_turn();
    void test_l_without_the_fire_lizard_says_wie_bitte();
    void test_takeoff_announces_itself_and_starts_flying_north();
    void test_flight_advances_without_any_input();
    void test_direction_key_only_turns_and_does_not_step();
    void test_other_keys_do_nothing_while_flying();
    void test_flight_ignores_terrain_that_blocks_walking();
    void test_landing_on_a_forbidden_tile_prints_nicht_hier_and_keeps_flying();
    void test_landing_on_grassland_ends_the_flight_and_keeps_the_mount();
    void test_riding_the_fire_lizard_on_the_ground_walks_like_on_foot();
    Int _shadowed_cells(Ref<WorldMapView> scene);
    void test_nothing_is_shaded_while_flying();
    void test_a_parked_vehicle_covers_the_flying_mount();
    void test_landing_runs_a_full_turn();
};

String TestWorldFlight::suite_name() {
    return "world_flight"_s;
}

Ref<SceneTree> TestWorldFlight::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestWorldFlight::_game_state() {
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

void TestWorldFlight::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<GameStateData> TestWorldFlight::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    state->begin_new_game();
    state->player_map_position = Vector2i(65, 89);
    return state;
}

Ref<WorldMapView> TestWorldFlight::_load_world_scene() {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/map/world_map.tscn"_s));
    assert_true(packed_scene != nullptr, "world_map.tscn konnte nicht geladen werden"_s);
    Ref<WorldMapView> scene = cast<WorldMapView>(packed_scene->instantiate());
    assert_true(scene != nullptr, "world_map.tscn hat kein WorldMapView-Skript"_s);
    // Kein Timer -- die Schritte werden im Test einzeln ausgeloest.
    scene->flight_step_delay_seconds = 0.0;
    scene->set_encounter_roller(make<TestWorldFlight::NoEncounterRoller>());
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

void TestWorldFlight::_press_key(Ref<WorldMapView> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

// --- Die Regeln (WorldFlightService) ---

void TestWorldFlight::test_takeoff_needs_the_fire_lizard() {
    // Z. 43: `IFPEEK(49157)<5GOTO33`.
    assert_false(WorldFlightService::can_take_off(TravelState::Mode::ON_FOOT));
    assert_false(WorldFlightService::can_take_off(TravelState::Mode::HORSE));
    assert_false(WorldFlightService::can_take_off(TravelState::Mode::MOUNT));
    assert_false(WorldFlightService::can_take_off(TravelState::Mode::SHIP));
    assert_true(WorldFlightService::can_take_off(TravelState::Mode::FLYING_MOUNT));
}

void TestWorldFlight::test_only_four_tiles_are_landable() {
    // Z. 55: `IFZ>2ANDZ<8ANDZ<>5GOTO4`.
    Array expected = array(
        {WorldTileTypes::Id::TERRAIN_GRASSLAND, WorldTileTypes::Id::TERRAIN_BUSHLAND, WorldTileTypes::Id::TERRAIN_SWAMP,
         WorldTileTypes::Id::TERRAIN_DESERT});
    for (Int tile_id = 0; tile_id < 20; ++tile_id) {
        assert_eq(WorldFlightService::can_land(tile_id), expected.has(tile_id), "Landeregel weicht bei Kachel %d ab"_s % tile_id);
    }
}

void TestWorldFlight::test_forest_is_the_surprising_exception() {
    // `ANDZ<>5` ist die einzige Ausnahme mitten im erlaubten Bereich --
    // wer sie uebersieht, landet auch im Wald.
    assert_false(WorldFlightService::can_land(WorldTileTypes::Id::TERRAIN_FOREST));
}

void TestWorldFlight::test_wing_beat_falls_on_every_eighth_step() {
    // Z. 588: `IFPEEK(49208)AND7THENRETURN`.
    Int beats = 0;
    for (Int counter = 0; counter < 64; ++counter) {
        if (WorldFlightService::is_wing_beat_step(counter)) {
            beats += 1;
            assert_eq(counter % 8, 0, "Fluegelschlag bei Zaehlerstand %d"_s % counter);
        }
    }
    assert_eq(beats, 8, "acht Schlaege auf 64 Schritte"_s);
}

void TestWorldFlight::test_initial_direction_is_north() {
    // Z. 44 `J=.` und Z. 50 `ONJ+1GOSUB51,…` -> Zeile 51 = SYS4563 = Norden.
    assert_eq(WorldFlightService::INITIAL_DIRECTION, Vector2i::UP);
}

// --- Der Zugzaehler laeuft, die Runde nicht (Z. 50 `SYS5440`) ---

void TestWorldFlight::test_turn_counter_advances_without_processing_a_turn() {
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>();
    Ref<CharacterData> character = make<CharacterData>();
    character->vitality = 50;
    character->vitality_max = 50;
    character->food = 0;
    character->poison_level = 5;
    Int vitality_before = character->vitality;
    for (Int i = 0; i < 200; ++i) {
        processor->advance_turn_counter();
    }
    assert_eq(processor->get_turn_count(), 200);
    assert_eq(character->vitality, vitality_before, "kein Hunger-/Giftschaden im Flug"_s);
    assert_eq(character->poison_level, 5, "kein Sumpfgas im Flug"_s);
}

// --- Die Schleife (WorldMapView) ---

void TestWorldFlight::test_l_without_the_fire_lizard_says_wie_bitte() {
    Ref<GameStateData> state = _reset_state();
    state->travel_state->mode = TravelState::Mode::ON_FOOT;
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_L);
    assert_false(scene->is_flying(), "ohne Feuerechse hebt niemand ab"_s);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    // Z. 43 springt auf Z. 33, und Z. 33 hat kein `SYS5681` davor -- die
    // Meldung haengt sich wie "WARTEN..." an das Dreieck aus Z. 9 an
    // (2026-08-10 korrigiert, zusammen mit derselben Stelle fuer `H`).
    assert_true(
        lines.has(IngameScreen::MOVEMENT_CURSOR + WorldFlightService::UNKNOWN_COMMAND_TEXT),
        "Z. 43 springt auf Z. 33: %s"_s % array({lines}));
    scene->queue_free();
    _cleanup_created_state();
}

void TestWorldFlight::test_takeoff_announces_itself_and_starts_flying_north() {
    Ref<GameStateData> state = _reset_state();
    state->travel_state->mode = TravelState::Mode::FLYING_MOUNT;
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_L);
    assert_true(scene->is_flying());
    assert_eq(scene->get_flight_direction(), Vector2i::UP);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    // Z. 44: die Ansage steht zwischen den Anfuehrungszeichen des
    // Ortszeichensatzes.
    String quoted =
        "%s%s%s"_s % array({LocationDialogueStep::QUOTE_GLYPH, WorldFlightService::TAKEOFF_TEXT, LocationDialogueStep::QUOTE_GLYPH});
    // Nr. 308d, am Original gemessen: die Ansage haengt an der
    // Cursorzeile -- `▶"IN DIE LÜFTE!"`.
    assert_true(lines.has(IngameScreen::MOVEMENT_CURSOR + quoted), "Abflugansage fehlt: %s"_s % array({lines}));
    scene->_is_flying = false;
    scene->queue_free();
    _cleanup_created_state();
}

// Der wichtigste Test der Suite: ohne jede Eingabe fliegt die Echse weiter.
void TestWorldFlight::test_flight_advances_without_any_input() {
    Ref<GameStateData> state = _reset_state();
    state->travel_state->mode = TravelState::Mode::FLYING_MOUNT;
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_L);
    Vector2i start = scene->get_player()->map_position;
    for (Int i = 0; i < 5; ++i) {
        scene->_advance_flight_step();
    }
    assert_eq(
        scene->get_player()->map_position, start + Vector2i::UP * 5,
        "fuenf Schleifendurchlaeufe ohne Taste muessen fuenf Felder ergeben"_s);
    scene->_is_flying = false;
    scene->queue_free();
    _cleanup_created_state();
}

void TestWorldFlight::test_direction_key_only_turns_and_does_not_step() {
    // Z. 46-49 setzen `J` und drucken den Namen -- der Schritt kommt erst in
    // Z. 50.
    Ref<GameStateData> state = _reset_state();
    state->travel_state->mode = TravelState::Mode::FLYING_MOUNT;
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_L);
    Vector2i before = scene->get_player()->map_position;
    _press_key(scene, KEY_RIGHT);
    assert_eq(scene->get_flight_direction(), Vector2i::RIGHT);
    assert_eq(scene->get_player()->map_position, before, "die Richtungstaste selbst bewegt nicht"_s);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    // Nr. 308d, am Original gemessen: `▶OSTEN` an der Cursorzeile.
    assert_true(lines.has(IngameScreen::MOVEMENT_CURSOR + "OSTEN"_s), "Richtungsname fehlt: %s"_s % array({lines}));
    scene->_advance_flight_step();
    assert_eq(scene->get_player()->map_position, before + Vector2i::RIGHT);
    scene->_is_flying = false;
    scene->queue_free();
    _cleanup_created_state();
}

void TestWorldFlight::test_other_keys_do_nothing_while_flying() {
    // Z. 45-49 kennen keinen Sammelzweig: `W`, `I`, `K` und die Leertaste
    // fallen durch, die Hauptschleife wird nicht erreicht.
    Ref<GameStateData> state = _reset_state();
    state->travel_state->mode = TravelState::Mode::FLYING_MOUNT;
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_L);
    Vector2i before = scene->get_player()->map_position;
    TypedArray<String> lines_before = scene->get_ingame_screen()->_message_lines.duplicate();
    for (Int keycode : array_of<Int>({KEY_W, KEY_I, KEY_K, KEY_SPACE, KEY_P})) {
        _press_key(scene, keycode);
    }
    assert_true(scene->is_flying(), "keine dieser Tasten beendet den Flug"_s);
    assert_eq(scene->get_player()->map_position, before);
    assert_eq(scene->get_ingame_screen()->_message_lines, lines_before, "keine dieser Tasten schreibt etwas"_s);
    scene->_is_flying = false;
    scene->queue_free();
    _cleanup_created_state();
}

void TestWorldFlight::test_flight_ignores_terrain_that_blocks_walking() {
    // Z. 51-54 rufen die Bewegungsroutinen direkt auf, ohne das
    // `SYS4877`/`PEEK(182)`-Gate der Z. 15-18.
    Ref<GameStateData> state = _reset_state();
    state->travel_state->mode = TravelState::Mode::FLYING_MOUNT;
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_L);
    Ref<WorldPlayer> player = scene->get_player();
    Ref<MapData> map_data = scene->get_map_data();
    bool crossed_blocked_tile = false;
    for (Int i = 0; i < 40; ++i) {
        scene->_advance_flight_step();
        Int tile_id = map_data->get_tile_id(player->map_position);
        if (WorldTileTypes::is_access_blocked(tile_id, WorldTileTypes::TravelMode::FOOT)) {
            crossed_blocked_tile = true;
            break;
        }
    }
    assert_true(crossed_blocked_tile, "der Flug muss ueber ein zu Fuss gesperrtes Feld gekommen sein"_s);
    scene->_is_flying = false;
    scene->queue_free();
    _cleanup_created_state();
}

void TestWorldFlight::test_landing_on_a_forbidden_tile_prints_nicht_hier_and_keeps_flying() {
    // Z. 55/56: "LANDE!" wird IMMER gedruckt, danach erst geprueft.
    Ref<GameStateData> state = _reset_state();
    state->travel_state->mode = TravelState::Mode::FLYING_MOUNT;
    // (68|89) ist Wald -- der lehrreiche Fall: zu Fuss begehbar, aber
    // laut Z. 55 (`ANDZ<>5`) trotzdem nicht landbar.
    state->player_map_position = Vector2i(68, 89);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_L);
    Int tile_id = scene->get_player()->get_current_tile_id();
    assert_eq(tile_id, WorldTileTypes::Id::TERRAIN_FOREST, "Testfeld muss Wald sein"_s);
    assert_false(WorldFlightService::can_land(tile_id), "Wald darf nicht landbar sein"_s);
    bool landed = scene->_try_land();
    assert_false(landed);
    assert_true(scene->is_flying(), "ein misslungener Landeversuch beendet den Flug nicht"_s);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    assert_true(lines.has(WorldFlightService::BLOCKED_LANDING_TEXT), "Meldung fehlt: %s"_s % array({lines}));
    String quoted =
        "%s%s%s"_s % array({LocationDialogueStep::QUOTE_GLYPH, WorldFlightService::LANDING_TEXT, LocationDialogueStep::QUOTE_GLYPH});
    // Nr. 308d: `▶"LANDE!"` / `NICHT HIER!` / leer / `▶` -- Z. 56
    // `SYS5681:PRINT"NICHT HIER!":SYS5681:SYS5681:PRINT"▶"`.
    Int at = lines.find(IngameScreen::MOVEMENT_CURSOR + quoted);
    assert_true(at >= 0, "die Ansage steht auch beim Fehlversuch: %s"_s % array({lines}));
    assert_eq(
        lines.slice(at, at + 4),
        array({IngameScreen::MOVEMENT_CURSOR + quoted, WorldFlightService::BLOCKED_LANDING_TEXT, ""_s, IngameScreen::MOVEMENT_CURSOR}),
        "Leerzeile vor dem neuen Cursor, war: %s"_s % array({lines}));
    scene->_is_flying = false;
    scene->queue_free();
    _cleanup_created_state();
}

void TestWorldFlight::test_landing_on_grassland_ends_the_flight_and_keeps_the_mount() {
    Ref<GameStateData> state = _reset_state();
    state->travel_state->mode = TravelState::Mode::FLYING_MOUNT;
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_L);
    // Ein landbares Feld suchen, indem tatsaechlich dorthin geflogen wird.
    Ref<WorldPlayer> player = scene->get_player();
    bool found = false;
    for (Int i = 0; i < 60; ++i) {
        scene->_advance_flight_step();
        if (WorldFlightService::can_land(player->get_current_tile_id())) {
            found = true;
            break;
        }
    }
    assert_true(found, "innerhalb von 60 Feldern muss ein landbares Feld kommen"_s);
    bool landed = scene->_try_land();
    assert_true(landed);
    assert_false(scene->is_flying());
    // Z. 55 `GOTO4` setzt $C005 nicht zurueck -- der Spieler sitzt weiter auf
    // der Echse.
    assert_eq(state->travel_state->mode, TravelState::Mode::FLYING_MOUNT);
    assert_eq(state->player_map_position, player->map_position);
    scene->queue_free();
    _cleanup_created_state();
}

// --- Nach dem Landen muss man laufen koennen ---

void TestWorldFlight::test_riding_the_fire_lizard_on_the_ground_walks_like_on_foot() {
    // Kollisionsroutine $12DA (ddd.asmb.asm): nur $C005 == 4 (Schiff) hat
    // einen eigenen Zweig; Modus 5 laeuft durch denselben wie Modus 1.
    for (Int tile_id = 0; tile_id < 20; ++tile_id) {
        [&] {
            const bool part1 = WorldTileTypes::is_access_allowed(tile_id, WorldTileTypes::TravelMode::FLIGHT);
            const bool part2 = WorldTileTypes::is_access_allowed(tile_id, WorldTileTypes::TravelMode::FOOT);
            const String part3 = "Kachel %d: Feuerechse am Boden muss wie zu Fuss behandelt werden"_s % tile_id;
            return assert_eq(part1, part2, part3);
        }();
        [&] {
            const bool part1 = WorldTileTypes::is_access_known(tile_id, WorldTileTypes::TravelMode::FLIGHT);
            const bool part2 = WorldTileTypes::is_access_known(tile_id, WorldTileTypes::TravelMode::FOOT);
            const String part3 = "Kachel %d: kein 'NICHT HIER!' aus einer UNKNOWN-Luecke"_s % tile_id;
            return assert_eq(part1, part2, part3);
        }();
    }
}

// Ein Wuerfler, der NIE ausloest. Er wird VOR `add_child()` gesetzt, weil
// der Eintritts-Rundenkopf (`_process_world_entry_turn()`) in `_ready()`
// laeuft und seit Abweichung Nr. 93 auch den Begegnungswurf aus Z. 10-12
// enthaelt: steht der Spieler beim Laden auf Sumpf, Bruecke oder Wald,
// faengt die Szene sonst mit 5-20 %% Wahrscheinlichkeit einen Kampf an, und
// jede folgende Taste laeuft ins Leere. Tests, die eine Begegnung WOLLEN,
// setzen danach ihren eigenen Wuerfler.
// --- Nr. 401: Sicht im Flug, Zug bei der Landung ---

Int TestWorldFlight::_shadowed_cells(Ref<WorldMapView> scene) {
    Int count = 0;
    for (PackedInt32Array row : scene->_last_viewport_cells) {
        count += row.count(ViewportVisibilityService::SHADOW_TILE_VALUE);
    }
    return count;
}

// Z. 50 laesst `SYS4482` aus der Bildaufbaukette von Z. 583 weg: im Flug
// verdecken Wald und Gebirge nichts. Nach der Landung (Z. 4 `SYS5966`) gilt
// die Sichtlinie wieder.
void TestWorldFlight::test_nothing_is_shaded_while_flying() {
    Ref<GameStateData> state = _reset_state();
    state->travel_state->mode = TravelState::Mode::FLYING_MOUNT;
    Ref<WorldMapView> scene = _load_world_scene();
    scene->use_original_viewport = true;
    scene->get_player()->place_at(Vector2i(104, 22));
    scene->_draw_original_viewport();
    assert_gt(_shadowed_cells(scene), 0, "am Boden verdeckt das Gebirge die Sicht"_s);
    _press_key(scene, KEY_L);
    scene->_advance_flight_step();
    assert_eq(_shadowed_cells(scene), 0, "im Flug ist alles zu sehen"_s);
    scene->_is_flying = false;
    scene->_draw_original_viewport();
    assert_gt(_shadowed_cells(scene), 0);
    scene->queue_free();
    _cleanup_created_state();
}

// Nr. 493: Z. 50 zeichnet die Echse vor den Fahrzeugen, `$174E` danach.
void TestWorldFlight::test_a_parked_vehicle_covers_the_flying_mount() {
    Ref<GameStateData> state = _reset_state();
    state->travel_state->mode = TravelState::Mode::FLYING_MOUNT;
    Ref<WorldMapView> scene = _load_world_scene();
    scene->use_original_viewport = true;
    Vector2i cell = scene->get_player()->map_position;
    state->travel_state->vehicle_positions.set(TravelState::Mode::HORSE, cell);
    Vector2i center = Vector2i(5, 5);
    Vector2i horse = Vector2i(MapTilesetBuilder::get_actor_atlas_x_for_graphic_id(28), 0);
    Vector2i lizard = Vector2i(MapTilesetBuilder::get_actor_atlas_x_for_graphic_id(31), 0);
    scene->_draw_original_viewport();
    assert_eq(scene->get_actor_layer()->get_cell_atlas_coords(center), lizard, "am Boden liegt die Echse oben"_s);
    scene->_is_flying = true;
    scene->_draw_original_viewport();
    assert_eq(scene->get_actor_layer()->get_cell_atlas_coords(center), horse, "im Flug das Pferd"_s);
    scene->_is_flying = false;
    scene->_draw_original_viewport(true);
    assert_eq(scene->get_actor_layer()->get_cell_atlas_coords(center), horse, "ebenso zwischen zwei Galoppschritten"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Z. 55 springt nach Z. 4: die Landung ist ein voller Zug.
void TestWorldFlight::test_landing_runs_a_full_turn() {
    Ref<GameStateData> state = _reset_state();
    state->travel_state->mode = TravelState::Mode::FLYING_MOUNT;
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_L);
    scene->get_player()->place_at(Vector2i(92, 40));
    Int before = scene->_turn_processor->get_turn_count();
    assert_true(scene->_try_land());
    assert_eq(scene->_turn_processor->get_turn_count(), before + 1);
    scene->queue_free();
    _cleanup_created_state();
}

static const ClassBinder<TestWorldFlight> binder_TestWorldFlight("TestWorldFlight", "res://tests/test_world_flight.gd", [](ClassInfo& c) {
    c.test("test_takeoff_needs_the_fire_lizard", &TestWorldFlight::test_takeoff_needs_the_fire_lizard);
    c.test("test_only_four_tiles_are_landable", &TestWorldFlight::test_only_four_tiles_are_landable);
    c.test("test_forest_is_the_surprising_exception", &TestWorldFlight::test_forest_is_the_surprising_exception);
    c.test("test_wing_beat_falls_on_every_eighth_step", &TestWorldFlight::test_wing_beat_falls_on_every_eighth_step);
    c.test("test_initial_direction_is_north", &TestWorldFlight::test_initial_direction_is_north);
    c.test("test_turn_counter_advances_without_processing_a_turn", &TestWorldFlight::test_turn_counter_advances_without_processing_a_turn);
    c.test("test_l_without_the_fire_lizard_says_wie_bitte", &TestWorldFlight::test_l_without_the_fire_lizard_says_wie_bitte);
    c.test(
        "test_takeoff_announces_itself_and_starts_flying_north", &TestWorldFlight::test_takeoff_announces_itself_and_starts_flying_north);
    c.test("test_flight_advances_without_any_input", &TestWorldFlight::test_flight_advances_without_any_input);
    c.test("test_direction_key_only_turns_and_does_not_step", &TestWorldFlight::test_direction_key_only_turns_and_does_not_step);
    c.test("test_other_keys_do_nothing_while_flying", &TestWorldFlight::test_other_keys_do_nothing_while_flying);
    c.test("test_flight_ignores_terrain_that_blocks_walking", &TestWorldFlight::test_flight_ignores_terrain_that_blocks_walking);
    c.test(
        "test_landing_on_a_forbidden_tile_prints_nicht_hier_and_keeps_flying",
        &TestWorldFlight::test_landing_on_a_forbidden_tile_prints_nicht_hier_and_keeps_flying);
    c.test(
        "test_landing_on_grassland_ends_the_flight_and_keeps_the_mount",
        &TestWorldFlight::test_landing_on_grassland_ends_the_flight_and_keeps_the_mount);
    c.test(
        "test_riding_the_fire_lizard_on_the_ground_walks_like_on_foot",
        &TestWorldFlight::test_riding_the_fire_lizard_on_the_ground_walks_like_on_foot);
    c.test("test_nothing_is_shaded_while_flying", &TestWorldFlight::test_nothing_is_shaded_while_flying);
    c.test("test_a_parked_vehicle_covers_the_flying_mount", &TestWorldFlight::test_a_parked_vehicle_covers_the_flying_mount);
    c.test("test_landing_runs_a_full_turn", &TestWorldFlight::test_landing_runs_a_full_turn);
});

Ref<WorldEncounterData> TestWorldFlight::NoEncounterRoller::roll(
    Vector2i _world_position, Int _terrain_id, Ref<CharacterData> _character, Int _travel_mode) {
    return nullptr;
}

static const ClassBinder<TestWorldFlight::NoEncounterRoller> binder_TestWorldFlight_NoEncounterRoller(
    "TestWorldFlight::NoEncounterRoller", "", [](ClassInfo&) {

    });

}  // namespace ddd
