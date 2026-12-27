// Uebersetzt aus tests/test_world_gallop_key.gd
#include "tests/suite.h"

#include "game/character/character_creation_rules.h"
#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/map/map_data.h"
#include "game/map/world_map_view.h"
#include "game/map/world_player.h"
#include "game/map/world_tile_types.h"
#include "game/ui/ingame_screen.h"
#include "game/world/travel_state.h"
#include "game/world/world_encounter_roller.h"
#include "game/world/world_flight_service.h"
#include "game/world/world_gallop_service.h"
#include "game/world/world_monster_slot.h"
#include "game/world/world_monster_state.h"
#include "game/world/world_turn_processor.h"
#include "game/world/world_turn_result.h"

namespace ddd {

// Die Galopptaste `H` (`ddd.twna.prg` Z. 21 -> 40-42, Wirkung in Z. 582).
// Analyse: docs/world_gallop_key_analysis.md.
//
// Der Kern ist nicht die Taste, sondern der Doppelschritt: Z. 583 springt auf
// Z. 15 zurueck, OHNE ein neues `GETU$`. Ein Tastendruck bewegt das Pferd
// zwei und das Einhorn drei Felder -- beides live gemessen.
class TestWorldGallopKey : public McpTestSuite {
    DDD_CLASS(TestWorldGallopKey, McpTestSuite)
public:
    // (65|89) ist Grasland; noerdlich davon geht es mehrere Felder weit weiter,
    // also reicht der Platz auch fuer den Dreifachschritt des Einhorns.
    static constexpr Vector2i START_POSITION = Vector2i(65, 89);

    class StubTurnProcessor : public WorldTurnProcessor {
        DDD_CLASS(TestWorldGallopKey::StubTurnProcessor, WorldTurnProcessor)
    public:
        Ref<WorldTurnResult> process_turn(Ref<CharacterData> _character, Int _terrain_id, bool _burns_on_lava = false) override;
    };

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    void _cleanup_created_state();
    Ref<GameStateData> _reset_state();
    Ref<WorldMapView> _load_world_scene();
    void _press_key(Ref<WorldMapView> scene, Int keycode);
    void test_only_horse_and_unicorn_may_toggle();
    void test_the_two_calls_are_huehaa_and_hooh();
    void test_a_walking_turn_is_always_one_step();
    void test_horse_gallops_two_and_unicorn_three();
    void test_ship_and_fire_lizard_stay_single_stepped_even_with_the_flag();
    void test_one_terrain_takes_the_gallop_away();
    void test_the_step_interval_is_the_measured_one();
    void test_mounting_clears_the_flag();
    void test_the_flag_survives_a_save();
    void test_h_on_foot_says_wie_bitte();
    void test_h_toggles_and_announces_both_ways();
    void test_the_call_is_framed_by_the_location_quote_glyph();
    void test_a_galloping_horse_moves_two_fields_per_key();
    void test_a_galloping_unicorn_moves_three_fields_per_key();
    void test_without_the_flag_the_horse_walks_one_field();
    void test_the_second_step_prints_its_direction_without_the_triangle();
    void test_the_turn_is_processed_once_for_the_whole_gallop();
    void test_a_blocked_follow_up_step_still_prints_its_direction();
    Vector2i _find_coast_start(Ref<MapData> map_data);
    bool _walkable(Ref<MapData> map_data, Vector2i position);
    Ref<WorldMapView> _press_north_with_monster_at(Int mode, Int distance);
    void test_a_monster_blocks_the_step();
    void test_a_monster_ends_the_gallop();
};

String TestWorldGallopKey::suite_name() {
    return "world_gallop_key"_s;
}

Ref<SceneTree> TestWorldGallopKey::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestWorldGallopKey::_game_state() {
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

void TestWorldGallopKey::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<GameStateData> TestWorldGallopKey::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    state->begin_new_game();
    state->player_map_position = START_POSITION;
    // Siehe test_world_turn_messages: der Platzhaltercharakter hungert,
    // sonst schiebt "DU HUNGERST!" Zeilen in die Pruefungen.
    state->character->food = CharacterCreationRules::START_FOOD;
    return state;
}

Ref<WorldMapView> TestWorldGallopKey::_load_world_scene() {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/map/world_map.tscn"_s));
    assert_true(packed_scene != nullptr, "world_map.tscn konnte nicht geladen werden"_s);
    Ref<WorldMapView> scene = cast<WorldMapView>(packed_scene->instantiate());
    assert_true(scene != nullptr, "world_map.tscn hat kein WorldMapView-Skript"_s);
    // Ohne Timer laeuft die Schrittfolge synchron durch -- der Testrunner
    // wartet eine Koroutine nicht ab.
    scene->gallop_step_delay_seconds = 0.0;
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
    scene->set_turn_processor(make<TestWorldGallopKey::StubTurnProcessor>());
    Ref<WorldEncounterRoller> roller = make<WorldEncounterRoller>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(7);
    roller->rng = rng;
    scene->set_encounter_roller(roller);
    Ref<RandomNumberGenerator> monster_rng = make<RandomNumberGenerator>();
    monster_rng->set_seed(1);
    scene->set_monster_rng(monster_rng);
    return scene;
}

void TestWorldGallopKey::_press_key(Ref<WorldMapView> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

// --- Die Regel (WorldGallopService) ---

void TestWorldGallopKey::test_only_horse_and_unicorn_may_toggle() {
    // Z. 40: `IFPEEK(49157)<2ORPEEK(49157)>3GOTO33`.
    assert_false(WorldGallopService::can_toggle(TravelState::Mode::ON_FOOT));
    assert_true(WorldGallopService::can_toggle(TravelState::Mode::HORSE));
    assert_true(WorldGallopService::can_toggle(TravelState::Mode::MOUNT));
    assert_false(WorldGallopService::can_toggle(TravelState::Mode::SHIP));
    assert_false(WorldGallopService::can_toggle(TravelState::Mode::FLYING_MOUNT));
}

void TestWorldGallopKey::test_the_two_calls_are_huehaa_and_hooh() {
    // Z. 41/42. Das Zeichen zwischen H und HAA ist PETSCII $5D, im
    // Zeichensatz des Spiels ein Ü -- live aus dem Bildschirmspeicher
    // gelesen (Schirmcode $1D).
    assert_eq(WorldGallopService::toggle_message(true), "HÜHAA!"_s);
    assert_eq(WorldGallopService::toggle_message(false), "HOOH!"_s);
    assert_false(WorldGallopService::GALLOP_ON_TEXT.contains("Ö"_s), "kein HÖHAA"_s);
}

void TestWorldGallopKey::test_a_walking_turn_is_always_one_step() {
    for (Int mode : array_of<Int>(
             {TravelState::Mode::ON_FOOT, TravelState::Mode::HORSE, TravelState::Mode::MOUNT, TravelState::Mode::SHIP,
              TravelState::Mode::FLYING_MOUNT})) {
        assert_eq(
            WorldGallopService::steps_per_turn(mode, false, WorldTileTypes::Id::TERRAIN_GRASSLAND), 1,
            "ohne Galopp ist Modus %d einschrittig"_s % mode);
    }
}

void TestWorldGallopKey::test_horse_gallops_two_and_unicorn_three() {
    // Live gemessen: ein Tastendruck bewegte das Pferd von y=72 auf 70 und
    // das Einhorn von y=68 auf 65.
    Int grass = WorldTileTypes::Id::TERRAIN_GRASSLAND;
    assert_eq(WorldGallopService::steps_per_turn(TravelState::Mode::HORSE, true, grass), 2);
    assert_eq(WorldGallopService::steps_per_turn(TravelState::Mode::MOUNT, true, grass), 3);
}

void TestWorldGallopKey::test_ship_and_fire_lizard_stay_single_stepped_even_with_the_flag() {
    // Z. 582 `WH>2` faengt sie ab -- zweite Sperre neben Z. 40.
    Int grass = WorldTileTypes::Id::TERRAIN_GRASSLAND;
    assert_eq(WorldGallopService::steps_per_turn(TravelState::Mode::SHIP, true, grass), 1);
    assert_eq(WorldGallopService::steps_per_turn(TravelState::Mode::FLYING_MOUNT, true, grass), 1);
    assert_eq(WorldGallopService::steps_per_turn(TravelState::Mode::ON_FOOT, true, grass), 1);
}

void TestWorldGallopKey::test_one_terrain_takes_the_gallop_away() {
    // Z. 582 `PEEK(2)=5` -- Kachel 5 ist der WALD. Der hier notierte
    // Verdacht ("vermutlich ist die Katalogzuordnung 4/5 vertauscht") ist
    // seit 2026-08-14 belegt und aufgeloest: Kachel 4 ist Buschland,
    // Kachel 5 ist Wald (world_tile_types.gd Klassendoku,
    // docs/world_tile_catalog.md Abschnitt 2.1). Damit passen alle drei
    // Indizien zusammen: das Handbuch schreibt den fehlenden Galoppvorteil
    // dem Wald zu, Z. 12 setzt dort die WALDSCHRATE an, und Z. 582 nimmt
    // genau auf Kachel 5 den Galopp weg.
    // Geprueft wird weiterhin die belegte Kachel-ID, kein Name.
    assert_eq(WorldGallopService::NO_GALLOP_TILE_ID, 5);
    for (Int tile_id = 0; tile_id < WorldTileTypes::TILE_COUNT; ++tile_id) {
        Int expected = tile_id == WorldGallopService::NO_GALLOP_TILE_ID ? 1 : 2;
        assert_eq(WorldGallopService::steps_per_turn(TravelState::Mode::HORSE, true, tile_id), expected, "Kachel %d"_s % tile_id);
    }
}

void TestWorldGallopKey::test_the_step_interval_is_the_measured_one() {
    // 216 216 Takte / 985 248 Hz (PAL) = 0,2194 s. Es gibt keine
    // Warteschleife -- das ist die Ausfuehrungszeit von Z. 582/583/15.
    assert_true(is_equal_approx(WorldGallopService::STEP_INTERVAL_SECONDS, 0.219));
    assert_true(
        WorldGallopService::STEP_INTERVAL_SECONDS > WorldFlightService::STEP_INTERVAL_SECONDS,
        "ein Galoppschritt ist langsamer als ein Flugschritt"_s);
}

// --- Der Merker (TravelState) ---

void TestWorldGallopKey::test_mounting_clears_the_flag() {
    // Z. 420 beginnt die BESTEIGE-Zeile mit `POKE49346,.`.
    Ref<TravelState> travel = make<TravelState>();
    travel->acquire_vehicle(TravelState::Mode::HORSE, Vector2i(10, 10));
    travel->gallop_active = true;
    assert_true(travel->board(TravelState::Mode::HORSE));
    assert_false(travel->gallop_active);
}

void TestWorldGallopKey::test_the_flag_survives_a_save() {
    // `$C0C2` liegt innerhalb des gespeicherten Bereichs `$C000`-`$C0D0`.
    Ref<TravelState> travel = make<TravelState>();
    travel->mode = TravelState::Mode::MOUNT;
    travel->gallop_active = true;
    Ref<TravelState> restored = TravelState::from_dictionary(travel->to_dictionary());
    assert_true(restored->gallop_active);
    assert_eq(restored->mode, TravelState::Mode::MOUNT);
    assert_false(TravelState::from_dictionary(Dictionary())->gallop_active, "Vorgabe ist Schritt"_s);
}

// --- Die Taste (WorldMapView) ---

void TestWorldGallopKey::test_h_on_foot_says_wie_bitte() {
    Ref<GameStateData> state = _reset_state();
    state->travel_state->mode = TravelState::Mode::ON_FOOT;
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_H);
    assert_false(state->travel_state->gallop_active);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    // Z. 40 springt auf Z. 33, und Z. 33 hat kein `SYS5681` davor -- die
    // Meldung haengt sich an das Dreieck an.
    assert_true(
        lines.has(IngameScreen::MOVEMENT_CURSOR + WorldMapView::UNKNOWN_COMMAND_TEXT()),
        "WIE BITTE..? fehlt oder steht ohne Dreieck: %s"_s % array({lines}));
    scene->queue_free();
    _cleanup_created_state();
}

void TestWorldGallopKey::test_h_toggles_and_announces_both_ways() {
    Ref<GameStateData> state = _reset_state();
    state->travel_state->mode = TravelState::Mode::HORSE;
    Ref<WorldMapView> scene = _load_world_scene();
    String quote = LocationDialogueStep::QUOTE_GLYPH;
    _press_key(scene, KEY_H);
    assert_true(state->travel_state->gallop_active, "Z. 41 setzt den Merker"_s);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    assert_true(
        lines.has("%s%s%s%s"_s % array({IngameScreen::MOVEMENT_CURSOR, quote, WorldGallopService::GALLOP_ON_TEXT, quote})),
        "HÜHAA-Zeile fehlt: %s"_s % array({lines}));
    _press_key(scene, KEY_H);
    assert_false(state->travel_state->gallop_active, "Z. 41 ist ein Umschalter"_s);
    lines = scene->get_ingame_screen()->_message_lines;
    assert_true(
        lines.has("%s%s%s%s"_s % array({IngameScreen::MOVEMENT_CURSOR, quote, WorldGallopService::GALLOP_OFF_TEXT, quote})),
        "HOOH-Zeile fehlt: %s"_s % array({lines}));
    scene->queue_free();
    _cleanup_created_state();
}

void TestWorldGallopKey::test_the_call_is_framed_by_the_location_quote_glyph() {
    // Z. 41/42 `PRINT"%HÜHAA!%"` -- das `%` ist im Zeichensatz das
    // Anfuehrungszeichen, kein Prozentzeichen.
    Ref<GameStateData> state = _reset_state();
    state->travel_state->mode = TravelState::Mode::HORSE;
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_H);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    bool found = false;
    for (String line : lines) {
        if (line.contains(WorldGallopService::GALLOP_ON_TEXT)) {
            found = true;
            assert_false(line.contains("%"_s), "kein literales Prozentzeichen: %s"_s % line);
            assert_true(line.contains(LocationDialogueStep::QUOTE_GLYPH));
        }
    }
    assert_true(found, "Meldung nicht gefunden: %s"_s % array({lines}));
    scene->queue_free();
    _cleanup_created_state();
}

// --- Der Doppelschritt (WorldMapView) ---

void TestWorldGallopKey::test_a_galloping_horse_moves_two_fields_per_key() {
    Ref<GameStateData> state = _reset_state();
    state->travel_state->mode = TravelState::Mode::HORSE;
    state->travel_state->gallop_active = true;
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<WorldPlayer> player = scene->get_player();
    Vector2i before = player->map_position;
    _press_key(scene, KEY_UP);
    assert_eq(player->map_position, before + Vector2i::UP * 2);
    scene->queue_free();
    _cleanup_created_state();
}

void TestWorldGallopKey::test_a_galloping_unicorn_moves_three_fields_per_key() {
    Ref<GameStateData> state = _reset_state();
    state->travel_state->mode = TravelState::Mode::MOUNT;
    state->travel_state->gallop_active = true;
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<WorldPlayer> player = scene->get_player();
    Vector2i before = player->map_position;
    _press_key(scene, KEY_UP);
    assert_eq(player->map_position, before + Vector2i::UP * 3);
    scene->queue_free();
    _cleanup_created_state();
}

void TestWorldGallopKey::test_without_the_flag_the_horse_walks_one_field() {
    Ref<GameStateData> state = _reset_state();
    state->travel_state->mode = TravelState::Mode::HORSE;
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<WorldPlayer> player = scene->get_player();
    Vector2i before = player->map_position;
    _press_key(scene, KEY_UP);
    assert_eq(player->map_position, before + Vector2i::UP);
    scene->queue_free();
    _cleanup_created_state();
}

void TestWorldGallopKey::test_the_second_step_prints_its_direction_without_the_triangle() {
    // Z. 583 endet auf `SYS5681`, Z. 15 druckt danach den Richtungsnamen --
    // das Dreieck kommt nur aus Z. 9, also einmal je Hauptschleifendurchlauf.
    // Live im Bildschirmspeicher gelesen: die zweite Zeile beginnt direkt
    // mit `0E 0F 12 04 05 0E` (NORDEN).
    Ref<GameStateData> state = _reset_state();
    state->travel_state->mode = TravelState::Mode::HORSE;
    state->travel_state->gallop_active = true;
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_UP);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    Int first = lines.find(IngameScreen::MOVEMENT_CURSOR + "NORDEN"_s);
    assert_true(first >= 0, "erste Richtungszeile fehlt: %s"_s % array({lines}));
    assert_eq(lines[first + 1], "NORDEN"_s, "zweite Richtungszeile ohne Dreieck: %s"_s % array({lines}));
    assert_eq(lines.count("NORDEN"_s), 1, "genau eine dreiecklose Zeile: %s"_s % array({lines}));
    scene->queue_free();
    _cleanup_created_state();
}

void TestWorldGallopKey::test_the_turn_is_processed_once_for_the_whole_gallop() {
    // Z. 583 kennt weder Gift noch Hunger noch einen Begegnungswurf -- die
    // Rundenverarbeitung aus Z. 4-14 laeuft erst nach dem letzten Schritt.
    Ref<GameStateData> state = _reset_state();
    state->travel_state->mode = TravelState::Mode::MOUNT;
    state->travel_state->gallop_active = true;
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<WorldTurnProcessor> processor = scene->get_turn_processor();
    Int before = processor->get_turn_count();
    _press_key(scene, KEY_UP);
    assert_eq(processor->get_turn_count(), before + 1, "drei Schritte, ein Zug"_s);
    scene->queue_free();
    _cleanup_created_state();
}

void TestWorldGallopKey::test_a_blocked_follow_up_step_still_prints_its_direction() {
    // Z. 15 druckt den Richtungsnamen VOR `SYS4877`; erst danach faellt der
    // Versuch ueber Z. 19/35-38 auf "BLOCKIERT!" in Z. 39.
    Ref<GameStateData> state = _reset_state();
    state->travel_state->mode = TravelState::Mode::HORSE;
    state->travel_state->gallop_active = true;
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<WorldPlayer> player = scene->get_player();
    // Ein Feld noerdlich der Kueste: der erste Schritt geht, der zweite
    // laeuft ins Wasser.
    Ref<MapData> map_data = scene->get_map_data();
    Vector2i start = _find_coast_start(map_data);
    assert_true(start != Vector2i(-1, -1), "keine passende Kuestenstelle gefunden"_s);
    player->place_at(start);
    _press_key(scene, KEY_UP);
    assert_eq(player->map_position, start + Vector2i::UP, "nur der erste Schritt gelingt"_s);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    assert_eq(lines.count("NORDEN"_s), 1, "der zweite Versuch meldet die Richtung: %s"_s % array({lines}));
    assert_true(lines.has(IngameScreen::BLOCKED_MESSAGE_TEXT), "BLOCKIERT! fehlt: %s"_s % array({lines}));
    scene->queue_free();
    _cleanup_created_state();
}

// Sucht ein Feld, von dem aus genau EIN Schritt nach Norden moeglich ist:
// Start und erstes Ziel begehbar, das zweite nicht. Das Ausgangsfeld darf
// nicht Kachel 5 sein, sonst greift die Terrainausnahme aus Z. 582.
Vector2i TestWorldGallopKey::_find_coast_start(Ref<MapData> map_data) {
    // Ohne Editor kommt die Weltkarte nicht hoch und `map_data` ist `null`.
    // Ohne diese Schranke laeuft die Suche trotzdem ueber 14400 Felder und
    // schreibt je Feld einen mehrzeiligen SCRIPT-ERROR-Block -- rund 14 MB
    // Ausgabe, die den headless-Differenzlauf um ein Vielfaches verlangsamt
    // haben (2026-09-04). Der Test faellt so oder so; er faellt jetzt nur
    // einmal und mit lesbarer Begruendung.
    if (map_data == nullptr) {
        return Vector2i(-1, -1);
    }
    for (Int y = 20; y < 140; ++y) {
        for (Int x = 20; x < 140; ++x) {
            Vector2i here = Vector2i(x, y);
            if (!_walkable(map_data, here) || map_data->get_tile_id(here) == WorldGallopService::NO_GALLOP_TILE_ID) {
                continue;
            }
            if (!_walkable(map_data, here + Vector2i::UP)) {
                continue;
            }
            if (_walkable(map_data, here + Vector2i::UP * 2)) {
                continue;
            }
            return here;
        }
    }
    return Vector2i(-1, -1);
}

bool TestWorldGallopKey::_walkable(Ref<MapData> map_data, Vector2i position) {
    if (!map_data->is_in_bounds(position)) {
        return false;
    }
    return WorldTileTypes::is_access_allowed(map_data->get_tile_id(position), WorldTileTypes::TravelMode::MOUNTED);
}

// --- Gegner im Weg (Abweichung Nr. 482) ---

Ref<WorldMapView> TestWorldGallopKey::_press_north_with_monster_at(Int mode, Int distance) {
    Ref<GameStateData> state = _reset_state();
    state->travel_state->mode = mode;
    state->travel_state->gallop_active = mode != TravelState::Mode::ON_FOOT;
    Ref<WorldMapView> scene = _load_world_scene();
    scene->get_monster_state()->clear_all();
    Ref<WorldMonsterSlot> slot = scene->get_monster_state()->slots[0];
    slot->enemy_index = 0;
    slot->offset = Vector2i(0, -distance);
    _press_key(scene, KEY_UP);
    return scene;
}

// `$12EC CMP #$1C`: ein Gegner sperrt sein Feld. Im Port stieg man auf ihn,
// und er war ohne Kampf verschwunden.
void TestWorldGallopKey::test_a_monster_blocks_the_step() {
    Ref<WorldMapView> scene = _press_north_with_monster_at(TravelState::Mode::ON_FOOT, 1);
    assert_eq(scene->get_player()->map_position, START_POSITION);
    assert_eq(scene->get_monster_state()->active_slots().size(), 1, "der Gegner ist noch da"_s);
    assert_eq(scene->get_monster_state()->active_slots()[0]->offset, Vector2i::ZERO, "und greift an"_s);
    scene->queue_free();
    _cleanup_created_state();
}

void TestWorldGallopKey::test_a_monster_ends_the_gallop() {
    Ref<WorldMapView> scene = _press_north_with_monster_at(TravelState::Mode::MOUNT, 2);
    assert_eq(scene->get_player()->map_position, START_POSITION + Vector2i::UP);
    scene->queue_free();
    _cleanup_created_state();
}

static const ClassBinder<TestWorldGallopKey> binder_TestWorldGallopKey(
    "TestWorldGallopKey", "res://tests/test_world_gallop_key.gd", [](ClassInfo& c) {
        c.test("test_only_horse_and_unicorn_may_toggle", &TestWorldGallopKey::test_only_horse_and_unicorn_may_toggle);
        c.test("test_the_two_calls_are_huehaa_and_hooh", &TestWorldGallopKey::test_the_two_calls_are_huehaa_and_hooh);
        c.test("test_a_walking_turn_is_always_one_step", &TestWorldGallopKey::test_a_walking_turn_is_always_one_step);
        c.test("test_horse_gallops_two_and_unicorn_three", &TestWorldGallopKey::test_horse_gallops_two_and_unicorn_three);
        c.test(
            "test_ship_and_fire_lizard_stay_single_stepped_even_with_the_flag",
            &TestWorldGallopKey::test_ship_and_fire_lizard_stay_single_stepped_even_with_the_flag);
        c.test("test_one_terrain_takes_the_gallop_away", &TestWorldGallopKey::test_one_terrain_takes_the_gallop_away);
        c.test("test_the_step_interval_is_the_measured_one", &TestWorldGallopKey::test_the_step_interval_is_the_measured_one);
        c.test("test_mounting_clears_the_flag", &TestWorldGallopKey::test_mounting_clears_the_flag);
        c.test("test_the_flag_survives_a_save", &TestWorldGallopKey::test_the_flag_survives_a_save);
        c.test("test_h_on_foot_says_wie_bitte", &TestWorldGallopKey::test_h_on_foot_says_wie_bitte);
        c.test("test_h_toggles_and_announces_both_ways", &TestWorldGallopKey::test_h_toggles_and_announces_both_ways);
        c.test(
            "test_the_call_is_framed_by_the_location_quote_glyph",
            &TestWorldGallopKey::test_the_call_is_framed_by_the_location_quote_glyph);
        c.test("test_a_galloping_horse_moves_two_fields_per_key", &TestWorldGallopKey::test_a_galloping_horse_moves_two_fields_per_key);
        c.test(
            "test_a_galloping_unicorn_moves_three_fields_per_key",
            &TestWorldGallopKey::test_a_galloping_unicorn_moves_three_fields_per_key);
        c.test("test_without_the_flag_the_horse_walks_one_field", &TestWorldGallopKey::test_without_the_flag_the_horse_walks_one_field);
        c.test(
            "test_the_second_step_prints_its_direction_without_the_triangle",
            &TestWorldGallopKey::test_the_second_step_prints_its_direction_without_the_triangle);
        c.test(
            "test_the_turn_is_processed_once_for_the_whole_gallop",
            &TestWorldGallopKey::test_the_turn_is_processed_once_for_the_whole_gallop);
        c.test(
            "test_a_blocked_follow_up_step_still_prints_its_direction",
            &TestWorldGallopKey::test_a_blocked_follow_up_step_still_prints_its_direction);
        c.test("test_a_monster_blocks_the_step", &TestWorldGallopKey::test_a_monster_blocks_the_step);
        c.test("test_a_monster_ends_the_gallop", &TestWorldGallopKey::test_a_monster_ends_the_gallop);
    });

Ref<WorldTurnResult> TestWorldGallopKey::StubTurnProcessor::process_turn(
    Ref<CharacterData> _character, Int _terrain_id, bool _burns_on_lava) {
    set_turn_count(get_turn_count() + 1);
    return make<WorldTurnResult>();
}

static const ClassBinder<TestWorldGallopKey::StubTurnProcessor> binder_TestWorldGallopKey_StubTurnProcessor(
    "TestWorldGallopKey::StubTurnProcessor", "", [](ClassInfo&) {

    });

}  // namespace ddd
