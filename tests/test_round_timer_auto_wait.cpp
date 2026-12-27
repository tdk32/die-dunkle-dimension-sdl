// Uebersetzt aus tests/test_round_timer_auto_wait.gd
#include "tests/suite.h"

#include "game/character/character_creation_rules.h"
#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/map/map_data.h"
#include "game/map/map_loader.h"
#include "game/map/world_map_view.h"
#include "game/map/world_player.h"
#include "game/map/world_tile_types.h"
#include "game/turns/round_timer_service.h"
#include "game/turns/round_timer_state.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_encounter_roller.h"
#include "game/world/world_turn_processor.h"
#include "game/world/world_turn_result.h"

namespace ddd {

// Prueft, dass der automatische Rundentimer-Ablauf denselben Aktionspfad
// wie die manuelle WARTEN-Aktion (Leertaste) durchlaeuft (siehe
// docs/original_round_timer_and_auto_wait_analysis.md Abschnitt 1: Original
// springt in beiden Faellen zu Zeile 34).
class TestRoundTimerAutoWait : public McpTestSuite {
    DDD_CLASS(TestRoundTimerAutoWait, McpTestSuite)
public:
    class NoEncounterRoller : public WorldEncounterRoller {
        DDD_CLASS(TestRoundTimerAutoWait::NoEncounterRoller, WorldEncounterRoller)
    public:
        Ref<WorldEncounterData> roll(Vector2i _world_position, Int _terrain_id, Ref<CharacterData> _character, Int _travel_mode) override;
    };

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup_created_state();
    Ref<WorldMapView> _load_world_scene();
    Ref<WorldEncounterRoller> _non_triggering_encounter_roller(
        Ref<CharacterData> character, Int terrain_id, Vector2i position, Int travel_mode);
    void _press_key(Ref<WorldMapView> scene, Int keycode);
    void test_manual_wait_processes_a_world_turn_and_resets_timer();
    void test_manual_wait_preserves_triangle_cursor_in_message_log();
    void test_blocked_movement_shows_direction_with_triangle_before_blocked_message();
    void test_swamp_gas_message_appears_green_without_triangle_or_blank_line();
    void test_round_timer_expiry_triggers_the_same_wait_action();
    void test_round_timer_does_not_advance_while_encounter_in_progress();
    void test_the_spell_letter_prompt_times_out_and_costs_a_turn();
    void test_the_spell_letter_prompt_does_not_time_out_early();
};

String TestRoundTimerAutoWait::suite_name() {
    return "round_timer_auto_wait"_s;
}

Ref<SceneTree> TestRoundTimerAutoWait::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestRoundTimerAutoWait::_game_state() {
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

Ref<GameStateData> TestRoundTimerAutoWait::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    state->begin_new_game();
    state->player_map_position = Vector2i(65, 89);
    // `GameState._create_default_character()` ist ein Platzhalter und laesst
    // `food` auf 0 -- eine echte Charaktererstellung vergibt 50 Rationen
    // (CharacterCreationRules.START_FOOD). Mit 0 schlaegt der Hungerwurf aus
    // Z. 262/263 mit 1 zu 3 in JEDEM Zug an und schiebt seit dem 2026-08-10
    // "DU HUNGERST!" in die hier geprueften Zeilen. Diese Suite prueft den
    // Rundentimer, nicht den Hunger -- also den Wurf stilllegen.
    state->character->food = CharacterCreationRules::START_FOOD;
    return state;
}

void TestRoundTimerAutoWait::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<WorldMapView> TestRoundTimerAutoWait::_load_world_scene() {
    // CACHE_MODE_IGNORE_DEEP, nicht load(): in einer langlaufenden
    // Editorsitzung misst die Suite sonst die Vorgaengerfassung von
    // WorldMapView (siehe feedback_godot_editor_script_cache_staleness).
    Ref<PackedScene> packed_scene =
        cast<PackedScene>(ResourceLoader::load("res://scenes/map/world_map.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed_scene != nullptr, "world_map.tscn konnte nicht geladen werden"_s);
    Ref<WorldMapView> scene = cast<WorldMapView>(packed_scene->instantiate());
    assert_true(scene != nullptr, "world_map.tscn hat kein WorldMapView-Skript"_s);
    scene->set_encounter_roller(make<TestRoundTimerAutoWait::NoEncounterRoller>());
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

// Liefert einen Begegnungswürfler, der auf dem angegebenen Feld garantiert
// NICHT auslöst -- der Seed wird gesucht und die Bedingung dabei direkt
// nachgewiesen (gleiches Suchmuster wie `_find_swamp_trigger_seed()` in
// test_game_state.gd, nur mit umgekehrtem Ziel).
//
// Hintergrund (Flake-Diagnose 2026-08-06): `WorldMapView` würfelt nach jeder
// erfolgreichen Bewegung über `_encounter_roller` eine Sonderbegegnung
// (world_map_view.gd Z. 880). Ohne gesetzten Würfler ist dessen RNG unseeded
// (`WorldEncounterRoller._init()`), und eine ausgelöste Begegnung schiebt
// "<GEGNER>"/"ÜBERFALLEN DICH!" in genau die Meldungszeilen, die der
// Sumpfgas-Test prüft -- Fehlerbild "Expected SUMPFGAS!, got ÜBERFALLEN
// DICH!". Den Turn-Processor allein zu seeden reicht nicht: Sumpfgas und
// Begegnung sind zwei getrennte Würfler.
//
// Nachtrag 2026-08-24 (Abweichung Nr. 178): `WorldEncounterRoller` liefert
// ausschliesslich die drei terraingebundenen Sonderbegegnungen, deshalb
// steht hier weiterhin "ÜBERFALLEN DICH!". Eine gewoehnliche Begegnung
// entsteht auf einem anderen Weg (Kontakt mit einem wandernden
// Kartengegner, `WorldMapView._build_monster_encounter()`) und meldet sich
// seit der Korrektur mit "GREIFT AN!" (`twna` Z. 57).
Ref<WorldEncounterRoller> TestRoundTimerAutoWait::_non_triggering_encounter_roller(
    Ref<CharacterData> character, Int terrain_id, Vector2i position, Int travel_mode) {
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        Ref<WorldEncounterRoller> probe = make<WorldEncounterRoller>();
        probe->rng->set_seed(seed_value);
        if (probe->roll(position, terrain_id, character, travel_mode) != nullptr) {
            continue;
        }
        // Frische Instanz: der Probelauf oben hat den RNG des Prüflings
        // bereits weitergedreht.
        Ref<WorldEncounterRoller> roller = make<WorldEncounterRoller>();
        roller->rng->set_seed(seed_value);
        return roller;
    }
    return nullptr;
}

void TestRoundTimerAutoWait::_press_key(Ref<WorldMapView> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

void TestRoundTimerAutoWait::test_manual_wait_processes_a_world_turn_and_resets_timer() {
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<WorldTurnProcessor> turn_processor = scene->get_turn_processor();
    Int turns_before = turn_processor->get_turn_count();
    scene->get_round_timer()->advance(1.0);
    _press_key(scene, KEY_SPACE);
    assert_eq(turn_processor->get_turn_count(), turns_before + 1, "manuelles Warten muss denselben WorldTurn wie Bewegung ausloesen"_s);
    assert_eq(scene->get_round_timer()->elapsed_seconds, 0.0, "Timer muss nach WARTEN zurueckgesetzt sein"_s);
    assert_eq(scene->get_round_timer()->last_reset_reason, WorldMapView::WAIT_ORIGIN_MANUAL);
    scene->queue_free();
    _cleanup_created_state();
}

// Nutzerkorrektur (Live-VICE-Referenzscreenshot): "WARTEN..." haengt an die
// bereits stehende Cursor-Zeile an (append_movement_result()) statt sie zu
// ersetzen (show_message()) -- das Dreieck "▶" muss deshalb erhalten
// bleiben, siehe world_map_view.gd::_perform_wait().
void TestRoundTimerAutoWait::test_manual_wait_preserves_triangle_cursor_in_message_log() {
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_SPACE);
    Ref<IngameScreen> ingame_screen = scene->get_ingame_screen();
    assert_true(ingame_screen != nullptr);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(ingame_screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    // Vorletzte Zeile: "▶WARTEN..." (letzte Zeile ist bereits die naechste,
    // frische Cursor-Zeile aus dem show_idle_cursor()-Aufruf danach).
    assert_eq(lines[lines.size() - 2], IngameScreen::MOVEMENT_CURSOR + "WARTEN..."_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Nutzerkorrektur (Live-VICE-Referenzscreenshot): ein blockierter
// Bewegungsversuch zeigt zuerst die versuchte Richtung mit Dreieck
// ("▶OSTEN"), ERST DANACH "BLOCKIERT!" auf einer eigenen, neuen Zeile --
// vorher fehlte die Richtungszeile komplett, siehe world_map_view.gd
// _update_status_ingame_screen().
void TestRoundTimerAutoWait::test_blocked_movement_shows_direction_with_triangle_before_blocked_message() {
    Ref<GameStateData> state = _reset_state();
    // (71,93): oestlich davon liegt Gebirge (Tile 9, zu Fuss blockiert,
    // siehe data/maps/world_map.json).
    state->player_map_position = Vector2i(71, 93);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_RIGHT);
    assert_eq(scene->get_player()->last_move_result, WorldPlayer::RESULT_BLOCKED);
    Ref<IngameScreen> ingame_screen = scene->get_ingame_screen();
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(ingame_screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    // Reihenfolge von unten: [frische Cursor-Zeile, Leerzeile, "BLOCKIERT!", "▶OSTEN"].
    assert_eq(lines[lines.size() - 3], "BLOCKIERT!"_s);
    assert_eq(lines[lines.size() - 4], IngameScreen::MOVEMENT_CURSOR + "OSTEN"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Nutzerkorrektur (Live-VICE-Referenzscreenshot, DDD-Quellcode.bas Z. 265
// "SYS5681:PRINT"SUMPFGAS!""): erfolgreicher Sumpfgas-Wurf zeigt eine
// eigene gruene Zeile OHNE Dreieck direkt nach der Richtungszeile, OHNE
// nachfolgende Leerzeile (anders als "BLOCKIERT!").
void TestRoundTimerAutoWait::test_swamp_gas_message_appears_green_without_triangle_or_blank_line() {
    _reset_state();
    // (62,93) ist Sumpf, unmittelbar westlich von (63,93) (Grasland,
    // begehbar) -- per Brute-Force-Seed-Suche einen RNG-Seed finden, bei
    // dem der 1-zu-3-Sumpfgas-Wurf im ersten Zug anschlaegt (siehe
    // test_game_state.gd fuer dasselbe Suchmuster).
    Vector2i target_position = Vector2i(62, 93);
    Ref<MapLoader> loader = make<MapLoader>();
    Ref<MapData> world_map = loader->load_from_file("res://data/maps/world_map.json"_s);
    assert_true(world_map != nullptr);
    assert_eq(world_map->get_tile_id(target_position), WorldTileTypes::Id::TERRAIN_SWAMP, "Testposition muss Sumpf sein"_s);
    Int found_seed = -1;
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        Ref<WorldTurnProcessor> probe = make<WorldTurnProcessor>();
        probe->rng->set_seed(seed_value);
        Ref<CharacterData> probe_character = make<CharacterData>();
        probe_character->character_name = "PROBE"_s;
        probe_character->level = 1;
        probe_character->vitality = 99;
        probe_character->vitality_max = 99;
        probe_character->poison_level = 0;
        probe_character->food = 50;
        Ref<WorldTurnResult> probe_result = probe->process_turn(probe_character, WorldTileTypes::Id::TERRAIN_SWAMP);
        if (probe_result->swamp_gas_triggered && !probe_result->is_dead) {
            found_seed = seed_value;
            break;
        }
    }
    assert_true(found_seed >= 0, "kein ausloesender Seed innerhalb von 200 Versuchen gefunden"_s);
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>();
    processor->rng->set_seed(found_seed);
    scene->set_turn_processor(processor);
    Ref<WorldPlayer> player = scene->get_player();
    player->map_position = Vector2i(63, 93);
    // Zweiter, unabhaengiger Wuerfler: ohne ihn ueberschreibt eine zufaellige
    // Sonderbegegnung die geprueften Meldungszeilen (siehe
    // _non_triggering_encounter_roller()).
    Ref<GameStateData> game_state = _game_state();
    Ref<WorldEncounterRoller> quiet_roller =
        _non_triggering_encounter_roller(game_state->character, WorldTileTypes::Id::TERRAIN_SWAMP, target_position, player->travel_mode);
    assert_true(quiet_roller != nullptr, "kein begegnungsfreier Seed innerhalb von 200 Versuchen gefunden"_s);
    scene->set_encounter_roller(quiet_roller);
    _press_key(scene, KEY_LEFT);
    assert_eq(player->map_position, target_position, "Bewegung nach Sumpf muss erfolgreich sein"_s);
    Ref<IngameScreen> ingame_screen = scene->get_ingame_screen();
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(ingame_screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    Int gas_index = lines.find(IngameScreen::SWAMP_GAS_MESSAGE_TEXT);
    assert_true(gas_index >= 0, "SUMPFGAS!-Zeile fehlt: %s"_s % array({lines}));
    // Keine Leerzeile davor (anders als bei "BLOCKIERT!", Z. 39) und kein
    // Dreieck -- direkt ueber der Meldung steht die Richtungszeile.
    assert_eq(lines[gas_index - 1], IngameScreen::MOVEMENT_CURSOR + "WESTEN"_s);
    assert_eq(label->line_colors[gas_index], IngameScreen::SWAMP_GAS_MESSAGE_COLOR());
    // Z. 266 haengt "VERGIFTET!" direkt darunter, wenn die
    // Geschicklichkeitsprobe misslungen ist -- der Probecharakter hat keine
    // Geschicklichkeit, also misslingt sie immer. Bis 2026-08-10 fehlte
    // diese Zeile auf der Weltkarte ganz (siehe
    // docs/world_turn_messages_analysis.md).
    assert_true(lines.size() > gas_index + 1, "hinter SUMPFGAS! fehlt eine Zeile: %s"_s % array({lines}));
    assert_eq(lines[gas_index + 1], WorldTurnResult::POISON_ACQUIRED_MESSAGE);
    assert_eq(label->line_colors[gas_index + 1], IngameScreen::LIGHT_GREEN_MESSAGE_COLOR());
    scene->queue_free();
    _cleanup_created_state();
}

void TestRoundTimerAutoWait::test_round_timer_expiry_triggers_the_same_wait_action() {
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<WorldTurnProcessor> turn_processor = scene->get_turn_processor();
    Int turns_before = turn_processor->get_turn_count();
    // Simuliert Frame-Fortschritt jenseits der Timer-Dauer, ohne auf echte
    // Engine-Frames angewiesen zu sein (McpTestSuite laeuft synchron).
    // _advance_round_timer() statt _process(), da _process() im
    // MCP-Testrunner durch den (dort immer wahren) Engine.is_editor_hint()-
    // Schutz sofort zurueckkehren wuerde (siehe WorldMapView-Klassendoku).
    scene->_advance_round_timer(RoundTimerService::DEFAULT_DURATION_SECONDS + 1.0);
    assert_eq(turn_processor->get_turn_count(), turns_before + 1, "Auto-Wait muss denselben WorldTurn wie manuelles Warten ausloesen"_s);
    assert_eq(scene->get_round_timer()->last_reset_reason, WorldMapView::WAIT_ORIGIN_ROUND_TIMER);
    assert_eq(scene->get_round_timer()->state, RoundTimerState::State::RUNNING, "nach der Aufloesung muss der Timer wieder laufen"_s);
    scene->queue_free();
    _cleanup_created_state();
}

void TestRoundTimerAutoWait::test_round_timer_does_not_advance_while_encounter_in_progress() {
    Ref<GameStateData> state = _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>();
    encounter->return_scene = "res://scenes/combat/combat_field.tscn"_s;
    state->begin_encounter(encounter);
    // _advance_round_timer() statt _process(), da _process() im
    // MCP-Testrunner durch den (dort immer wahren) Engine.is_editor_hint()-
    // Schutz sofort zurueckkehren wuerde (siehe WorldMapView-Klassendoku).
    scene->_advance_round_timer(RoundTimerService::DEFAULT_DURATION_SECONDS + 1.0);
    assert_true(scene->get_round_timer()->is_paused(), "waehrend eines Kampfes darf der Timer nicht laufen"_s);
    assert_eq(scene->get_round_timer()->state, RoundTimerState::State::PAUSED);
    scene->queue_free();
    _cleanup_created_state();
}

// --- Der Zeitablauf der Zauber-Buchstabenabfrage (twna Z. 292, Nr. 100) ---
//
//     291 PRINT"ZAUBERSPRUCH":SYS5681:PRINT"{9E}-WELCHER? ";:Z=0
//     292 Z=Z+1:GETU$:IFZ<600ANDU$=""GOTO292
//     294 PRINT"{9E}KEINER{13}":RETURN
//
// `Z=Z+1` steht in DERSELBEN Zeile wie das Sprungziel -- anders als die
// Richtungsabfrage der Städte (Z. 252 springt auf sich selbst) läuft dieser
// Zähler wirklich hoch. Der Port hatte den Timer während des Zauberdialogs
// pausiert; die Abfrage stand damit unbegrenzt offen.

void TestRoundTimerAutoWait::test_the_spell_letter_prompt_times_out_and_costs_a_turn() {
    Ref<GameStateData> state = _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    scene->set_encounter_roller(_non_triggering_encounter_roller(
        state->character, scene->get_player()->get_current_tile_id(), scene->get_player()->map_position, state->get_travel_mode()));
    _press_key(scene, KEY_Z);
    Int turns_before = scene->get_turn_processor()->get_turn_count();
    scene->_advance_round_timer(0.0);
    scene->_advance_round_timer(RoundTimerService::LETTER_PROMPT_DURATION_SECONDS + 0.1);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    assert_true(label->text.replace("\n"_s, ""_s).contains("KEINER"_s), "Z. 294"_s);
    assert_eq(
        scene->get_turn_processor()->get_turn_count(), turns_before + 1, "Z. 294 kehrt nach Z. 25 zurueck, und die endet auf GOTO4"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Bewegliches Prüfmaß: kurz vor Ablauf steht die Abfrage noch.
void TestRoundTimerAutoWait::test_the_spell_letter_prompt_does_not_time_out_early() {
    Ref<GameStateData> state = _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_Z);
    Int turns_before = scene->get_turn_processor()->get_turn_count();
    scene->_advance_round_timer(0.0);
    // Deutlich mehr als die Erkundungsdauer, aber weniger als die der
    // Buchstabenabfrage -- der Unterschied ist genau der Punkt.
    scene->_advance_round_timer(RoundTimerService::DEFAULT_DURATION_SECONDS + 0.1);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    assert_false(label->text.replace("\n"_s, ""_s).contains("KEINER"_s), "noch nicht abgelaufen"_s);
    assert_eq(scene->get_turn_processor()->get_turn_count(), turns_before, "und noch kein Zug"_s);
    scene->queue_free();
    _cleanup_created_state();
}

static const ClassBinder<TestRoundTimerAutoWait> binder_TestRoundTimerAutoWait(
    "TestRoundTimerAutoWait", "res://tests/test_round_timer_auto_wait.gd", [](ClassInfo& c) {
        c.test(
            "test_manual_wait_processes_a_world_turn_and_resets_timer",
            &TestRoundTimerAutoWait::test_manual_wait_processes_a_world_turn_and_resets_timer);
        c.test(
            "test_manual_wait_preserves_triangle_cursor_in_message_log",
            &TestRoundTimerAutoWait::test_manual_wait_preserves_triangle_cursor_in_message_log);
        c.test(
            "test_blocked_movement_shows_direction_with_triangle_before_blocked_message",
            &TestRoundTimerAutoWait::test_blocked_movement_shows_direction_with_triangle_before_blocked_message);
        c.test(
            "test_swamp_gas_message_appears_green_without_triangle_or_blank_line",
            &TestRoundTimerAutoWait::test_swamp_gas_message_appears_green_without_triangle_or_blank_line);
        c.test(
            "test_round_timer_expiry_triggers_the_same_wait_action",
            &TestRoundTimerAutoWait::test_round_timer_expiry_triggers_the_same_wait_action);
        c.test(
            "test_round_timer_does_not_advance_while_encounter_in_progress",
            &TestRoundTimerAutoWait::test_round_timer_does_not_advance_while_encounter_in_progress);
        c.test(
            "test_the_spell_letter_prompt_times_out_and_costs_a_turn",
            &TestRoundTimerAutoWait::test_the_spell_letter_prompt_times_out_and_costs_a_turn);
        c.test(
            "test_the_spell_letter_prompt_does_not_time_out_early",
            &TestRoundTimerAutoWait::test_the_spell_letter_prompt_does_not_time_out_early);
    });

Ref<WorldEncounterData> TestRoundTimerAutoWait::NoEncounterRoller::roll(
    Vector2i _world_position, Int _terrain_id, Ref<CharacterData> _character, Int _travel_mode) {
    return nullptr;
}

static const ClassBinder<TestRoundTimerAutoWait::NoEncounterRoller> binder_TestRoundTimerAutoWait_NoEncounterRoller(
    "TestRoundTimerAutoWait::NoEncounterRoller", "", [](ClassInfo&) {

    });

}  // namespace ddd
