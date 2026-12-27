// Uebersetzt aus tests/test_fire_castle_controller.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_player_controller.h"
#include "game/cities/city_turn_processor.h"
#include "game/cities/city_turn_result.h"
#include "game/core/game_state.h"
#include "game/fire_castle/fire_castle_controller.h"
#include "game/fire_castle/fire_castle_conversation.h"
#include "game/fire_castle/fire_castle_dialogue_data.h"
#include "game/fire_castle/lava_hazard_service.h"
#include "game/ui/ingame_screen.h"
#include "game/world/turn_counter_state.h"

namespace ddd {

// Burg Fulgar (Area 14): Eingabeverhalten des Ortstreibers -- Bewegung,
// Ausgangsbestaetigung, Ansprache und die Ablehnung von W/R/I. Selbes
// Muster wie test_druid_cottage_controller.gd (Szene wird tatsaechlich
// instanziert). Erwartungswerte aus ddd.twno.prg, siehe
// docs/fire_castle_analysis.md.
class TestFireCastleController : public McpTestSuite {
    DDD_CLASS(TestFireCastleController, McpTestSuite)
public:
    inline static const String SCENE_PATH = "res://scenes/locations/fire_castle.tscn"_s;

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup(Ref<Node> scene);
    Ref<FireCastleController> _load_scene();
    void _press(Ref<FireCastleController> scene, Int keycode);
    Array _lines(Ref<FireCastleController> scene);
    void _teleport(Ref<FireCastleController> scene, Vector2i position);
    void test_scene_loads_and_places_player_at_original_start();
    void test_blocked_move_names_direction_then_reports_blocked();
    void test_weapon_armor_inventory_keys_are_rejected_with_original_text();
    void test_unknown_key_answers_wie_bitte();
    void test_space_triggers_a_wait_round();
    void test_talk_key_asks_for_direction();
    void test_talking_to_fgor_prints_original_address();
    void test_talking_to_fulgar_prints_his_own_address();
    void test_talking_into_empty_space_answers_keine_antwort();
    void test_stepping_onto_exit_asks_before_leaving();
    void test_declining_the_exit_steps_back_into_the_castle();
    void test_confirming_the_exit_leaves_the_location();
    void test_west_at_the_map_edge_falls_into_wie_bitte();
    void test_east_at_the_map_edge_falls_into_wie_bitte();
    void test_one_column_further_in_the_direction_is_named_again();
    void test_north_and_south_have_no_edge_guard();
    Vector2i _lava_with_safe_south(Ref<FireCastleController> scene);
    void test_the_lava_death_waits_like_the_original();
    void test_the_lava_death_frame_stands_in_the_window_in_its_colours();
    void test_the_lava_death_lasts_as_long_as_measured();
    void test_staying_and_a_cancelled_talk_cost_one_turn_each();
};

String TestFireCastleController::suite_name() {
    return "fire_castle_controller"_s;
}

Ref<SceneTree> TestFireCastleController::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestFireCastleController::_game_state() {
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

Ref<GameStateData> TestFireCastleController::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    state->begin_new_game();
    state->enter_location(14, Vector2i(17, 36));
    return state;
}

void TestFireCastleController::_cleanup(Ref<Node> scene) {
    if (scene != nullptr) {
        scene->queue_free();
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<FireCastleController> TestFireCastleController::_load_scene() {
    // KORRIGIERT 2026-08-17: hier stand CACHE_MODE_REPLACE. Das laedt die
    // Szene neu, aber nicht ihre Abhaengigkeiten -- und das Skript ist eine
    // Abhaengigkeit (Nr. 76.4). Nur _DEEP laedt auch das Skript neu.
    Ref<PackedScene> packed = cast<PackedScene>(ResourceLoader::load(SCENE_PATH, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "fire_castle.tscn konnte nicht geladen werden"_s);
    Ref<FireCastleController> scene = cast<FireCastleController>(packed->instantiate());
    assert_true(scene != nullptr, "fire_castle.tscn hat kein FireCastleController-Skript"_s);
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

void TestFireCastleController::_press(Ref<FireCastleController> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

Array TestFireCastleController::_lines(Ref<FireCastleController> scene) {
    return scene->get_ingame_screen()->get("_message_lines"_s).to<Array>();
}

void TestFireCastleController::_teleport(Ref<FireCastleController> scene, Vector2i position) {
    scene->get_player()->configure(scene->get_map_data(), position);
    scene->_draw();
}

void TestFireCastleController::test_scene_loads_and_places_player_at_original_start() {
    _reset_state();
    Ref<FireCastleController> scene = _load_scene();
    assert_eq(scene->get_last_error(), ""_s);
    assert_true(scene->get_map_data() != nullptr);
    assert_eq(scene->get_player()->map_position, Vector2i(17, 36));
    assert_eq(scene->get_npc_runtime_states().size(), 16);
    assert_eq(scene->get_input_mode(), FireCastleController::InputMode::MOVEMENT);
    _cleanup(scene);
}

// Z. 210-236: der Richtungsname erscheint IMMER, "BLOCKIERT!" nur bei
// Kollision (Z. 214).
void TestFireCastleController::test_blocked_move_names_direction_then_reports_blocked() {
    _reset_state();
    Ref<FireCastleController> scene = _load_scene();
    // F'GOR steht auf (17,27) und blockiert den Schritt nach Norden.
    _teleport(scene, Vector2i(17, 28));
    _press(scene, KEY_UP);
    Array lines = _lines(scene);
    assert_contains(lines, "▶NORDEN"_s);
    assert_contains(lines, IngameScreen::BLOCKED_MESSAGE_TEXT);
    assert_eq(scene->get_player()->map_position, Vector2i(17, 28));
    _cleanup(scene);
}

// Z. 129-131 + 191.
void TestFireCastleController::test_weapon_armor_inventory_keys_are_rejected_with_original_text() {
    _reset_state();
    Ref<FireCastleController> scene = _load_scene();
    for (Array entry : array_of<Array>({array({KEY_W, "WAFFE"_s}), array({KEY_R, "RÜSTUNG"_s}), array({KEY_I, "INVENTUR"_s})})) {
        _press(scene, to_int(entry[0]));
        Array lines = _lines(scene);
        assert_contains(lines, "▶%s"_s % to_string(entry[1]));
        assert_contains(lines, "MACH DAS"_s);
        assert_contains(lines, "DRAUSSEN!"_s);
    }
    _cleanup(scene);
}

// Z. 190.
void TestFireCastleController::test_unknown_key_answers_wie_bitte() {
    _reset_state();
    Ref<FireCastleController> scene = _load_scene();
    _press(scene, KEY_X);
    assert_contains(_lines(scene), "▶%s"_s % FireCastleController::UNKNOWN_KEY_TEXT);
    _cleanup(scene);
}

// Z. 122/200.
void TestFireCastleController::test_space_triggers_a_wait_round() {
    _reset_state();
    Ref<FireCastleController> scene = _load_scene();
    Ref<CityTurnResult> turn_before = scene->get_last_turn_result();
    _press(scene, KEY_SPACE);
    assert_contains(_lines(scene), "▶%s"_s % FireCastleController::WAIT_MESSAGE);
    assert_true(scene->get_last_turn_result() != nullptr);
    assert_true(turn_before != scene->get_last_turn_result());
    _cleanup(scene);
}

// Z. 240/254: "KOMMUNIZIERE" haengt an der Cursor-Zeile, die Richtungsfrage
// bekommt eine eigene Zeile.
void TestFireCastleController::test_talk_key_asks_for_direction() {
    _reset_state();
    Ref<FireCastleController> scene = _load_scene();
    _press(scene, KEY_K);
    assert_eq(scene->get_input_mode(), FireCastleController::InputMode::AWAITING_TALK_DIRECTION);
    Array lines = _lines(scene);
    assert_contains(lines, "▶%s"_s % FireCastleController::TALK_COMMAND_TEXT);
    assert_contains(lines, FireCastleController::TALK_DIRECTION_PROMPT);
    _cleanup(scene);
}

// Z. 262/280-297: der Burgverwalter wird als Feuerteufel angesprochen.
void TestFireCastleController::test_talking_to_fgor_prints_original_address() {
    _reset_state();
    Ref<FireCastleController> scene = _load_scene();
    _teleport(scene, Vector2i(17, 28));
    _press(scene, KEY_K);
    _press(scene, KEY_UP);
    assert_eq(to_string(scene->get_last_interacted_npc().get("npc_id"_s, ""_s)), "fire_castle_fgor"_s);
    Array lines = _lines(scene);
    assert_contains(lines, FireCastleController::TALK_INTRO_TEXT);
    assert_contains(lines, "EINEN FEUER-"_s);
    assert_contains(lines, "TEUFEL AN."_s);
    // Die Anrede geht unmittelbar in das Gespraech ueber (Z. 298/400).
    assert_eq(scene->get_input_mode(), FireCastleController::InputMode::CONVERSATION);
    _cleanup(scene);
}

// Z. 261/287: FULGAR bekommt eine eigene Anrede und startet danach seine
// Szene, ohne je die Schluesselwortabfrage zu erreichen (Z. 297).
void TestFireCastleController::test_talking_to_fulgar_prints_his_own_address() {
    _reset_state();
    Ref<FireCastleController> scene = _load_scene();
    _teleport(scene, Vector2i(17, 3));
    _press(scene, KEY_K);
    _press(scene, KEY_UP);
    assert_eq(to_string(scene->get_last_interacted_npc().get("npc_id"_s, ""_s)), "fire_castle_fulgar"_s);
    assert_eq(scene->get_conversation()->role, FireCastleDialogueData::ROLE_FIRE_DEMON);
    assert_eq(scene->get_input_mode(), FireCastleController::InputMode::AWAITING_PAGE_KEY);
    _cleanup(scene);
}

// Z. 279.
void TestFireCastleController::test_talking_into_empty_space_answers_keine_antwort() {
    _reset_state();
    Ref<FireCastleController> scene = _load_scene();
    _press(scene, KEY_K);
    _press(scene, KEY_LEFT);
    assert_contains(_lines(scene), FireCastleController::NO_ANSWER_TEXT);
    assert_eq(scene->get_input_mode(), FireCastleController::InputMode::MOVEMENT);
    _cleanup(scene);
}

// Z. 105/3300: der Ausgang fragt dreizeilig nach.
void TestFireCastleController::test_stepping_onto_exit_asks_before_leaving() {
    _reset_state();
    Ref<FireCastleController> scene = _load_scene();
    _press(scene, KEY_DOWN);
    assert_eq(scene->get_input_mode(), FireCastleController::InputMode::EXIT_CONFIRMATION);
    Array lines = _lines(scene);
    assert_contains(lines, "MÖCHTEST DU"_s);
    assert_contains(lines, "DIE FEUERBURG"_s);
    assert_true(to_string(lines[lines.size() - 1]).begins_with("VERLASSEN?"_s));
    _cleanup(scene);
}

// Z. 3301: bei "N" geht es genau ein Feld zurueck.
void TestFireCastleController::test_declining_the_exit_steps_back_into_the_castle() {
    _reset_state();
    Ref<FireCastleController> scene = _load_scene();
    _press(scene, KEY_DOWN);
    _press(scene, KEY_N);
    assert_eq(scene->get_input_mode(), FireCastleController::InputMode::MOVEMENT);
    assert_eq(scene->get_player()->map_position, Vector2i(17, 36));
    assert_false(scene->is_transitioning_to_overworld());
    _cleanup(scene);
}

// Z. 6000: bei "J" folgt die hellrote Abschiedsmeldung und der Ort wird
// verlassen (der Szenenwechsel selbst bleibt aus, weil die Testszene nicht
// current_scene ist).
void TestFireCastleController::test_confirming_the_exit_leaves_the_location() {
    Ref<GameStateData> state = _reset_state();
    Ref<FireCastleController> scene = _load_scene();
    _press(scene, KEY_DOWN);
    _press(scene, KEY_J);
    assert_true(scene->is_transitioning_to_overworld());
    assert_false(state->is_in_location());
    Array lines = _lines(scene);
    assert_contains(lines, "DU VERLÄSST"_s);
    assert_contains(lines, "DIE BURG."_s);
    _cleanup(scene);
}

// Z. 126/127 -- die Randsperre, die `twno` als EINZIGER Ortstreiber hat:
//
//     126 IFU$=":"ANDX>.GOTO230
//     127 IFU$=";"ANDX<34GOTO234
//
// Alle uebrigen Treiber schreiben dort `126 IFU$=":"GOTO230`. Am west- oder
// ostlichen Kartenrand faellt die Taste damit bis Z. 190 durch: kein
// Richtungsname, kein "BLOCKIERT!", sondern "WIE BITTE..?".
//
// (0|40) und (34|40) sind begehbar, vom Eingang aus erreichbar und -- anders
// als die Reihen 34-37 derselben Spalten -- KEINE Lava: sonst schiebt der
// Lavazyklus aus Z. 102/6200 den Spieler zurueck und ersetzt die Meldungen.
void TestFireCastleController::test_west_at_the_map_edge_falls_into_wie_bitte() {
    _reset_state();
    Ref<FireCastleController> scene = _load_scene();
    _teleport(scene, Vector2i(0, 40));
    _press(scene, KEY_LEFT);
    Array lines = _lines(scene);
    assert_contains(lines, "▶%s"_s % FireCastleController::UNKNOWN_KEY_TEXT);
    assert_false(
        ""_s.join(PackedStringArray(lines)).contains("WESTEN"_s),
        "Z. 126 laesst die Taste gar nicht erst in Z. 230 -- der Name wird nie gedruckt"_s);
    assert_false(""_s.join(PackedStringArray(lines)).contains(IngameScreen::BLOCKED_MESSAGE_TEXT));
    assert_eq(scene->get_player()->map_position, Vector2i(0, 40));
    _cleanup(scene);
}

void TestFireCastleController::test_east_at_the_map_edge_falls_into_wie_bitte() {
    _reset_state();
    Ref<FireCastleController> scene = _load_scene();
    _teleport(scene, Vector2i(34, 40));
    _press(scene, KEY_RIGHT);
    Array lines = _lines(scene);
    assert_contains(lines, "▶%s"_s % FireCastleController::UNKNOWN_KEY_TEXT);
    assert_false(""_s.join(PackedStringArray(lines)).contains("OSTEN"_s));
    assert_eq(scene->get_player()->map_position, Vector2i(34, 40));
    _cleanup(scene);
}

// Bewegliches Pruefmass: EINE Spalte weiter innen greift die Sperre nicht
// mehr, dort meldet der Treiber ganz normal "WESTEN" (und je nach Kachel
// "BLOCKIERT!"). Ohne diesen Fall waere ein pauschales "jede Westtaste
// faellt in Z. 190" ebenfalls gruen.
void TestFireCastleController::test_one_column_further_in_the_direction_is_named_again() {
    _reset_state();
    Ref<FireCastleController> scene = _load_scene();
    _teleport(scene, Vector2i(1, 40));
    _press(scene, KEY_LEFT);
    Array lines = _lines(scene);
    assert_contains(lines, "▶WESTEN"_s);
    assert_false(""_s.join(PackedStringArray(lines)).contains(FireCastleController::UNKNOWN_KEY_TEXT));
    _cleanup(scene);
}

// Nord und Sued haben keine Randsperre -- Z. 124/125 stehen ohne Zusatz da.
void TestFireCastleController::test_north_and_south_have_no_edge_guard() {
    _reset_state();
    Ref<FireCastleController> scene = _load_scene();
    _teleport(scene, Vector2i(0, 40));
    _press(scene, KEY_UP);
    assert_contains(_lines(scene), "▶NORDEN"_s);
    _cleanup(scene);
}

// ----- Der Lavatod in der Zeit des Originals (Abweichung Nr. 339) -----

// Eine Lavazelle, deren suedlicher Nachbar keine Lava ist -- der Rueckstoss
// nach einem Schritt nach Norden landet dort.
Vector2i TestFireCastleController::_lava_with_safe_south(Ref<FireCastleController> scene) {
    Ref<CityMapData> map = scene->get_map_data();
    for (Int y = 1, y_end = map->height - 1; y < y_end; ++y) {
        for (Int x = 0, x_end = map->width; x < x_end; ++x) {
            Vector2i cell = Vector2i(x, y);
            if (map->get_tile(cell) == LavaHazardService::LAVA_TILE_VALUE
                && map->get_tile(cell + Vector2i::DOWN) != LavaHazardService::LAVA_TILE_VALUE) {
                return cell;
            }
        }
    }
    return Vector2i(-1, -1);
}

// Gemessen im laufenden `twno`: drei Pausen zu 192 J, das Feuer breitet sich
// ueber 151 Zellen aus (386 J), Blitz und Klang 64 J. Bis dahin stand der
// ganze Lavatod im selben Augenblick da.
void TestFireCastleController::test_the_lava_death_waits_like_the_original() {
    Ref<GameStateData> state = _reset_state();
    Ref<FireCastleController> scene = _load_scene();
    Vector2i lava = _lava_with_safe_south(scene);
    assert_true(lava.x >= 0, "keine Lavazelle gefunden"_s);
    state->character->vitality = 12;
    _teleport(scene, lava);
    scene->_last_key_direction = Vector2i::UP;
    scene->_run_main_loop_round(CityTurnProcessor::ACTION_PLAYER_MOVED);
    // Nr. 538: erst brennt die Figur, dann kommt der Todesrahmen.
    scene->skip_timed_wait_for_test();
    String text = "|"_s.join(PackedStringArray(_lines(scene)));
    assert_eq(scene->get_input_mode(), FireCastleController::InputMode::LAVA_DEATH, "der Lavatod laeuft"_s);
    assert_true(text.contains("DU BIST TOT!"_s), "Z. 6302 sofort"_s);
    assert_false(text.contains("ODER DOCH NICHT?"_s), "Z. 6310 erst nach Pause und Feuer, war: %s"_s % text);
    assert_eq(state->character->vitality, 0, "Z. 6300 zeigt 00"_s);
    assert_true(scene->get_pending_timed_steps() > FireCastleController::LAVA_SPREAD_CELLS, "151 Feuerzellen stehen aus"_s);
    scene->finish_timed_steps_for_test();
    text = "|"_s.join(PackedStringArray(_lines(scene)));
    assert_true(text.contains("RETTET DICH."_s), "Z. 6322"_s);
    assert_eq(state->character->vitality, LavaHazardService::RESCUE_VITALITY, "Z. 6320 POKE49230,30"_s);
    assert_eq(scene->get_player()->map_position, lava + Vector2i::DOWN, "zurueckgeschoben"_s);
    assert_eq(scene->get_input_mode(), FireCastleController::InputMode::MOVEMENT);
    _cleanup(scene);
}

// Abweichung Nr. 341: Z. 6300-6302 im Fenster -- drei Rahmenzeilen
// unmittelbar untereinander, Ober- und Unterkante weiss, in der Mitte die
// Senkrechten weiss und "DU BIST TOT!" gelb.
void TestFireCastleController::test_the_lava_death_frame_stands_in_the_window_in_its_colours() {
    Ref<GameStateData> state = _reset_state();
    Ref<FireCastleController> scene = _load_scene();
    Vector2i lava = _lava_with_safe_south(scene);
    assert_true(lava.x >= 0, "keine Lavazelle gefunden"_s);
    state->character->vitality = 12;
    _teleport(scene, lava);
    scene->_last_key_direction = Vector2i::UP;
    scene->_run_main_loop_round(CityTurnProcessor::ACTION_PLAYER_MOVED);
    // Nr. 538: erst brennt die Figur, dann kommt der Todesrahmen.
    scene->skip_timed_wait_for_test();
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    Array lines = _lines(scene);
    Int at = lines.find(LavaHazardService::DEATH_LINES()[0]);
    assert_true(at >= 1 && at < lines.size() - 1, "war: %s"_s % array({lines}));
    if (at >= 1 && at < lines.size() - 1) {
        assert_eq(lines[at - 1], LavaHazardService::DEATH_FRAME_TOP);
        assert_eq(lines[at + 1], LavaHazardService::DEATH_FRAME_BOTTOM);
        Array colors = screen->get("_message_line_colors"_s).to<Array>();
        Array splits = screen->get("_message_line_color_splits"_s).to<Array>();
        Array secondary = screen->get("_message_line_colors_secondary"_s).to<Array>();
        Array splits_second = screen->get("_message_line_color_splits_second"_s).to<Array>();
        Array tertiary = screen->get("_message_line_colors_tertiary"_s).to<Array>();
        assert_eq(colors[at - 1], IngameScreen::DEFAULT_MESSAGE_COLOR, "Z. 6300 {05}"_s);
        assert_eq(colors[at + 1], IngameScreen::DEFAULT_MESSAGE_COLOR, "Z. 6302 {05}"_s);
        assert_eq(colors[at], IngameScreen::DEFAULT_MESSAGE_COLOR, "Senkrechte weiss"_s);
        assert_eq(splits[at], 2, "{9E} hinter `# `"_s);
        assert_eq(secondary[at], IngameScreen::PROMPT_COLOR(), "DU BIST TOT! gelb"_s);
        assert_eq(splits_second[at], 14, "{05} vor dem schliessenden #"_s);
        assert_eq(tertiary[at], IngameScreen::DEFAULT_MESSAGE_COLOR);
    }
    scene->finish_timed_steps_for_test();
    _cleanup(scene);
}

// Die gemessenen Dauern, als Summe: 3 x 192 + 386 + 64 = 1026 Jiffies.
void TestFireCastleController::test_the_lava_death_lasts_as_long_as_measured() {
    double total = 3.0 * FireCastleController::LAVA_DEATH_PAUSE_SECONDS
                   + FireCastleController::LAVA_SPREAD_CELLS * FireCastleController::LAVA_SPREAD_STEP_SECONDS
                   + FireCastleController::DEMON_FLASH_SECONDS;
    assert_true(absf(total * 60.0 - 1026.0) < 0.5, "%f Jiffies"_s % (total * 60.0));
}

// Nr. 471: Z. 3301 und Z. 258 laufen je einmal durch Z. 100.
void TestFireCastleController::test_staying_and_a_cancelled_talk_cost_one_turn_each() {
    Ref<GameStateData> state = _reset_state();
    Ref<FireCastleController> scene = _load_scene();
    Int before = state->turn_counter_state->turns;
    _press(scene, KEY_DOWN);
    _press(scene, KEY_N);
    assert_eq(state->turn_counter_state->turns, before + 2, "Schritt auf den Ausgang und `N`"_s);
    _press(scene, KEY_K);
    scene->_abort_talk_direction();
    assert_eq(state->turn_counter_state->turns, before + 3);
    _cleanup(scene);
}

static const ClassBinder<TestFireCastleController> binder_TestFireCastleController(
    "TestFireCastleController", "res://tests/test_fire_castle_controller.gd", [](ClassInfo& c) {
        c.test(
            "test_scene_loads_and_places_player_at_original_start",
            &TestFireCastleController::test_scene_loads_and_places_player_at_original_start);
        c.test(
            "test_blocked_move_names_direction_then_reports_blocked",
            &TestFireCastleController::test_blocked_move_names_direction_then_reports_blocked);
        c.test(
            "test_weapon_armor_inventory_keys_are_rejected_with_original_text",
            &TestFireCastleController::test_weapon_armor_inventory_keys_are_rejected_with_original_text);
        c.test("test_unknown_key_answers_wie_bitte", &TestFireCastleController::test_unknown_key_answers_wie_bitte);
        c.test("test_space_triggers_a_wait_round", &TestFireCastleController::test_space_triggers_a_wait_round);
        c.test("test_talk_key_asks_for_direction", &TestFireCastleController::test_talk_key_asks_for_direction);
        c.test("test_talking_to_fgor_prints_original_address", &TestFireCastleController::test_talking_to_fgor_prints_original_address);
        c.test("test_talking_to_fulgar_prints_his_own_address", &TestFireCastleController::test_talking_to_fulgar_prints_his_own_address);
        c.test(
            "test_talking_into_empty_space_answers_keine_antwort",
            &TestFireCastleController::test_talking_into_empty_space_answers_keine_antwort);
        c.test("test_stepping_onto_exit_asks_before_leaving", &TestFireCastleController::test_stepping_onto_exit_asks_before_leaving);
        c.test(
            "test_declining_the_exit_steps_back_into_the_castle",
            &TestFireCastleController::test_declining_the_exit_steps_back_into_the_castle);
        c.test("test_confirming_the_exit_leaves_the_location", &TestFireCastleController::test_confirming_the_exit_leaves_the_location);
        c.test("test_west_at_the_map_edge_falls_into_wie_bitte", &TestFireCastleController::test_west_at_the_map_edge_falls_into_wie_bitte);
        c.test("test_east_at_the_map_edge_falls_into_wie_bitte", &TestFireCastleController::test_east_at_the_map_edge_falls_into_wie_bitte);
        c.test(
            "test_one_column_further_in_the_direction_is_named_again",
            &TestFireCastleController::test_one_column_further_in_the_direction_is_named_again);
        c.test("test_north_and_south_have_no_edge_guard", &TestFireCastleController::test_north_and_south_have_no_edge_guard);
        c.test("test_the_lava_death_waits_like_the_original", &TestFireCastleController::test_the_lava_death_waits_like_the_original);
        c.test(
            "test_the_lava_death_frame_stands_in_the_window_in_its_colours",
            &TestFireCastleController::test_the_lava_death_frame_stands_in_the_window_in_its_colours);
        c.test("test_the_lava_death_lasts_as_long_as_measured", &TestFireCastleController::test_the_lava_death_lasts_as_long_as_measured);
        c.test(
            "test_staying_and_a_cancelled_talk_cost_one_turn_each",
            &TestFireCastleController::test_staying_and_a_cancelled_talk_cost_one_turn_each);
    });

}  // namespace ddd
