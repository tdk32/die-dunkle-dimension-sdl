// Uebersetzt aus tests/test_world_catapult.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/map/map_data.h"
#include "game/map/map_loader.h"
#include "game/map/world_map_view.h"
#include "game/map/world_tile_types.h"
#include "game/turns/round_timer_service.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"
#include "game/world/travel_state.h"
#include "game/world/world_catapult_result.h"
#include "game/world/world_catapult_service.h"
#include "game/world/world_monster_slot.h"
#include "game/world/world_monster_state.h"
#include "game/world/world_turn_processor.h"

namespace ddd {

// Schiffskatapult, Original-Taste `K` (DDD-Quellcode.bas Z. 440-456,
// Herleitung in docs/ship_system_analysis.md Abschnitt 4).
//
// Geprueft werden die Regeln des Services (Reichweite, Blocker,
// Trefferwurf, Vertreiben statt Toeten) und die Verdrahtung in
// WorldMapView (Schiffspflicht, Richtungsabfrage, kein Zugverbrauch).
class TestWorldCatapult : public McpTestSuite {
    DDD_CLASS(TestWorldCatapult, McpTestSuite)
public:
    // Offenes Wasser noerdlich von Thorwal -- die drei Felder nach Norden
    // ((47|31), (47|30), (47|29)) sind ebenfalls Wasser, die Flugbahn hat
    // also freie Bahn.
    static constexpr Vector2i OPEN_SEA = Vector2i(47, 32);
    // Bewusst Slot 0 statt find_free_slot() -- das Original sucht dort von
    // hinten (Index 9 zuerst), was den Test unnoetig an die Suchrichtung
    // binden wuerde.
    static constexpr Int TEST_SLOT = 0;

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _sailing_state(Int dexterity = 20);
    void _cleanup(Ref<WorldMapView> scene = nullptr);
    Ref<MapData> _map_data();
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    Ref<WorldMonsterState> _monster_state_with(Vector2i offset, Int enemy_index = 3);
    Ref<WorldMapView> _load_world_scene();
    void _press_key(Ref<WorldMapView> scene, Int keycode);
    String _message_text(Ref<WorldMapView> scene);
    void test_catapult_needs_a_ship();
    void test_hit_clears_the_slot_and_reports_the_enemy();
    void test_failed_roll_does_not_clear_the_slot();
    void test_range_is_three_fields_inclusive();
    void test_forest_and_mountain_stop_the_shot();
    void test_terrain_under_a_missed_enemy_does_not_block();
    void test_k_without_a_ship_says_wie_bitte();
    void test_k_then_direction_fires_and_reports();
    void test_any_other_key_aborts_the_direction_prompt();
    void test_catapult_consumes_a_world_turn();
    void test_an_aborted_catapult_prompt_also_consumes_a_turn();
    void test_the_catapult_prompt_times_out_with_keine_not_with_warten();
    void test_the_catapult_prompt_lines_match_the_original();
    void test_the_catapult_direction_is_appended_to_the_prompt();
    void test_k_without_a_ship_hangs_wie_bitte_on_the_cursor();
    void test_a_miss_is_reported_in_light_red();
};

String TestWorldCatapult::suite_name() {
    return "world_catapult"_s;
}

Ref<SceneTree> TestWorldCatapult::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestWorldCatapult::_game_state() {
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

// Der Spieler sitzt auf dem Schiff und steht auf offenem Wasser.
Ref<GameStateData> TestWorldCatapult::_sailing_state(Int dexterity) {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    state->character->dexterity = dexterity;
    state->player_map_position = OPEN_SEA;
    state->travel_state->acquire_vehicle(TravelState::Mode::SHIP, OPEN_SEA);
    state->travel_state->board(TravelState::Mode::SHIP);
    return state;
}

void TestWorldCatapult::_cleanup(Ref<WorldMapView> scene) {
    if (scene != nullptr) {
        scene->queue_free();
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<MapData> TestWorldCatapult::_map_data() {
    Ref<MapLoader> loader = make<MapLoader>();
    Ref<MapData> data = loader->load_from_file("res://data/maps/world_map.json"_s);
    assert_true(data != nullptr, loader->last_error);
    return data;
}

Ref<RandomNumberGenerator> TestWorldCatapult::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

Ref<WorldMonsterState> TestWorldCatapult::_monster_state_with(Vector2i offset, Int enemy_index) {
    Ref<WorldMonsterState> state = make<WorldMonsterState>();
    Ref<WorldMonsterSlot> slot = state->slots[TEST_SLOT];
    slot->enemy_index = enemy_index;
    slot->offset = offset;
    return state;
}

Ref<WorldMapView> TestWorldCatapult::_load_world_scene() {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/map/world_map.tscn"_s));
    Ref<WorldMapView> scene = cast<WorldMapView>(packed_scene->instantiate());
    assert_true(scene != nullptr, "world_map.tscn hat kein WorldMapView-Skript"_s);
    scene->catapult_step_delay_seconds = 0.0;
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

void TestWorldCatapult::_press_key(Ref<WorldMapView> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

String TestWorldCatapult::_message_text(Ref<WorldMapView> scene) {
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    return label->text.replace("\n"_s, " "_s);
}

// Z. 440: `IFPEEK(49157)<>4GOTO33`.
void TestWorldCatapult::test_catapult_needs_a_ship() {
    Ref<GameStateData> state = _sailing_state();
    state->travel_state->disembark(OPEN_SEA);
    Ref<WorldCatapultResult> result = [&] {
        const Ref<TravelState> part1 = state->travel_state;
        const Ref<WorldMonsterState> part2 = make<WorldMonsterState>();
        const Ref<MapData> part3 = _map_data();
        const Vector2i part5 = Vector2i::UP;
        const Ref<CharacterData> part6 = state->character;
        const Ref<RandomNumberGenerator> part7 = _rng(1);
        return WorldCatapultService::fire(part1, part2, part3, OPEN_SEA, part5, part6, part7);
    }();
    assert_eq(result->outcome, WorldCatapultResult::Outcome::NOT_ON_A_SHIP);
    assert_eq(result->messages(), array({"WIE BITTE..?"_s}));
    _cleanup();
}

// Z. 450 `IFHQ>31ANDFNR(20)<=GE`: Treffer bei ausreichender
// Geschicklichkeit -- der Gegner wird VERTRIEBEN, nicht getoetet.
void TestWorldCatapult::test_hit_clears_the_slot_and_reports_the_enemy() {
    Ref<GameStateData> state = _sailing_state(20);
    Ref<WorldMonsterState> monsters = _monster_state_with(Vector2i(0, -2));
    Ref<WorldCatapultResult> result = [&] {
        const Ref<TravelState> part1 = state->travel_state;
        const Ref<WorldMonsterState> part2 = monsters;
        const Ref<MapData> part3 = _map_data();
        const Vector2i part5 = Vector2i::UP;
        const Ref<CharacterData> part6 = state->character;
        const Ref<RandomNumberGenerator> part7 = _rng(1);
        return WorldCatapultService::fire(part1, part2, part3, OPEN_SEA, part5, part6, part7);
    }();
    assert_true(result->is_hit());
    assert_eq(result->slot_index, TEST_SLOT);
    assert_false(result->enemy_name.is_empty());
    assert_eq(result->messages()[1], "VERTRIEBEN!"_s);
    assert_false(monsters->slots[TEST_SLOT]->is_active(), "Z. 456 leert den Slot"_s);
    assert_eq(monsters->active_count(), 0);
    _cleanup();
}

// Geschicklichkeit 0 kann den Wurf nie bestehen (`FNR(20)` liefert
// mindestens 1) -- das Geschoss fliegt weiter und geht daneben.
void TestWorldCatapult::test_failed_roll_does_not_clear_the_slot() {
    Ref<GameStateData> state = _sailing_state(0);
    Ref<WorldMonsterState> monsters = _monster_state_with(Vector2i(0, -1));
    Ref<WorldCatapultResult> result = [&] {
        const Ref<TravelState> part1 = state->travel_state;
        const Ref<WorldMonsterState> part2 = monsters;
        const Ref<MapData> part3 = _map_data();
        const Vector2i part5 = Vector2i::UP;
        const Ref<CharacterData> part6 = state->character;
        const Ref<RandomNumberGenerator> part7 = _rng(7);
        return WorldCatapultService::fire(part1, part2, part3, OPEN_SEA, part5, part6, part7);
    }();
    assert_false(result->is_hit());
    assert_eq(result->messages(), array({"DANEBEN!"_s}));
    assert_true(monsters->slots[TEST_SLOT]->is_active(), "Ein verfehlter Schuss vertreibt niemanden"_s);
    _cleanup();
}

// Z. 451 `ABS(X)=3ORABS(Y)=3`: drei Felder, das dritte zaehlt noch.
void TestWorldCatapult::test_range_is_three_fields_inclusive() {
    Ref<GameStateData> state = _sailing_state(20);
    Ref<WorldMonsterState> in_range = _monster_state_with(Vector2i(0, -3));
    Ref<WorldCatapultResult> hit = [&] {
        const Ref<TravelState> part1 = state->travel_state;
        const Ref<WorldMonsterState> part2 = in_range;
        const Ref<MapData> part3 = _map_data();
        const Vector2i part5 = Vector2i::UP;
        const Ref<CharacterData> part6 = state->character;
        const Ref<RandomNumberGenerator> part7 = _rng(1);
        return WorldCatapultService::fire(part1, part2, part3, OPEN_SEA, part5, part6, part7);
    }();
    assert_true(hit->is_hit(), "Das dritte Feld liegt noch in Reichweite"_s);
    assert_eq(hit->path.size(), 3);
    Ref<WorldMonsterState> out_of_range = _monster_state_with(Vector2i(0, -4));
    Ref<WorldCatapultResult> miss = [&] {
        const Ref<TravelState> part1 = state->travel_state;
        const Ref<WorldMonsterState> part2 = out_of_range;
        const Ref<MapData> part3 = _map_data();
        const Vector2i part5 = Vector2i::UP;
        const Ref<CharacterData> part6 = state->character;
        const Ref<RandomNumberGenerator> part7 = _rng(1);
        return WorldCatapultService::fire(part1, part2, part3, OPEN_SEA, part5, part6, part7);
    }();
    assert_false(miss->is_hit(), "Das vierte Feld ist ausser Reichweite"_s);
    assert_eq(miss->path.size(), 3);
    assert_true(out_of_range->slots[TEST_SLOT]->is_active());
    _cleanup();
}

// Z. 451 `HQ=5ORHQ=9`: Wald (Kachel 5) und Gebirge (9) fangen das Geschoss
// ab, ein dahinter stehender Gegner bleibt unbehelligt.
//
// Hiess bis 2026-08-14 `test_bushland_...` -- Kachel 5 ist der Wald, das
// Buschland ist Kachel 4 (siehe docs/world_tile_catalog.md Abschnitt 2.1).
// Geprueft wurde immer die richtige Kachel-ID, nur der Name war der alte.
void TestWorldCatapult::test_forest_and_mountain_stop_the_shot() {
    Ref<GameStateData> state = _sailing_state(20);
    Ref<MapData> map_data = _map_data();
    // Kuenstliche Sperrkachel direkt vor dem Schiff.
    map_data->tiles[OPEN_SEA.y - 1].set(OPEN_SEA.x, WorldTileTypes::Id::TERRAIN_MOUNTAIN);
    Ref<WorldMonsterState> monsters = _monster_state_with(Vector2i(0, -2));
    Ref<WorldCatapultResult> result =
        WorldCatapultService::fire(state->travel_state, monsters, map_data, OPEN_SEA, Vector2i::UP, state->character, _rng(1));
    assert_false(result->is_hit());
    assert_eq(result->path.size(), 1, "Das Geschoss bleibt an der Sperrkachel haengen"_s);
    assert_true(monsters->slots[TEST_SLOT]->is_active());
    _cleanup();
}

// Z. 451: das Gelaende UNTER einem Gegner haelt das Geschoss nicht auf --
// `HQ` traegt dort die Gegnerkachel (>31), nicht den Gelaendewert.
void TestWorldCatapult::test_terrain_under_a_missed_enemy_does_not_block() {
    Ref<GameStateData> state = _sailing_state(0);
    Ref<MapData> map_data = _map_data();
    map_data->tiles[OPEN_SEA.y - 1].set(OPEN_SEA.x, WorldTileTypes::Id::TERRAIN_MOUNTAIN);
    Ref<WorldMonsterState> monsters = _monster_state_with(Vector2i(0, -1));
    Ref<WorldCatapultResult> result =
        WorldCatapultService::fire(state->travel_state, monsters, map_data, OPEN_SEA, Vector2i::UP, state->character, _rng(3));
    assert_false(result->is_hit());
    assert_eq(result->path.size(), 3, "Der Schuss fliegt ueber den verfehlten Gegner hinweg weiter"_s);
    _cleanup();
}

// Verdrahtung: `K` ohne Schiff meldet "WIE BITTE..?" und fragt keine
// Richtung ab.
void TestWorldCatapult::test_k_without_a_ship_says_wie_bitte() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_K);
    assert_contains(_message_text(scene), "WIE BITTE..?"_s);
    _cleanup(scene);
}

// Z. 441-447: `K`, dann eine Richtungstaste -- die Kurzform der Richtung
// erscheint, danach das Schussergebnis.
void TestWorldCatapult::test_k_then_direction_fires_and_reports() {
    Ref<GameStateData> state = _sailing_state(20);
    Ref<WorldMapView> scene = _load_world_scene();
    scene->set_catapult_rng(_rng(1));
    scene->get_monster_state()->clear_all();
    Ref<WorldMonsterSlot> slot = scene->get_monster_state()->slots[TEST_SLOT];
    slot->enemy_index = 3;
    slot->offset = Vector2i(0, -2);
    _press_key(scene, KEY_K);
    assert_contains(_message_text(scene), "KATAPULT"_s);
    assert_contains(_message_text(scene), "-RICHTUNG?"_s);
    _press_key(scene, KEY_UP);
    assert_contains(_message_text(scene), "NORD"_s);
    assert_contains(_message_text(scene), "VERTRIEBEN!"_s);
    assert_true(scene->last_catapult_result->is_hit());
    _cleanup(scene);
}

// Z. 448 `Z=666:GOTO442`: jede andere Taste beendet die Richtungsabfrage
// mit "KEINE" -- und feuert nicht.
void TestWorldCatapult::test_any_other_key_aborts_the_direction_prompt() {
    Ref<GameStateData> state = _sailing_state(20);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_K);
    _press_key(scene, KEY_X);
    assert_contains(_message_text(scene), "KEINE"_s);
    assert_true(scene->last_catapult_result == nullptr, "Es darf kein Schuss ausgeloest werden"_s);
    _cleanup(scene);
}

// Z. 451/456 enden auf `GOTO4` -- und das IST der Zug. Belegt im
// Maschinencode: Z. 4 beginnt mit `SYS5966:SYS5440`, und `SYS5440` ist
// `$1540` = `INC $C038` mit Uebertrag auf $C039/$C03A, also genau der
// Zaehler, den Z. 529 als "ZÜGE GESPIELT" ausgibt. In `twna` steht
// `SYS5440` nur an zwei Stellen: Z. 4 und die Flugschleife Z. 50, die an
// Z. 4 vorbeilaeuft.
//
// Bis 2026-08-12 behauptete dieser Test das Gegenteil -- die vierte
// Wiederholung desselben Lesefehlers, siehe
// [[feedback_a_jump_target_is_the_turn]].
void TestWorldCatapult::test_catapult_consumes_a_world_turn() {
    Ref<GameStateData> state = _sailing_state(20);
    Ref<WorldMapView> scene = _load_world_scene();
    scene->set_catapult_rng(_rng(1));
    Int turns_before = scene->get_turn_processor()->get_turn_count();
    _press_key(scene, KEY_K);
    _press_key(scene, KEY_UP);
    assert_eq(scene->get_turn_processor()->get_turn_count(), turns_before + 1);
    _cleanup(scene);
}

// Z. 448 schickt jede falsche Taste ueber Z. 442 in denselben Ausgang wie
// den Zeitablauf. In der korrigierten Fassung des Herausgebers steht dort
// `GOTO 4` -- also ebenfalls ein Zug.
void TestWorldCatapult::test_an_aborted_catapult_prompt_also_consumes_a_turn() {
    Ref<GameStateData> state = _sailing_state(20);
    Ref<WorldMapView> scene = _load_world_scene();
    Int turns_before = scene->get_turn_processor()->get_turn_count();
    _press_key(scene, KEY_K);
    _press_key(scene, KEY_X);
    assert_contains(_message_text(scene), "KEINE"_s);
    assert_eq(scene->get_turn_processor()->get_turn_count(), turns_before + 1);
    _cleanup(scene);
}

// Der Leerlauf der Katapultabfrage hat einen EIGENEN Ausgang: Z. 442 meldet
// "KEINE" und faellt in die Hauptschleife. Vorher zog der Port hier einen
// stillen "WARTEN..."-Zug, waehrend die Abfrage offen stehen blieb.
void TestWorldCatapult::test_the_catapult_prompt_times_out_with_keine_not_with_warten() {
    Ref<GameStateData> state = _sailing_state(20);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_K);
    scene->_advance_round_timer(RoundTimerService::DEFAULT_DURATION_SECONDS + 1.0);
    String text = _message_text(scene);
    assert_contains(text, "KEINE"_s);
    assert_false(text.contains("WARTEN..."_s), "die Abfrage endet mit KEINE, nicht mit WARTEN..."_s);
    assert_false(scene->_awaiting_catapult_direction, "die Abfrage muss geschlossen sein"_s);
    _cleanup(scene);
}

// Nr. 308c, am Original (G64) gemessen:
//
//   ▶KATAPULT            weiss
//   -RICHTUNG? KEINE     gelb (Abfrage), weiss (Antwort)
//   ▶
//
// Der Kopf haengt an der Cursorzeile, die Antwort an der Abfragezeile. Der
// Port ersetzte den Cursor, zeichnete die Abfrage weiss und schrieb
// `KEINE`/die Richtung in eine eigene Zeile.
void TestWorldCatapult::test_the_catapult_prompt_lines_match_the_original() {
    _sailing_state(20);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_K);
    _press_key(scene, KEY_X);
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    TypedArray<String> lines = screen->_message_lines;
    Int at = lines.find(IngameScreen::MOVEMENT_CURSOR + "KATAPULT"_s);
    assert_true(at >= 0, "▶KATAPULT erwartet, war: %s"_s % array({lines}));
    assert_eq(lines[at + 1], WorldMapView::CATAPULT_PROMPT + "KEINE"_s, "war: %s"_s % array({lines}));
    assert_eq(
        screen->_message_line_colors[at + 1], IngameScreen::PROMPT_COLOR(),
        "Abfrage gelb, war: %s"_s % array({screen->_message_line_colors[at + 1]}));
    _cleanup(scene);
}

// Nr. 308c: auch die Richtung steht in der Abfragezeile (`-RICHTUNG? NORD`,
// Z. 444 `PRINT"NORD"` ohne `SYS5681` davor).
void TestWorldCatapult::test_the_catapult_direction_is_appended_to_the_prompt() {
    _sailing_state(20);
    Ref<WorldMapView> scene = _load_world_scene();
    scene->set_catapult_rng(_rng(1));
    _press_key(scene, KEY_K);
    _press_key(scene, KEY_UP);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    assert_true(lines.has(WorldMapView::CATAPULT_PROMPT + "NORD"_s), "-RICHTUNG? NORD erwartet, war: %s"_s % array({lines}));
    _cleanup(scene);
}

// Nr. 308c, am Original gemessen: ohne Schiff `▶WIE BITTE..?` an der Cursorzeile.
void TestWorldCatapult::test_k_without_a_ship_hangs_wie_bitte_on_the_cursor() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_K);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    assert_true(
        lines.has(IngameScreen::MOVEMENT_CURSOR + WorldMapView::UNKNOWN_COMMAND_TEXT()),
        "▶WIE BITTE..? erwartet, war: %s"_s % array({lines}));
    _cleanup(scene);
}

// Abweichung Nr. 421: `{96}` in Z. 451, `DANEBEN!` ist hellrot.
void TestWorldCatapult::test_a_miss_is_reported_in_light_red() {
    Ref<GameStateData> state = _sailing_state();
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_K);
    _press_key(scene, KEY_UP);
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    Int at = screen->_message_lines.find("DANEBEN!"_s);
    assert_true(at >= 0, "DANEBEN! fehlt: %s"_s % array({screen->_message_lines}));
    assert_eq(screen->_message_line_colors[at], IngameScreen::BLOCKED_MESSAGE_COLOR());
    assert_true(state != nullptr);
    scene->queue_free();
    _cleanup();
}

static const ClassBinder<TestWorldCatapult> binder_TestWorldCatapult(
    "TestWorldCatapult", "res://tests/test_world_catapult.gd", [](ClassInfo& c) {
        c.test("test_catapult_needs_a_ship", &TestWorldCatapult::test_catapult_needs_a_ship);
        c.test("test_hit_clears_the_slot_and_reports_the_enemy", &TestWorldCatapult::test_hit_clears_the_slot_and_reports_the_enemy);
        c.test("test_failed_roll_does_not_clear_the_slot", &TestWorldCatapult::test_failed_roll_does_not_clear_the_slot);
        c.test("test_range_is_three_fields_inclusive", &TestWorldCatapult::test_range_is_three_fields_inclusive);
        c.test("test_forest_and_mountain_stop_the_shot", &TestWorldCatapult::test_forest_and_mountain_stop_the_shot);
        c.test("test_terrain_under_a_missed_enemy_does_not_block", &TestWorldCatapult::test_terrain_under_a_missed_enemy_does_not_block);
        c.test("test_k_without_a_ship_says_wie_bitte", &TestWorldCatapult::test_k_without_a_ship_says_wie_bitte);
        c.test("test_k_then_direction_fires_and_reports", &TestWorldCatapult::test_k_then_direction_fires_and_reports);
        c.test("test_any_other_key_aborts_the_direction_prompt", &TestWorldCatapult::test_any_other_key_aborts_the_direction_prompt);
        c.test("test_catapult_consumes_a_world_turn", &TestWorldCatapult::test_catapult_consumes_a_world_turn);
        c.test(
            "test_an_aborted_catapult_prompt_also_consumes_a_turn",
            &TestWorldCatapult::test_an_aborted_catapult_prompt_also_consumes_a_turn);
        c.test(
            "test_the_catapult_prompt_times_out_with_keine_not_with_warten",
            &TestWorldCatapult::test_the_catapult_prompt_times_out_with_keine_not_with_warten);
        c.test("test_the_catapult_prompt_lines_match_the_original", &TestWorldCatapult::test_the_catapult_prompt_lines_match_the_original);
        c.test(
            "test_the_catapult_direction_is_appended_to_the_prompt",
            &TestWorldCatapult::test_the_catapult_direction_is_appended_to_the_prompt);
        c.test(
            "test_k_without_a_ship_hangs_wie_bitte_on_the_cursor", &TestWorldCatapult::test_k_without_a_ship_hangs_wie_bitte_on_the_cursor);
        c.test("test_a_miss_is_reported_in_light_red", &TestWorldCatapult::test_a_miss_is_reported_in_light_red);
    });

}  // namespace ddd
