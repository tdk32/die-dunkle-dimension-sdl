// Uebersetzt aus tests/test_world_turn_messages.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/map/map_tileset_builder.h"
#include "game/map/world_map_view.h"
#include "game/map/world_player.h"
#include "game/map/world_tile_types.h"
#include "game/map/world_viewport_renderer.h"
#include "game/ui/ingame_screen.h"
#include "game/world/travel_state.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_encounter_roller.h"
#include "game/world/world_lava_result.h"
#include "game/world/world_lava_service.h"
#include "game/world/world_turn_processor.h"
#include "game/world/world_turn_result.h"

namespace ddd {

// Die Zugmeldungen der Weltkarte (`ddd.twna.prg` Z. 259/263/265/266 und 285).
// Analyse: docs/world_turn_messages_analysis.md.
//
// Der Kern ist nicht der Text, sondern woran die Meldungen haengen: am ZUG,
// nicht am Schritt. Im Original druckt sie Z. 4-8, also jeder Durchlauf der
// Hauptschleife -- auch der nach "WARTEN...".
// Liefert ein vorbereitetes Ergebnis statt zu wuerfeln. Damit haengt kein
// Anzeigetest an einem RNG-Startwert.
class TestWorldTurnMessages : public McpTestSuite {
    DDD_CLASS(TestWorldTurnMessages, McpTestSuite)
public:
    class StubTurnProcessor : public WorldTurnProcessor {
        DDD_CLASS(TestWorldTurnMessages::StubTurnProcessor, WorldTurnProcessor)
    public:
        Ref<WorldTurnResult> prepared;

        StubTurnProcessor();
        Ref<WorldTurnResult> process_turn(Ref<CharacterData> _character, Int _terrain_id, bool _burns_on_lava = false) override;
    };

    class AlwaysEncounterRoller : public WorldEncounterRoller {
        DDD_CLASS(TestWorldTurnMessages::AlwaysEncounterRoller, WorldEncounterRoller)
    public:
        Ref<WorldEncounterData> roll(Vector2i world_position, Int terrain_id, Ref<CharacterData> _character, Int travel_mode) override;
    };

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    void _cleanup_created_state();
    Ref<GameStateData> _reset_state();
    Ref<WorldMapView> _load_world_scene(Ref<WorldTurnProcessor> entry_processor = nullptr);
    Ref<WorldEncounterRoller> _silent_encounter_roller();
    void _press_key(Ref<WorldMapView> scene, Int keycode);
    void test_the_three_missing_lines_have_their_original_wording();
    void test_the_swamp_gas_text_has_only_one_wording();
    void test_the_lines_fit_the_message_window_without_a_break();
    void test_the_messages_follow_the_original_order();
    void test_a_quiet_turn_says_nothing();
    void test_vergiftet_needs_the_failed_dexterity_roll();
    void test_hunger_is_the_only_turn_message_that_is_not_green();
    void test_both_lava_lines_are_light_red();
    void test_lava_and_swamp_gas_can_never_share_a_turn();
    void test_the_poison_line_follows_the_direction_line();
    void test_the_poison_line_is_green_in_the_log();
    void test_all_three_lines_appear_in_one_turn();
    void test_waiting_shows_the_turn_messages_too();
    void test_waiting_does_not_repeat_the_last_direction();
    void test_waiting_still_ends_on_a_fresh_cursor_line();
    void test_the_dismount_line_comes_before_the_turn_messages();
    void test_the_unknown_location_line_comes_before_the_turn_messages();
    void test_the_boarding_line_comes_before_the_turn_messages();
    void test_entering_a_location_shows_no_turn_messages();
    void test_an_encounter_in_the_same_turn_does_not_swallow_the_dismount_line();
    Ref<WorldEncounterRoller> _always_encounter_roller();
    void test_a_deadly_turn_keeps_its_cause_line();
    Vector2i _marker_cell(Ref<WorldMapView> scene);
    Int _marker_atlas_x(Ref<WorldMapView> scene);
    void test_the_poison_damage_line_marks_the_player_cell_light_green();
    void test_the_hunger_line_marks_the_player_cell_cyan();
    void test_swamp_gas_without_poisoning_shows_no_marker();
    void test_swamp_gas_with_poisoning_marks_the_player_cell();
    void test_the_two_lava_lines_share_one_marker();
    void test_an_ordinary_encounter_announces_greift_an();
    void test_a_terrain_ambush_still_announces_ueberfallen_dich();
    Array _poison_after(Int keycode, Vector2i position);
    void test_a_blocked_step_still_reports_the_poison();
    void test_every_refused_command_still_reports_the_poison();
    void test_the_entry_turn_speaks();
};

String TestWorldTurnMessages::suite_name() {
    return "world_turn_messages"_s;
}

Ref<SceneTree> TestWorldTurnMessages::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestWorldTurnMessages::_game_state() {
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

void TestWorldTurnMessages::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<GameStateData> TestWorldTurnMessages::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    state->begin_new_game();
    // Grasland westlich der Druidenhuette -- ringsum begehbar, keine Lava,
    // kein Sumpf (sonst wuerfe der echte Zugprozessor dazwischen).
    state->player_map_position = Vector2i(65, 89);
    return state;
}

Ref<WorldMapView> TestWorldTurnMessages::_load_world_scene(Ref<WorldTurnProcessor> entry_processor) {
    // CACHE_MODE_IGNORE_DEEP laedt auch die Skripte neu. Mit dem einfachen
    // `load()` stand hier die Fassung aus dem Editor-Cache, und eine frisch
    // hinzugefuegte Eigenschaft fehlte schlicht (siehe Nr. 76.4 und den
    // gleichlautenden Kommentar in test_druid_cottage_controller.gd).
    Ref<PackedScene> packed_scene =
        cast<PackedScene>(ResourceLoader::load("res://scenes/map/world_map.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed_scene != nullptr, "world_map.tscn konnte nicht geladen werden"_s);
    Ref<WorldMapView> scene = cast<WorldMapView>(packed_scene->instantiate());
    assert_true(scene != nullptr, "world_map.tscn hat kein WorldMapView-Skript"_s);
    if (entry_processor != nullptr) {
        scene->set_turn_processor(entry_processor);
    }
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
    // Kein Begegnungswurf und keine Gegnerbewegung -- diese Suite prueft
    // ausschliesslich das Meldungsfenster (siehe
    // [[feedback_dungeon_suite_flake_in_full_run]]).
    scene->set_encounter_roller(_silent_encounter_roller());
    Ref<RandomNumberGenerator> monster_rng = make<RandomNumberGenerator>();
    monster_rng->set_seed(1);
    scene->set_monster_rng(monster_rng);
    // Aus demselben Grund die Wartezeit des Ereignismarkers: bei 0.0 setzt
    // _play_event_marker() ihn synchron und laesst keine Coroutine offen. Sonst
    // haengt nach jedem Test eine 0,5-s-Coroutine, die der naechste
    // CACHE_MODE_IGNORE_DEEP-Ladevorgang abbricht -- und der Marker haengt an
    // der Uhr statt am Zug (siehe [[feedback_a_test_behind_an_await_measures_the_state_before]]).
    scene->event_marker_display_seconds = 0.0;
    return scene;
}

Ref<WorldEncounterRoller> TestWorldTurnMessages::_silent_encounter_roller() {
    Ref<WorldEncounterRoller> roller = make<WorldEncounterRoller>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(7);
    roller->rng = rng;
    return roller;
}

void TestWorldTurnMessages::_press_key(Ref<WorldMapView> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

// --- Text und Reihenfolge (WorldTurnResult) ---

void TestWorldTurnMessages::test_the_three_missing_lines_have_their_original_wording() {
    // Z. 259/263/266, aus dem detokenisierten PRG.
    assert_eq(WorldTurnResult::POISON_DAMAGE_MESSAGE, "DAS GIFT WIRKT!"_s);
    assert_eq(WorldTurnResult::HUNGER_DAMAGE_MESSAGE, "DU HUNGERST!"_s);
    assert_eq(WorldTurnResult::POISON_ACQUIRED_MESSAGE, "VERGIFTET!"_s);
}

void TestWorldTurnMessages::test_the_swamp_gas_text_has_only_one_wording() {
    // WorldTurnResult fuehrt die Konstante selbst, damit eine reine
    // Ergebnisklasse nicht von IngameScreen abhaengt. Dieser Test haelt beide
    // Fassungen zusammen.
    assert_eq(WorldTurnResult::SWAMP_GAS_MESSAGE, IngameScreen::SWAMP_GAS_MESSAGE_TEXT);
}

void TestWorldTurnMessages::test_the_lines_fit_the_message_window_without_a_break() {
    // Alle vier passen in die 16 Spalten des Meldungsfensters -- kein
    // Vorbrechen an Original-PRINT-Grenzen noetig.
    for (String line : array_of<String>(
             {WorldTurnResult::POISON_DAMAGE_MESSAGE, WorldTurnResult::HUNGER_DAMAGE_MESSAGE, WorldTurnResult::SWAMP_GAS_MESSAGE,
              WorldTurnResult::POISON_ACQUIRED_MESSAGE})) {
        assert_true(line.length() <= IngameScreen::MESSAGE_LOG_LINE_WIDTH, "'%s' ist %d Zeichen lang"_s % array({line, line.length()}));
    }
}

void TestWorldTurnMessages::test_the_messages_follow_the_original_order() {
    // Z. 4 (Gift) -> Z. 5 (Hunger) -> Z. 8 (Sumpfgas -> Vergiftung).
    Ref<WorldTurnResult> result = make<WorldTurnResult>();
    result->poison_damage_applied = true;
    result->hunger_damage_applied = true;
    result->swamp_gas_triggered = true;
    result->swamp_gas_poisoned = true;
    assert_eq(
        result->messages(), array(
                                {WorldTurnResult::POISON_DAMAGE_MESSAGE, WorldTurnResult::HUNGER_DAMAGE_MESSAGE,
                                 WorldTurnResult::SWAMP_GAS_MESSAGE, WorldTurnResult::POISON_ACQUIRED_MESSAGE}));
}

void TestWorldTurnMessages::test_a_quiet_turn_says_nothing() {
    assert_eq(make<WorldTurnResult>()->messages(), Array());
}

void TestWorldTurnMessages::test_vergiftet_needs_the_failed_dexterity_roll() {
    // Z. 265 druckt "SUMPFGAS!" und kehrt bei bestandener Probe zurueck --
    // "VERGIFTET!" steht erst in Z. 266.
    Ref<WorldTurnResult> result = make<WorldTurnResult>();
    result->swamp_gas_triggered = true;
    assert_eq(result->messages(), array({WorldTurnResult::SWAMP_GAS_MESSAGE}));
}

// --- Farben (WorldMapView._turn_message_color) ---

void TestWorldTurnMessages::test_hunger_is_the_only_turn_message_that_is_not_green() {
    // Z. 263 traegt {9F} (Cyan), Z. 259/265/266 tragen {99} (Hellgruen).
    // Dieselbe Farbcodierung wie bei der Todesursache (Z. 530/531).
    Ref<WorldMapView> scene = _load_world_scene();
    assert_eq(scene->_turn_message_color(WorldTurnResult::HUNGER_DAMAGE_MESSAGE), IngameScreen::CYAN_MESSAGE_COLOR());
    for (String line : array_of<String>(
             {WorldTurnResult::POISON_DAMAGE_MESSAGE, WorldTurnResult::SWAMP_GAS_MESSAGE, WorldTurnResult::POISON_ACQUIRED_MESSAGE})) {
        assert_eq(scene->_turn_message_color(line), IngameScreen::LIGHT_GREEN_MESSAGE_COLOR(), "'%s' ist im Original {99}"_s % line);
    }
    scene->queue_free();
}

void TestWorldTurnMessages::test_both_lava_lines_are_light_red() {
    // Z. 285 `PRINT"{96}LAVA VERBRENNT{13}":SYS5681:PRINT"DICH!{13}"`. Die
    // zweite Zeile hat kein eigenes Steuerbyte -- eine PETSCII-Farbe gilt bis
    // zur naechsten, und die naechste setzt erst Z. 9 des folgenden
    // Durchlaufs ({05}, Weiss). Bis 2026-08-10 waren beide Zeilen weiss.
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<WorldLavaResult> lava = make<WorldLavaResult>();
    lava->outcome = WorldLavaResult::Outcome::BURNED;
    for (String line : lava->messages()) {
        assert_eq(scene->_turn_message_color(line), IngameScreen::BLOCKED_MESSAGE_COLOR(), "'%s' ist im Original {96}"_s % line);
    }
    assert_eq(lava->messages().size(), 2);
    scene->queue_free();
}

// --- Lava und Sumpfgas schliessen sich aus ---

void TestWorldTurnMessages::test_lava_and_swamp_gas_can_never_share_a_turn() {
    // Z. 6 verlaesst die Kette mit GOTO284 und Z. 290 endet auf GOTO4. Im
    // Port haengen beide an derselben terrain_id -- deshalb genuegt in
    // _show_turn_messages() das simple Nacheinander.
    // `GameFlagState` braucht seinen Katalog aus dem GameState -- eine frisch
    // gebaute Instanz hat keinen und liefert fuer jede Kennung `null`.
    Ref<GameStateData> state = _reset_state();
    state->character->dexterity = 1;
    state->character->vitality = 9999;
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(12345);
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>(rng);
    for (Int terrain_id = 0; terrain_id < WorldTileTypes::TILE_COUNT; ++terrain_id) {
        Ref<WorldTurnResult> result = processor->process_turn(state->character, terrain_id);
        Ref<WorldLavaResult> lava =
            WorldLavaService::evaluate(terrain_id, state->character, state->game_flag_state, Vector2i(10, 10), Vector2i::UP);
        assert_false(result->swamp_gas_triggered && lava->is_lava(), "Kachel %d meldet gleichzeitig Sumpfgas und Lava"_s % terrain_id);
    }
    _cleanup_created_state();
}

// --- Die Anzeige (WorldMapView) ---

void TestWorldTurnMessages::test_the_poison_line_follows_the_direction_line() {
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<TestWorldTurnMessages::StubTurnProcessor> processor = make<TestWorldTurnMessages::StubTurnProcessor>();
    processor->prepared->poison_damage_applied = true;
    scene->set_turn_processor(processor);
    _press_key(scene, KEY_UP);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    Int direction_index = lines.find("%sNORDEN"_s % IngameScreen::MOVEMENT_CURSOR);
    Int message_index = lines.find(WorldTurnResult::POISON_DAMAGE_MESSAGE);
    assert_true(direction_index >= 0, "Richtungszeile fehlt: %s"_s % array({lines}));
    assert_true(message_index >= 0, "Giftmeldung fehlt: %s"_s % array({lines}));
    assert_true(message_index > direction_index, "Z. 259 druckt NACH Z. 15: %s"_s % array({lines}));
    // `SYS5681:PRINT"…"` ohne zweite `SYS5681` -- keine Leerzeile dahinter
    // (anders als "BLOCKIERT!", Z. 39).
    assert_eq(
        lines[message_index + 1], IngameScreen::MOVEMENT_CURSOR,
        "hinter der Giftmeldung steht direkt die Cursorzeile: %s"_s % array({lines}));
    scene->queue_free();
    _cleanup_created_state();
}

void TestWorldTurnMessages::test_the_poison_line_is_green_in_the_log() {
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<TestWorldTurnMessages::StubTurnProcessor> processor = make<TestWorldTurnMessages::StubTurnProcessor>();
    processor->prepared->poison_damage_applied = true;
    scene->set_turn_processor(processor);
    _press_key(scene, KEY_UP);
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    Int index = screen->_message_lines.find(WorldTurnResult::POISON_DAMAGE_MESSAGE);
    assert_true(index >= 0);
    assert_eq(screen->_message_line_colors[index], IngameScreen::LIGHT_GREEN_MESSAGE_COLOR());
    scene->queue_free();
    _cleanup_created_state();
}

void TestWorldTurnMessages::test_all_three_lines_appear_in_one_turn() {
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<TestWorldTurnMessages::StubTurnProcessor> processor = make<TestWorldTurnMessages::StubTurnProcessor>();
    processor->prepared->poison_damage_applied = true;
    processor->prepared->hunger_damage_applied = true;
    processor->prepared->swamp_gas_triggered = true;
    processor->prepared->swamp_gas_poisoned = true;
    scene->set_turn_processor(processor);
    _press_key(scene, KEY_UP);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    Int previous = -1;
    for (String line : array_of<String>(
             {WorldTurnResult::POISON_DAMAGE_MESSAGE, WorldTurnResult::HUNGER_DAMAGE_MESSAGE, WorldTurnResult::SWAMP_GAS_MESSAGE,
              WorldTurnResult::POISON_ACQUIRED_MESSAGE})) {
        Int index = lines.find(line);
        assert_true(index > previous, "'%s' steht nicht an der richtigen Stelle: %s"_s % array({line, lines}));
        previous = index;
    }
    scene->queue_free();
    _cleanup_created_state();
}

void TestWorldTurnMessages::test_waiting_shows_the_turn_messages_too() {
    // Z. 20 -> 34 endet auf GOTO4: der Wartezug durchlaeuft Z. 4-8 genauso
    // wie ein Schritt. Bis 2026-08-10 zeigte der Port sie nur nach einer
    // Bewegung.
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<TestWorldTurnMessages::StubTurnProcessor> processor = make<TestWorldTurnMessages::StubTurnProcessor>();
    processor->prepared->hunger_damage_applied = true;
    scene->set_turn_processor(processor);
    _press_key(scene, KEY_SPACE);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    Int wait_index = lines.find("%sWARTEN..."_s % IngameScreen::MOVEMENT_CURSOR);
    Int message_index = lines.find(WorldTurnResult::HUNGER_DAMAGE_MESSAGE);
    assert_true(wait_index >= 0, "WARTEN...-Zeile fehlt: %s"_s % array({lines}));
    assert_true(message_index >= 0, "Hungermeldung fehlt: %s"_s % array({lines}));
    assert_eq(message_index, wait_index + 1, "keine Leerzeile dazwischen: %s"_s % array({lines}));
    scene->queue_free();
    _cleanup_created_state();
}

void TestWorldTurnMessages::test_waiting_does_not_repeat_the_last_direction() {
    // `WorldPlayer.last_move_result` bleibt nach einem Schritt auf
    // RESULT_MOVED stehen; nur `WorldPlayer.configure()` setzt ihn zurueck.
    // Ohne `_move_result_pending` schrieb deshalb jeder Wartezug die
    // Richtung des letzten Schrittes noch einmal ins Fenster.
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    scene->set_turn_processor(make<TestWorldTurnMessages::StubTurnProcessor>());
    _press_key(scene, KEY_UP);
    TypedArray<String> lines_after_move = scene->get_ingame_screen()->_message_lines.duplicate();
    _press_key(scene, KEY_SPACE);
    TypedArray<String> lines_after_wait = scene->get_ingame_screen()->_message_lines;
    String direction_line = "%sNORDEN"_s % IngameScreen::MOVEMENT_CURSOR;
    assert_eq(
        lines_after_move.count(direction_line), 1, "der Schritt selbst meldet die Richtung genau einmal: %s"_s % array({lines_after_move}));
    assert_eq(lines_after_wait.count(direction_line), 1, "der Wartezug darf sie nicht wiederholen: %s"_s % array({lines_after_wait}));
    assert_eq(scene->get_player()->last_move_result, WorldPlayer::RESULT_MOVED, "der Diagnosewert bleibt trotzdem stehen"_s);
    scene->queue_free();
    _cleanup_created_state();
}

void TestWorldTurnMessages::test_waiting_still_ends_on_a_fresh_cursor_line() {
    // Z. 9 druckt am Anfang jedes Hauptschleifendurchlaufs eine neue
    // "▶"-Zeile -- auch wenn der Zug gar nichts zu melden hatte.
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    scene->set_turn_processor(make<TestWorldTurnMessages::StubTurnProcessor>());
    _press_key(scene, KEY_SPACE);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    assert_eq(lines[lines.size() - 1], IngameScreen::MOVEMENT_CURSOR, "%s"_s % array({lines}));
    assert_eq(
        lines[lines.size() - 2], "%sWARTEN..."_s % IngameScreen::MOVEMENT_CURSOR,
        "genau eine Cursorzeile, keine leere dazwischen: %s"_s % array({lines}));
    scene->queue_free();
    _cleanup_created_state();
}

// --- Taste `B` ohne Ortswechsel (Nr. 58.7) ---

// Z. 417 druckt "ABSTEIGEN", DANN springt Z. 418 auf Z. 4 -- die
// Zugmeldungen des Rundenkopfs stehen also DARUNTER. Im Port haengt die
// Reihenfolge daran, dass _process_enter_result_turn() die Meldung VOR dem
// Zug druckt: `_update_status_ingame_screen()` prueft Tod und Begegnung vor
// dem Ortsergebnis und wuerde sie sonst verdraengen.
void TestWorldTurnMessages::test_the_dismount_line_comes_before_the_turn_messages() {
    Ref<GameStateData> state = _reset_state();
    state->travel_state->acquire_vehicle(TravelState::Mode::HORSE, state->player_map_position);
    state->travel_state->board(TravelState::Mode::HORSE);
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<TestWorldTurnMessages::StubTurnProcessor> processor = make<TestWorldTurnMessages::StubTurnProcessor>();
    processor->prepared->hunger_damage_applied = true;
    scene->set_turn_processor(processor);
    _press_key(scene, KEY_B);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    Int dismount_index = lines.find("%sABSTEIGEN"_s % IngameScreen::MOVEMENT_CURSOR);
    Int message_index = lines.find(WorldTurnResult::HUNGER_DAMAGE_MESSAGE);
    assert_true(dismount_index >= 0, "Absteigezeile fehlt: %s"_s % array({lines}));
    assert_true(message_index >= 0, "Hungermeldung fehlt: %s"_s % array({lines}));
    assert_eq(message_index, dismount_index + 1, "keine Leerzeile dazwischen: %s"_s % array({lines}));
    assert_eq(lines[lines.size() - 1], IngameScreen::MOVEMENT_CURSOR, "Z. 9 setzt danach eine frische Cursorzeile: %s"_s % array({lines}));
    scene->queue_free();
    _cleanup_created_state();
}

// Dasselbe fuer die Fehlanzeige (Z. 400 -> 33) und das Aufsteigen (Z. 423):
// beide Meldungen haengen sich an die stehende Cursorzeile an, die
// Zugmeldung folgt.
void TestWorldTurnMessages::test_the_unknown_location_line_comes_before_the_turn_messages() {
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<TestWorldTurnMessages::StubTurnProcessor> processor = make<TestWorldTurnMessages::StubTurnProcessor>();
    processor->prepared->poison_damage_applied = true;
    scene->set_turn_processor(processor);
    _press_key(scene, KEY_B);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    Int unknown_index = lines.find("%s%s"_s % array({IngameScreen::MOVEMENT_CURSOR, WorldMapView::UNKNOWN_COMMAND_TEXT()}));
    Int message_index = lines.find(WorldTurnResult::POISON_DAMAGE_MESSAGE);
    assert_true(unknown_index >= 0, "WIE BITTE..? fehlt oder steht ohne Dreieck: %s"_s % array({lines}));
    assert_eq(message_index, unknown_index + 1, "Z. 259 druckt nach Z. 33: %s"_s % array({lines}));
    scene->queue_free();
    _cleanup_created_state();
}

void TestWorldTurnMessages::test_the_boarding_line_comes_before_the_turn_messages() {
    Ref<GameStateData> state = _reset_state();
    state->travel_state->acquire_vehicle(TravelState::Mode::HORSE, state->player_map_position);
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<TestWorldTurnMessages::StubTurnProcessor> processor = make<TestWorldTurnMessages::StubTurnProcessor>();
    processor->prepared->hunger_damage_applied = true;
    scene->set_turn_processor(processor);
    _press_key(scene, KEY_B);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    // Z. 420 `PRINT"BESTEIGE{13}":SYS5681:IFJ=2THENPRINT"PFERD{13}` -- der
    // Name steht auf einer eigenen Zeile, die Zugmeldung erst danach.
    Int board_index = lines.find("%sBESTEIGE"_s % IngameScreen::MOVEMENT_CURSOR);
    Int name_index = lines.find("PFERD"_s);
    Int message_index = lines.find(WorldTurnResult::HUNGER_DAMAGE_MESSAGE);
    assert_true(board_index >= 0, "BESTEIGE fehlt: %s"_s % array({lines}));
    assert_eq(name_index, board_index + 1, "PFERD steht direkt darunter: %s"_s % array({lines}));
    assert_eq(message_index, name_index + 1, "die Zugmeldung folgt zuletzt: %s"_s % array({lines}));
    scene->queue_free();
    _cleanup_created_state();
}

// Die Ortsansage selbst bleibt zuglos -- und behaelt ihre Sonderform: kein
// frischer Cursor dahinter (Z. 402 laedt nach).
void TestWorldTurnMessages::test_entering_a_location_shows_no_turn_messages() {
    Ref<GameStateData> state = _reset_state();
    // Druidenhuette (Kachel 14).
    state->player_map_position = Vector2i(64, 89);
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<TestWorldTurnMessages::StubTurnProcessor> processor = make<TestWorldTurnMessages::StubTurnProcessor>();
    processor->prepared->hunger_damage_applied = true;
    scene->set_turn_processor(processor);
    _press_key(scene, KEY_B);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    assert_true(lines.find(WorldTurnResult::HUNGER_DAMAGE_MESSAGE) < 0, "das Betreten zieht keine Runde: %s"_s % array({lines}));
    assert_eq(
        lines[lines.size() - 1], "%sBETRETE HÜTTE"_s % IngameScreen::MOVEMENT_CURSOR,
        "die Ansage bleibt die letzte Zeile, kein Cursor dahinter: %s"_s % array({lines}));
    scene->queue_free();
    _cleanup_created_state();
}

// Der Haken, den die Uebergabe zu Nr. 58.7 genannt hat:
// `_update_status_ingame_screen()` prueft Begegnung und Tod VOR dem
// Ortsergebnis. Wuerde die Absteigemeldung erst dort gedruckt, verschluckte
// ein Zug mit Begegnung sie. Im Original steht sie schon im Fenster, bevor
// Z. 418 auf Z. 4 springt -- der Port druckt sie deshalb ebenfalls vorher.
void TestWorldTurnMessages::test_an_encounter_in_the_same_turn_does_not_swallow_the_dismount_line() {
    Ref<GameStateData> state = _reset_state();
    state->character->level = 1;
    state->travel_state->acquire_vehicle(TravelState::Mode::HORSE, state->player_map_position);
    state->travel_state->board(TravelState::Mode::HORSE);
    Ref<WorldMapView> scene = _load_world_scene();
    scene->set_turn_processor(make<TestWorldTurnMessages::StubTurnProcessor>());
    scene->set_encounter_roller(_always_encounter_roller());
    _press_key(scene, KEY_B);
    assert_true(state->has_pending_encounter(), "der Testaufbau muss wirklich eine Begegnung ausloesen"_s);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    Int dismount_index = lines.find("%sABSTEIGEN"_s % IngameScreen::MOVEMENT_CURSOR);
    // Der Stubwuerfler liefert eine GEWOEHNLICHE Begegnung
    // (`is_special_encounter` bleibt false), und die meldet sich nach
    // `twna` Z. 57 mit "GREIFT AN!" -- bis zur Korrektur der Abweichung
    // Nr. 178 stand hier "ÜBERFALLEN DICH!", der Text der drei
    // terraingebundenen Sonderbegegnungen aus Z. 490-493.
    Int encounter_index = lines.find("GREIFT AN!"_s);
    assert_true(dismount_index >= 0, "Z. 417 druckt VOR dem Sprung auf Z. 4: %s"_s % array({lines}));
    assert_true(encounter_index > dismount_index, "die Begegnung steht darunter: %s"_s % array({lines}));
    scene->queue_free();
    _cleanup_created_state();
}

// Liefert in jedem Zug eine Begegnung -- der echte Roller wuerfelt, und die
// wandernden Gegner brauchen mehrere Zuege.
//
// Der frueher hier stehende Kommentar behauptete, der echte Roller kehre
// "ohne `RESULT_MOVED` sofort zurueck (Z. 583 haengt den Wurf an den
// Schritt)". Beides war falsch: der Wurf steht in Z. 10-12, also im
// Rundenkopf hinter Z. 4, und jedes `GOTO4` laeuft dort hindurch
// (Abweichung Nr. 93).

Ref<WorldEncounterRoller> TestWorldTurnMessages::_always_encounter_roller() {
    return make<TestWorldTurnMessages::AlwaysEncounterRoller>();
}

// Dieselbe Mechanik im Todeszweig: `show_message()` ersetzt die unterste
// Zeile, also die Ursachenzeile, die `_show_turn_messages()` unmittelbar
// davor gedruckt hat. Der Todesbildschirm selbst ist eine Porterfindung
// (Z. 530), die Reihenfolge davor nicht.
void TestWorldTurnMessages::test_a_deadly_turn_keeps_its_cause_line() {
    Ref<GameStateData> state = _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    // Nr. 79.4: das Laden der Weltkarte laeuft in den Rundenkopf (twna Z. 3
    // faellt auf Z. 4 durch) -- ein Charakter mit 1 Vitalitaet und Gift 9
    // stuerbe also schon beim Aufbau der Szene. Dieser Test will den Tod
    // DURCH DEN SCHRITT messen, deshalb erst danach scharf stellen.
    state->character->vitality = 1;
    Ref<TestWorldTurnMessages::StubTurnProcessor> processor = make<TestWorldTurnMessages::StubTurnProcessor>();
    processor->prepared->hunger_damage_applied = true;
    processor->prepared->is_dead = true;
    processor->prepared->death_cause = WorldTurnResult::DeathCause::STARVATION;
    scene->set_turn_processor(processor);
    _press_key(scene, KEY_SPACE);
    assert_true(scene->is_player_dead(), "der Testaufbau muss wirklich toeten"_s);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    Int cause_index = lines.find(WorldTurnResult::HUNGER_DAMAGE_MESSAGE);
    assert_true(cause_index >= 0, "die Ursachenzeile darf nicht ueberschrieben werden: %s"_s % array({lines}));
    // Nr. 425: danach folgt im Original unmittelbar der Sterbekasten (Z. 530).
    // Die Zeilen "VERHUNGERT / DU BIST / GESTORBEN." waren Porterfindung.
    assert_eq(lines.back(), WorldTurnResult::HUNGER_DAMAGE_MESSAGE, "nichts folgt darunter: %s"_s % array({lines}));
    scene->queue_free();
    _cleanup_created_state();
}

// --- Der Ereignismarker auf dem Spielerfeld (twna Z. 259/263/266/285) ----
//
// Das Original legt Zeichen 23 in der Farbe des Ereignisses kurz auf die
// Pufferzelle 892 -- das Feld des Spielers -- und stellt danach die
// urspruengliche Kachel wieder her:
//
//   259  H=PEEK(892):POKE51223,13:POKE892,23:SYS4361:...:POKE892,H:SYS4361
//
// Im Port liegt der Marker auf einer eigenen Ebene (WorldEffectLayer), die
// Kachel darunter bleibt unangetastet. Geprueft wird der Zustand direkt nach
// dem Zug, also VOR dem `await`, das ihn nach
// WorldMapView.EVENT_MARKER_DISPLAY_SECONDS wieder loescht.

// Die Zelle, auf der der Marker liegen muss: der Spieler steht immer in der
// Mitte des 11x11-Ausschnitts.
Vector2i TestWorldTurnMessages::_marker_cell(Ref<WorldMapView> scene) {
    return scene->_viewport_renderer->get_center();
}

Int TestWorldTurnMessages::_marker_atlas_x(Ref<WorldMapView> scene) {
    Ref<TileMapLayer> layer = scene->_effect_layer;
    if (layer == nullptr) {
        return -1;
    }
    Vector2i coords = layer->get_cell_atlas_coords(_marker_cell(scene));
    return coords.x;
}

void TestWorldTurnMessages::test_the_poison_damage_line_marks_the_player_cell_light_green() {
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<TestWorldTurnMessages::StubTurnProcessor> processor = make<TestWorldTurnMessages::StubTurnProcessor>();
    processor->prepared->poison_damage_applied = true;
    scene->set_turn_processor(processor);
    _press_key(scene, KEY_UP);
    assert_true(scene->_effect_layer != nullptr, "WorldEffectLayer fehlt in world_map.tscn"_s);
    assert_eq(_marker_atlas_x(scene), MapTilesetBuilder::get_marker_atlas_x_for_color(13), "Z. 259 setzt POKE51223,13 -- hellgruen"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Hunger ist die einzige der vier Stellen mit einer anderen Markerfarbe
// (Z. 263 `POKE51223,3`) -- dieselbe Trennung wie bei der Textfarbe.
void TestWorldTurnMessages::test_the_hunger_line_marks_the_player_cell_cyan() {
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<TestWorldTurnMessages::StubTurnProcessor> processor = make<TestWorldTurnMessages::StubTurnProcessor>();
    processor->prepared->hunger_damage_applied = true;
    scene->set_turn_processor(processor);
    _press_key(scene, KEY_UP);
    Int cyan = MapTilesetBuilder::get_marker_atlas_x_for_color(3);
    assert_eq(_marker_atlas_x(scene), cyan, "Z. 263 setzt POKE51223,3 -- cyan"_s);
    assert_true(cyan != MapTilesetBuilder::get_marker_atlas_x_for_color(13), "Hunger- und Giftmarker duerfen nicht dieselbe Spalte sein"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Das bewegliche Pruefmass: `SUMPFGAS!` allein bekommt **keinen** Marker.
// Z. 265 druckt nur und prueft die Gewandtheit (`IFGE=>FNR(20)THENRETURN`);
// erst Z. 266 -- der tatsaechliche Giftschaden -- setzt das Zeichen. Ohne
// diesen Gegenfall waeren die Tests darueber auch dann gruen, wenn der Port
// bei jeder Zugmeldung einen Marker zeigte.
void TestWorldTurnMessages::test_swamp_gas_without_poisoning_shows_no_marker() {
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<TestWorldTurnMessages::StubTurnProcessor> processor = make<TestWorldTurnMessages::StubTurnProcessor>();
    processor->prepared->swamp_gas_triggered = true;
    processor->prepared->swamp_gas_poisoned = false;
    scene->set_turn_processor(processor);
    _press_key(scene, KEY_UP);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    assert_true(lines.has(WorldTurnResult::SWAMP_GAS_MESSAGE), "die Meldung muss stehen: %s"_s % array({lines}));
    assert_eq(_marker_atlas_x(scene), -1, "Z. 265 setzt keinen Marker"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Z. 266 haengt am selben Zug wie Z. 265: erst die Ansage, dann -- wenn die
// Gewandtheitsprobe misslingt -- Marker und Vergiftung.
void TestWorldTurnMessages::test_swamp_gas_with_poisoning_marks_the_player_cell() {
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<TestWorldTurnMessages::StubTurnProcessor> processor = make<TestWorldTurnMessages::StubTurnProcessor>();
    processor->prepared->swamp_gas_triggered = true;
    processor->prepared->swamp_gas_poisoned = true;
    scene->set_turn_processor(processor);
    _press_key(scene, KEY_UP);
    assert_eq(_marker_atlas_x(scene), MapTilesetBuilder::get_marker_atlas_x_for_color(13), "Z. 266 setzt POKE51223,13"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Z. 285 druckt ZWEI Zeilen ("LAVA VERBRENNT" / "DICH!"), setzt den Marker
// aber nur einmal -- und in einer dritten Farbe (10, hellrot).
void TestWorldTurnMessages::test_the_two_lava_lines_share_one_marker() {
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<WorldLavaResult> lava = make<WorldLavaResult>();
    lava->outcome = WorldLavaResult::Outcome::BURNED;
    scene->last_lava_result = lava;
    scene->_lava_message_pending = true;
    scene->_show_turn_messages();
    // Zwischenschritte einzeln geprueft: im Gesamtlauf war nur dieser eine
    // Test rot, isoliert gruen -- die Meldung soll sagen, WAS fehlt.
    assert_true(scene->_effect_layer != nullptr, "WorldEffectLayer fehlt"_s);
    assert_true(scene->_effect_layer->tile_set != nullptr, "Effektebene hat kein TileSet"_s);
    assert_true(scene->_viewport_renderer != nullptr, "kein Viewport-Renderer"_s);
    Int expected_x = MapTilesetBuilder::get_marker_atlas_x_for_color(10);
    assert_true(expected_x >= 0, "Markerspalte fuer Farbe 10 fehlt im Atlas"_s);
    [&] {
        const bool part1 = lava->messages().size() == 2;
        const String part2 = "Z. 285 druckt zwei Zeilen: %s"_s % array({lava->messages()});
        return assert_true(part1, part2);
    }();
    assert_eq(_marker_atlas_x(scene), expected_x, "Z. 285 setzt POKE51223,10 -- hellrot"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Abweichung Nr. 178, im Durchspiellauf der 64. Sitzung gefunden.
//
// Das Original kennt ZWEI Ansagen, und sie haengen daran, WIE die Begegnung
// zustande kam:
//
//    57 …K=PEEK(892)-32:PRINTM$(K)"{13}":SYS5681:PRINT"GREIFT AN!{13}"
//   490 K=22:POKE892,54:SYS4361:PRINT"{9D}{96}BRÜCKENTROLLE{13}
//   491 SYS5681:POKE198,0:PRINT"ÜBERFALLEN DICH!{13}":SYS5681:GOTO58
//
// Z. 57 ist der Kontakt mit einem wandernden Kartengegner (Z. 9), Z. 490-493
// sind die drei terraingebundenen Sonderbegegnungen aus Z. 10-12. Der Port
// meldete im Textfenster der Weltkarte IMMER "ÜBERFALLEN DICH!" -- und
// widersprach sich damit eine Szene spaeter selbst: der Kampfbildschirm
// unterscheidet seit jeher richtig (CombatFieldController
// ._build_encounter_attack_lines()). Live gemessen: derselbe Kampf zeigte
// erst "RÄUBER / ÜBERFALLEN DICH!" und dann "RÄUBER / GREIFT AN!".
void TestWorldTurnMessages::test_an_ordinary_encounter_announces_greift_an() {
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<WorldEncounterData> gewoehnlich = make<WorldEncounterData>("test_gewoehnlich"_s);
    gewoehnlich->enemy_name = "RÄUBER"_s;
    gewoehnlich->is_special_encounter = false;
    assert_eq(scene->_encounter_message(gewoehnlich), "RÄUBER\nGREIFT AN!"_s);
    scene->queue_free();
    _cleanup_created_state();
}

void TestWorldTurnMessages::test_a_terrain_ambush_still_announces_ueberfallen_dich() {
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<WorldEncounterData> hinterhalt = make<WorldEncounterData>("test_sonder"_s);
    hinterhalt->enemy_name = "Brueckentrolle"_s;
    hinterhalt->is_special_encounter = true;
    hinterhalt->special_encounter_type = "BRÜCKENTROLLE"_s;
    assert_eq(scene->_encounter_message(hinterhalt), "BRÜCKENTROLLE\nÜBERFALLEN DICH!"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Abweichung Nr. 420: die Zugmeldungen haengen an JEDEM `GOTO4`. Im Port
// verschluckten sie "BLOCKIERT!" und zehn Befehle, die den Cursor selbst
// druckten -- das Gift zog Vitalitaet ab, ohne dass es jemand sagte.
Array TestWorldTurnMessages::_poison_after(Int keycode, Vector2i position) {
    Ref<GameStateData> state = _reset_state();
    state->player_map_position = position;
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<TestWorldTurnMessages::StubTurnProcessor> processor = make<TestWorldTurnMessages::StubTurnProcessor>();
    processor->prepared->poison_damage_applied = true;
    scene->set_turn_processor(processor);
    _press_key(scene, keycode);
    Array lines = scene->get_ingame_screen()->_message_lines.duplicate();
    scene->queue_free();
    _cleanup_created_state();
    return lines;
}

// Am Original gemessen (Feld 14|63): `▶WESTEN / BLOCKIERT! / (leer) /
// DAS GIFT WIRKT! / ▶`.
void TestWorldTurnMessages::test_a_blocked_step_still_reports_the_poison() {
    Array lines = _poison_after(KEY_LEFT, Vector2i(14, 63));
    assert_eq(lines.slice(-5), array({"▶WESTEN"_s, "BLOCKIERT!"_s, ""_s, "DAS GIFT WIRKT!"_s, "▶"_s}));
}

// `K` ohne Schiff, `H` ohne Pferd, `L` ohne Echse, `P` ohne Sextant.
void TestWorldTurnMessages::test_every_refused_command_still_reports_the_poison() {
    for (Int keycode : array_of<Int>({KEY_K, KEY_H, KEY_L, KEY_P})) {
        Array lines = _poison_after(keycode, Vector2i(65, 89));
        assert_eq(lines.slice(-3), array({"▶WIE BITTE..?"_s, "DAS GIFT WIRKT!"_s, "▶"_s}), OS::get_keycode_string(keycode));
    }
}

// Nr. 439: der Eintrittszug (Z. 3 faellt auf Z. 4 durch) druckt seine Zeilen
// wie jeder andere Zug, und zwar VOR dem ersten Dreieck.
void TestWorldTurnMessages::test_the_entry_turn_speaks() {
    for (bool after_combat : array_of<bool>({false, true})) {
        Ref<GameStateData> state = _reset_state();
        Ref<TestWorldTurnMessages::StubTurnProcessor> processor = make<TestWorldTurnMessages::StubTurnProcessor>();
        processor->prepared->hunger_damage_applied = true;
        if (after_combat) {
            state->carry_screen_messages(array({dict({{"text"_s, "-- SIEG --"_s}})}));
        }
        Ref<WorldMapView> scene = _load_world_scene(processor);
        TypedArray<String> texts;
        for (Dictionary entry : each<Dictionary>(scene->_ingame_screen->snapshot_message_lines())) {
            texts.append(to_string(entry["text"_s]));
        }
        Int at = texts.find("DU HUNGERST!"_s);
        assert_true(at > 0, "Der Eintrittszug schweigt: %s"_s % array({texts}));
        assert_eq(texts[at - 1], after_combat ? "-- SIEG --"_s : ""_s);
        if (!state->has_pending_encounter()) {
            assert_eq(texts[at + 1], IngameScreen::MOVEMENT_CURSOR);
        }
        scene->queue_free();
        _cleanup_created_state();
    }
}

static const ClassBinder<TestWorldTurnMessages> binder_TestWorldTurnMessages(
    "TestWorldTurnMessages", "res://tests/test_world_turn_messages.gd", [](ClassInfo& c) {
        c.test(
            "test_the_three_missing_lines_have_their_original_wording",
            &TestWorldTurnMessages::test_the_three_missing_lines_have_their_original_wording);
        c.test("test_the_swamp_gas_text_has_only_one_wording", &TestWorldTurnMessages::test_the_swamp_gas_text_has_only_one_wording);
        c.test(
            "test_the_lines_fit_the_message_window_without_a_break",
            &TestWorldTurnMessages::test_the_lines_fit_the_message_window_without_a_break);
        c.test("test_the_messages_follow_the_original_order", &TestWorldTurnMessages::test_the_messages_follow_the_original_order);
        c.test("test_a_quiet_turn_says_nothing", &TestWorldTurnMessages::test_a_quiet_turn_says_nothing);
        c.test("test_vergiftet_needs_the_failed_dexterity_roll", &TestWorldTurnMessages::test_vergiftet_needs_the_failed_dexterity_roll);
        c.test(
            "test_hunger_is_the_only_turn_message_that_is_not_green",
            &TestWorldTurnMessages::test_hunger_is_the_only_turn_message_that_is_not_green);
        c.test("test_both_lava_lines_are_light_red", &TestWorldTurnMessages::test_both_lava_lines_are_light_red);
        c.test("test_lava_and_swamp_gas_can_never_share_a_turn", &TestWorldTurnMessages::test_lava_and_swamp_gas_can_never_share_a_turn);
        c.test("test_the_poison_line_follows_the_direction_line", &TestWorldTurnMessages::test_the_poison_line_follows_the_direction_line);
        c.test("test_the_poison_line_is_green_in_the_log", &TestWorldTurnMessages::test_the_poison_line_is_green_in_the_log);
        c.test("test_all_three_lines_appear_in_one_turn", &TestWorldTurnMessages::test_all_three_lines_appear_in_one_turn);
        c.test("test_waiting_shows_the_turn_messages_too", &TestWorldTurnMessages::test_waiting_shows_the_turn_messages_too);
        c.test("test_waiting_does_not_repeat_the_last_direction", &TestWorldTurnMessages::test_waiting_does_not_repeat_the_last_direction);
        c.test("test_waiting_still_ends_on_a_fresh_cursor_line", &TestWorldTurnMessages::test_waiting_still_ends_on_a_fresh_cursor_line);
        c.test(
            "test_the_dismount_line_comes_before_the_turn_messages",
            &TestWorldTurnMessages::test_the_dismount_line_comes_before_the_turn_messages);
        c.test(
            "test_the_unknown_location_line_comes_before_the_turn_messages",
            &TestWorldTurnMessages::test_the_unknown_location_line_comes_before_the_turn_messages);
        c.test(
            "test_the_boarding_line_comes_before_the_turn_messages",
            &TestWorldTurnMessages::test_the_boarding_line_comes_before_the_turn_messages);
        c.test("test_entering_a_location_shows_no_turn_messages", &TestWorldTurnMessages::test_entering_a_location_shows_no_turn_messages);
        c.test(
            "test_an_encounter_in_the_same_turn_does_not_swallow_the_dismount_line",
            &TestWorldTurnMessages::test_an_encounter_in_the_same_turn_does_not_swallow_the_dismount_line);
        c.test("test_a_deadly_turn_keeps_its_cause_line", &TestWorldTurnMessages::test_a_deadly_turn_keeps_its_cause_line);
        c.test(
            "test_the_poison_damage_line_marks_the_player_cell_light_green",
            &TestWorldTurnMessages::test_the_poison_damage_line_marks_the_player_cell_light_green);
        c.test("test_the_hunger_line_marks_the_player_cell_cyan", &TestWorldTurnMessages::test_the_hunger_line_marks_the_player_cell_cyan);
        c.test(
            "test_swamp_gas_without_poisoning_shows_no_marker", &TestWorldTurnMessages::test_swamp_gas_without_poisoning_shows_no_marker);
        c.test(
            "test_swamp_gas_with_poisoning_marks_the_player_cell",
            &TestWorldTurnMessages::test_swamp_gas_with_poisoning_marks_the_player_cell);
        c.test("test_the_two_lava_lines_share_one_marker", &TestWorldTurnMessages::test_the_two_lava_lines_share_one_marker);
        c.test("test_an_ordinary_encounter_announces_greift_an", &TestWorldTurnMessages::test_an_ordinary_encounter_announces_greift_an);
        c.test(
            "test_a_terrain_ambush_still_announces_ueberfallen_dich",
            &TestWorldTurnMessages::test_a_terrain_ambush_still_announces_ueberfallen_dich);
        c.test("test_a_blocked_step_still_reports_the_poison", &TestWorldTurnMessages::test_a_blocked_step_still_reports_the_poison);
        c.test(
            "test_every_refused_command_still_reports_the_poison",
            &TestWorldTurnMessages::test_every_refused_command_still_reports_the_poison);
        c.test("test_the_entry_turn_speaks", &TestWorldTurnMessages::test_the_entry_turn_speaks);
    });

TestWorldTurnMessages::StubTurnProcessor::StubTurnProcessor() {
    prepared = make<WorldTurnResult>();
}

Ref<WorldTurnResult> TestWorldTurnMessages::StubTurnProcessor::process_turn(
    Ref<CharacterData> _character, Int _terrain_id, bool _burns_on_lava) {
    set_turn_count(get_turn_count() + 1);
    return prepared;
}

static const ClassBinder<TestWorldTurnMessages::StubTurnProcessor> binder_TestWorldTurnMessages_StubTurnProcessor(
    "TestWorldTurnMessages::StubTurnProcessor", "", [](ClassInfo&) {

    });

Ref<WorldEncounterData> TestWorldTurnMessages::AlwaysEncounterRoller::roll(
    Vector2i world_position, Int terrain_id, Ref<CharacterData> _character, Int travel_mode) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>();
    encounter->encounter_id = "testbegegnung"_s;
    encounter->enemy_name = "ORK"_s;
    encounter->enemy_count = 1;
    encounter->terrain_id = terrain_id;
    encounter->world_position = world_position;
    encounter->travel_mode = travel_mode;
    return encounter;
}

static const ClassBinder<TestWorldTurnMessages::AlwaysEncounterRoller> binder_TestWorldTurnMessages_AlwaysEncounterRoller(
    "TestWorldTurnMessages::AlwaysEncounterRoller", "", [](ClassInfo&) {

    });

}  // namespace ddd
