// Uebersetzt aus tests/test_combat_field_controller.gd
#include "tests/suite.h"

#include "game/audio/original_audio_controller.h"
#include "game/character/character_data.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_field_controller.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_state.h"
#include "game/combat/combat_status_effect_service.h"
#include "game/combat/combat_tileset_builder.h"
#include "game/core/game_state.h"
#include "game/items/equipment_catalog.h"
#include "game/items/equipment_service.h"
#include "game/items/inventory_overview_menu.h"
#include "game/items/shield_data.h"
#include "game/items/weapon_data.h"
#include "game/map/world_tile_types.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ddd_player_status_panel.h"
#include "game/ui/ingame_screen.h"
#include "game/ui/pause_banner_sequence.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Prueft CombatFieldController (Aufgabenstufe 3: statisches, originalgetreues
// Kampffeld, siehe docs/combat_screen_analysis.md und
// docs/combat_field_implementation.md). Keine Kampfmechanik wird hier
// erwartet oder getestet -- nur Kartendarstellung, Akteurdarstellung,
// Begegnungsanzeige, Debugoverlay und Debug-Ruecksprung.
class TestCombatFieldController : public McpTestSuite {
    DDD_CLASS(TestCombatFieldController, McpTestSuite)
public:
    // --- Nr. 202: die Schildrueckfrage im Kampf ----------------------------------
    //
    // `twna` Z. 82 (`IFU$="W"THENGOSUB232:GOTO153`) ruft dasselbe Unterprogramm
    // wie Z. 23 auf der Weltkarte. Die Rueckfrage aus Z. 240-243 gilt hier also
    // genauso; nur der Ruecksprung ist ein anderer -- Z. 153 ist der Gegnerzug.

    static constexpr Int SHIELD_SPELL_WING_INDEX = 18;
    static constexpr Int SHIELD_LARGE_INDEX = 1;

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup_created_state();
    void _grant_magic_ingredients(Ref<CharacterData> character);
    Ref<CombatFieldController> _load_combat_field(Int rng_seed = 1);
    Ref<WorldEncounterData> _make_encounter(Int terrain_id = WorldTileTypes::Id::TERRAIN_SWAMP, String enemy_name = "Moorleichen"_s);
    void test_shows_encounter_message_when_pending();
    void test_binds_status_panel_so_player_name_and_level_are_visible();
    void test_no_crash_without_pending_encounter();
    void test_loading_scene_initializes_active_combat_from_pending_encounter();
    void test_map_layer_shows_terrain_matching_combat_state();
    void test_player_and_enemies_are_visible_on_actor_layer();
    void test_moving_player_clears_actor_graphic_from_previous_position();
    void test_escape_shows_direction_then_yellow_penalty_sequence();
    void test_debug_overlay_hidden_initially_and_f3_toggles_it();
    void test_movement_key_moves_player_and_consumes_action();
    void test_unbound_keys_consume_a_round_without_moving_the_player();
    void test_debug_return_restores_world_position_and_clears_both_states();
    void test_debug_return_without_pending_encounter_is_safe();
    void _attack_direction(Ref<CombatFieldController> scene, Int direction_keycode);
    void test_ranged_weapon_equipped_hits_enemy_two_cells_away_via_attack_key();
    void test_unarmed_character_cannot_hit_enemy_two_cells_away();
    void test_debug_return_twice_does_not_trigger_second_transition_attempt();
    void _cast_spell_via_input(Ref<CombatFieldController> scene, Int letter_keycode, Int direction_keycode = -1);
    void test_casting_known_directional_spell_via_z_key_hits_enemy();
    void test_casting_known_self_spell_via_z_key_needs_no_direction();
    void test_unknown_letter_while_selecting_spell_shows_keiner_and_consumes_turn();
    void _press_combat_key(Ref<CombatFieldController> scene, Int keycode);
    void test_w_key_shows_waffe_benutzen_prompt_in_yellow();
    void test_w_then_a_equips_haende_and_shows_pink_confirmation();
    void test_w_then_unowned_weapon_letter_shows_rejection_and_keeps_current_weapon();
    void test_attack_direction_prompt_shows_abbreviated_direction_in_yellow();
    void test_missed_attack_shows_daneben_in_pink();
    void test_parried_attack_shows_hat_pariert_in_pink();
    void test_killed_enemy_shows_getoetet_and_punkte_in_pink_with_blank_lines();
    void test_the_last_kill_shows_no_cursor_line_before_the_victory_line();
    void test_a_kill_that_leaves_enemies_still_shows_the_next_turn_cursor();
    void test_the_german_minus_key_pauses_the_combat();
    void test_the_space_key_waits_and_does_not_pause();
    void test_i_key_opens_the_inventory_overview_without_ending_the_turn();
    void test_closing_the_inventory_costs_exactly_one_round();
    void test_inventory_paging_keys_never_reach_the_combat_loop();
    void test_backspace_clears_the_whole_heal_amount();
    void test_heal_amount_field_fills_from_the_left();
    void _press_combat_key_direct_heal(Ref<CombatFieldController> scene, Int keycode);
    Ref<CombatFieldController> _combat_at_shield_prompt();
    String _combat_message_text(Ref<CombatFieldController> scene);
    void test_the_spell_wing_opens_the_shield_question_in_combat();
    void test_answering_no_in_combat_keeps_the_shield_off();
    void test_answering_yes_in_combat_attaches_the_shield();
    void test_any_other_key_keeps_waiting_in_combat();
    void test_a_one_handed_weapon_asks_nothing_in_combat();
    void test_the_projectile_step_defaults_to_the_chosen_value_not_the_measured_one();
    void test_a_project_setting_overrides_the_projectile_step();
    void test_a_non_positive_setting_is_rejected();
    void test_the_stun_letter_disappears_in_the_turn_head_that_expires_it();
};

String TestCombatFieldController::suite_name() {
    return "combat_field_controller"_s;
}

Ref<SceneTree> TestCombatFieldController::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestCombatFieldController::_game_state() {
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

Ref<GameStateData> TestCombatFieldController::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    return state;
}

void TestCombatFieldController::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

void TestCombatFieldController::_grant_magic_ingredients(Ref<CharacterData> character) {
    for (Int ingredient_id = 0; ingredient_id < 8; ++ingredient_id) {
        character->set_ingredient_quantity(ingredient_id, 9);
    }
}

Ref<CombatFieldController> TestCombatFieldController::_load_combat_field(Int rng_seed) {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/combat/combat_field.tscn"_s));
    assert_true(packed_scene != nullptr, "combat_field.tscn konnte nicht geladen werden"_s);
    Ref<CombatFieldController> scene = cast<CombatFieldController>(packed_scene->instantiate());
    assert_true(scene != nullptr, "combat_field.tscn hat kein CombatFieldController-Skript"_s);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(rng_seed);
    scene->set_rng(rng);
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

Ref<WorldEncounterData> TestCombatFieldController::_make_encounter(Int terrain_id, String enemy_name) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("test_encounter"_s);
    encounter->enemy_name = enemy_name;
    encounter->enemy_count = 2;
    encounter->terrain_id = terrain_id;
    encounter->world_position = Vector2i(58, 84);
    encounter->player_level = 1;
    encounter->is_special_encounter = true;
    encounter->special_encounter_type = enemy_name.to_upper();
    encounter->return_scene = "res://scenes/combat/combat_field.tscn"_s;
    return encounter;
}

// Nutzerkorrektur 2026-08-05 (Live-VICE-Referenzscreenshot): kein "(Xn)"/
// "GELÄNDE:"/"KAMPF BEGINNT..." im Original -- siehe
// CombatFieldController._build_encounter_attack_lines()-Klassendoku fuer
// die Quellenherleitung. Erwartete Zeilenfolge jetzt: Gegnername,
// "ÜBERFALLEN DICH!" (Sonderbegegnung), Leerzeile, "--- KONFLIKT ---",
// Leerzeile, Ausruestung, Leerzeile, Cursor.
void TestCombatFieldController::test_shows_encounter_message_when_pending() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    state->character->level = 3;
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<DddBitmapLabel> message_label =
        cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    String joined_text = message_label->text.replace("\n"_s, ""_s);
    assert_contains(joined_text, "MOORLEICHEN"_s);
    assert_contains(joined_text, "ÜBERFALLEN DICH!"_s);
    assert_contains(joined_text, "--- KONFLIKT ---"_s);
    assert_contains(joined_text, "DU BENUTZT"_s);
    assert_false(joined_text.contains("GELÄNDE"_s), "kein Originalbeleg fuer eine Gelaendezeile"_s);
    assert_false(joined_text.contains("KAMPF BEGINNT"_s), "kein Originalbeleg fuer diese Zeile"_s);
    // Angriffsmeldung in Pink, "--- KONFLIKT ---" in Standardfarbe,
    // Ausruestung in Gelb (Live-Pixelvergleich, siehe
    // IngameScreen.show_combat_encounter_start()-Klassendoku).
    PackedStringArray lines = message_label->text.split("\n"_s);
    Int name_index = lines.find("MOORLEICHEN"_s);
    assert_true(name_index >= 0, "Gegnername muss als eigene Zeile vorkommen"_s);
    assert_eq(message_label->line_colors[name_index], IngameScreen::BLOCKED_MESSAGE_COLOR());
    Int konflikt_index = lines.find("--- KONFLIKT ---"_s);
    assert_true(konflikt_index >= 0);
    assert_eq(message_label->line_colors[konflikt_index], IngameScreen::DEFAULT_MESSAGE_COLOR);
    Int equipment_index = lines.find("DU BENUTZT"_s);
    assert_true(equipment_index >= 0);
    assert_eq(message_label->line_colors[equipment_index], IngameScreen::FLEE_PENALTY_COLOR());
    scene->queue_free();
    _cleanup_created_state();
}

void TestCombatFieldController::test_binds_status_panel_so_player_name_and_level_are_visible() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    state->character->level = 3;
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<DddPlayerStatusPanel> status_panel = scene->get_ingame_screen()->get_status_panel();
    assert_true(status_panel != nullptr, "IngameScreen muss ein PlayerStatusPanel besitzen"_s);
    Ref<DddBitmapLabel> name_label = cast<DddBitmapLabel>(status_panel->get_node("NameLabel"_s));
    assert_contains(name_label->text, "TESTHELD"_s);
    scene->queue_free();
    _cleanup_created_state();
}

void TestCombatFieldController::test_no_crash_without_pending_encounter() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<CombatFieldController> scene = _load_combat_field();
    assert_false(state->has_pending_encounter());
    assert_false(state->has_active_combat());
    scene->queue_free();
    _cleanup_created_state();
}

// PendingEncounter -> CombatState initialisieren -> CombatField laden: nach
// dem Laden der Szene muss GameState sowohl PendingEncounter als auch
// ActiveCombat konsistent fuehren (kein Widerspruch).
void TestCombatFieldController::test_loading_scene_initializes_active_combat_from_pending_encounter() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    assert_true(state->has_pending_encounter());
    assert_true(state->has_active_combat());
    assert_eq(
        state->active_combat->encounter_data, state->pending_encounter,
        "ActiveCombat muss dieselbe WorldEncounterData referenzieren, keine Kopie"_s);
    scene->queue_free();
    _cleanup_created_state();
}

void TestCombatFieldController::test_map_layer_shows_terrain_matching_combat_state() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    assert_true(combat->is_ready());
    Ref<TileMapLayer> map_layer = scene->get_map_layer();
    assert_true(map_layer != nullptr);
    Int expected_atlas_x = CombatTilesetBuilder::get_atlas_x_for_original_tile_id(combat->map_data->tiles[0][0]);
    Vector2i actual_atlas_coords = map_layer->get_cell_atlas_coords(Vector2i(0, 0));
    assert_eq(actual_atlas_coords.x, expected_atlas_x);
    scene->queue_free();
    _cleanup_created_state();
}

void TestCombatFieldController::test_player_and_enemies_are_visible_on_actor_layer() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    Ref<TileMapLayer> actor_layer = scene->get_actor_layer();
    assert_true(actor_layer != nullptr);
    assert_true(actor_layer->get_cell_source_id(combat->player_actor->position) >= 0, "Spielerposition muss eine Akteurgrafik zeigen"_s);
    for (Ref<CombatActorState> enemy : combat->enemy_actors) {
        assert_true(
            actor_layer->get_cell_source_id(enemy->position) >= 0, "Gegnerposition %s muss eine Akteurgrafik zeigen"_s % enemy->position);
    }
    scene->queue_free();
    _cleanup_created_state();
}

// Regressionsfund (Nutzerhinweis): nach einer Spielerbewegung darf an der
// VORHERIGEN Position keine Akteurgrafik mehr stehen -- _draw_combat_field()
// rief bislang _actor_layer.clear() nie auf (anders als _draw_terrain(),
// das _map_layer.clear() bereits aufruft), wodurch die alte Zelle als
// "Geisterkopie" neben der neuen bestehen blieb.
void TestCombatFieldController::test_moving_player_clears_actor_graphic_from_previous_position() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s));
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    Ref<TileMapLayer> actor_layer = scene->get_actor_layer();
    Vector2i position_before = combat->player_actor->position;
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = KEY_RIGHT;
    event->physical_keycode = KEY_RIGHT;
    event->pressed = true;
    scene->_unhandled_input(event);
    assert_eq(combat->player_actor->position, position_before + Vector2i::RIGHT);
    assert_eq(
        actor_layer->get_cell_source_id(position_before), -1,
        "alte Spielerposition darf nach der Bewegung keine Akteurgrafik mehr zeigen"_s);
    assert_true(
        actor_layer->get_cell_source_id(combat->player_actor->position) >= 0, "neue Spielerposition muss eine Akteurgrafik zeigen"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Nutzerkorrektur (Live-VICE-Referenzscreenshot): eine Flucht zeigt zuerst
// die Fluchtrichtung mit Dreieck (wie eine erfolgreiche Bewegung), dann
// eine Leerzeile, "-- DU FLIEHST --" in Standardfarbe, eine weitere
// Leerzeile, die Strafmeldung in Gelb (RGB 255,255,70), abschliessend eine
// Leerzeile vor der naechsten Cursor-Zeile.
void TestCombatFieldController::test_escape_shows_direction_then_yellow_penalty_sequence() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s));
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    // Nordrand des 11x11-Kampffelds -- ein weiterer Schritt nach Norden
    // ueberschreitet den Rand und loest die garantierte Flucht aus (siehe
    // CombatEscapeService.is_escape_move()), unabhaengig vom Terrain an
    // dieser Position selbst.
    combat->player_actor->position = Vector2i(5, 0);
    TypedArray<Vector2i> standing;
    for (Ref<CombatActorState> enemy : combat->enemy_actors) {
        if (enemy->is_visible) {
            standing.append(enemy->position);
        }
    }
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = KEY_UP;
    event->physical_keycode = KEY_UP;
    event->pressed = true;
    scene->_unhandled_input(event);
    assert_true(combat->escaped);
    // Nr. 534: Z. 150 nimmt nur die Figur vom Feld, die Gegner stehen noch da,
    // und das Kampffeld bleibt, bis der Fluchtklang verklungen ist.
    assert_eq(scene->_actor_layer->get_used_cells().size(), standing.size());
    for (Vector2i cell : standing) {
        assert_true(scene->_actor_layer->get_cell_source_id(cell) >= 0, "Gegner auf %s"_s % array({cell}));
    }
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    if (audio != nullptr) {
        double flight_seconds = audio->get_event_chain_seconds(array_of<String>({"world_combat_player_flees"_s}));
        assert_true(flight_seconds > 0.2, "war %f"_s % flight_seconds);
        assert_true(scene->_remaining_turn_seconds() > flight_seconds - 0.2, "Rest %f"_s % scene->_remaining_turn_seconds());
    }
    Ref<IngameScreen> ingame_screen = scene->get_ingame_screen();
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(ingame_screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    // Z. 151 und Z. 537 schieben ZWEI Leerzeilen unter "ABGEZOGEN!" (Nr. 429).
    assert_eq(lines[lines.size() - 2], ""_s);
    Int last = lines.size() - 2;
    // Von unten: [frische Cursor-Zeile, zwei Leerzeilen, "ABGEZOGEN!", "DIR n PUNKTE",
    // "FEIGHEIT WERDEN", "FÜR DEINE", Leerzeile, "-- DU FLIEHST --", Leerzeile, "▶NORDEN"].
    assert_eq(lines[last - 1], ""_s);
    assert_eq(lines[last - 2], "ABGEZOGEN!"_s);
    assert_true(lines[last - 3].begins_with("DIR "_s));
    assert_eq(lines[last - 4], "FEIGHEIT WERDEN"_s);
    assert_eq(lines[last - 5], "FÜR DEINE"_s);
    assert_eq(lines[last - 6], ""_s);
    assert_eq(lines[last - 7], "-- DU FLIEHST --"_s);
    assert_eq(lines[last - 8], ""_s);
    assert_eq(lines[last - 9], IngameScreen::MOVEMENT_CURSOR + "NORDEN"_s);
    for (Int offset : array_of<Int>({2, 3, 4, 5})) {
        assert_eq(label->line_colors[last - offset], IngameScreen::FLEE_PENALTY_COLOR(), "Zeile %d muss gelb sein"_s % (last - offset));
    }
    assert_eq(label->line_colors[last - 7], IngameScreen::DEFAULT_MESSAGE_COLOR, "'-- DU FLIEHST --' bleibt Standardfarbe"_s);
    assert_eq(label->line_colors[last - 9], IngameScreen::DEFAULT_MESSAGE_COLOR, "Richtungszeile bleibt Standardfarbe"_s);
    scene->queue_free();
    _cleanup_created_state();
}

void TestCombatFieldController::test_debug_overlay_hidden_initially_and_f3_toggles_it() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    assert_false(scene->get_ingame_screen()->is_debug_visible(), "DebugOverlay muss anfangs verborgen sein"_s);
    Ref<InputEventKey> f3_event = make<InputEventKey>();
    f3_event->physical_keycode = KEY_F3;
    f3_event->pressed = true;
    scene->_unhandled_input(f3_event);
    assert_true(scene->get_ingame_screen()->is_debug_visible(), "F3 muss das DebugOverlay einblenden"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Aufgabenstufe 2: Bewegungstasten bewegen den Spieler jetzt tatsaechlich
// (siehe docs/combat_turn_system_analysis.md Abschnitt 2) -- die
// detaillierte Bewegungslogik wird in tests/test_combat_movement.gd
// geprueft, hier nur die End-zu-End-Verdrahtung ueber die Szene.
void TestCombatFieldController::test_movement_key_moves_player_and_consumes_action() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    // Bruecken-Vorlage statt generischem world_viewport-Pfad: feste, bekannte
    // Kachelverteilung (siehe docs/combat_turn_system_analysis.md Abschnitt
    // 11/CombatMapLoader) -- macht die Zielzelle deterministisch begehbar,
    // ohne von den tatsaechlichen Weltkartendaten an (58,84) abzuhaengen.
    state->begin_encounter(_make_encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s));
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    Vector2i position_before = combat->player_actor->position;
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = KEY_RIGHT;
    event->physical_keycode = KEY_RIGHT;
    event->pressed = true;
    scene->_unhandled_input(event);
    assert_eq(combat->player_actor->position, position_before + Vector2i::RIGHT);
    assert_true(combat->action_consumed);
    scene->queue_free();
    _cleanup_created_state();
}

// Unbekannte/nicht gebundene Tasten (weder Bewegung, Warten noch Angriff --
// siehe ATTACK_KEYCODE=KEY_A) duerfen den Kampfzustand nicht veraendern.
// KORRIGIERT 2026-08-12: dieser Test verlangte frueher, dass eine unbekannte
// Taste keine Runde verbraucht. Z. 86 lautet aber
// `PRINT"WIE BITTE..?":GOTO153`, und Z. 153 ist der Gegnerzug -- byteweise
// belegt in docs/combat_turn_head_analysis.md Abschnitt 4. Bewegen darf sie
// den Spieler weiterhin nicht.
void TestCombatFieldController::test_unbound_keys_consume_a_round_without_moving_the_player() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    Int round_before = combat->round_number;
    Vector2i position_before = combat->player_actor->position;
    for (Int keycode : array_of<Int>({KEY_Q, KEY_X})) {
        Ref<InputEventKey> event = make<InputEventKey>();
        event->physical_keycode = keycode;
        event->pressed = true;
        scene->_unhandled_input(event);
    }
    assert_true(state->has_active_combat(), "unbekannte Tasten duerfen den Kampf nicht beenden"_s);
    assert_eq(combat->round_number, round_before + 2, "jede unbekannte Taste zieht eine Runde (Z. 86 -> 153)"_s);
    assert_eq(combat->player_actor->position, position_before, "unbekannte Tasten duerfen den Spieler nicht bewegen"_s);
    scene->queue_free();
    _cleanup_created_state();
}

void TestCombatFieldController::test_debug_return_restores_world_position_and_clears_both_states() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    assert_true(state->has_active_combat());
    scene->perform_debug_return();
    assert_false(state->has_pending_encounter());
    assert_false(state->has_active_combat(), "Debug-Ruecksprung muss beide Zustaende gemeinsam bereinigen"_s);
    assert_eq(state->player_map_position, Vector2i(58, 84));
    assert_true(scene->is_transitioning_to_overworld());
    scene->queue_free();
    _cleanup_created_state();
}

void TestCombatFieldController::test_debug_return_without_pending_encounter_is_safe() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<CombatFieldController> scene = _load_combat_field();
    scene->perform_debug_return();
    assert_false(state->has_pending_encounter());
    assert_false(state->has_active_combat());
    scene->queue_free();
    _cleanup_created_state();
}

// Aufgabenstufe 3, siehe docs/combat_ranged_analysis.md Abschnitt 3: keine
// eigene Fernkampftaste -- dieselbe Angriffstaste + Richtung wie Nahkampf,
// die ausgeruestete Waffe entscheidet automatisch ueber den Aktionstyp.
void TestCombatFieldController::_attack_direction(Ref<CombatFieldController> scene, Int direction_keycode) {
    Ref<InputEventKey> attack_event = make<InputEventKey>();
    attack_event->physical_keycode = KEY_A;
    attack_event->pressed = true;
    scene->_unhandled_input(attack_event);
    Ref<InputEventKey> direction_event = make<InputEventKey>();
    direction_event->keycode = direction_keycode;
    direction_event->physical_keycode = direction_keycode;
    direction_event->pressed = true;
    scene->_unhandled_input(direction_event);
}

// Ein Nahkampfangriff kann einen zwei Felder entfernten Gegner nicht
// treffen (Reichweite 1) -- eine ausgeruestete Fernkampfwaffe hingegen
// schon. Belegt End-zu-End, dass die Waffe (nicht eine separate Taste)
// ueber den Aktionstyp entscheidet.
void TestCombatFieldController::test_ranged_weapon_equipped_hits_enemy_two_cells_away_via_attack_key() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->equipped_weapon_id = 12;  // KURZBOGEN
    state->character->attack = 20;
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s));
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i(2, 0);
    combat->enemy_actors[0]->metadata.set("parry_stat"_s, 0);
    combat->enemy_actors[0]->current_vitality = 50;
    combat->enemy_actors[0]->vitality_max = 50;
    _attack_direction(scene, KEY_RIGHT);
    assert_true(
        combat->enemy_actors[0]->current_vitality < 50,
        "ausgeruestete Fernkampfwaffe muss auf Distanz 2 treffen (Nahkampf haette DANEBEN! ergeben)"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Gegenprobe: mit der unbewaffneten Standardausruestung (Haende) bleibt
// derselbe entfernte Gegner unerreichbar -- bestaetigt, dass der obige
// Test tatsaechlich Fernkampf und nicht zufaellig Nahkampf pruefte.
void TestCombatFieldController::test_unarmed_character_cannot_hit_enemy_two_cells_away() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->attack = 20;
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s));
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i(2, 0);
    combat->enemy_actors[0]->current_vitality = 50;
    combat->enemy_actors[0]->vitality_max = 50;
    _attack_direction(scene, KEY_RIGHT);
    assert_eq(
        combat->enemy_actors[0]->current_vitality, 50, "unbewaffneter Nahkampf darf einen zwei Felder entfernten Gegner nicht treffen"_s);
    scene->queue_free();
    _cleanup_created_state();
}

void TestCombatFieldController::test_debug_return_twice_does_not_trigger_second_transition_attempt() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    scene->perform_debug_return();
    assert_true(scene->is_transitioning_to_overworld());
    scene->perform_debug_return();
    assert_false(state->has_pending_encounter());
    assert_false(state->has_active_combat());
    scene->queue_free();
    _cleanup_created_state();
}

// Aufgabenstufe 3, siehe docs/combat_magic_analysis.md Abschnitt 2: "Z"
// (Zauber) + Buchstabe (A-P), bei Richtungszaubern zusaetzlich eine
// Kardinalrichtung -- identischer zweistufiger Ablauf wie beim Angriff.
void TestCombatFieldController::_cast_spell_via_input(Ref<CombatFieldController> scene, Int letter_keycode, Int direction_keycode) {
    Ref<InputEventKey> spell_menu_event = make<InputEventKey>();
    spell_menu_event->physical_keycode = KEY_Z;
    spell_menu_event->pressed = true;
    scene->_unhandled_input(spell_menu_event);
    Ref<InputEventKey> letter_event = make<InputEventKey>();
    letter_event->physical_keycode = letter_keycode;
    letter_event->pressed = true;
    scene->_unhandled_input(letter_event);
    if (direction_keycode != -1) {
        // Die Richtung wird erst hinter dem Zauberklang gelesen (Nr. 427).
        scene->_attack_animation_running = false;
        Ref<InputEventKey> direction_event = make<InputEventKey>();
        direction_event->keycode = direction_keycode;
        direction_event->physical_keycode = direction_keycode;
        direction_event->pressed = true;
        scene->_unhandled_input(direction_event);
    }
}

void TestCombatFieldController::test_casting_known_directional_spell_via_z_key_hits_enemy() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->charisma = 20;
    state->character->attack = 20;
    state->debug_grant_spell(9);  // DONNERKEIL, Buchstabe I
    _grant_magic_ingredients(state->character);
    state->debug_set_astral_energy(20, 20);
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s));
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i(2, 0);
    combat->enemy_actors[0]->metadata.set("parry_stat"_s, 0);
    combat->enemy_actors[0]->metadata.set("armor"_s, 0);
    combat->enemy_actors[0]->current_vitality = 50;
    combat->enemy_actors[0]->vitality_max = 50;
    _cast_spell_via_input(scene, KEY_I, KEY_RIGHT);  // I = 9. Buchstabe = DONNERKEIL
    assert_eq(combat->enemy_actors[0]->current_vitality, 50 - 13, "DONNERKEIL muss 13 festen Schaden verursachen"_s);
    assert_eq(state->character->astral_energy, 20 - 5);
    scene->queue_free();
    _cleanup_created_state();
}

void TestCombatFieldController::test_casting_known_self_spell_via_z_key_needs_no_direction() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->charisma = 20;
    state->debug_grant_spell(3);  // SCHUTZSCHILD, Buchstabe C
    _grant_magic_ingredients(state->character);
    state->debug_set_astral_energy(20, 20);
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s));
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    _cast_spell_via_input(scene, KEY_C);
    assert_true(state->character->active_effects.has("S"_s));
    assert_eq(combat->round_number, 1, "Selbstzauber verbraucht die Aktion ohne Richtungswahl"_s);
    scene->queue_free();
    _cleanup_created_state();
}

void TestCombatFieldController::test_unknown_letter_while_selecting_spell_shows_keiner_and_consumes_turn() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s));
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    Ref<InputEventKey> spell_menu_event = make<InputEventKey>();
    spell_menu_event->physical_keycode = KEY_Z;
    spell_menu_event->pressed = true;
    scene->_unhandled_input(spell_menu_event);
    Ref<InputEventKey> invalid_letter = make<InputEventKey>();
    invalid_letter->physical_keycode = KEY_ENTER;  // kein Buchstabe A-P
    invalid_letter->pressed = true;
    scene->_unhandled_input(invalid_letter);
    assert_eq(combat->round_number, 1, "auch eine ungueltige Zauberwahl verbraucht die Aktion"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// --- Waffenwechsel im Kampf (Taste W, Nutzerhinweis 2026-08-05, Live-VICE-
// Pixelvergleich) ---

void TestCombatFieldController::_press_combat_key(Ref<CombatFieldController> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    scene->_unhandled_input(event);
}

void TestCombatFieldController::test_w_key_shows_waffe_benutzen_prompt_in_yellow() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s));
    Ref<CombatFieldController> scene = _load_combat_field();
    _press_combat_key(scene, KEY_W);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    // Waehrend auf die Eingabe gewartet wird, haengt _trim_and_redraw_message_log()
    // das blinkende Cursor-Folgezeichen (IngameScreen.CURSOR_FOLLOWUP_GLYPH,
    // ein unsichtbares Sonderglyph) an die angezeigte Zeile an -- ein exakter
    // Textvergleich auf "-WELCHE? (A-S) " allein trifft daher hier nie zu,
    // siehe begins_with() statt find().
    Int prompt_index = -1;
    for (Int i = 0, i_end = lines.size(); i < i_end; ++i) {
        if (lines[i].begins_with("-WELCHE? (A-S) "_s)) {
            prompt_index = i;
            break;
        }
    }
    assert_true(prompt_index >= 0, "Prompt-Zeile muss den originalgetreuen trailing Space behalten"_s);
    assert_eq(label->line_colors[prompt_index], IngameScreen::PROMPT_COLOR());
    // Original-Muster (Live-VICE-Pixelvergleich 2026-08-05): "WAFFE BENUTZEN"
    // haengt an die bereits stehende Cursor-Zeile an (append_movement_result(),
    // ergibt "▶WAFFE BENUTZEN"), steht also NICHT allein in der Zeile.
    Int header_index = lines.find("▶WAFFE BENUTZEN"_s);
    assert_true(header_index >= 0);
    assert_eq(label->line_colors[header_index], IngameScreen::DEFAULT_MESSAGE_COLOR);
    scene->queue_free();
    _cleanup_created_state();
}

// Buchstabe "A" = Waffenindex 0 = HÄNDE, immer verfuegbar (kein Besitz-
// Erfordernis, siehe EquipmentService.equip_weapon()-Klassendoku) --
// deterministisch unabhaengig vom Startinventar testbar.
void TestCombatFieldController::test_w_then_a_equips_haende_and_shows_pink_confirmation() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->equipped_weapon_id = 12;  // KURZBOGEN, damit ein echter Wechsel stattfindet
    state->character->dexterity = 20;           // begin_new_game()-Uebergangscharakter hat GE=0, unter jeder Waffenschwelle
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s));
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    Int round_before = combat->round_number;
    _press_combat_key(scene, KEY_W);
    _press_combat_key(scene, KEY_A);
    assert_eq(state->character->equipped_weapon_id, 0, "HÄNDE muessen ausgeruestet sein"_s);
    // KORRIGIERT 2026-08-12: hier stand "Waffenwechsel verbraucht im Original
    // keinen Kampfzug". Z. 82 lautet `IFU$="W"THENGOSUB232:GOTO153`; GOSUB232
    // endet auf RETURN, der Ruecksprung landet auf demselben GOTO153, und
    // Z. 153 ist der Gegnerzug. Siehe docs/combat_turn_head_analysis.md
    // Abschnitt 4. Der Tastendruck `W` selbst oeffnet nur das Menue -- die
    // Runde faellt erst mit der Buchstabenwahl an, deshalb genau eine.
    assert_eq(combat->round_number, round_before + 1, "Waffenwechsel kostet eine volle Runde (Z. 82 -> 153)"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    Int prompt_index = lines.find("-WELCHE? (A-S) A"_s);
    assert_true(prompt_index >= 0, "Buchstabe muss an die Prompt-Zeile angehaengt werden"_s);
    assert_eq(label->line_colors[prompt_index], IngameScreen::PROMPT_COLOR());
    // Der Name kommt aus dem Katalog, nicht aus einem Literal -- seit der
    // Namenskorrektur (docs/port_vs_original_deviations.md Nr. 47) steht
    // dort die Originalschreibweise mit Umlaut.
    Int weapon_index = lines.find(EquipmentCatalog::get_weapon(0)->item_name);
    assert_true(weapon_index >= 0);
    assert_eq(label->line_colors[weapon_index], IngameScreen::BLOCKED_MESSAGE_COLOR());
    Int bereit_index = lines.find("BEREIT."_s);
    assert_true(bereit_index >= 0);
    assert_eq(label->line_colors[bereit_index], IngameScreen::BLOCKED_MESSAGE_COLOR());
    scene->queue_free();
    _cleanup_created_state();
}

void TestCombatFieldController::test_w_then_unowned_weapon_letter_shows_rejection_and_keeps_current_weapon() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->equipped_weapon_id = 0;
    state->character->owned_weapon_ids = array_of<Int>({
        0  // nur HAENDE besessen
    });
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s));
    Ref<CombatFieldController> scene = _load_combat_field();
    _press_combat_key(scene, KEY_W);
    _press_combat_key(scene, KEY_F);  // Index 5 = SCHWERT, nicht besessen
    assert_eq(state->character->equipped_weapon_id, 0, "kein Wechsel bei nicht besessener Waffe"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    assert_contains(label->text.replace("\n"_s, ""_s), "HAST DU NICHT!"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// --- Farbige Original-Meldungen (Nutzerhinweis 2026-08-05, Live-VICE-
// Pixelvergleich: "-RICHTUNG?" gelb, die angehaengte Kurzform der Richtung
// selbst weiss, "DANEBEN!" pink. Korrektur (erneuter, praeziserer
// Pixelabgleich derselben Sitzung): "<GEGNER> HAT PARIERT." ist NICHT
// violett, sondern komplett pink -- wie "<GEGNER> IST"/"GETÖTET!"/...
// "PUNKTE." (siehe IngameScreen.PARRY_MESSAGE_COLOR-Korrekturkommentar,
// CombatFieldController._result_message_color()). "DU PARIERST." (Spieler
// pariert) bleibt unveraendert violett, siehe test_ingame_screen.gd.) ---

void TestCombatFieldController::test_attack_direction_prompt_shows_abbreviated_direction_in_yellow() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->attack = 20;
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s));
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i::RIGHT;
    combat->enemy_actors[0]->metadata.set("parry_stat"_s, 0);
    _attack_direction(scene, KEY_RIGHT);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    Int richtung_index = lines.find("-RICHTUNG? OST"_s);
    assert_true(richtung_index >= 0, "abgekuerzte Richtung 'OST' (nicht 'OSTEN') muss angehaengt werden"_s);
    assert_eq(label->line_colors[richtung_index], IngameScreen::PROMPT_COLOR());
    scene->queue_free();
    _cleanup_created_state();
}

void TestCombatFieldController::test_missed_attack_shows_daneben_in_pink() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->attack = 0;  // garantierter Fehlschlag
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s));
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    // Kein Gegner im Zielfeld -> "DANEBEN!" (leeres Zielfeld, unabhaengig
    // vom Trefferwurf, siehe CombatState._apply_attack_action()).
    combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i(0, 5);
    _attack_direction(scene, KEY_RIGHT);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    Int daneben_index = lines.find("DANEBEN!"_s);
    assert_true(daneben_index >= 0);
    assert_eq(label->line_colors[daneben_index], IngameScreen::MISS_MESSAGE_COLOR());
    scene->queue_free();
    _cleanup_created_state();
}

void TestCombatFieldController::test_parried_attack_shows_hat_pariert_in_pink() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->attack = 20;
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s));
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i::RIGHT;
    combat->enemy_actors[0]->metadata.set("parry_stat"_s, 20);  // garantierte Parade
    _attack_direction(scene, KEY_RIGHT);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    Int pariert_index = lines.find("HAT PARIERT."_s);
    assert_true(pariert_index >= 0);
    assert_eq(label->line_colors[pariert_index], IngameScreen::MISS_MESSAGE_COLOR());
    // Die vorangestellte Gegnernamenzeile ("TROLL", siehe combat_name-
    // Override fuer Brueckentrolle) ist Teil desselben Meldungsblocks und
    // erhaelt dieselbe Farbe (Live-VICE-Pixelvergleich 2026-08-05).
    Int name_index = lines.find("TROLL"_s);
    assert_true(name_index >= 0);
    assert_eq(label->line_colors[name_index], IngameScreen::MISS_MESSAGE_COLOR());
    scene->queue_free();
    _cleanup_created_state();
}

void TestCombatFieldController::test_killed_enemy_shows_getoetet_and_punkte_in_pink_with_blank_lines() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->attack = 20;
    state->character->strength = 99;
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s));
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i::RIGHT;
    combat->enemy_actors[0]->metadata.set("parry_stat"_s, 0);
    combat->enemy_actors[0]->current_vitality = 1;
    _attack_direction(scene, KEY_RIGHT);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    Int name_index = lines.find("TROLL IST"_s);
    assert_true(name_index >= 0);
    assert_eq(label->line_colors[name_index], IngameScreen::MISS_MESSAGE_COLOR());
    Int getoetet_index = lines.find("GETÖTET!"_s);
    assert_true(getoetet_index >= 0);
    assert_eq(label->line_colors[getoetet_index], IngameScreen::MISS_MESSAGE_COLOR());
    // Leerzeile zwischen "GETÖTET!" und "DU ERHÄLST" (Live-VICE-Pixelvergleich).
    assert_eq(lines[getoetet_index + 1], ""_s);
    Int erhaeltst_index = lines.find("DU ERHÄLST"_s);
    assert_true(erhaeltst_index >= 0);
    assert_eq(erhaeltst_index, getoetet_index + 2);
    assert_eq(label->line_colors[erhaeltst_index], IngameScreen::MISS_MESSAGE_COLOR());
    Int punkte_index = erhaeltst_index + 1;
    assert_true(lines[punkte_index].ends_with("PUNKTE."_s));
    assert_eq(label->line_colors[punkte_index], IngameScreen::MISS_MESSAGE_COLOR());
    // Abschliessende Leerzeile vor dem naechsten Eingabe-Cursor.
    assert_eq(lines[punkte_index + 1], ""_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Abweichung Nr. 261 (Ablaufvergleich 2026-09-05): der Eingabe-Cursor ist im
// Original der Zugkopf Z. 73, und der wird nach dem Todesstoss des LETZTEN
// Gegners nie erreicht -- Z. 153 faellt ueber die Siegpruefung Z. 156 direkt
// nach Z. 157. Zwischen "<n> PUNKTE." und "----- SIEG -----" steht genau EINE
// Leerzeile, keine Cursorzeile. Beide Auflagen sind hier zeichengleich.
void TestCombatFieldController::test_the_last_kill_shows_no_cursor_line_before_the_victory_line() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->attack = 20;
    state->character->strength = 99;
    state->player_map_position = Vector2i(58, 84);
    Ref<WorldEncounterData> encounter = _make_encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s);
    encounter->enemy_count = 1;
    state->begin_encounter(encounter);
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    assert_eq(combat->enemy_actors.size(), 1);
    combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i::RIGHT;
    combat->enemy_actors[0]->metadata.set("parry_stat"_s, 0);
    combat->enemy_actors[0]->current_vitality = 1;
    _attack_direction(scene, KEY_RIGHT);
    assert_true(combat->combat_finished);
    assert_true(combat->victory);
    // Der Rohpuffer, nicht label.text: die LETZTE Zeile bekommt beim Zeichnen
    // das Cursor-Folgezeichen angehaengt (siehe _trim_and_redraw_message_log()).
    Array lines = scene->get_ingame_screen()->_message_lines;
    Int victory_index = lines.find("----- SIEG -----"_s);
    assert_true(victory_index >= 0, "Siegzeile fehlt"_s);
    Int punkte_index = -1;
    for (Int i = 0, i_end = victory_index; i < i_end; ++i) {
        if (truthy(invoke(lines[i], "ends_with"_s, "PUNKTE."_s))) {
            punkte_index = i;
        }
    }
    assert_true(punkte_index >= 0, "Erfahrungszeile fehlt"_s);
    // Genau eine Leerzeile dazwischen -- und keine Cursorzeile.
    assert_eq(victory_index, punkte_index + 2);
    assert_eq(lines[punkte_index + 1], ""_s);
    for (Int i = punkte_index, i_end = victory_index; i < i_end; ++i) {
        assert_true(
            !truthy(invoke(lines[i], "begins_with"_s, IngameScreen::MOVEMENT_CURSOR)),
            "Zwischen Erfahrungszeile und Siegzeile steht eine Cursorzeile: %s"_s % lines[i]);
    }
    scene->queue_free();
    _cleanup_created_state();
}

// Gegenprobe zu Nr. 261: laeuft der Kampf nach dem Todesstoss weiter, gehoert
// der Zugkopf-Cursor (Z. 73) sehr wohl hinter den Block.
void TestCombatFieldController::test_a_kill_that_leaves_enemies_still_shows_the_next_turn_cursor() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->attack = 20;
    state->character->strength = 99;
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s));
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    assert_true(combat->enemy_actors.size() >= 2);
    combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i::RIGHT;
    combat->enemy_actors[0]->metadata.set("parry_stat"_s, 0);
    combat->enemy_actors[0]->current_vitality = 1;
    _attack_direction(scene, KEY_RIGHT);
    assert_true(!combat->combat_finished);
    Array lines = scene->get_ingame_screen()->_message_lines;
    assert_eq(
        to_string(lines[lines.size() - 1]), IngameScreen::MOVEMENT_CURSOR,
        "Der Zugkopf-Cursor fehlt nach einem Todesstoss mitten im Kampf"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Abweichung Nr. 263: die Pausetaste (Z. 85) muss auch auf einem deutschen
// Layout ankommen. Dort liegt `-`/`_` an der US-Position von `/`, waehrend
// an der US-Minusposition das `ß` sitzt -- die reine `physical_keycode`-
// Abfrage war auf der Zieltastatur nicht erreichbar.
void TestCombatFieldController::test_the_german_minus_key_pauses_the_combat() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    assert_true(!scene->is_paused());
    Ref<InputEventKey> event = make<InputEventKey>();
    event->physical_keycode = KEY_SLASH;
    event->keycode = KEY_MINUS;
    event->unicode = 95;
    event->pressed = true;
    scene->_unhandled_input(event);
    assert_true(scene->is_paused(), "die deutsche Minustaste pausiert den Kampf nicht"_s);
    Array lines = scene->get_ingame_screen()->_message_lines;
    assert_true(lines.has(PauseBannerSequence::BANNER_TEXT), "die Pausenanzeige fehlt: %s"_s % str(lines));
    scene->queue_free();
    _cleanup_created_state();
}

// Gegenprobe zu Nr. 263: die Leertaste bleibt das WARTEN aus Z. 80
// (`IFU$=" "THENZ=666:GOTO74`) und pausiert NICHT.
void TestCombatFieldController::test_the_space_key_waits_and_does_not_pause() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<InputEventKey> event = make<InputEventKey>();
    event->physical_keycode = KEY_SPACE;
    event->keycode = KEY_SPACE;
    event->unicode = 32;
    event->pressed = true;
    scene->_unhandled_input(event);
    assert_true(!scene->is_paused(), "die Leertaste pausiert statt zu warten"_s);
    Array lines = scene->get_ingame_screen()->_message_lines;
    bool found = false;
    for (Variant line : lines) {
        if (to_string(line).contains("WARTEN..."_s)) {
            found = true;
        }
    }
    assert_true(found, "die Leertaste erzeugt kein WARTEN...: %s"_s % str(lines));
    scene->queue_free();
    _cleanup_created_state();
}

// --- Inventur im Kampf (Z. 84 GOSUB540 -> GOTO153) ---

void TestCombatFieldController::test_i_key_opens_the_inventory_overview_without_ending_the_turn() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    Int round_before = combat->round_number;
    _press_combat_key(scene, KEY_I);
    Ref<InventoryOverviewMenu> menu = scene->get_inventory_overview_menu();
    assert_true(menu != nullptr && menu->is_open, "Taste I muss die Inventur oeffnen"_s);
    assert_eq(
        combat->round_number, round_before,
        "Z. 541-566 haengen zwischen den Seiten in WAIT198,1 -- der Zug faellt erst beim Schliessen an"_s);
    scene->queue_free();
    _cleanup_created_state();
}

void TestCombatFieldController::test_closing_the_inventory_costs_exactly_one_round() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    Int round_before = combat->round_number;
    _press_combat_key(scene, KEY_I);
    Ref<InventoryOverviewMenu> menu = scene->get_inventory_overview_menu();
    assert_true(menu->is_open);
    // Jede Taste blaettert eine Seite weiter; nach der letzten schliesst sie.
    Int guard = 0;
    while (menu->is_open && guard < 20) {
        _press_combat_key(scene, KEY_SPACE);
        guard += 1;
    }
    assert_true(guard < 20, "die Inventur muss sich durchblaettern lassen"_s);
    assert_true(guard > 1, "die Inventur hat mehrere Seiten"_s);
    assert_false(menu->is_open, "nach der letzten Seite schliesst dieselbe Taste die Anzeige"_s);
    assert_eq(
        combat->round_number, round_before + 1,
        "Z. 566 -> 475 -> 466 -> 470 RETURN landet auf dem GOTO153 der Zeile 84: genau eine Runde"_s);
    scene->queue_free();
    _cleanup_created_state();
}

void TestCombatFieldController::test_inventory_paging_keys_never_reach_the_combat_loop() {
    // Waehrend der Anzeige darf keine Blaettertaste als Kampfbefehl wirken --
    // im Original wartet Z. 541-566 in einer eigenen Schleife.
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    Vector2i position_before = combat->player_actor->position;
    _press_combat_key(scene, KEY_I);
    // KEY_A waere sonst der Angriffsbefehl, KEY_UP eine Bewegung.
    _press_combat_key(scene, KEY_A);
    _press_combat_key(scene, KEY_UP);
    assert_eq(combat->player_actor->position, position_before, "Blaettern darf den Spieler nicht bewegen"_s);
    assert_eq(combat->round_number, 0, "solange die Inventur offen ist, laeuft kein Kampfzug"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// --- Mengenabfrage der WUNDERHEILUNG (Z. 314-318) ---

// Z. 316 `IFU$=CHR$(20)THENPRINTLEFT$("{9D}{9D}",I);:GOTO315` springt auf
// Z. 315 `PRINT"{1F}000{9D}{9D}{9D}";:J=0:FORI=0TO2` zurueck. Das setzt die
// Summe auf null UND die Ziffernschleife auf ihren Anfang -- die Ruecktaste
// verwirft also die ganze Zahl, nicht nur die letzte Ziffer. Dieser Port hat
// bis 2026-08-16 einzeln geloescht.
void TestCombatFieldController::test_backspace_clears_the_whole_heal_amount() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    scene->_awaiting_heal_amount = true;
    scene->_heal_amount_buffer = "12"_s;
    _press_combat_key_direct_heal(scene, KEY_BACKSPACE);
    assert_eq(scene->_heal_amount_buffer, ""_s, "die Ruecktaste raeumt das ganze Feld"_s);
    assert_true(scene->_awaiting_heal_amount, "die Abfrage laeuft weiter, sie beginnt nur von vorn"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Z. 315/318: die Nullen stehen schon da und werden von LINKS ueberschrieben
// -- nach der ersten Ziffer zeigt das Feld `700`, passend zur Gewichtung
// `10^(2-I)` aus Z. 318.
void TestCombatFieldController::test_heal_amount_field_fills_from_the_left() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    assert_eq(scene->_format_heal_amount(""_s), "000"_s);
    assert_eq(scene->_format_heal_amount("7"_s), "700"_s);
    assert_eq(scene->_format_heal_amount("71"_s), "710"_s);
    assert_eq(scene->_format_heal_amount("712"_s), "712"_s);
    scene->queue_free();
    _cleanup_created_state();
}

void TestCombatFieldController::_press_combat_key_direct_heal(Ref<CombatFieldController> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    scene->_handle_heal_amount_input(event);
}

// Bringt den Kampf bis zur offenen Schildfrage und liefert die Szene.
Ref<CombatFieldController> TestCombatFieldController::_combat_at_shield_prompt() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    Ref<CharacterData> character = state->character;
    character->dexterity = 99;
    state->debug_grant_item(EquipmentService::SLOT_WEAPON, SHIELD_SPELL_WING_INDEX);
    for (Ref<ShieldData> shield : EquipmentCatalog::get_all_shields()) {
        state->debug_grant_item(EquipmentService::SLOT_SHIELD, shield->index);
    }
    state->begin_encounter(_make_encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s));
    Ref<CombatFieldController> scene = _load_combat_field();
    _press_combat_key(scene, KEY_W);
    _press_combat_key(scene, KEY_S);  // Buchstabe S = Index 18
    return scene;
}

String TestCombatFieldController::_combat_message_text(Ref<CombatFieldController> scene) {
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    return label != nullptr ? label->text : ""_s;
}

// Z. 240: die Frage steht nach "BEREIT." -- und der Zug ist noch nicht
// verbraucht, weil Z. 82 erst nach dem RETURN auf Z. 153 springt.
void TestCombatFieldController::test_the_spell_wing_opens_the_shield_question_in_combat() {
    Ref<CombatFieldController> scene = _combat_at_shield_prompt();
    Ref<CombatState> combat = scene->_get_active_combat();
    assert_true(scene->is_shield_prompt_open(), "Z. 240 muss auch im Kampf fragen"_s);
    assert_true(_combat_message_text(scene).contains("-SCHILD? (J/N) "_s));
    assert_eq(
        _game_state()->character->equipped_shield_id, EquipmentCatalog::NO_SHIELD_INDEX,
        "Z. 238 hat den Schild abgelegt, Z. 244 ist noch nicht erreicht"_s);
    assert_true(
        combat != nullptr && combat->phase == CombatState::Phase::PLAYER_TURN, "der Zug haengt am RETURN, nicht an der Waffenwahl"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Z. 241 "N": kein Schild, und danach kostet Z. 82 die Runde.
void TestCombatFieldController::test_answering_no_in_combat_keeps_the_shield_off() {
    Ref<CombatFieldController> scene = _combat_at_shield_prompt();
    _press_combat_key(scene, KEY_N);
    assert_false(scene->is_shield_prompt_open());
    assert_eq(_game_state()->character->equipped_shield_id, EquipmentCatalog::NO_SHIELD_INDEX);
    assert_false(_combat_message_text(scene).contains("DU BENUTZT DEN"_s));
    scene->queue_free();
    _cleanup_created_state();
}

// Z. 242 "J": der grosse Schild kommt (Z. 244 vor Z. 245).
void TestCombatFieldController::test_answering_yes_in_combat_attaches_the_shield() {
    Ref<CombatFieldController> scene = _combat_at_shield_prompt();
    _press_combat_key(scene, KEY_J);
    assert_false(scene->is_shield_prompt_open());
    assert_eq(_game_state()->character->equipped_shield_id, SHIELD_LARGE_INDEX);
    assert_true(_combat_message_text(scene).contains("DU BENUTZT DEN"_s));
    scene->queue_free();
    _cleanup_created_state();
}

// Z. 243 `GOTO241` -- jede andere Taste wartet weiter. Insbesondere darf
// eine Richtungstaste hier keinen Angriff ausloesen.
void TestCombatFieldController::test_any_other_key_keeps_waiting_in_combat() {
    Ref<CombatFieldController> scene = _combat_at_shield_prompt();
    for (Int keycode : array_of<Int>({KEY_A, KEY_X, KEY_SPACE, KEY_5})) {
        _press_combat_key(scene, keycode);
        assert_true(scene->is_shield_prompt_open(), "Taste %d darf die Frage nicht beenden (Z. 243)"_s % keycode);
        assert_eq(_game_state()->character->equipped_shield_id, EquipmentCatalog::NO_SHIELD_INDEX);
    }
    _press_combat_key(scene, KEY_J);
    assert_false(scene->is_shield_prompt_open());
    assert_eq(_game_state()->character->equipped_shield_id, SHIELD_LARGE_INDEX);
    scene->queue_free();
    _cleanup_created_state();
}

// Gegenprobe: eine Einhandwaffe fragt nicht -- Z. 239 schickt sie direkt auf
// Z. 244, und der Wechsel kostet sofort seine Runde.
void TestCombatFieldController::test_a_one_handed_weapon_asks_nothing_in_combat() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->character->dexterity = 99;
    state->debug_grant_item(EquipmentService::SLOT_WEAPON, 5);
    for (Ref<ShieldData> shield : EquipmentCatalog::get_all_shields()) {
        state->debug_grant_item(EquipmentService::SLOT_SHIELD, shield->index);
    }
    state->begin_encounter(_make_encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s));
    Ref<CombatFieldController> scene = _load_combat_field();
    _press_combat_key(scene, KEY_W);
    _press_combat_key(scene, KEY_F);  // Buchstabe F = Index 5
    assert_false(scene->is_shield_prompt_open(), "Index 5 darf nicht fragen"_s);
    assert_eq(state->character->equipped_shield_id, SHIELD_LARGE_INDEX, "Z. 244 legt den grossen Schild sofort an"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// --- Nr. 260.6: die Schrittdauer der Geschossbahn ist einstellbar ---
//
// Gemessen ist sie inzwischen (90,4 ms Hinflug, 89,8 ms Rueckflug, CIA-2-
// Kaskadenzaehler im laufenden Original). Die **Vorgabe bleibt trotzdem
// 0,22 s**: 0,08 s -- fast genau der Originalwert -- hat der Auftraggeber
// am 2026-08-06 als zu schnell verworfen und die Entscheidung am
// 2026-09-11 nach der Messung bestaetigt.

void TestCombatFieldController::test_the_projectile_step_defaults_to_the_chosen_value_not_the_measured_one() {
    Ref<CombatFieldController> scene = _load_combat_field();
    assert_eq(scene->projectile_step_seconds, CombatFieldController::PROJECTILE_STEP_SECONDS, "ohne Projekteinstellung gilt die Vorgabe"_s);
    assert_eq(CombatFieldController::PROJECTILE_STEP_SECONDS, 0.22, "die Vorgabe ist eine Auftraggeberentscheidung, keine Messung"_s);
    assert_true(
        CombatFieldController::PROJECTILE_STEP_SECONDS > CombatFieldController::PROJECTILE_STEP_SECONDS_ORIGINAL,
        "die Vorgabe ist LANGSAMER als das gemessene Original -- bewusst"_s);
    scene->queue_free();
    _cleanup_created_state();
}

void TestCombatFieldController::test_a_project_setting_overrides_the_projectile_step() {
    String key = CombatFieldController::PROJECTILE_STEP_SETTING;
    bool had = ProjectSettings::has_setting(key);
    Variant before = had ? ProjectSettings::get_setting(key) : Variant();
    ProjectSettings::set_setting(key, CombatFieldController::PROJECTILE_STEP_SECONDS_ORIGINAL);
    Ref<CombatFieldController> scene = _load_combat_field();
    assert_eq(
        scene->projectile_step_seconds, CombatFieldController::PROJECTILE_STEP_SECONDS_ORIGINAL, "die Einstellung schlaegt die Vorgabe"_s);
    scene->queue_free();
    _cleanup_created_state();
    if (had) {
        ProjectSettings::set_setting(key, before);
    } else {
        ProjectSettings::clear(key);
    }
}

// Ein Wert <= 0 wuerde die Bahn ueberspringen statt sie zu beschleunigen --
// und Nr. 288 (waehrend der Bahn nimmt der Kampfbildschirm keine Taste an)
// haengt an ihrer Dauer. Deshalb wird er verworfen, nicht uebernommen.
void TestCombatFieldController::test_a_non_positive_setting_is_rejected() {
    String key = CombatFieldController::PROJECTILE_STEP_SETTING;
    bool had = ProjectSettings::has_setting(key);
    Variant before = had ? ProjectSettings::get_setting(key) : Variant();
    ProjectSettings::set_setting(key, 0.0);
    Ref<CombatFieldController> scene = _load_combat_field();
    assert_eq(
        scene->projectile_step_seconds, CombatFieldController::PROJECTILE_STEP_SECONDS, "0 wird verworfen, die Vorgabe bleibt stehen"_s);
    scene->queue_free();
    _cleanup_created_state();
    if (had) {
        ProjectSettings::set_setting(key, before);
    } else {
        ProjectSettings::clear(key);
    }
}

// **Das `B` verschwindet in dem Zugkopf, der die Betaeubung ablaufen
// laesst** -- `twna` Z. 279 macht beides in einer Zeile:
//
//     279 J=PEEK(49279):IFJTHENPOKE49279,J-1:IFJ=1THENPOKE1451,32
//
// **Dieser Test ist aus einem falschen Verdacht entstanden** (2026-09-12),
// und genau deshalb steht er hier: `CombatStatusEffectService.advance_stun()`
// laeuft im `CombatState.begin_player_turn()`, und der wird in
// `_perform_player_action()` **nach** beiden `character_updated`-Signalen
// gerufen -- das Panel haengt allein an diesem Signal, kein Polling. Der
// abgelaufene Zustand haette das `B` also einen Zug zu lang stehen lassen.
//
// **Er tut es nicht**, weil ein betaeubter Zug gar nicht bis zur
// Tastenauswertung kommt: die Sperre sitzt seit Nr. 230 am Rundenkopf
// (`resolve_stunned_turns()` -> `_build_pass_action()`), und der gesperrte
// Zug laeuft durch **dieselbe** `_perform_player_action()` -- dessen
// Signale tragen den Zustand nach dem Ablauf mit.
//
// Der Test haelt damit eine Kette fest, die an drei Stellen haengt
// (Zugkopf, Sperre, Signal). Wer eine davon umbaut -- etwa die Emits vor
// den Zugkopf zieht oder die Sperre aus dem Rundenkopf nimmt -- sieht es
// hier.
void TestCombatFieldController::test_the_stun_letter_disappears_in_the_turn_head_that_expires_it() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s));
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<DddPlayerStatusPanel> panel = scene->get_ingame_screen()->get_status_panel();
    Ref<DddBitmapLabel> condition_label = cast<DddBitmapLabel>(panel->get_node("ConditionLabel"_s));
    // Eine Runde Betaeubung: der Zugkopf des naechsten Zugs laesst sie
    // ablaufen (Z. 279 dekrementiert VOR der Sperrpruefung).
    CombatStatusEffectService::apply_player_stun(state->character, 1);
    state->character_updated.emit(state->character);
    assert_true(condition_label->text.contains("B"_s), "die Betaeubung muss erst einmal stehen"_s);
    // Ein ganzer Zug: WARTEN reicht -- Z. 279 haengt am Zugkopf, nicht an
    // der Aktion.
    _press_combat_key(scene, KEY_SPACE);
    assert_false(state->character->stunned, "der Zugkopf muss die Betaeubung ablaufen lassen (Z. 279)"_s);
    assert_false(
        condition_label->text.contains("B"_s), ("Z. 279 loescht die Zelle 1451 in demselben Zugkopf, der den Zaehler "_s
                                                + "auf 0 bringt -- das `B` darf den Zug nicht ueberleben. Zeile: \"%s\""_s)
                                                   % array({condition_label->text}));
    scene->queue_free();
    _cleanup_created_state();
}

static const ClassBinder<TestCombatFieldController> binder_TestCombatFieldController(
    "TestCombatFieldController", "res://tests/test_combat_field_controller.gd", [](ClassInfo& c) {
        c.test("test_shows_encounter_message_when_pending", &TestCombatFieldController::test_shows_encounter_message_when_pending);
        c.test(
            "test_binds_status_panel_so_player_name_and_level_are_visible",
            &TestCombatFieldController::test_binds_status_panel_so_player_name_and_level_are_visible);
        c.test("test_no_crash_without_pending_encounter", &TestCombatFieldController::test_no_crash_without_pending_encounter);
        c.test(
            "test_loading_scene_initializes_active_combat_from_pending_encounter",
            &TestCombatFieldController::test_loading_scene_initializes_active_combat_from_pending_encounter);
        c.test(
            "test_map_layer_shows_terrain_matching_combat_state",
            &TestCombatFieldController::test_map_layer_shows_terrain_matching_combat_state);
        c.test(
            "test_player_and_enemies_are_visible_on_actor_layer",
            &TestCombatFieldController::test_player_and_enemies_are_visible_on_actor_layer);
        c.test(
            "test_moving_player_clears_actor_graphic_from_previous_position",
            &TestCombatFieldController::test_moving_player_clears_actor_graphic_from_previous_position);
        c.test(
            "test_escape_shows_direction_then_yellow_penalty_sequence",
            &TestCombatFieldController::test_escape_shows_direction_then_yellow_penalty_sequence);
        c.test(
            "test_debug_overlay_hidden_initially_and_f3_toggles_it",
            &TestCombatFieldController::test_debug_overlay_hidden_initially_and_f3_toggles_it);
        c.test(
            "test_movement_key_moves_player_and_consumes_action",
            &TestCombatFieldController::test_movement_key_moves_player_and_consumes_action);
        c.test(
            "test_unbound_keys_consume_a_round_without_moving_the_player",
            &TestCombatFieldController::test_unbound_keys_consume_a_round_without_moving_the_player);
        c.test(
            "test_debug_return_restores_world_position_and_clears_both_states",
            &TestCombatFieldController::test_debug_return_restores_world_position_and_clears_both_states);
        c.test(
            "test_debug_return_without_pending_encounter_is_safe",
            &TestCombatFieldController::test_debug_return_without_pending_encounter_is_safe);
        c.test(
            "test_ranged_weapon_equipped_hits_enemy_two_cells_away_via_attack_key",
            &TestCombatFieldController::test_ranged_weapon_equipped_hits_enemy_two_cells_away_via_attack_key);
        c.test(
            "test_unarmed_character_cannot_hit_enemy_two_cells_away",
            &TestCombatFieldController::test_unarmed_character_cannot_hit_enemy_two_cells_away);
        c.test(
            "test_debug_return_twice_does_not_trigger_second_transition_attempt",
            &TestCombatFieldController::test_debug_return_twice_does_not_trigger_second_transition_attempt);
        c.test(
            "test_casting_known_directional_spell_via_z_key_hits_enemy",
            &TestCombatFieldController::test_casting_known_directional_spell_via_z_key_hits_enemy);
        c.test(
            "test_casting_known_self_spell_via_z_key_needs_no_direction",
            &TestCombatFieldController::test_casting_known_self_spell_via_z_key_needs_no_direction);
        c.test(
            "test_unknown_letter_while_selecting_spell_shows_keiner_and_consumes_turn",
            &TestCombatFieldController::test_unknown_letter_while_selecting_spell_shows_keiner_and_consumes_turn);
        c.test(
            "test_w_key_shows_waffe_benutzen_prompt_in_yellow",
            &TestCombatFieldController::test_w_key_shows_waffe_benutzen_prompt_in_yellow);
        c.test(
            "test_w_then_a_equips_haende_and_shows_pink_confirmation",
            &TestCombatFieldController::test_w_then_a_equips_haende_and_shows_pink_confirmation);
        c.test(
            "test_w_then_unowned_weapon_letter_shows_rejection_and_keeps_current_weapon",
            &TestCombatFieldController::test_w_then_unowned_weapon_letter_shows_rejection_and_keeps_current_weapon);
        c.test(
            "test_attack_direction_prompt_shows_abbreviated_direction_in_yellow",
            &TestCombatFieldController::test_attack_direction_prompt_shows_abbreviated_direction_in_yellow);
        c.test("test_missed_attack_shows_daneben_in_pink", &TestCombatFieldController::test_missed_attack_shows_daneben_in_pink);
        c.test("test_parried_attack_shows_hat_pariert_in_pink", &TestCombatFieldController::test_parried_attack_shows_hat_pariert_in_pink);
        c.test(
            "test_killed_enemy_shows_getoetet_and_punkte_in_pink_with_blank_lines",
            &TestCombatFieldController::test_killed_enemy_shows_getoetet_and_punkte_in_pink_with_blank_lines);
        c.test(
            "test_the_last_kill_shows_no_cursor_line_before_the_victory_line",
            &TestCombatFieldController::test_the_last_kill_shows_no_cursor_line_before_the_victory_line);
        c.test(
            "test_a_kill_that_leaves_enemies_still_shows_the_next_turn_cursor",
            &TestCombatFieldController::test_a_kill_that_leaves_enemies_still_shows_the_next_turn_cursor);
        c.test("test_the_german_minus_key_pauses_the_combat", &TestCombatFieldController::test_the_german_minus_key_pauses_the_combat);
        c.test("test_the_space_key_waits_and_does_not_pause", &TestCombatFieldController::test_the_space_key_waits_and_does_not_pause);
        c.test(
            "test_i_key_opens_the_inventory_overview_without_ending_the_turn",
            &TestCombatFieldController::test_i_key_opens_the_inventory_overview_without_ending_the_turn);
        c.test(
            "test_closing_the_inventory_costs_exactly_one_round",
            &TestCombatFieldController::test_closing_the_inventory_costs_exactly_one_round);
        c.test(
            "test_inventory_paging_keys_never_reach_the_combat_loop",
            &TestCombatFieldController::test_inventory_paging_keys_never_reach_the_combat_loop);
        c.test("test_backspace_clears_the_whole_heal_amount", &TestCombatFieldController::test_backspace_clears_the_whole_heal_amount);
        c.test("test_heal_amount_field_fills_from_the_left", &TestCombatFieldController::test_heal_amount_field_fills_from_the_left);
        c.test(
            "test_the_spell_wing_opens_the_shield_question_in_combat",
            &TestCombatFieldController::test_the_spell_wing_opens_the_shield_question_in_combat);
        c.test(
            "test_answering_no_in_combat_keeps_the_shield_off",
            &TestCombatFieldController::test_answering_no_in_combat_keeps_the_shield_off);
        c.test(
            "test_answering_yes_in_combat_attaches_the_shield",
            &TestCombatFieldController::test_answering_yes_in_combat_attaches_the_shield);
        c.test("test_any_other_key_keeps_waiting_in_combat", &TestCombatFieldController::test_any_other_key_keeps_waiting_in_combat);
        c.test(
            "test_a_one_handed_weapon_asks_nothing_in_combat", &TestCombatFieldController::test_a_one_handed_weapon_asks_nothing_in_combat);
        c.test(
            "test_the_projectile_step_defaults_to_the_chosen_value_not_the_measured_one",
            &TestCombatFieldController::test_the_projectile_step_defaults_to_the_chosen_value_not_the_measured_one);
        c.test(
            "test_a_project_setting_overrides_the_projectile_step",
            &TestCombatFieldController::test_a_project_setting_overrides_the_projectile_step);
        c.test("test_a_non_positive_setting_is_rejected", &TestCombatFieldController::test_a_non_positive_setting_is_rejected);
        c.test(
            "test_the_stun_letter_disappears_in_the_turn_head_that_expires_it",
            &TestCombatFieldController::test_the_stun_letter_disappears_in_the_turn_head_that_expires_it);
    });

}  // namespace ddd
