// Uebersetzt aus tests/test_game_state.gd
#include "tests/suite.h"

#include "game/character/character_creation_rules.h"
#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/map/map_data.h"
#include "game/map/map_loader.h"
#include "game/map/map_tileset_builder.h"
#include "game/map/world_map_view.h"
#include "game/map/world_player.h"
#include "game/map/world_tile_types.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"
#include "game/world/travel_state.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_encounter_roller.h"
#include "game/world/world_turn_processor.h"
#include "game/world/world_turn_result.h"

namespace ddd {

class TestGameState : public McpTestSuite {
    DDD_CLASS(TestGameState, McpTestSuite)
public:
    // Die Druidenhuette liegt drei Felder OESTLICH des Startfelds (json 64|89,
    // Tile 14 -- kartenweit einmalig). Bis 2026-08-09 setzte der Port den Spieler
    // direkt darauf; seit der Korrektur der Startposition (siehe
    // docs/new_game_start_analysis.md) muss der Test die Huette selbst anfahren.
    static constexpr Vector2i DRUID_HUT_WORLD_POSITION = Vector2i(64, 89);

    class NoEncounterRoller : public WorldEncounterRoller {
        DDD_CLASS(TestGameState::NoEncounterRoller, WorldEncounterRoller)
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
    void _press_key(Ref<WorldMapView> scene, Int keycode);
    void test_new_game_default_state();
    void test_world_actor_graphic_id_for_foot_is_27();
    void test_world_player_uses_game_state_start_position();
    void test_world_map_updates_game_state_after_allowed_move();
    void test_world_map_move_message_uses_original_cursor_prefix();
    void test_world_map_does_not_update_game_state_after_blocked_move();
    void test_mounted_move_into_swamp_updates_game_state();
    void test_world_map_scene_uses_existing_game_state_position();
    void test_enter_location_sets_area_and_local_position();
    void test_leave_location_restores_overworld_position();
    void test_world_map_key_b_enters_druid_cottage_on_its_tile();
    void test_world_map_key_b_on_normal_terrain_is_rejected();
    void test_world_map_key_b_dismounts_instead_of_entering_when_not_on_foot();
    void test_world_map_key_b_pressed_twice_does_not_trigger_second_transition();
    void test_world_map_movement_ignored_while_transitioning();
    void test_reset_for_tests_provides_default_character_with_original_start_hp();
    void test_begin_new_game_does_not_overwrite_existing_character();
    void test_apply_character_creation_result_makes_character_valid();
    void test_reset_character_clears_active_character();
    void test_heal_player_uses_active_character_vitality();
    void test_character_updated_signal_emits_on_creation_result();
    void test_character_updated_signal_emits_on_heal();
    void test_character_updated_signal_emits_null_on_reset();
    void test_world_map_actor_stays_at_local_center();
    void test_the_lower_vehicle_shows_on_a_shared_cell();
    Ref<WorldEncounterData> _make_encounter(Vector2i world_position = Vector2i(70, 80));
    void test_begin_encounter_sets_pending_state();
    void test_begin_encounter_does_not_duplicate_character_or_position();
    void test_begin_encounter_ignores_second_call_while_in_progress();
    void test_clear_encounter_resets_state();
    void test_complete_encounter_debug_return_restores_world_position();
    void test_complete_encounter_debug_return_without_pending_encounter_is_noop();
    void test_encounter_started_signal_emits_on_begin_encounter();
    Int _find_swamp_trigger_seed(Ref<CharacterData> character);
    void test_swamp_encounter_locks_movement_and_shows_message();
    void test_no_swamp_encounter_when_not_entering_swamp();
    void test_encounter_cleared_signal_emits_on_clear_encounter();
    Int _find_death_trigger_seed();
    void test_player_death_locks_movement_and_shows_message();
    void test_travel_mode_is_a_view_on_the_travel_state();
    void test_the_unicorn_rides_with_its_own_figure();
    void test_new_game_clears_parked_vehicles();
    void test_the_placeholder_character_starts_with_rations();
};

String TestGameState::suite_name() {
    return "game_state"_s;
}

Ref<SceneTree> TestGameState::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestGameState::_game_state() {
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

Ref<GameStateData> TestGameState::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    return state;
}

void TestGameState::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<WorldMapView> TestGameState::_load_world_scene() {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/map/world_map.tscn"_s));
    assert_true(packed_scene != nullptr, "world_map.tscn konnte nicht geladen werden"_s);
    Ref<WorldMapView> scene = cast<WorldMapView>(packed_scene->instantiate());
    assert_true(scene != nullptr, "world_map.tscn hat kein WorldMapView-Skript"_s);
    scene->set_encounter_roller(make<TestGameState::NoEncounterRoller>());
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

void TestGameState::_press_key(Ref<WorldMapView> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

void TestGameState::test_new_game_default_state() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    assert_eq(state->player_map_position, GameStateData::NEW_GAME_START_POSITION);
    assert_eq(state->get_travel_mode(), WorldTileTypes::TravelMode::FOOT);
    assert_true(state->has_started_new_game);
    _cleanup_created_state();
}

void TestGameState::test_world_actor_graphic_id_for_foot_is_27() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    assert_eq(state->get_world_actor_graphic_id(), 27);
    assert_eq(state->get_travel_mode_display_name(), "zu Fuss"_s);
    _cleanup_created_state();
}

void TestGameState::test_world_player_uses_game_state_start_position() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<MapLoader> loader = make<MapLoader>();
    Ref<MapData> data = loader->load_from_file("res://data/maps/world_map.json"_s);
    assert_true(data != nullptr, loader->last_error);
    Ref<WorldPlayer> player = make<WorldPlayer>();
    player->configure_from_game_state(data, 16, state);
    assert_eq(player->map_position, GameStateData::NEW_GAME_START_POSITION);
    // Startfeld ist der See westlich der Huette (siehe
    // docs/new_game_start_analysis.md).
    assert_eq(player->get_current_tile_id(), WorldTileTypes::Id::TERRAIN_WATER_SHALLOW);
    _cleanup_created_state();
}

void TestGameState::test_world_map_updates_game_state_after_allowed_move() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<WorldMapView> scene = _load_world_scene();
    TypedArray<PackedInt32Array> before = scene->get_last_viewport_cells();
    _press_key(scene, KEY_RIGHT);
    Vector2i expected = GameStateData::NEW_GAME_START_POSITION + Vector2i(1, 0);
    assert_eq(scene->get_player()->last_move_result, WorldPlayer::RESULT_MOVED);
    assert_eq(scene->get_player()->map_position, expected);
    assert_eq(state->player_map_position, expected);
    assert_eq(scene->get_last_viewport_cells()[5][5], scene->get_map_data()->get_tile_id(expected));
    assert_eq(scene->get_last_viewport_cells()[5][4], before[5][5]);
    scene->queue_free();
    _cleanup_created_state();
}

// Original (docs/ingame_screen_layout_analysis.md Abschnitt 10.3): das
// Dreieckssymbol "▶" wird in der Hauptschleife als Eingabe-Cursor gedruckt
// und bleibt vor dem bei Erfolg gedruckten Richtungsnamen stehen -- keine
// Wegweiser-Funktion, siehe Analyse fuer die vollstaendige Herleitung.
void TestGameState::test_world_map_move_message_uses_original_cursor_prefix() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    // `GameState._create_default_character()` ist ein Platzhalter und laesst
    // `food` auf 0 -- eine echte Charaktererstellung vergibt 50 Rationen
    // (CharacterCreationRules.START_FOOD). Mit 0 schlaegt der Hungerwurf mit
    // 1 zu 3 in JEDEM Zug an und schiebt "DU HUNGERST!" zwischen die hier
    // geprueften Zeilen. Dieser Test prueft den Cursor, nicht den Hunger --
    // also den Wurf stilllegen (dasselbe Muster wie in
    // test_round_timer_auto_wait).
    state->character->food = CharacterCreationRules::START_FOOD;
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_RIGHT);
    // Nach der abgeschlossenen Bewegung steht (IngameScreen.show_idle_cursor())
    // bereits eine frische Cursor-Zeile bereit, mit unsichtbarem
    // Cursor-Folgezeichen (Blink-Anfangszustand "sichtbar"), siehe
    // docs/ingame_screen_layout_analysis.md Abschnitt 10.3.1.
    // Originalgetreues 12-Zeilen-Fenster (Korrekturauftrag): die zwei echten
    // Meldungszeilen stehen in den untersten zwei von zwoelf Zeilen, der
    // Rest ist mit Leerzeilen aufgefuellt (siehe IngameScreen.MESSAGE_LOG_LINE_COUNT).
    Ref<DddBitmapLabel> message_label =
        cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    String expected_padding = "\n"_s.repeat(IngameScreen::MESSAGE_LOG_LINE_COUNT - 2);
    assert_eq(message_label->text, expected_padding + "▶OSTEN\n"_s + IngameScreen::MOVEMENT_CURSOR + IngameScreen::CURSOR_FOLLOWUP_GLYPH);
    scene->queue_free();
    _cleanup_created_state();
}

void TestGameState::test_world_map_does_not_update_game_state_after_blocked_move() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(62, 89);
    Ref<WorldMapView> scene = _load_world_scene();
    TypedArray<PackedInt32Array> before = scene->get_last_viewport_cells();
    _press_key(scene, KEY_LEFT);
    assert_eq(scene->get_player()->last_move_result, WorldPlayer::RESULT_BLOCKED);
    assert_eq(scene->get_player()->map_position, Vector2i(62, 89));
    assert_eq(state->player_map_position, Vector2i(62, 89));
    assert_eq(scene->get_last_viewport_cells(), before);
    scene->queue_free();
    _cleanup_created_state();
}

// Hier stand bis 2026-08-14 ein Gegenstueck, das einen UNKNOWN-Zug
// erwartete. Es gibt kein UNKNOWN mehr (siehe
// docs/port_vs_original_deviations.md Nr. 61), und der BLOCKED-Fall ist
// direkt darueber schon abgedeckt -- eine zweite Variante davon waere eine
// Dublette gewesen.
//
// Stattdessen der positive Gegentest zum behobenen Fehler, auf Szenenebene:
// Sumpf (61,94) war beritten unpassierbar, weil `WorldPlayer` einen
// UNKNOWN-Zug ablehnt. Jetzt muss er durchgehen und den GameState
// mitziehen. Das Original kennt die Sperre nicht -- $12DA verzweigt einzig
// fuer den Schiffsmodus.
void TestGameState::test_mounted_move_into_swamp_updates_game_state() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(61, 95);
    state->set_travel_mode(WorldTileTypes::TravelMode::MOUNTED);
    Ref<WorldMapView> scene = _load_world_scene();
    // KEY_UP statt KEY_W (Korrekturauftrag: W ist jetzt die Original-Taste
    // fuer "Waffe anlegen", siehe world_map_view.gd _is_equip_weapon_input())
    // -- ui_up (Pfeiltaste) bleibt unveraendert fuer Bewegung nach oben
    // zustaendig.
    _press_key(scene, KEY_UP);
    assert_eq(scene->get_player()->last_move_result, WorldPlayer::RESULT_MOVED);
    assert_eq(scene->get_player()->map_position, Vector2i(61, 94));
    assert_eq(state->player_map_position, Vector2i(61, 94));
    assert_eq(scene->get_player()->get_current_tile_id(), WorldTileTypes::Id::TERRAIN_SWAMP);
    scene->queue_free();
    _cleanup_created_state();
}

void TestGameState::test_world_map_scene_uses_existing_game_state_position() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(65, 89);
    Ref<WorldMapView> scene = _load_world_scene();
    assert_eq(scene->get_player()->map_position, Vector2i(65, 89));
    assert_eq(scene->get_player()->get_current_tile_id(), WorldTileTypes::Id::TERRAIN_GRASSLAND);
    scene->queue_free();
    _cleanup_created_state();
}

void TestGameState::test_enter_location_sets_area_and_local_position() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    assert_true(state->is_in_overworld());
    assert_false(state->is_in_location());
    state->enter_location(GameStateData::AREA_DRUID_COTTAGE, Vector2i(5, 9));
    assert_eq(state->current_area_id, GameStateData::AREA_DRUID_COTTAGE);
    assert_eq(state->previous_area_id, GameStateData::AREA_OVERWORLD);
    assert_eq(state->player_local_position, Vector2i(5, 9));
    assert_eq(state->saved_world_position, GameStateData::NEW_GAME_START_POSITION);
    assert_eq(state->player_map_position, GameStateData::NEW_GAME_START_POSITION);
    assert_true(state->is_inside_location);
    assert_true(state->is_in_location());
    assert_false(state->is_in_overworld());
    _cleanup_created_state();
}

void TestGameState::test_leave_location_restores_overworld_position() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->enter_location(GameStateData::AREA_DRUID_COTTAGE, Vector2i(5, 9));
    state->leave_location();
    assert_eq(state->current_area_id, GameStateData::AREA_OVERWORLD);
    assert_eq(state->previous_area_id, GameStateData::AREA_DRUID_COTTAGE);
    assert_eq(state->player_map_position, GameStateData::NEW_GAME_START_POSITION);
    assert_eq(state->player_local_position, GameStateData::INVALID_LOCAL_POSITION);
    assert_false(state->is_inside_location);
    assert_true(state->is_in_overworld());
    _cleanup_created_state();
}

void TestGameState::test_world_map_key_b_enters_druid_cottage_on_its_tile() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = DRUID_HUT_WORLD_POSITION;
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_B);
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_ENTERED);
    assert_true(scene->is_transitioning_to_location());
    assert_eq(state->current_area_id, GameStateData::AREA_DRUID_COTTAGE);
    assert_eq(state->player_local_position, Vector2i(5, 9));
    assert_eq(state->saved_world_position, DRUID_HUT_WORLD_POSITION);
    assert_true(state->is_inside_location);
    scene->queue_free();
    _cleanup_created_state();
}

void TestGameState::test_world_map_key_b_on_normal_terrain_is_rejected() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(65, 89);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_B);
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_NOT_A_LOCATION);
    assert_false(scene->is_transitioning_to_location());
    assert_true(state->is_in_overworld());
    scene->queue_free();
    _cleanup_created_state();
}

// KORREKTUR 2026-08-07: Frueher erwartete dieser Test die Ablehnung
// `wrong_travel_mode`. Das Original lehnt nicht ab, es steigt ab --
// Z. 389 `J=PEEK(49157):IFJ>1GOTO417` faengt jeden `B`-Druck ab, bevor der
// Ortszugang ueberhaupt erreicht wird (siehe
// docs/ship_boarding_implementation.md). Der Ortswechsel bleibt aus, das
// war an der alten Erwartung richtig.
void TestGameState::test_world_map_key_b_dismounts_instead_of_entering_when_not_on_foot() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->set_travel_mode(WorldTileTypes::TravelMode::MOUNTED);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_B);
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_DISEMBARKED);
    assert_eq(state->get_travel_mode(), WorldTileTypes::TravelMode::FOOT);
    assert_false(scene->is_transitioning_to_location());
    assert_true(state->is_in_overworld());
    scene->queue_free();
    _cleanup_created_state();
}

void TestGameState::test_world_map_key_b_pressed_twice_does_not_trigger_second_transition() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = DRUID_HUT_WORLD_POSITION;
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_B);
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_ENTERED);
    Int area_after_first_press = state->current_area_id;
    Vector2i local_after_first_press = state->player_local_position;
    _press_key(scene, KEY_B);
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_ALREADY_TRANSITIONING);
    assert_eq(state->current_area_id, area_after_first_press);
    assert_eq(state->player_local_position, local_after_first_press);
    scene->queue_free();
    _cleanup_created_state();
}

void TestGameState::test_world_map_movement_ignored_while_transitioning() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = DRUID_HUT_WORLD_POSITION;
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_B);
    assert_true(scene->is_transitioning_to_location());
    Vector2i position_after_enter = scene->get_player()->map_position;
    _press_key(scene, KEY_RIGHT);
    assert_eq(scene->get_player()->map_position, position_after_enter);
    scene->queue_free();
    _cleanup_created_state();
}

void TestGameState::test_reset_for_tests_provides_default_character_with_original_start_hp() {
    Ref<GameStateData> state = _reset_state();
    assert_true(state->character != nullptr);
    // Original ddd.prep.prg Zeile 1440: Start-Vitalitaet 99, nicht 100
    // (siehe docs/character_creation_analysis.md Abschnitt 5).
    assert_eq(state->get_player_hp(), 99);
    assert_eq(state->get_player_max_hp(), 99);
    assert_eq(state->get_player_poison_factor(), 0);
    assert_false(state->has_valid_character(), "Uebergangscharakter ohne Namen darf nicht als gueltig gelten"_s);
    _cleanup_created_state();
}

void TestGameState::test_begin_new_game_does_not_overwrite_existing_character() {
    Ref<GameStateData> state = _reset_state();
    Ref<CharacterCreationRules> rules = make<CharacterCreationRules>();
    Ref<CharacterData> character = rules->create_base_character("GARION"_s, CharacterData::Gender::MALE);
    state->apply_character_creation_result(character);
    state->begin_new_game();
    assert_true(state->character == character, "begin_new_game() darf einen bereits gesetzten Charakter nicht ersetzen"_s);
    assert_true(state->has_valid_character());
    _cleanup_created_state();
}

void TestGameState::test_apply_character_creation_result_makes_character_valid() {
    Ref<GameStateData> state = _reset_state();
    Ref<CharacterCreationRules> rules = make<CharacterCreationRules>();
    Ref<CharacterData> character = rules->create_base_character("GARION"_s, CharacterData::Gender::MALE);
    rules->finalize_start_state(character);
    state->apply_character_creation_result(character);
    assert_true(state->has_valid_character());
    assert_eq(state->get_player_hp(), 99);
    assert_contains(state->get_character_summary(), "GARION"_s);
    _cleanup_created_state();
}

void TestGameState::test_reset_character_clears_active_character() {
    Ref<GameStateData> state = _reset_state();
    Ref<CharacterCreationRules> rules = make<CharacterCreationRules>();
    state->apply_character_creation_result(rules->create_base_character("GARION"_s, CharacterData::Gender::MALE));
    state->reset_character();
    assert_false(state->has_valid_character());
    assert_eq(state->get_character_summary(), "Kein Charakter erstellt."_s);
    _cleanup_created_state();
}

void TestGameState::test_heal_player_uses_active_character_vitality() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->set_player_hp(1);
    state->set_player_poison_factor(5);
    state->heal_player();
    assert_eq(state->get_player_hp(), state->get_player_max_hp());
    assert_eq(state->get_player_poison_factor(), 0);
    _cleanup_created_state();
}

void TestGameState::test_character_updated_signal_emits_on_creation_result() {
    Ref<GameStateData> state = _reset_state();
    Array received;
    state->character_updated.connect(lambda(this, [=, this](Ref<CharacterData> character) mutable -> void { received.append(character); }));
    Ref<CharacterCreationRules> rules = make<CharacterCreationRules>();
    Ref<CharacterData> character = rules->create_base_character("GARION"_s, CharacterData::Gender::MALE);
    state->apply_character_creation_result(character);
    assert_eq(received.size(), 1);
    assert_eq(received[0], character);
    _cleanup_created_state();
}

void TestGameState::test_character_updated_signal_emits_on_heal() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Array received_count = array({0});
    state->character_updated.connect(
        lambda(this, [=, this](Ref<CharacterData> _character) mutable -> void { received_count.set(0, received_count[0] + 1); }));
    state->heal_player();
    assert_eq(received_count[0], 1);
    _cleanup_created_state();
}

void TestGameState::test_character_updated_signal_emits_null_on_reset() {
    Ref<GameStateData> state = _reset_state();
    Ref<CharacterCreationRules> rules = make<CharacterCreationRules>();
    state->apply_character_creation_result(rules->create_base_character("GARION"_s, CharacterData::Gender::MALE));
    Array received;
    state->character_updated.connect(lambda(this, [=, this](Ref<CharacterData> character) mutable -> void { received.append(character); }));
    state->reset_character();
    assert_eq(received.size(), 1);
    assert_true(received[0] == nullptr);
    _cleanup_created_state();
}

void TestGameState::test_world_map_actor_stays_at_local_center() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<TileMapLayer> actor_layer = scene->get_actor_layer();
    assert_true(actor_layer != nullptr, "ActorLayer fehlt"_s);
    assert_eq(actor_layer->get_cell_atlas_coords(Vector2i(5, 5)), Vector2i(0, 0));
    _press_key(scene, KEY_RIGHT);
    assert_eq(actor_layer->get_cell_atlas_coords(Vector2i(5, 5)), Vector2i(0, 0));
    scene->queue_free();
    _cleanup_created_state();
}

// Nr. 490: `$16EC` zeichnet von Slot 5 nach 2, das Einhorn liegt also ueber dem Schiff.
void TestGameState::test_the_lower_vehicle_shows_on_a_shared_cell() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Vector2i cell = state->player_map_position + Vector2i(1, 0);
    state->travel_state->vehicle_positions.set(TravelState::Mode::MOUNT, cell);
    state->travel_state->vehicle_positions.set(TravelState::Mode::SHIP, cell);
    Ref<WorldMapView> scene = _load_world_scene();
    Int expected = MapTilesetBuilder::get_actor_atlas_x_for_graphic_id(29);
    assert_eq(scene->get_actor_layer()->get_cell_atlas_coords(Vector2i(6, 5)), Vector2i(expected, 0));
    scene->queue_free();
    _cleanup_created_state();
}

Ref<WorldEncounterData> TestGameState::_make_encounter(Vector2i world_position) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("test_encounter"_s);
    encounter->enemy_name = "Moorleichen"_s;
    encounter->enemy_count = 3;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_SWAMP;
    encounter->world_position = world_position;
    encounter->player_level = 1;
    encounter->is_special_encounter = true;
    encounter->special_encounter_type = "MOORLEICHEN"_s;
    encounter->return_scene = "res://scenes/combat/combat_field.tscn"_s;
    return encounter;
}

void TestGameState::test_begin_encounter_sets_pending_state() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(70, 80);
    Ref<WorldEncounterData> encounter = _make_encounter();
    state->begin_encounter(encounter);
    assert_true(state->has_pending_encounter());
    assert_eq(state->pending_encounter, encounter);
    assert_eq(state->encounter_origin_world_position, Vector2i(70, 80));
    assert_eq(state->encounter_return_scene, "res://scenes/combat/combat_field.tscn"_s);
    assert_true(state->encounter_in_progress);
    _cleanup_created_state();
}

void TestGameState::test_begin_encounter_does_not_duplicate_character_or_position() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(70, 80);
    Ref<WorldEncounterData> encounter = _make_encounter();
    state->begin_encounter(encounter);
    // PendingEncounter darf CharacterData und Weltposition nicht duplizieren:
    // GameState haelt weiterhin genau eine Charakterinstanz, keine zweite
    // ueber den Begegnungszustand.
    assert_true(state->character != nullptr);
    assert_eq(state->pending_encounter->world_position, Vector2i(70, 80));
    assert_eq(state->player_map_position, Vector2i(70, 80));
    _cleanup_created_state();
}

void TestGameState::test_begin_encounter_ignores_second_call_while_in_progress() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<WorldEncounterData> first = _make_encounter();
    Ref<WorldEncounterData> second = _make_encounter(Vector2i(1, 1));
    state->begin_encounter(first);
    state->begin_encounter(second);
    assert_eq(state->pending_encounter, first, "keine doppelte PendingEncounter zulaessig"_s);
    _cleanup_created_state();
}

void TestGameState::test_clear_encounter_resets_state() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->begin_encounter(_make_encounter());
    state->clear_encounter();
    assert_false(state->has_pending_encounter());
    assert_true(state->pending_encounter == nullptr);
    assert_eq(state->encounter_origin_world_position, GameStateData::INVALID_ENCOUNTER_ORIGIN);
    assert_eq(state->encounter_return_scene, ""_s);
    assert_false(state->encounter_in_progress);
    _cleanup_created_state();
}

void TestGameState::test_complete_encounter_debug_return_restores_world_position() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(70, 80);
    state->begin_encounter(_make_encounter());
    state->player_map_position = Vector2i(0, 0);
    state->complete_encounter_debug_return();
    assert_eq(state->player_map_position, Vector2i(70, 80));
    assert_false(state->has_pending_encounter());
    _cleanup_created_state();
}

void TestGameState::test_complete_encounter_debug_return_without_pending_encounter_is_noop() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(70, 80);
    state->complete_encounter_debug_return();
    assert_eq(state->player_map_position, Vector2i(70, 80));
    assert_false(state->has_pending_encounter());
    _cleanup_created_state();
}

void TestGameState::test_encounter_started_signal_emits_on_begin_encounter() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Array received;
    state->encounter_started.connect(
        lambda(this, [=, this](Ref<WorldEncounterData> encounter) mutable -> void { received.append(encounter); }));
    Ref<WorldEncounterData> encounter = _make_encounter();
    state->begin_encounter(encounter);
    assert_eq(received.size(), 1);
    assert_eq(received[0], encounter);
    _cleanup_created_state();
}

// Sucht einen RNG-Seed, unter dem WorldEncounterRoller auf Sumpfterrain
// (Analyse Abschnitt 2.1, 10%% Wahrscheinlichkeit) sicher ausloest, damit die
// Integrationstests deterministisch bleiben, ohne WorldEncounterRoller
// selbst zu veraendern.
Int TestGameState::_find_swamp_trigger_seed(Ref<CharacterData> character) {
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<WorldEncounterRoller> probe = make<WorldEncounterRoller>();
        probe->rng->set_seed(seed_value);
        Ref<WorldEncounterData> result =
            probe->roll(Vector2i(58, 84), WorldTileTypes::Id::TERRAIN_SWAMP, character, WorldTileTypes::TravelMode::FOOT);
        if (result != nullptr) {
            return seed_value;
        }
    }
    assert_true(false, "kein ausloesender Seed innerhalb von 300 Versuchen gefunden"_s);
    return -1;
}

void TestGameState::test_swamp_encounter_locks_movement_and_shows_message() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    // Der GameState-Uebergangscharakter (_create_default_character()) hat
    // level=0 (kein echter Spielstand) -- WorldEnemyData.minimum_level=1
    // wuerde ihn sonst aus jeder Kandidatenliste herausfiltern.
    state->character->level = 1;
    state->player_map_position = Vector2i(58, 83);
    Ref<WorldMapView> scene = _load_world_scene();
    Int seed_value = _find_swamp_trigger_seed(state->character);
    Ref<WorldEncounterRoller> roller = make<WorldEncounterRoller>();
    roller->rng->set_seed(seed_value);
    scene->set_encounter_roller(roller);
    // Ohne festen Wuerfel stellte Z. 582 in seltenen Laeufen einen Gegner in
    // den Weg, und der Schritt in den Sumpf fiel aus.
    Ref<RandomNumberGenerator> monster_rng = make<RandomNumberGenerator>();
    monster_rng->set_seed(1);
    scene->set_monster_rng(monster_rng);
    _press_key(scene, KEY_DOWN);
    assert_true(state->has_pending_encounter(), "Betreten von Sumpfterrain muss mit diesem Seed eine Begegnung ausloesen"_s);
    assert_true(scene->is_encounter_in_progress());
    Ref<DddBitmapLabel> message_label =
        cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    // Siehe test_combat_field_controller.gd: MESSAGE_LOG_LINE_WIDTH bricht
    // jetzt hart bei 15 Zeichen um.
    assert_contains(message_label->text.replace("\n"_s, ""_s), "ÜBERFALLEN DICH!"_s);
    Vector2i position_during_encounter = scene->get_player()->map_position;
    _press_key(scene, KEY_RIGHT);
    assert_eq(scene->get_player()->map_position, position_during_encounter, "Bewegung muss waehrend einer Begegnung gesperrt sein"_s);
    _press_key(scene, KEY_B);
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_ENCOUNTER_IN_PROGRESS);
    assert_true(state->has_pending_encounter(), "wiederholte Eingabe darf keine zweite Begegnung/keinen Ortswechsel ausloesen"_s);
    scene->queue_free();
    _cleanup_created_state();
}

void TestGameState::test_no_swamp_encounter_when_not_entering_swamp() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(65, 89);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_RIGHT);
    assert_false(state->has_pending_encounter(), "Grasland darf keine terraingebundene Begegnung ausloesen"_s);
    assert_false(scene->is_encounter_in_progress());
    scene->queue_free();
    _cleanup_created_state();
}

void TestGameState::test_encounter_cleared_signal_emits_on_clear_encounter() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->begin_encounter(_make_encounter());
    Array received_count = array({0});
    state->encounter_cleared.connect(lambda(this, [=, this]() mutable -> void { received_count.set(0, received_count[0] + 1); }));
    state->clear_encounter();
    assert_eq(received_count[0], 1);
    _cleanup_created_state();
}

// Sucht einen RNG-Seed, unter dem WorldTurnProcessor (Analyse Abschnitt 1.3,
// Giftschaden 1-zu-3-Chance) einen Charakter mit Vitalitaet 1 sicher toetet,
// ohne WorldTurnProcessor selbst zu veraendern (siehe _find_swamp_trigger_seed
// fuer dasselbe Testmuster).
Int TestGameState::_find_death_trigger_seed() {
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
        Ref<WorldTurnResult> result = probe->process_turn(probe_character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
        if (result->is_dead) {
            return seed_value;
        }
    }
    assert_true(false, "kein toedlicher Seed innerhalb von 300 Versuchen gefunden"_s);
    return -1;
}

void TestGameState::test_player_death_locks_movement_and_shows_message() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->level = 1;
    state->character->vitality = 99;
    state->character->vitality_max = 99;
    state->character->food = 50;
    state->player_map_position = Vector2i(65, 89);
    Ref<WorldMapView> scene = _load_world_scene();
    // Nr. 79.4: das Laden der Weltkarte laeuft in den Rundenkopf (twna Z. 3
    // faellt auf Z. 4 durch) -- ein Charakter mit 1 Vitalitaet und Gift 9
    // stuerbe also schon beim Aufbau der Szene. Dieser Test will den Tod
    // DURCH DEN SCHRITT messen, deshalb erst danach scharf stellen.
    state->character->vitality = 1;
    state->character->poison_level = 9;
    Int seed_value = _find_death_trigger_seed();
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>();
    processor->rng->set_seed(seed_value);
    scene->set_turn_processor(processor);
    _press_key(scene, KEY_RIGHT);
    assert_true(scene->is_player_dead(), "Vitalitaet <= 0 nach einem Zug muss als Tod erkannt werden"_s);
    Ref<DddBitmapLabel> message_label =
        cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    // Nr. 425: der Tod selbst meldet sich erst im Sterbekasten.
    assert_true(!message_label->text.contains("GESTORBEN"_s), message_label->text);
    assert_contains(message_label->text, "DAS GIFT WIRKT!"_s);
    Vector2i position_after_death = scene->get_player()->map_position;
    _press_key(scene, KEY_LEFT);
    assert_eq(scene->get_player()->map_position, position_after_death, "Bewegung muss nach dem Tod gesperrt sein"_s);
    _press_key(scene, KEY_B);
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_PLAYER_DEAD, "Ortsbetreten muss nach dem Tod gesperrt sein"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// `travel_mode` ist eine Sicht auf `travel_state.mode` (siehe
// GameStateData): wer das eine setzt, aendert das andere mit -- es gibt
// keinen zweiten, konkurrierenden Zustand.
void TestGameState::test_travel_mode_is_a_view_on_the_travel_state() {
    Ref<GameStateData> state = make<GameStateData>();
    state->set_travel_mode(WorldTileTypes::TravelMode::SHIP);
    assert_eq(state->travel_state->mode, TravelState::Mode::SHIP);
    state->travel_state->mode = TravelState::Mode::FLYING_MOUNT;
    assert_eq(state->get_travel_mode(), WorldTileTypes::TravelMode::FLIGHT);
    assert_eq(state->get_world_actor_graphic_id(), GameStateData::WORLD_ACTOR_FLIGHT_GRAPHIC_ID);
    state->free();
}

// Nr. 488: das Original zeichnet `26 + $C005`, das Einhorn also als 29.
void TestGameState::test_the_unicorn_rides_with_its_own_figure() {
    Ref<GameStateData> state = make<GameStateData>();
    state->travel_state->mode = TravelState::Mode::HORSE;
    assert_eq(state->get_world_actor_graphic_id(), 28);
    state->travel_state->mode = TravelState::Mode::MOUNT;
    assert_eq(state->get_world_actor_graphic_id(), 29);
    state->free();
}

// Ein neues Spiel startet zu Fuss und ohne jedes abgestellte Fahrzeug.
void TestGameState::test_new_game_clears_parked_vehicles() {
    Ref<GameStateData> state = make<GameStateData>();
    state->travel_state->acquire_vehicle(TravelState::Mode::SHIP, Vector2i(45, 35));
    state->begin_new_game();
    assert_true(state->travel_state->is_on_foot());
    assert_true(state->travel_state->vehicle_positions.is_empty());
    state->free();
}

// Ein Wuerfler, der NIE ausloest. Er wird VOR `add_child()` gesetzt, weil
// der Eintritts-Rundenkopf (`_process_world_entry_turn()`) in `_ready()`
// laeuft und seit Abweichung Nr. 93 auch den Begegnungswurf aus Z. 10-12
// enthaelt: steht der Spieler beim Laden auf Sumpf, Bruecke oder Wald,
// faengt die Szene sonst mit 5-20 %% Wahrscheinlichkeit einen Kampf an, und
// jede folgende Taste laeuft ins Leere. Tests, die eine Begegnung WOLLEN,
// setzen danach ihren eigenen Wuerfler.

// Der Uebergangscharakter aus `_create_default_character()` muss dieselben
// Rationen mitbringen wie eine echte Charaktererstellung. Bis zum
// 2026-08-22 stand `food` hier auf 0, und der Hungerwurf (`twna` Z. 262/263,
// 1 zu 3) schlug in jedem Zug an -- 42 Testdateien raeumten das einzeln weg.
//
// Das bewegliche Pruefmass steht daneben: der Platzhalter bleibt trotzdem
// ein Platzhalter, `has_valid_character()` meldet weiterhin `false`. Sonst
// waere dieser Test auch dann gruen, wenn der Platzhalter zu einem
// vollwertigen Charakter geworden waere.
void TestGameState::test_the_placeholder_character_starts_with_rations() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    assert_eq(state->character->food, CharacterCreationRules::START_FOOD, "der Platzhalter darf nicht mit leeren Vorraeten starten"_s);
    assert_false(state->has_valid_character(), "er bleibt trotzdem ungueltig -- das regelt der leere character_name"_s);
}

static const ClassBinder<TestGameState> binder_TestGameState("TestGameState", "res://tests/test_game_state.gd", [](ClassInfo& c) {
    c.test("test_new_game_default_state", &TestGameState::test_new_game_default_state);
    c.test("test_world_actor_graphic_id_for_foot_is_27", &TestGameState::test_world_actor_graphic_id_for_foot_is_27);
    c.test("test_world_player_uses_game_state_start_position", &TestGameState::test_world_player_uses_game_state_start_position);
    c.test("test_world_map_updates_game_state_after_allowed_move", &TestGameState::test_world_map_updates_game_state_after_allowed_move);
    c.test(
        "test_world_map_move_message_uses_original_cursor_prefix", &TestGameState::test_world_map_move_message_uses_original_cursor_prefix);
    c.test(
        "test_world_map_does_not_update_game_state_after_blocked_move",
        &TestGameState::test_world_map_does_not_update_game_state_after_blocked_move);
    c.test("test_mounted_move_into_swamp_updates_game_state", &TestGameState::test_mounted_move_into_swamp_updates_game_state);
    c.test(
        "test_world_map_scene_uses_existing_game_state_position", &TestGameState::test_world_map_scene_uses_existing_game_state_position);
    c.test("test_enter_location_sets_area_and_local_position", &TestGameState::test_enter_location_sets_area_and_local_position);
    c.test("test_leave_location_restores_overworld_position", &TestGameState::test_leave_location_restores_overworld_position);
    c.test("test_world_map_key_b_enters_druid_cottage_on_its_tile", &TestGameState::test_world_map_key_b_enters_druid_cottage_on_its_tile);
    c.test("test_world_map_key_b_on_normal_terrain_is_rejected", &TestGameState::test_world_map_key_b_on_normal_terrain_is_rejected);
    c.test(
        "test_world_map_key_b_dismounts_instead_of_entering_when_not_on_foot",
        &TestGameState::test_world_map_key_b_dismounts_instead_of_entering_when_not_on_foot);
    c.test(
        "test_world_map_key_b_pressed_twice_does_not_trigger_second_transition",
        &TestGameState::test_world_map_key_b_pressed_twice_does_not_trigger_second_transition);
    c.test("test_world_map_movement_ignored_while_transitioning", &TestGameState::test_world_map_movement_ignored_while_transitioning);
    c.test(
        "test_reset_for_tests_provides_default_character_with_original_start_hp",
        &TestGameState::test_reset_for_tests_provides_default_character_with_original_start_hp);
    c.test(
        "test_begin_new_game_does_not_overwrite_existing_character",
        &TestGameState::test_begin_new_game_does_not_overwrite_existing_character);
    c.test(
        "test_apply_character_creation_result_makes_character_valid",
        &TestGameState::test_apply_character_creation_result_makes_character_valid);
    c.test("test_reset_character_clears_active_character", &TestGameState::test_reset_character_clears_active_character);
    c.test("test_heal_player_uses_active_character_vitality", &TestGameState::test_heal_player_uses_active_character_vitality);
    c.test(
        "test_character_updated_signal_emits_on_creation_result", &TestGameState::test_character_updated_signal_emits_on_creation_result);
    c.test("test_character_updated_signal_emits_on_heal", &TestGameState::test_character_updated_signal_emits_on_heal);
    c.test("test_character_updated_signal_emits_null_on_reset", &TestGameState::test_character_updated_signal_emits_null_on_reset);
    c.test("test_world_map_actor_stays_at_local_center", &TestGameState::test_world_map_actor_stays_at_local_center);
    c.test("test_the_lower_vehicle_shows_on_a_shared_cell", &TestGameState::test_the_lower_vehicle_shows_on_a_shared_cell);
    c.test("test_begin_encounter_sets_pending_state", &TestGameState::test_begin_encounter_sets_pending_state);
    c.test(
        "test_begin_encounter_does_not_duplicate_character_or_position",
        &TestGameState::test_begin_encounter_does_not_duplicate_character_or_position);
    c.test(
        "test_begin_encounter_ignores_second_call_while_in_progress",
        &TestGameState::test_begin_encounter_ignores_second_call_while_in_progress);
    c.test("test_clear_encounter_resets_state", &TestGameState::test_clear_encounter_resets_state);
    c.test(
        "test_complete_encounter_debug_return_restores_world_position",
        &TestGameState::test_complete_encounter_debug_return_restores_world_position);
    c.test(
        "test_complete_encounter_debug_return_without_pending_encounter_is_noop",
        &TestGameState::test_complete_encounter_debug_return_without_pending_encounter_is_noop);
    c.test(
        "test_encounter_started_signal_emits_on_begin_encounter", &TestGameState::test_encounter_started_signal_emits_on_begin_encounter);
    c.test("test_swamp_encounter_locks_movement_and_shows_message", &TestGameState::test_swamp_encounter_locks_movement_and_shows_message);
    c.test("test_no_swamp_encounter_when_not_entering_swamp", &TestGameState::test_no_swamp_encounter_when_not_entering_swamp);
    c.test(
        "test_encounter_cleared_signal_emits_on_clear_encounter", &TestGameState::test_encounter_cleared_signal_emits_on_clear_encounter);
    c.test("test_player_death_locks_movement_and_shows_message", &TestGameState::test_player_death_locks_movement_and_shows_message);
    c.test("test_travel_mode_is_a_view_on_the_travel_state", &TestGameState::test_travel_mode_is_a_view_on_the_travel_state);
    c.test("test_the_unicorn_rides_with_its_own_figure", &TestGameState::test_the_unicorn_rides_with_its_own_figure);
    c.test("test_new_game_clears_parked_vehicles", &TestGameState::test_new_game_clears_parked_vehicles);
    c.test("test_the_placeholder_character_starts_with_rations", &TestGameState::test_the_placeholder_character_starts_with_rations);
});

Ref<WorldEncounterData> TestGameState::NoEncounterRoller::roll(
    Vector2i _world_position, Int _terrain_id, Ref<CharacterData> _character, Int _travel_mode) {
    return nullptr;
}

static const ClassBinder<TestGameState::NoEncounterRoller> binder_TestGameState_NoEncounterRoller(
    "TestGameState::NoEncounterRoller", "", [](ClassInfo&) {

    });

}  // namespace ddd
