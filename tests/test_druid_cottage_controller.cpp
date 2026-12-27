// Uebersetzt aus tests/test_druid_cottage_controller.gd
#include "tests/suite.h"

#include "game/audio/original_audio_controller.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_renderer.h"
#include "game/locations/cerfax_conversation.h"
#include "game/locations/cerfax_dialogue_data.h"
#include "game/locations/druid_cottage_controller.h"
#include "game/locations/location_map_data.h"
#include "game/locations/location_npc_movement_service.h"
#include "game/locations/location_player.h"
#include "game/turns/round_timer_service.h"
#include "game/ui/c64_palette.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"
#include "game/world/turn_counter_state.h"

namespace ddd {

// Stufe 2: originalgetreue Druidenhuetten-Innenkarte mit Rasterbewegung.
// Cerfax steht bereits fest im Weg, aber ohne Dialog (folgt in Stufe 3).
// Katzen sind bewusst nicht Teil dieser Umsetzung.
class TestDruidCottageController : public McpTestSuite {
    DDD_CLASS(TestDruidCottageController, McpTestSuite)
public:
    // Die NPC-Liste von `data/locations/druid_cottage_map.json`: Index 0 ist
    // Cerfax (5|4, unbeweglich), Index 1 und 2 sind die beiden Katzen aus
    // `ddd.twnb.prg` Z. 25 (`X(0)=2:Y(0)=7:X(1)=7:Y(1)=8`).
    static constexpr Int CAT_ONE_INDEX = 1;
    static constexpr Int CAT_TWO_INDEX = 2;

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup_created_state();
    Ref<DruidCottageController> _load_cottage_scene();
    void _press_key(Ref<DruidCottageController> scene, Int keycode);
    void test_scene_loads_map_and_spawns_player_at_start();
    void test_terrain_layer_renders_known_tile_at_origin();
    void test_allowed_movement_updates_player_and_game_state();
    void test_movement_into_wall_is_blocked();
    void test_cerfax_blocks_movement_onto_his_field();
    void test_crossing_south_edge_leaves_to_overworld();
    void test_movement_ignored_after_leaving_triggered();
    void _type_word(Ref<DruidCottageController> scene, String word);
    void test_k_then_direction_towards_cerfax_starts_conversation();
    void test_k_then_direction_away_from_cerfax_shows_no_answer();
    void test_typing_heil_keyword_heals_player();
    void test_wied_ends_conversation_and_returns_to_movement();
    void test_movement_is_ignored_while_conversation_is_active();
    Ref<DddBitmapLabel> _message_label(Ref<DruidCottageController> scene);
    PackedStringArray _message_lines(Ref<DruidCottageController> scene);
    Int _line_index(Ref<DruidCottageController> scene, String text);
    Int _count_lines(Ref<DruidCottageController> scene, String text);
    Ref<DruidCottageController> _enter_cottage(Vector2i start, bool quick_answer = false);
    void test_space_performs_the_original_wait_action();
    void test_idle_timer_triggers_the_wait_action();
    void test_talk_direction_never_times_out();
    void test_idle_timer_does_not_run_during_a_conversation();
    void test_talking_to_a_cat_yields_a_random_sound();
    void test_movement_direction_is_appended_to_the_cursor_line();
    void test_blocked_move_keeps_direction_line_and_adds_red_message();
    void test_talk_command_and_direction_prompt_match_the_original();
    void test_conversation_start_renders_original_lines_and_colors();
    void test_typed_keyword_and_echo_appear_in_the_input_line();
    void test_long_answer_waits_for_a_key_at_the_original_page_break();
    void test_yes_no_answer_is_appended_to_the_question_line();
    void test_talking_into_empty_space_shows_red_no_answer_line();
    void test_cats_wander_while_the_player_acts();
    void test_cerfax_never_moves();
    void test_cats_block_like_any_other_object();
    void test_the_cats_have_already_moved_once_on_entry();
    void test_a_speech_block_moves_the_cats_but_costs_no_turn();
    void test_a_step_in_the_cottage_still_costs_a_turn();
    void test_the_screen_flash_follows_the_sound();
};

String TestDruidCottageController::suite_name() {
    return "druid_cottage_controller"_s;
}

Ref<SceneTree> TestDruidCottageController::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestDruidCottageController::_game_state() {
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

Ref<GameStateData> TestDruidCottageController::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    return state;
}

void TestDruidCottageController::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<DruidCottageController> TestDruidCottageController::_load_cottage_scene() {
    // KORRIGIERT 2026-08-17: hier stand CACHE_MODE_REPLACE mit der Begruendung
    // "erzwingt ein frisches Laden von der Festplatte". Das stimmt fuer die
    // Szene, aber nicht fuer ihre Abhaengigkeiten -- und das Skript ist eine
    // Abhaengigkeit (Nr. 76.4). Die Suite hat damit die Vorgaengerfassung des
    // Controllers gemessen; eine neu hinzugefuegte Eigenschaft war schlicht
    // nicht da. _DEEP laedt auch das Skript neu.
    Ref<PackedScene> packed_scene = cast<PackedScene>(
        ResourceLoader::load("res://scenes/locations/druid_cottage.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed_scene != nullptr, "druid_cottage.tscn konnte nicht geladen werden"_s);
    Ref<DruidCottageController> scene = cast<DruidCottageController>(packed_scene->instantiate());
    assert_true(scene != nullptr, "druid_cottage.tscn hat kein DruidCottageController-Skript"_s);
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

void TestDruidCottageController::_press_key(Ref<DruidCottageController> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

void TestDruidCottageController::test_scene_loads_map_and_spawns_player_at_start() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->enter_location(GameStateData::AREA_DRUID_COTTAGE, Vector2i(5, 9));
    Ref<DruidCottageController> scene = _load_cottage_scene();
    assert_eq(scene->get_last_error(), ""_s);
    assert_true(scene->get_map_data() != nullptr);
    assert_eq(scene->get_player()->map_position, Vector2i(5, 9));
    Ref<TileMapLayer> actor_layer = scene->get_actor_layer();
    assert_true(actor_layer != nullptr, "ActorLayer fehlt"_s);
    Int expected_player_atlas = scene->get_map_data()->get_atlas_index(27);
    assert_eq(actor_layer->get_cell_atlas_coords(Vector2i(5, 9)), Vector2i(expected_player_atlas, 0));
    Int expected_cerfax_atlas = scene->get_map_data()->get_atlas_index(71);
    assert_eq(actor_layer->get_cell_atlas_coords(Vector2i(5, 4)), Vector2i(expected_cerfax_atlas, 0));
    scene->queue_free();
    _cleanup_created_state();
}

void TestDruidCottageController::test_terrain_layer_renders_known_tile_at_origin() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->enter_location(GameStateData::AREA_DRUID_COTTAGE, Vector2i(5, 9));
    Ref<DruidCottageController> scene = _load_cottage_scene();
    Ref<TileMapLayer> tile_layer = scene->get_tile_layer();
    assert_true(tile_layer != nullptr, "TileLayer fehlt"_s);
    // Original-Rohwert 3 bei (0,0), siehe docs/location_entry_analysis.md 9.4.
    Int expected_atlas = scene->get_map_data()->get_atlas_index(3);
    assert_eq(tile_layer->get_cell_atlas_coords(Vector2i(0, 0)), Vector2i(expected_atlas, 0));
    scene->queue_free();
    _cleanup_created_state();
}

void TestDruidCottageController::test_allowed_movement_updates_player_and_game_state() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->enter_location(GameStateData::AREA_DRUID_COTTAGE, Vector2i(5, 9));
    Ref<DruidCottageController> scene = _load_cottage_scene();
    // Bewegung laeuft ausschliesslich ueber die Pfeiltasten: das Original
    // bewegt mit `@ / : ;`, und keine Buchstabentaste steht in Z. 122-128
    // (WASD-Zweitbelegung entfallen am 2026-08-16).
    _press_key(scene, KEY_UP);
    assert_eq(scene->get_player()->last_move_result, LocationPlayer::RESULT_MOVED);
    assert_eq(scene->get_player()->map_position, Vector2i(5, 8));
    assert_eq(state->player_local_position, Vector2i(5, 8));
    scene->queue_free();
    _cleanup_created_state();
}

void TestDruidCottageController::test_movement_into_wall_is_blocked() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->enter_location(GameStateData::AREA_DRUID_COTTAGE, Vector2i(5, 9));
    Ref<DruidCottageController> scene = _load_cottage_scene();
    _press_key(scene, KEY_LEFT);
    assert_eq(scene->get_player()->last_move_result, LocationPlayer::RESULT_BLOCKED);
    assert_eq(scene->get_player()->map_position, Vector2i(5, 9));
    scene->queue_free();
    _cleanup_created_state();
}

void TestDruidCottageController::test_cerfax_blocks_movement_onto_his_field() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->enter_location(GameStateData::AREA_DRUID_COTTAGE, Vector2i(5, 3));
    Ref<DruidCottageController> scene = _load_cottage_scene();
    _press_key(scene, KEY_DOWN);
    assert_eq(scene->get_player()->last_move_result, LocationPlayer::RESULT_BLOCKED);
    assert_eq(scene->get_player()->map_position, Vector2i(5, 3));
    scene->queue_free();
    _cleanup_created_state();
}

void TestDruidCottageController::test_crossing_south_edge_leaves_to_overworld() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(64, 89);
    state->enter_location(GameStateData::AREA_DRUID_COTTAGE, Vector2i(5, 9));
    Ref<DruidCottageController> scene = _load_cottage_scene();
    _press_key(scene, KEY_DOWN);
    assert_eq(scene->get_player()->last_move_result, LocationPlayer::RESULT_LEFT_LOCATION);
    assert_true(scene->is_transitioning_to_overworld());
    assert_true(state->is_in_overworld());
    assert_eq(state->player_map_position, Vector2i(64, 89));
    scene->queue_free();
    _cleanup_created_state();
}

void TestDruidCottageController::test_movement_ignored_after_leaving_triggered() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(64, 89);
    state->enter_location(GameStateData::AREA_DRUID_COTTAGE, Vector2i(5, 9));
    Ref<DruidCottageController> scene = _load_cottage_scene();
    _press_key(scene, KEY_DOWN);
    assert_true(scene->is_transitioning_to_overworld());
    _press_key(scene, KEY_UP);
    assert_eq(scene->get_player()->map_position, Vector2i(5, 10));
    scene->queue_free();
    _cleanup_created_state();
}

// Stufe 3: Cerfax als ansprechbarer NPC (Original-Taste K + Richtung,
// siehe docs/location_entry_analysis.md Abschnitt 3/9.8/9.9).

void TestDruidCottageController::_type_word(Ref<DruidCottageController> scene, String word) {
    for (Int i = 0, i_end = word.length(); i < i_end; ++i) {
        _press_key(scene, word.unicode_at(i));
    }
}

void TestDruidCottageController::test_k_then_direction_towards_cerfax_starts_conversation() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->enter_location(GameStateData::AREA_DRUID_COTTAGE, Vector2i(5, 3));
    Ref<DruidCottageController> scene = _load_cottage_scene();
    _press_key(scene, KEY_K);
    assert_eq(scene->get_input_mode(), DruidCottageController::InputMode::AWAITING_TALK_DIRECTION);
    _press_key(scene, KEY_DOWN);
    assert_eq(scene->get_input_mode(), DruidCottageController::InputMode::CONVERSATION);
    assert_true(scene->get_conversation() != nullptr);
    assert_true(scene->get_conversation()->is_active);
    scene->queue_free();
    _cleanup_created_state();
}

void TestDruidCottageController::test_k_then_direction_away_from_cerfax_shows_no_answer() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->enter_location(GameStateData::AREA_DRUID_COTTAGE, Vector2i(5, 9));
    Ref<DruidCottageController> scene = _load_cottage_scene();
    _press_key(scene, KEY_K);
    _press_key(scene, KEY_UP);
    assert_eq(scene->get_input_mode(), DruidCottageController::InputMode::MOVEMENT);
    assert_true(scene->get_conversation() == nullptr);
    scene->queue_free();
    _cleanup_created_state();
}

void TestDruidCottageController::test_typing_heil_keyword_heals_player() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->set_player_hp(1);
    state->set_player_poison_factor(4);
    state->enter_location(GameStateData::AREA_DRUID_COTTAGE, Vector2i(5, 3));
    Ref<DruidCottageController> scene = _load_cottage_scene();
    scene->get_dialogue_data()->abort_chance = 0.0;
    _press_key(scene, KEY_K);
    _press_key(scene, KEY_DOWN);
    _type_word(scene, "HEIL"_s);
    assert_eq(state->get_player_hp(), state->get_player_max_hp());
    assert_eq(state->get_player_poison_factor(), 0);
    scene->queue_free();
    _cleanup_created_state();
}

void TestDruidCottageController::test_wied_ends_conversation_and_returns_to_movement() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->enter_location(GameStateData::AREA_DRUID_COTTAGE, Vector2i(5, 3));
    Ref<DruidCottageController> scene = _load_cottage_scene();
    scene->get_dialogue_data()->abort_chance = 0.0;
    _press_key(scene, KEY_K);
    _press_key(scene, KEY_DOWN);
    _type_word(scene, "WIED"_s);
    assert_eq(scene->get_input_mode(), DruidCottageController::InputMode::MOVEMENT);
    assert_false(scene->get_conversation()->is_active);
    scene->queue_free();
    _cleanup_created_state();
}

void TestDruidCottageController::test_movement_is_ignored_while_conversation_is_active() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->enter_location(GameStateData::AREA_DRUID_COTTAGE, Vector2i(5, 3));
    Ref<DruidCottageController> scene = _load_cottage_scene();
    _press_key(scene, KEY_K);
    _press_key(scene, KEY_DOWN);
    assert_eq(scene->get_input_mode(), DruidCottageController::InputMode::CONVERSATION);
    // W ist waehrend des Gespraechs ein Dialogbuchstabe, keine Bewegung.
    _press_key(scene, KEY_UP);
    assert_eq(scene->get_player()->map_position, Vector2i(5, 3));
    scene->queue_free();
    _cleanup_created_state();
}

// Stufe 4: originalgetreue Darstellung im 12-Zeilen-Textfenster
// (ddd.twnb.prg Z. 100-270 und 400-534, live gegen den VICE-Bildschirm-
// speicher geprueft -- siehe docs/druid_cottage_dialogue_analysis.md).

Ref<DddBitmapLabel> TestDruidCottageController::_message_label(Ref<DruidCottageController> scene) {
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    assert_true(screen != nullptr, "IngameScreen fehlt"_s);
    return cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
}

PackedStringArray TestDruidCottageController::_message_lines(Ref<DruidCottageController> scene) {
    return _message_label(scene)->text.split("\n"_s);
}

// Sucht eine Zeile im Textfenster und liefert ihren Index (-1 = nicht da).
Int TestDruidCottageController::_line_index(Ref<DruidCottageController> scene, String text) {
    PackedStringArray lines = _message_lines(scene);
    for (Int i = 0, i_end = lines.size(); i < i_end; ++i) {
        if (lines[i] == text) {
            return i;
        }
    }
    return -1;
}

Int TestDruidCottageController::_count_lines(Ref<DruidCottageController> scene, String text) {
    Int count = 0;
    for (String line : _message_lines(scene)) {
        if (line == text) {
            count += 1;
        }
    }
    return count;
}

Ref<DruidCottageController> TestDruidCottageController::_enter_cottage(Vector2i start, bool quick_answer) {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->enter_location(GameStateData::AREA_DRUID_COTTAGE, start);
    Ref<DruidCottageController> scene = _load_cottage_scene();
    // Die 50%-Kurzantwort (Z. 402) und die 5%-Abbruchchance (Z. 410) wuerden
    // die Ausgabe sonst zufaellig veraendern -- fuer die Darstellungspruefungen
    // fest verdrahten.
    scene->get_dialogue_data()->quick_answer_chance = quick_answer ? 1.0 : 0.0;
    scene->get_dialogue_data()->abort_chance = 0.0;
    return scene;
}

// Original Z. 122/200: die Leertaste haengt "WARTEN..." an die Cursor-Zeile
// an und fuehrt einen ganz normalen Hauptschleifendurchlauf aus.
void TestDruidCottageController::test_space_performs_the_original_wait_action() {
    Ref<DruidCottageController> scene = _enter_cottage(Vector2i(5, 9));
    _press_key(scene, KEY_SPACE);
    Int index = _line_index(scene, IngameScreen::MOVEMENT_CURSOR + "WARTEN..."_s);
    assert_true(index >= 0, "WARTEN... fehlt: %s"_s % _message_label(scene)->text);
    assert_eq(_message_label(scene)->line_colors[index], IngameScreen::DEFAULT_MESSAGE_COLOR);
    assert_eq(scene->get_player()->map_position, Vector2i(5, 9));
    scene->queue_free();
    _cleanup_created_state();
}

// Original Z. 110/200: ohne Eingabe laeuft der Zaehler ab und loest dieselbe
// WARTEN-Aktion aus. _advance_round_timer() wird direkt aufgerufen, weil
// _process() im Editor-Testlauf nicht feuert.
void TestDruidCottageController::test_idle_timer_triggers_the_wait_action() {
    Ref<DruidCottageController> scene = _enter_cottage(Vector2i(5, 9));
    Ref<RoundTimerService> timer = scene->get_round_timer();
    scene->_advance_round_timer(0.0);
    assert_eq(timer->duration_seconds, DruidCottageController::IDLE_WAIT_SECONDS);
    scene->_advance_round_timer(DruidCottageController::IDLE_WAIT_SECONDS + 0.1);
    assert_true(_line_index(scene, IngameScreen::MOVEMENT_CURSOR + "WARTEN..."_s) >= 0);
    assert_eq(scene->get_input_mode(), DruidCottageController::InputMode::MOVEMENT);
    scene->queue_free();
    _cleanup_created_state();
}

// KORRIGIERT 2026-08-12: dieser Test verlangte frueher, dass die
// Richtungsabfrage nach rund acht Sekunden mit "NEIN" abbricht. Einen
// solchen Zeitablauf gibt es im Original nicht -- Z. 252
// (`GETU$:IFU$=""GOTO252`) springt auf sich selbst, `Z` bleibt stehen, und
// Z. 258 ("NEIN") ist nur ueber eine falsche Taste erreichbar. Die Abfrage
// wartet unbegrenzt.
void TestDruidCottageController::test_talk_direction_never_times_out() {
    Ref<DruidCottageController> scene = _enter_cottage(Vector2i(5, 3));
    _press_key(scene, KEY_K);
    assert_eq(scene->get_input_mode(), DruidCottageController::InputMode::AWAITING_TALK_DIRECTION);
    // Weit ueber jede Leerlaufschranke hinaus laufen lassen.
    scene->_advance_round_timer(0.0);
    for (Int i = 0; i < 20; ++i) {
        scene->_advance_round_timer(DruidCottageController::IDLE_WAIT_SECONDS);
    }
    assert_eq(scene->get_input_mode(), DruidCottageController::InputMode::AWAITING_TALK_DIRECTION, "die Abfrage steht weiterhin"_s);
    assert_true(_line_index(scene, DruidCottageController::TALK_DIRECTION_PROMPT + "NEIN"_s) < 0, "kein NEIN ohne Tastendruck"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Waehrend eines Gespraechs zaehlt das Original nicht mit (Z. 910/960/971
// haben eigene GET-Schleifen ohne Zaehler).
void TestDruidCottageController::test_idle_timer_does_not_run_during_a_conversation() {
    Ref<DruidCottageController> scene = _enter_cottage(Vector2i(5, 3));
    _press_key(scene, KEY_K);
    _press_key(scene, KEY_DOWN);
    assert_eq(scene->get_input_mode(), DruidCottageController::InputMode::CONVERSATION);
    scene->_advance_round_timer(DruidCottageController::IDLE_WAIT_SECONDS * 5.0);
    assert_eq(_line_index(scene, IngameScreen::MOVEMENT_CURSOR + "WARTEN..."_s), -1);
    assert_true(scene->get_round_timer()->is_paused());
    scene->queue_free();
    _cleanup_created_state();
}

// Original Z. 270-294: eine Katze ist ansprechbar und antwortet mit einem
// zufaelligen Laut -- ohne Schluesselwortabfrage.
void TestDruidCottageController::test_talking_to_a_cat_yields_a_random_sound() {
    // Spieler auf (2,6); die Katze wird direkt suedlich auf (2,7) gesetzt.
    // Ihre Startposition ist zwar (2,7), aber der Rundenkopf beim Betreten
    // (Z. 30 -> Z. 100 -> `GOSUB300`) hat sie da eventuell schon wegbewegt.
    Ref<DruidCottageController> scene = _enter_cottage(Vector2i(2, 6));
    scene->get_map_data()->set_npc_position(CAT_ONE_INDEX, Vector2i(2, 7));
    scene->get_cat_rng()->set_seed(3);
    _press_key(scene, KEY_K);
    _press_key(scene, KEY_DOWN);
    PackedStringArray lines = _message_lines(scene);
    Int greeting = _line_index(scene, "DU SPRICHST"_s);
    assert_true(greeting >= 0, "Katzen-Ansprache fehlt: %s"_s % _message_label(scene)->text);
    assert_eq(lines[greeting + 1], "EINE KATZE AN."_s);
    assert_eq(_message_label(scene)->line_colors[greeting], IngameScreen::CYAN_MESSAGE_COLOR());
    Int header = _line_index(scene, "DIE KATZE SAGT:"_s);
    assert_eq(header, greeting + 3, "Vor der Sprecherzeile fehlt die Leerzeile"_s);
    assert_eq(_message_label(scene)->line_colors[header], IngameScreen::PROMPT_COLOR());
    String sound = lines[header + 1];
    assert_true(array({"\"MIAU!\""_s, "\"MAUNZ!\""_s, "\"FAUCH!\""_s, "\"SCHNURR!\""_s}).has(sound), "Unerwarteter Laut: %s"_s % sound);
    assert_eq(_message_label(scene)->line_colors[header + 1], IngameScreen::LIGHT_GREEN_MESSAGE_COLOR());
    // Kein Schluesselwortdialog -- direkt zurueck in die Bewegungsschleife.
    assert_eq(scene->get_input_mode(), DruidCottageController::InputMode::MOVEMENT);
    assert_eq(_line_index(scene, LocationDialogueRenderer::DEFAULT_KEYWORD_PROMPT), -1);
    scene->queue_free();
    _cleanup_created_state();
}

// Original Z. 210: der Richtungsname haengt sich an die laufende
// Cursor-Zeile an und ergibt "▶OSTEN" -- weiss, nicht rot.
void TestDruidCottageController::test_movement_direction_is_appended_to_the_cursor_line() {
    Ref<DruidCottageController> scene = _enter_cottage(Vector2i(5, 9));
    _press_key(scene, KEY_UP);
    Int index = _line_index(scene, IngameScreen::MOVEMENT_CURSOR + "NORDEN"_s);
    assert_true(index >= 0, "Richtungszeile fehlt: %s"_s % _message_label(scene)->text);
    assert_eq(_message_label(scene)->line_colors[index], IngameScreen::DEFAULT_MESSAGE_COLOR);
    scene->queue_free();
    _cleanup_created_state();
}

// Original Z. 214: "BLOCKIERT!" steht in einer EIGENEN hellroten Zeile unter
// der Richtungszeile (die stehen bleibt), gefolgt von einer Leerzeile.
void TestDruidCottageController::test_blocked_move_keeps_direction_line_and_adds_red_message() {
    Ref<DruidCottageController> scene = _enter_cottage(Vector2i(5, 9));
    _press_key(scene, KEY_LEFT);
    PackedStringArray lines = _message_lines(scene);
    Int blocked_index = _line_index(scene, IngameScreen::BLOCKED_MESSAGE_TEXT);
    assert_true(blocked_index >= 0, "BLOCKIERT! fehlt: %s"_s % _message_label(scene)->text);
    assert_eq(lines[blocked_index - 1], IngameScreen::MOVEMENT_CURSOR + "WESTEN"_s);
    assert_eq(lines[blocked_index + 1], ""_s);
    assert_eq(_message_label(scene)->line_colors[blocked_index], IngameScreen::BLOCKED_MESSAGE_COLOR());
    scene->queue_free();
    _cleanup_created_state();
}

// Original Z. 240-257: "▶KOMMUNIZIERE", darunter die gelbe Richtungsabfrage,
// deren angehaengte Antwort (Kurzform "SÜD") weiss bleibt.
void TestDruidCottageController::test_talk_command_and_direction_prompt_match_the_original() {
    Ref<DruidCottageController> scene = _enter_cottage(Vector2i(5, 3));
    _press_key(scene, KEY_K);
    Int command_index = _line_index(scene, IngameScreen::MOVEMENT_CURSOR + "KOMMUNIZIERE"_s);
    assert_true(command_index >= 0, "KOMMUNIZIERE fehlt: %s"_s % _message_label(scene)->text);
    assert_eq(_message_label(scene)->line_colors[command_index + 1], IngameScreen::PROMPT_COLOR());
    _press_key(scene, KEY_DOWN);
    Int prompt_index = _line_index(scene, DruidCottageController::TALK_DIRECTION_PROMPT + "SÜD"_s);
    assert_true(prompt_index >= 0, "Richtungsabfrage fehlt: %s"_s % _message_label(scene)->text);
    assert_eq(_message_label(scene)->line_color_splits[prompt_index], DruidCottageController::TALK_DIRECTION_PROMPT.length());
    scene->queue_free();
    _cleanup_created_state();
}

// Original Z. 400/950/952: Leerzeile, cyanfarbene Ansprache, Leerzeile,
// gelbe Sprecherzeile, hellgruene Rede mit fuehrendem Anfuehrungszeichen,
// dann die gelbe Schluesselwortabfrage mit frischer Cursor-Zeile.
void TestDruidCottageController::test_conversation_start_renders_original_lines_and_colors() {
    Ref<DruidCottageController> scene = _enter_cottage(Vector2i(5, 3), true);
    _press_key(scene, KEY_K);
    _press_key(scene, KEY_DOWN);
    PackedStringArray lines = _message_lines(scene);
    Ref<DddBitmapLabel> label = _message_label(scene);
    Int greeting_index = _line_index(scene, "DU SPRICHST DEN"_s);
    assert_true(greeting_index >= 0, "Ansprache fehlt: %s"_s % label->text);
    assert_eq(lines[greeting_index - 1], ""_s);
    assert_eq(lines[greeting_index + 1], "DRUIDEN AN."_s);
    assert_eq(label->line_colors[greeting_index], IngameScreen::CYAN_MESSAGE_COLOR());
    assert_eq(label->line_colors[greeting_index + 1], IngameScreen::CYAN_MESSAGE_COLOR());
    Int header_index = _line_index(scene, "DER DRUIDE SAGT:"_s);
    assert_eq(header_index, greeting_index + 3, "Vor der Sprecherzeile fehlt die Leerzeile"_s);
    assert_eq(label->line_colors[header_index], IngameScreen::PROMPT_COLOR());
    assert_eq(lines[header_index + 1], "\"ICH BIN"_s);
    assert_eq(lines[header_index + 2], "CERFAX.\""_s);
    assert_eq(label->line_colors[header_index + 1], IngameScreen::LIGHT_GREEN_MESSAGE_COLOR());
    Int prompt_index = _line_index(scene, LocationDialogueRenderer::DEFAULT_KEYWORD_PROMPT);
    assert_eq(prompt_index, header_index + 4, "Vor DEIN BEGEHR? fehlt die Leerzeile"_s);
    assert_eq(label->line_colors[prompt_index], IngameScreen::PROMPT_COLOR());
    assert_true(lines[prompt_index + 1].begins_with(IngameScreen::MOVEMENT_CURSOR));
    scene->queue_free();
    _cleanup_created_state();
}

// Original Z. 930: jeder getippte Buchstabe erscheint sofort hinter dem
// Dreieck, Z. 413-427 haengen anschliessend die Wortergaenzung an.
void TestDruidCottageController::test_typed_keyword_and_echo_appear_in_the_input_line() {
    Ref<DruidCottageController> scene = _enter_cottage(Vector2i(5, 3));
    _press_key(scene, KEY_K);
    _press_key(scene, KEY_DOWN);
    _type_word(scene, "DRU"_s);
    assert_eq(_message_lines(scene)[IngameScreen::MESSAGE_LOG_LINE_COUNT - 1].substr(0, 4), IngameScreen::MOVEMENT_CURSOR + "DRU"_s);
    _press_key(scene, KEY_I);
    assert_true(_line_index(scene, IngameScreen::MOVEMENT_CURSOR + "DRUIDE"_s) >= 0);
    scene->queue_free();
    _cleanup_created_state();
}

// Original Z. 960: laengere Antworten halten an einem Seitenumbruch an, bis
// eine beliebige Taste gedrueckt wird.
void TestDruidCottageController::test_long_answer_waits_for_a_key_at_the_original_page_break() {
    Ref<DruidCottageController> scene = _enter_cottage(Vector2i(5, 3));
    _press_key(scene, KEY_K);
    _press_key(scene, KEY_DOWN);
    _type_word(scene, "DRUI"_s);
    assert_eq(scene->get_input_mode(), DruidCottageController::InputMode::AWAITING_PAGE_KEY);
    assert_true(_line_index(scene, "ZAUBERER."_s) >= 0);
    assert_eq(_line_index(scene, "WIR HELFEN."_s), -1, "Zweite Seite darf noch nicht sichtbar sein"_s);
    _press_key(scene, KEY_SPACE);
    assert_eq(scene->get_input_mode(), DruidCottageController::InputMode::CONVERSATION);
    assert_true(_line_index(scene, "WIR HELFEN."_s) >= 0);
    scene->queue_free();
    _cleanup_created_state();
}

// Original Z. 526/970/971: die J/N-Antwort erscheint hinter der Fragezeile,
// danach folgt die Antwort ohne erneute Sprecherzeile.
void TestDruidCottageController::test_yes_no_answer_is_appended_to_the_question_line() {
    Ref<DruidCottageController> scene = _enter_cottage(Vector2i(5, 3));
    _press_key(scene, KEY_K);
    _press_key(scene, KEY_DOWN);
    _type_word(scene, "GESU"_s);
    assert_true(scene->get_conversation()->is_awaiting_yes_no);
    _press_key(scene, KEY_J);
    assert_true(_line_index(scene, "DIR DENN GUT? J"_s) >= 0, _message_label(scene)->text);
    Int answer_index = _line_index(scene, "DAS FREUT MICH"_s);
    assert_true(answer_index >= 0, _message_label(scene)->text);
    assert_eq(_message_lines(scene)[answer_index - 1], ""_s);
    assert_eq(_count_lines(scene, "DER DRUIDE SAGT:"_s), 1, "J/N-Antwort bekommt keine zweite Sprecherzeile"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Original Z. 270: die Ansprache ins Leere meldet hellrot "KEINE ANTWORT!"
// auf einer eigenen Zeile, gefolgt von einer Leerzeile.
void TestDruidCottageController::test_talking_into_empty_space_shows_red_no_answer_line() {
    Ref<DruidCottageController> scene = _enter_cottage(Vector2i(5, 9));
    _press_key(scene, KEY_K);
    _press_key(scene, KEY_UP);
    Int index = _line_index(scene, "KEINE ANTWORT!"_s);
    assert_true(index >= 0, "KEINE ANTWORT! fehlt: %s"_s % _message_label(scene)->text);
    assert_eq(_message_label(scene)->line_colors[index], IngameScreen::BLOCKED_MESSAGE_COLOR());
    assert_eq(_message_lines(scene)[index + 1], ""_s);
    assert_eq(scene->get_input_mode(), DruidCottageController::InputMode::MOVEMENT);
    scene->queue_free();
    _cleanup_created_state();
}

// Original ddd.twnb.prg Z. 100 (`GOSUB300`): die Katzen ziehen einen Schritt
// pro Hauptschleifendurchlauf, also nach jeder abgeschlossenen Spieleraktion
// -- und werden dabei neu gezeichnet.
void TestDruidCottageController::test_cats_wander_while_the_player_acts() {
    Ref<DruidCottageController> scene = _enter_cottage(Vector2i(5, 9));
    scene->get_npc_movement_service()->rng->set_seed(20260806);
    Ref<LocationMapData> map_data = scene->get_map_data();
    Array start_positions = array({map_data->get_npc_position(1), map_data->get_npc_position(2)});
    // Blockierte Bewegung nach Westen: der Spieler bleibt stehen, die
    // Hauptschleife laeuft aber weiter -- genau wie im Original.
    for (Int i = 0; i < 25; ++i) {
        _press_key(scene, KEY_LEFT);
    }
    bool moved = map_data->get_npc_position(1) != start_positions[0] || map_data->get_npc_position(2) != start_positions[1];
    assert_true(moved, "Nach 25 Aktionen hat sich keine Katze bewegt"_s);
    Ref<TileMapLayer> actor_layer = scene->get_actor_layer();
    Int expected_cat_atlas = map_data->get_atlas_index(74);
    for (Int index : array_of<Int>({1, 2})) {
        assert_eq(
            actor_layer->get_cell_atlas_coords(map_data->get_npc_position(index)), Vector2i(expected_cat_atlas, 0),
            "Katze %d wird nicht an ihrer neuen Position gezeichnet"_s % index);
    }
    scene->queue_free();
    _cleanup_created_state();
}

// Cerfax bewegt sich nie (ddd.twnb.prg Z. 300 laeuft nur ueber die beiden
// Katzen-Indizes), damit die Ansprache verlaesslich bleibt.
void TestDruidCottageController::test_cerfax_never_moves() {
    Ref<DruidCottageController> scene = _enter_cottage(Vector2i(5, 9));
    scene->get_npc_movement_service()->rng->set_seed(4711);
    for (Int i = 0; i < 25; ++i) {
        _press_key(scene, KEY_LEFT);
    }
    assert_eq(scene->get_map_data()->get_npc_position(0), Vector2i(5, 4));
    scene->queue_free();
    _cleanup_created_state();
}

// Die beiden Katzen (Rohwert 74) starten im Original auf (2,7) und (7,8)
// (ddd.twnb.prg Z. 25) und blockieren wie jedes andere Objekt (Z. 310).
//
// **Sie stehen dort aber nicht mehr, wenn der Spieler das erste Bild
// sieht.** Z. 30 faellt auf Z. 100 durch, und Z. 100 beginnt mit
// `GOSUB300` -- dem Katzenzug. Der Test setzt die Katze deshalb selbst auf
// das Feld, dessen Blockade er prueft; die Startposition prueft
// test_the_cats_have_already_moved_once_on_entry().
void TestDruidCottageController::test_cats_block_like_any_other_object() {
    Ref<DruidCottageController> scene = _enter_cottage(Vector2i(2, 6));
    Ref<LocationMapData> map_data = scene->get_map_data();
    map_data->set_npc_position(CAT_ONE_INDEX, Vector2i(2, 7));
    scene->get_actor_layer()->clear();
    scene->_draw_actors();
    Int expected_cat_atlas = map_data->get_atlas_index(74);
    assert_eq(scene->get_actor_layer()->get_cell_atlas_coords(Vector2i(2, 7)), Vector2i(expected_cat_atlas, 0));
    _press_key(scene, KEY_DOWN);
    assert_eq(scene->get_player()->last_move_result, LocationPlayer::RESULT_BLOCKED);
    scene->queue_free();
    _cleanup_created_state();
}

// Der Rundenkopf laeuft EINMAL, bevor die erste Taste gelesen wird
// (`twnb` Z. 30 faellt auf Z. 100 durch, Z. 100 beginnt mit `GOSUB300`).
// Jede Katze steht also auf ihrem Startfeld -- falls ihr Wurf blockiert war
// (Z. 310) -- oder auf einem der vier Nachbarfelder. Weiter kann sie in
// einem einzigen Zyklus nicht kommen.
void TestDruidCottageController::test_the_cats_have_already_moved_once_on_entry() {
    Ref<DruidCottageController> scene = _enter_cottage(Vector2i(5, 9));
    Ref<LocationMapData> map_data = scene->get_map_data();
    for (Array pair : array_of<Array>({array({CAT_ONE_INDEX, Vector2i(2, 7)}), array({CAT_TWO_INDEX, Vector2i(7, 8)})})) {
        Int index = pair[0].to<Int>();
        Vector2i start = pair[1].to<Vector2i>();
        Vector2i actual = map_data->get_npc_position(index);
        Int distance = absi(actual.x - start.x) + absi(actual.y - start.y);
        assert_true(distance <= 1, "Katze %d steht auf %s, mehr als ein Feld von %s entfernt"_s % array({index, actual, start}));
    }
    scene->queue_free();
    _cleanup_created_state();
}

// Abweichung Nr. 141. Der Redeblock des Druiden ruft `GOSUB300` und sonst
// nichts:
//
//     950 GOSUB300:SYS4361:GOSUB999:PRINT"{9E}DER DRUIDE SAGT:";:SYS4361
//     100 GOSUB300:SYS4361:SYS5681:SYS5440:PRINT"{05}@{C7}{9D}";:Z=0:IFY>9GOTO600
//
// Die Katzen ziehen also waehrend des Gespraechs weiter -- `SYS5440` steht
// aber ausschliesslich in Z. 100. Der Port haengte den Schritt-Renderer bis
// zum 2026-08-21 am vollen `_process_npc_turn()`, und jede Antwort zog
// einen Zug mit Gift, Hunger und Nahrungstakt.
void TestDruidCottageController::test_a_speech_block_moves_the_cats_but_costs_no_turn() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->enter_location(GameStateData::AREA_DRUID_COTTAGE, Vector2i(5, 3));
    Ref<DruidCottageController> scene = _load_cottage_scene();
    // Wie in `_enter_cottage()` die beiden Wuerfe des Gespraechs festlegen --
    // dieser Test war der einzige der sechs mit Worteingabe, dem sie fehlten.
    // Z. 410 verabschiedet den Druiden mit 5 % Wahrscheinlichkeit statt das
    // Wort zu beantworten; das setzt `is_active = false`, und der daraus
    // folgende `Pause.ENDED` laeuft ueber `_show_idle_cursor()` in
    // `_process_npc_turn()` -- also in genau den Zug, dessen Ausbleiben dieser
    // Test prueft. Im Gesamtlauf vom 2026-08-22 ist er so gefallen.
    scene->get_dialogue_data()->quick_answer_chance = 0.0;
    scene->get_dialogue_data()->abort_chance = 0.0;
    _press_key(scene, KEY_K);
    _press_key(scene, KEY_DOWN);
    assert_eq(scene->get_input_mode(), DruidCottageController::InputMode::CONVERSATION);
    Int turns_before = state->turn_counter_state->turns;
    _type_word(scene, "NAME"_s);
    assert_eq(state->turn_counter_state->turns, turns_before, "Z. 950 hat kein SYS5440"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Das bewegliche Pruefmass: der Zaehler laeuft sehr wohl -- er haengt an
// Z. 100, also am Schritt. Ohne diesen Gegenfall waere der Test darueber
// auch dann gruen, wenn die Huette gar nicht mehr zaehlte.
void TestDruidCottageController::test_a_step_in_the_cottage_still_costs_a_turn() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->enter_location(GameStateData::AREA_DRUID_COTTAGE, Vector2i(5, 9));
    Ref<DruidCottageController> scene = _load_cottage_scene();
    Int turns_before = state->turn_counter_state->turns;
    _press_key(scene, KEY_UP);
    assert_eq(state->turn_counter_state->turns, turns_before + 1, "Z. 100 endet auf SYS5440"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Der Blitz haengt am Klang statt an einem eigenen Takt (Abweichung Nr. 404).
void TestDruidCottageController::test_the_screen_flash_follows_the_sound() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->enter_location(GameStateData::AREA_DRUID_COTTAGE, Vector2i(5, 3));
    Ref<DruidCottageController> scene = _load_cottage_scene();
    Ref<IngameScreen> screen = cast<IngameScreen>(scene->get_node("IngameScreen"_s));
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    audio->screen_flash_changed.emit(53281, 7);
    assert_eq(screen->get_background_color(), C64Palette::color(7));
    audio->screen_flash_finished.emit();
    assert_eq(screen->get_background_color(), Color::BLACK);
    scene->queue_free();
}

static const ClassBinder<TestDruidCottageController> binder_TestDruidCottageController(
    "TestDruidCottageController", "res://tests/test_druid_cottage_controller.gd", [](ClassInfo& c) {
        c.test(
            "test_scene_loads_map_and_spawns_player_at_start",
            &TestDruidCottageController::test_scene_loads_map_and_spawns_player_at_start);
        c.test(
            "test_terrain_layer_renders_known_tile_at_origin",
            &TestDruidCottageController::test_terrain_layer_renders_known_tile_at_origin);
        c.test(
            "test_allowed_movement_updates_player_and_game_state",
            &TestDruidCottageController::test_allowed_movement_updates_player_and_game_state);
        c.test("test_movement_into_wall_is_blocked", &TestDruidCottageController::test_movement_into_wall_is_blocked);
        c.test("test_cerfax_blocks_movement_onto_his_field", &TestDruidCottageController::test_cerfax_blocks_movement_onto_his_field);
        c.test("test_crossing_south_edge_leaves_to_overworld", &TestDruidCottageController::test_crossing_south_edge_leaves_to_overworld);
        c.test("test_movement_ignored_after_leaving_triggered", &TestDruidCottageController::test_movement_ignored_after_leaving_triggered);
        c.test(
            "test_k_then_direction_towards_cerfax_starts_conversation",
            &TestDruidCottageController::test_k_then_direction_towards_cerfax_starts_conversation);
        c.test(
            "test_k_then_direction_away_from_cerfax_shows_no_answer",
            &TestDruidCottageController::test_k_then_direction_away_from_cerfax_shows_no_answer);
        c.test("test_typing_heil_keyword_heals_player", &TestDruidCottageController::test_typing_heil_keyword_heals_player);
        c.test(
            "test_wied_ends_conversation_and_returns_to_movement",
            &TestDruidCottageController::test_wied_ends_conversation_and_returns_to_movement);
        c.test(
            "test_movement_is_ignored_while_conversation_is_active",
            &TestDruidCottageController::test_movement_is_ignored_while_conversation_is_active);
        c.test("test_space_performs_the_original_wait_action", &TestDruidCottageController::test_space_performs_the_original_wait_action);
        c.test("test_idle_timer_triggers_the_wait_action", &TestDruidCottageController::test_idle_timer_triggers_the_wait_action);
        c.test("test_talk_direction_never_times_out", &TestDruidCottageController::test_talk_direction_never_times_out);
        c.test(
            "test_idle_timer_does_not_run_during_a_conversation",
            &TestDruidCottageController::test_idle_timer_does_not_run_during_a_conversation);
        c.test("test_talking_to_a_cat_yields_a_random_sound", &TestDruidCottageController::test_talking_to_a_cat_yields_a_random_sound);
        c.test(
            "test_movement_direction_is_appended_to_the_cursor_line",
            &TestDruidCottageController::test_movement_direction_is_appended_to_the_cursor_line);
        c.test(
            "test_blocked_move_keeps_direction_line_and_adds_red_message",
            &TestDruidCottageController::test_blocked_move_keeps_direction_line_and_adds_red_message);
        c.test(
            "test_talk_command_and_direction_prompt_match_the_original",
            &TestDruidCottageController::test_talk_command_and_direction_prompt_match_the_original);
        c.test(
            "test_conversation_start_renders_original_lines_and_colors",
            &TestDruidCottageController::test_conversation_start_renders_original_lines_and_colors);
        c.test(
            "test_typed_keyword_and_echo_appear_in_the_input_line",
            &TestDruidCottageController::test_typed_keyword_and_echo_appear_in_the_input_line);
        c.test(
            "test_long_answer_waits_for_a_key_at_the_original_page_break",
            &TestDruidCottageController::test_long_answer_waits_for_a_key_at_the_original_page_break);
        c.test(
            "test_yes_no_answer_is_appended_to_the_question_line",
            &TestDruidCottageController::test_yes_no_answer_is_appended_to_the_question_line);
        c.test(
            "test_talking_into_empty_space_shows_red_no_answer_line",
            &TestDruidCottageController::test_talking_into_empty_space_shows_red_no_answer_line);
        c.test("test_cats_wander_while_the_player_acts", &TestDruidCottageController::test_cats_wander_while_the_player_acts);
        c.test("test_cerfax_never_moves", &TestDruidCottageController::test_cerfax_never_moves);
        c.test("test_cats_block_like_any_other_object", &TestDruidCottageController::test_cats_block_like_any_other_object);
        c.test(
            "test_the_cats_have_already_moved_once_on_entry", &TestDruidCottageController::test_the_cats_have_already_moved_once_on_entry);
        c.test(
            "test_a_speech_block_moves_the_cats_but_costs_no_turn",
            &TestDruidCottageController::test_a_speech_block_moves_the_cats_but_costs_no_turn);
        c.test("test_a_step_in_the_cottage_still_costs_a_turn", &TestDruidCottageController::test_a_step_in_the_cottage_still_costs_a_turn);
        c.test("test_the_screen_flash_follows_the_sound", &TestDruidCottageController::test_the_screen_flash_follows_the_sound);
    });

}  // namespace ddd
