// Uebersetzt aus tests/test_skull_keep_controller.gd
#include "tests/suite.h"

#include "game/audio/original_audio_controller.h"
#include "game/audio/original_sound_effect_state.h"
#include "game/audio/sound_effect_event_catalog.h"
#include "game/character/character_data.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/cities/city_map_renderer.h"
#include "game/cities/city_player_controller.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_renderer.h"
#include "game/dragon_lair/dragon_lair_combat_service.h"
#include "game/locations/skull_keep_archdemon_picture.h"
#include "game/locations/skull_keep_archdemon_service.h"
#include "game/locations/skull_keep_combat_beat.h"
#include "game/locations/skull_keep_combat_service.h"
#include "game/locations/skull_keep_controller.h"
#include "game/locations/skull_keep_credits.h"
#include "game/locations/skull_keep_crystal_conversation.h"
#include "game/locations/skull_keep_guardian.h"
#include "game/locations/skull_keep_tile_catalog.h"
#include "game/magic/non_combat_spell_conversation.h"
#include "game/magic/non_combat_spell_conversation_state.h"
#include "game/magic/spell_cast_result.h"
#include "game/quests/quest_item_state.h"
#include "game/turns/round_timer_service.h"
#include "game/ui/c64_palette.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"
#include "game/world/turn_counter_state.h"

namespace ddd {

// Regressionstests fuer die Schaedelfeste-Kartenladung ohne editorseitige
// Szeneninstanzierung -- gleiches Muster wie test_magic_order_controller.gd
// und test_trisdic_controller.gd. Live-Szenen werden separat ueber
// project_run validiert.
//
// Belege: docs/skull_keep_analysis.md, Quelle ddd.twnq.prg.
class TestSkullKeepController : public McpTestSuite {
    DDD_CLASS(TestSkullKeepController, McpTestSuite)
public:
    // ----- Die Druckwelle des Abspanns (Abweichung Nr. 246) -----------------

    // Die Zellen, die die Welle im Original trifft: `K=898-11*I` ist der
    // Zeilenanfang (Spalte X−5) der Kartenzeile Y+1−I, `J=0TO8` neun Spalten.
    // Der Kristall steht auf (18|4), also y = 5, 4, 3, 2, 1 und x = 13…21.
    static constexpr Vector2i SHOCKWAVE_CRYSTAL = Vector2i(18, 4);
    // --- Die Grundfarben der weissen Kacheln (Abweichung Nr. 256) -----------
    //
    // `TileData.modulate` multipliziert. Die Kacheln, deren Farbe `twnq`
    // waehrend des Spiels umschreibt, liegen deshalb WEISS im Atlas -- und
    // bekommen ihre Grundfarbe beim Laden von `TileAtlasCatalog`.
    // `extract_city_maps.RUNTIME_RECOLOURED_TILES["q"]` fuehrt die Belegzeilen.

    // Kachel -> Farbindex, den `twnq` in der Tabelle stehen laesst. Dieselben
    // Werte wie in test_skull_keep_map_extraction.DRIVER_TILE_COLOURS, hier
    // aber nur fuer die elf laufzeitumgefaerbten.
    static const Dictionary& RUNTIME_BASE_COLOURS();

    String suite_name() override;
    Ref<CityMapData> _map_data();
    void test_loads_via_the_generic_city_map_loader();
    void test_player_starts_at_the_original_entry();
    void test_exit_is_one_row_south_of_the_entry_and_asks_back();
    void test_collision_matches_the_original_movement_rule();
    void test_location_has_no_npcs();
    void test_entry_has_at_least_one_walkable_neighbour();
    void test_trigger_cells_are_walkable();
    void test_tile_catalog_knows_the_location();
    Ref<SkullKeepController> _scene();
    void _move_player_into_corridor(Ref<SkullKeepController> scene);
    Ref<RandomNumberGenerator> _seeded(Int value);
    void test_combat_starts_with_guardians_and_switches_input_mode();
    void test_the_ambush_keeps_the_direction_line_and_its_blank_lines();
    void test_an_adjacent_guardian_blocks_the_step();
    void test_step_in_combat_moves_guardians_not_the_player();
    void test_every_action_hands_the_turn_to_the_guardians();
    void test_attack_into_empty_direction_stays_in_combat();
    void test_combat_ends_when_every_guardian_is_dead();
    void test_archdemon_trigger_covers_the_extracted_cells();
    void test_archdemon_and_guardian_triggers_never_overlap();
    void test_archdemon_event_costs_vitality_and_keeps_playing();
    void test_archdemon_event_kills_when_vitality_runs_out();
    void test_the_archdemon_appears_before_the_damage_falls();
    void test_the_archdemon_stars_fly_from_the_eyes_to_the_player();
    void test_the_strike_shows_its_mark_on_the_target_field();
    void _press(Ref<SkullKeepController> scene, Int keycode);
    void test_w_without_the_zauberschwinge_refuses();
    void test_w_with_the_zauberschwinge_equips_it_and_drops_the_shield();
    void test_an_unknown_key_answers_wie_bitte();
    void test_the_blocked_keys_keep_their_own_answers();
    void test_the_use_refusal_stands_right_below_the_input();
    void test_a_non_movement_key_still_rolls_the_ambush();
    Ref<GameStateData> _prepared_state(Ref<SkullKeepController> scene);
    String _message_text(Ref<SkullKeepController> scene);
    void test_space_in_combat_waits_and_hands_the_turn_to_the_guardians();
    void test_an_unknown_key_in_combat_answers_and_costs_the_turn();
    void test_w_in_combat_equips_the_zauberschwinge();
    void test_space_outside_combat_waits();
    void test_attack_with_a_weak_weapon_still_costs_the_turn();
    void test_a_non_direction_key_cancels_the_attack_and_costs_the_turn();
    void test_idle_timer_uses_the_measured_skull_keep_duration();
    void test_idle_timer_triggers_the_wait_action();
    void test_idle_timeout_costs_a_turn();
    void test_idle_timer_stays_silent_before_the_threshold();
    void test_any_key_resets_the_counter();
    void test_each_input_loop_carries_its_own_measured_duration();
    void test_combat_timeout_waits_and_lets_the_guardians_move();
    void test_combat_counter_outlasts_the_exploration_duration();
    void test_attack_prompt_timeout_answers_keine();
    void test_counter_pauses_in_a_loop_without_a_counter();
    void test_east_is_blocked_at_column_32();
    void test_east_still_works_one_column_before_the_bound();
    void test_the_bound_does_not_touch_north_and_south();
    void test_west_at_column_zero_stays_blocked();
    void test_other_locations_have_no_movement_bound();
    void test_w_without_the_weapon_throws_the_player_out();
    void test_the_flight_waits_in_the_corner_and_scrolls_twice();
    void test_w_with_the_weapon_leaves_the_player_where_he_is();
    void test_the_bannbrecher_fade_uses_the_four_original_colours();
    void test_the_bannbrecher_fade_leaves_the_rock_white();
    void test_the_fade_targets_the_tile_not_a_single_cell();
    void test_a_successful_bannbrecher_runs_the_wall_fade();
    void test_the_rock_stays_visible_until_the_fade_is_over();
    Int _rock_cells(Ref<SkullKeepController> scene);
    void test_the_credits_paint_the_explosion_colours();
    void test_both_landscape_tiles_get_the_same_colour();
    void test_the_flier_sprite_sits_at_eighty_eighty();
    void test_the_light_burst_replaces_the_flier();
    Vector2i _hero_cell(Ref<SkullKeepController> scene);
    void test_the_victory_changes_the_picture_step_by_step();
    TypedArray<Vector2i> _tiles_with_value(Ref<CityMapData> map_data, Int value);
    void test_the_shockwave_tears_down_the_wall_around_the_crystal();
    void test_the_shockwave_runs_bottom_to_top();
    void test_the_shockwave_leaves_everything_that_is_not_the_wall();
    void test_the_effect_handler_recognises_the_shockwave_rows();
    void _fall_ready(Ref<SkullKeepController> scene);
    Task<void> test_the_fall_builds_a_twentytwo_row_field();
    void test_the_fall_field_has_the_original_geometry();
    void test_a_whirl_step_moves_the_bands();
    void test_the_figure_cycles_four_phases_and_takes_its_colour();
    void test_the_figure_disappears_for_the_last_two_stages();
    void test_the_credits_continue_after_the_fall();
    void _combat_with_kind(Ref<SkullKeepController> scene, Int kind);
    Vector2i _guardian_cell(Ref<SkullKeepController> scene);
    void test_the_growth_frames_hang_at_the_tileset_as_their_own_source();
    void test_a_standing_golem_is_drawn_from_the_last_growth_frame();
    void test_the_growth_starts_at_the_corridor_frame();
    void test_the_growth_stops_at_the_first_step_while_it_waits();
    void test_the_ambush_starts_with_the_warning_alone();
    void test_phantoms_do_not_grow_and_are_not_drawn();
    void test_the_growth_step_carries_the_measured_duration();
    void _type_letter(Ref<SkullKeepController> scene, String letter);
    void _speak_the_doom_word(Ref<SkullKeepController> scene);
    void test_the_doom_sequence_runs_and_the_text_follows();
    void test_the_doom_sequence_burns_the_crystal_into_lava();
    void test_the_doom_sequence_places_two_sprites_on_the_same_spot();
    void test_the_doom_sequence_switches_both_sprites_off_at_the_end();
    void test_the_sprite_enable_mask_is_the_original_register();
    void test_the_blink_alternates_twenty_times_starting_with_sprite_zero();
    void test_the_doom_sequence_carries_the_original_numbers();
    void test_the_doom_sequence_lights_up_before_it_darkens();
    Ref<SkullKeepTileCatalog> _loaded_catalog();
    void test_the_catalog_knows_the_base_colour_of_every_white_tile();
    void test_the_tileset_carries_the_base_colours_after_loading();
    void test_most_base_colours_are_not_white_at_all();
    void test_the_credits_explosion_hits_every_step_from_white();
    void test_the_rock_returns_to_the_colour_the_catalog_carries();
    void test_the_loaded_scene_shows_the_tiles_in_their_base_colour();
    Ref<SkullKeepController> _combat_scene();
    void test_the_attack_prompt_and_its_answer_share_one_line();
    void test_the_attack_direction_is_appended_to_the_prompt();
    void test_the_combat_colours_are_inherited_like_the_original();
    void test_the_last_kill_and_the_victory_carry_the_measured_blank_lines();
    void test_the_demon_scream_scrolls_with_the_window();
    void _stand_below_a_wall(Ref<SkullKeepController> scene);
    Int _count_tile_kinds(Ref<SkullKeepController> scene);
    void test_the_guardian_fight_takes_place_on_open_floor();
    void test_the_map_returns_after_the_victory();
    Ref<SkullKeepController> _scene_at(Vector2i position);
    Color _color_of(Ref<SkullKeepController> scene, String text);
    void test_the_refusals_carry_the_original_colours();
    void test_the_archdemon_interrupts_without_an_empty_command_line();
    void test_the_victory_costs_a_turn();
    void test_a_blocked_step_runs_the_turn_head();
    void test_the_exit_question_costs_two_turns();
    void test_the_guardian_points_stop_at_the_cap();
    void test_the_step_onto_the_exit_sounds();
};

String TestSkullKeepController::suite_name() {
    return "skull_keep_controller"_s;
}

Ref<CityMapData> TestSkullKeepController::_map_data() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    Ref<CityMapData> map_data =
        loader->load_path("%s/%s.json"_s % array({SkullKeepTileCatalog::LOCATION_ROOT, SkullKeepTileCatalog::LOCATION_ID}));
    assert_true(map_data != nullptr, loader->last_error);
    return map_data;
}

// Der Kern der Architekturentscheidung: kein zweites Kartendatenmodell.
void TestSkullKeepController::test_loads_via_the_generic_city_map_loader() {
    Ref<CityMapData> map_data = _map_data();
    assert_eq(map_data->area_id, 16);
    assert_eq(map_data->width, 35);
    assert_eq(map_data->height, 43);
}

// Z. 25: `X=17:Y=36`.
void TestSkullKeepController::test_player_starts_at_the_original_entry() {
    assert_eq(_map_data()->get_entry_position(), Vector2i(17, 36));
}

// Z. 105 -> 3300-3301.
void TestSkullKeepController::test_exit_is_one_row_south_of_the_entry_and_asks_back() {
    Ref<CityMapData> map_data = _map_data();
    Vector2i entry = map_data->get_entry_position();
    Vector2i exit_position = Vector2i(entry.x, entry.y + 1);
    assert_true(map_data->is_exit(exit_position));
    assert_true(map_data->get_exit_prompt(exit_position).contains("VERLASSEN"_s));
    assert_true(map_data->get_exit_prompt(exit_position).contains("SCHÄDELFESTE"_s));
}

// Z. 210/220/230/234: nur Kachel 10 und 11 sind begehbar.
void TestSkullKeepController::test_collision_matches_the_original_movement_rule() {
    Ref<CityMapData> map_data = _map_data();
    Int walkable = 0;
    Int blocked = 0;
    for (Int y = 0, y_end = map_data->height; y < y_end; ++y) {
        for (Int x = 0, x_end = map_data->width; x < x_end; ++x) {
            Vector2i position = Vector2i(x, y);
            Int tile = map_data->get_tile(position);
            bool is_walkable = map_data->get_collision(position) == "walkable"_s;
            assert_eq(is_walkable, tile == 10 || tile == 11, "Feld (%d|%d) mit Kachel %d"_s % array({x, y, tile}));
            if (is_walkable) {
                walkable += 1;
            } else {
                blocked += 1;
            }
        }
    }
    assert_true(walkable > 0 && blocked > 0, "die Karte muss beides enthalten"_s);
}

// Der Ort hat keine Gespraechspartner (Z. 240-241).
void TestSkullKeepController::test_location_has_no_npcs() {
    assert_true(_map_data()->get_npc_spawns().is_empty());
}

// Der Spieler muss vom Startfeld aus tatsaechlich laufen koennen -- sonst
// waere die Kollisionsableitung zwar formal richtig, das Gebiet aber
// unbetretbar.
void TestSkullKeepController::test_entry_has_at_least_one_walkable_neighbour() {
    Ref<CityMapData> map_data = _map_data();
    Vector2i entry = map_data->get_entry_position();
    Int reachable = 0;
    TypedArray<Vector2i> directions = array_of<Vector2i>({Vector2i::UP, Vector2i::DOWN, Vector2i::LEFT, Vector2i::RIGHT});
    for (Vector2i direction : directions) {
        Vector2i neighbour = entry + direction;
        if (map_data->is_inside(neighbour) && map_data->get_collision(neighbour) == "walkable"_s) {
            reachable += 1;
        }
    }
    assert_true(reachable > 0, "vom Startfeld muss mindestens ein Schritt moeglich sein"_s);
}

// Die Ausloeserfelder aus Z. 101/102 liegen in den Kartendaten und muessen
// begehbar sein -- ein Ausloeser auf einer blockierten Kachel waere tot.
void TestSkullKeepController::test_trigger_cells_are_walkable() {
    String text = FileAccess::get_file_as_string("res://data/skull_keep/skull_keep.json"_s);
    Dictionary data = JSON::parse_string(text).to<Dictionary>();
    Ref<CityMapData> map_data = _map_data();
    for (Variant trigger : each<Variant>(data["trigger_cells"_s])) {
        Dictionary entry = trigger.to<Dictionary>();
        for (Variant cell : each<Variant>(entry["cells"_s])) {
            Vector2i position = Vector2i(to_int(cell.to<Dictionary>()["x"_s]), to_int(cell.to<Dictionary>()["y"_s]));
            assert_eq(
                map_data->get_collision(position), "walkable"_s,
                "Ausloeser %s auf blockiertem Feld %s"_s % array({entry["trigger_id"_s], position}));
        }
    }
}

// Der Tilekatalog muss den Ort kennen, sonst rendert der Controller nichts.
void TestSkullKeepController::test_tile_catalog_knows_the_location() {
    Ref<SkullKeepTileCatalog> catalog = make<SkullKeepTileCatalog>();
    assert_true(catalog->load_default(), catalog->last_error);
    assert_true(catalog->has_location(SkullKeepTileCatalog::LOCATION_ID));
    assert_eq(catalog->get_atlas_coords(SkullKeepTileCatalog::LOCATION_ID, 11), Vector2i(11, 0));
}

// --- Waechterkampf-Verdrahtung (Z. 400-664) -----------------------------
//
// Der Controller wird wie in test_druid_cottage_controller.gd ueber die
// Szene instanziert, damit Kartenladung und Renderer echt mitlaufen.

Ref<SkullKeepController> TestSkullKeepController::_scene() {
    Ref<Resource> packed = ResourceLoader::load("res://scenes/locations/skull_keep.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP);
    assert_true(packed != nullptr, "skull_keep.tscn konnte nicht geladen werden"_s);
    Ref<SkullKeepController> scene = cast<SkullKeepController>(cast<PackedScene>(packed)->instantiate());
    assert_true(scene != nullptr, "skull_keep.tscn hat kein SkullKeepController-Skript"_s);
    Ref<SceneTree> tree = cast<SceneTree>(Engine::get_main_loop());
    tree->root->add_child(scene);
    // **NOTIFICATION_READY von Hand.** `add_child()` stellt sie nicht selbst
    // zu -- Godot tut das im naechsten Frame, und der headless-Ersatzlaeufer
    // arbeitet alle Suiten in `_initialize()` ab, ohne einen einzigen Frame.
    // Jedes `@onready`-Feld der Szene bleibt sonst null, und die Suite meldet
    // "IngameScreen fehlt", obwohl der Knoten im Baum steht (am 2026-09-07
    // gemessen). Im EDITOR stellt `add_child()` READY dagegen SOFORT zu --
    // dort liefe `_ready()` sonst ein zweites Mal (am 2026-09-07 gemessen:
    // `is_node_ready()` ist direkt hinter `add_child()` schon wahr). Daher
    // die Abfrage davor.
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    // Dieselbe Vorsorge wie `credits_delay_scale` und
    // `bannbrecher_fade_step_seconds`: ohne sie bleibt hinter jedem
    // Waechterkampf eine Coroutine der Wachstumsanimation offen, die das
    // naechste Skript-Neuladen abbricht und eine Warnung schreibt. Die
    // beiden Animationstests setzen sich ihren Wert selbst.
    scene->golem_growth_step_seconds = 0.0;
    scene->ambush_delay_scale = 0.0;
    scene->archdemon_delay_scale = 0.0;
    scene->combat_delay_scale = 0.0;
    return scene;
}

// Der Hinterhalt loest im Original nur AUF einer Gangkachel aus (Z. 102),
// und die Waechter erscheinen ausschliesslich auf Gangkacheln (Z. 422).
// Am Eingang (17|36) liegt keine in Reichweite -- die Tests stellen den
// Spieler deshalb erst in einen Gang.
void TestSkullKeepController::_move_player_into_corridor(Ref<SkullKeepController> scene) {
    Ref<CityMapData> map_data = scene->get_map_data();
    for (Int y = 0, y_end = map_data->height; y < y_end; ++y) {
        for (Int x = 0, x_end = map_data->width; x < x_end; ++x) {
            Vector2i position = Vector2i(x, y);
            if (map_data->get_tile(position) != SkullKeepCombatService::CORRIDOR_TILE) {
                continue;
            }
            Int neighbours = 0;
            for (Int dy = -2; dy < 3; ++dy) {
                for (Int dx = -2; dx < 3; ++dx) {
                    Vector2i probe = position + Vector2i(dx, dy);
                    if (map_data->is_inside(probe) && map_data->get_tile(probe) == SkullKeepCombatService::CORRIDOR_TILE) {
                        neighbours += 1;
                    }
                }
            }
            if (neighbours >= 10) {
                scene->get_player()->map_position = position;
                return;
            }
        }
    }
    assert_true(false, "keine geeignete Gangkachel gefunden"_s);
}

Ref<RandomNumberGenerator> TestSkullKeepController::_seeded(Int value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(value);
    return rng;
}

void TestSkullKeepController::test_combat_starts_with_guardians_and_switches_input_mode() {
    Ref<SkullKeepController> scene = _scene();
    _move_player_into_corridor(scene);
    scene->set_rng(_seeded(12345));
    scene->begin_guardian_combat();
    assert_true(scene->is_in_combat(), "nach dem Hinterhalt muessen Waechter leben"_s);
    assert_eq(scene->get_input_mode(), SkullKeepController::InputMode::GUARDIAN_COMBAT);
    assert_true(scene->get_guardians().size() >= 3);
    scene->queue_free();
}

// Abweichung Nr. 331: `▶NORDEN` bleibt stehen, darunter "DU WIRST" /
// "ANGEGRIFFEN!" / leer / "--- KONFLIKT ---" / leer / Ankuendigung / `▶`.
void TestSkullKeepController::test_the_ambush_keeps_the_direction_line_and_its_blank_lines() {
    Ref<SkullKeepController> scene = _scene();
    _move_player_into_corridor(scene);
    scene->set_rng(_seeded(12345));
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    screen->show_idle_cursor();
    screen->append_movement_result("NORDEN"_s);
    scene->begin_guardian_combat();
    Array lines = screen->get("_message_lines"_s).to<Array>();
    Int at = lines.rfind("DU WIRST"_s);
    assert_true(at > 0, "war: %s"_s % array({lines}));
    if (at <= 0) {
        scene->queue_free();
        return;
    }
    assert_eq(lines[at - 1], IngameScreen::MOVEMENT_CURSOR + "NORDEN"_s, "Z. 100 ohne SYS5681, war: %s"_s % array({lines}));
    assert_eq(
        lines.slice(at, at + 5), array({"DU WIRST"_s, "ANGEGRIFFEN!"_s, ""_s, "--- KONFLIKT ---"_s, ""_s}), "war: %s"_s % array({lines}));
    assert_eq(lines.back(), IngameScreen::MOVEMENT_CURSOR, "Z. 500: der Cursor direkt unter der Ankuendigung"_s);
    assert_ne(lines[lines.size() - 2], ""_s, "keine Leerzeile vor dem Cursor, war: %s"_s % array({lines}));
    scene->queue_free();
}

// Nr. 382: Z. 530 `IFPEEK(881)>11GOTO536` -- ein Waechter auf dem Nachbarfeld
// (Kachel 40, auch das unsichtbare Phantom) versperrt den Weg. Bis dahin
// schob der Schritt ihn auf das Feld des Spielers.
void TestSkullKeepController::test_an_adjacent_guardian_blocks_the_step() {
    for (Int kind : array_of<Int>({SkullKeepGuardian::Kind::PHANTOM, SkullKeepGuardian::Kind::GOLEM})) {
        Ref<SkullKeepController> scene = _scene();
        _move_player_into_corridor(scene);
        scene->set_rng(_seeded(12345));
        scene->begin_guardian_combat();
        TypedArray<Ref<SkullKeepGuardian>> guardians = scene->get_guardians();
        for (Ref<SkullKeepGuardian> guardian : guardians) {
            guardian->hit_points = 0;
        }
        guardians.set(0, SkullKeepGuardian::create(kind, Vector2i::UP));
        scene->step_in_combat(Vector2i::UP);
        assert_eq(guardians[0]->offset, Vector2i::UP, "der Waechter bleibt stehen"_s);
        assert_contains(scene->get_ingame_screen()->get("_message_lines"_s), "BLOCKIERT!"_s);
        scene->queue_free();
    }
}

// Z. 530-564: ein Schritt im Kampf bewegt den Spieler NICHT.
//
// Die genaue Verschiebung steht im Dienst-Test
// (`skull_keep_combat::test_guardians_shift_against_the_walking_direction`).
// Hier ist sie nicht mehr direkt ablesbar, weil auf jeden Schritt der
// Gegenzug folgt (Z. 535 endet auf `GOTO1000`) und die Waechter darin einen
// weiteren Schritt tun.
void TestSkullKeepController::test_step_in_combat_moves_guardians_not_the_player() {
    Ref<SkullKeepController> scene = _scene();
    _move_player_into_corridor(scene);
    scene->set_rng(_seeded(777));
    scene->begin_guardian_combat();
    Vector2i before_player = scene->get_player()->map_position;
    TypedArray<Vector2i> before_offsets;
    for (Ref<SkullKeepGuardian> guardian : scene->get_guardians()) {
        before_offsets.append(guardian->offset);
    }
    scene->step_in_combat(Vector2i::UP);
    assert_eq(scene->get_player()->map_position, before_player, "der Spieler bleibt ortsfest"_s);
    Int moved = 0;
    for (Int index = 0, index_end = scene->get_guardians().size(); index < index_end; ++index) {
        Ref<SkullKeepGuardian> guardian = scene->get_guardians()[index];
        if (guardian->is_alive() && guardian->offset != before_offsets[index]) {
            moved += 1;
        }
    }
    assert_true(moved > 0, "die Waechter muessen sich stattdessen verschieben"_s);
    scene->queue_free();
}

// Z. 1000: JEDE Aktion kostet den Zug -- auch ein Hieb ins Leere. Danach
// zieht jeder lebende Waechter (Z. 1100 ff.), und genau daran haengen die
// vier Klaenge des Gegenzugs.
void TestSkullKeepController::test_every_action_hands_the_turn_to_the_guardians() {
    Ref<SkullKeepController> scene = _scene();
    _move_player_into_corridor(scene);
    scene->set_rng(_seeded(4711));
    scene->begin_guardian_combat();
    TypedArray<Vector2i> before;
    for (Ref<SkullKeepGuardian> guardian : scene->get_guardians()) {
        before.append(guardian->offset);
    }
    // Ein Versatz, auf dem sicher kein Waechter steht -- reines "DANEBEN!".
    scene->attack_in_direction(Vector2i(9, 9));
    Int moved = 0;
    for (Int index = 0, index_end = scene->get_guardians().size(); index < index_end; ++index) {
        if (scene->get_guardians()[index]->offset != before[index]) {
            moved += 1;
        }
    }
    assert_true(moved > 0, "nach der Aktion muss sich mindestens ein Waechter bewegt haben"_s);
    scene->queue_free();
}

// Z. 612: ein Angriff ins Leere meldet "DANEBEN!" und bleibt im Kampf.
void TestSkullKeepController::test_attack_into_empty_direction_stays_in_combat() {
    Ref<SkullKeepController> scene = _scene();
    _move_player_into_corridor(scene);
    scene->set_rng(_seeded(31337));
    scene->begin_guardian_combat();
    // Ein Versatz, auf dem sicher kein Waechter steht (ausserhalb -4..+4).
    scene->attack_in_direction(Vector2i(9, 9));
    assert_eq(scene->get_input_mode(), SkullKeepController::InputMode::GUARDIAN_COMBAT);
    assert_true(scene->is_in_combat());
    scene->queue_free();
}

// Z. 1010: sind alle Waechter tot, endet der Kampf und der Ort ist wieder
// normal begehbar.
void TestSkullKeepController::test_combat_ends_when_every_guardian_is_dead() {
    Ref<SkullKeepController> scene = _scene();
    _move_player_into_corridor(scene);
    scene->set_rng(_seeded(2468));
    scene->begin_guardian_combat();
    for (Ref<SkullKeepGuardian> guardian : scene->get_guardians()) {
        guardian->hit_points = 0;
    }
    assert_false(scene->is_in_combat());
    scene->queue_free();
}

// --- Erzdaemon-Ereignis (Z. 101 / 290-322, Analyse Abschnitt 11) ---

// Z. 101: `IFY<9ANDQ0=10GOTO300`. Der Auslöser muss auf genau den Feldern
// greifen, die die Extraktion als `arch_demon_event` markiert hat.
void TestSkullKeepController::test_archdemon_trigger_covers_the_extracted_cells() {
    Ref<CityMapData> map_data = _map_data();
    Int triggering = 0;
    for (Int y = 0, y_end = map_data->height; y < y_end; ++y) {
        for (Int x = 0, x_end = map_data->width; x < x_end; ++x) {
            Vector2i position = Vector2i(x, y);
            if (SkullKeepArchdemonService::should_trigger(map_data->get_tile(position), position)) {
                triggering += 1;
            }
        }
    }
    assert_eq(triggering, 107);
}

// Die beiden Ausloeser der Karte schliessen sich ueber die Kachel aus:
// Erzdaemon auf 10 (Z. 101), Waechterkampf auf 11 (Z. 102).
void TestSkullKeepController::test_archdemon_and_guardian_triggers_never_overlap() {
    Ref<CityMapData> map_data = _map_data();
    for (Int y = 0, y_end = map_data->height; y < y_end; ++y) {
        for (Int x = 0, x_end = map_data->width; x < x_end; ++x) {
            Vector2i position = Vector2i(x, y);
            Int tile = map_data->get_tile(position);
            if (!SkullKeepArchdemonService::should_trigger(tile, position)) {
                continue;
            }
            assert_true(tile != SkullKeepCombatService::CORRIDOR_TILE, "Feld (%d|%d) wuerde beide Ereignisse ausloesen"_s % array({x, y}));
        }
    }
}

// Z. 300-301 gefolgt von Z. 318: der Text erscheint und die Vitalitaet
// sinkt um 14-20 (ohne Ruestung).
void TestSkullKeepController::test_archdemon_event_costs_vitality_and_keeps_playing() {
    Ref<SkullKeepController> scene = _scene();
    scene->set_rng(_seeded(4711));
    Ref<CharacterData> character = scene->get_character();
    assert_true(character != nullptr, "kein Charakter im Vorschauzustand"_s);
    character->vitality_max = 200;
    character->vitality = 200;
    character->equipped_armor_id = 0;
    scene->trigger_archdemon_event();
    Int lost = 200 - character->vitality;
    assert_true(lost >= 14 && lost <= 20, "Schaden war %d"_s % lost);
    assert_eq(scene->get_input_mode(), SkullKeepController::InputMode::MOVEMENT);
    scene->queue_free();
}

// Z. 320/322: reicht die Vitalitaet nicht, endet das Spiel.
void TestSkullKeepController::test_archdemon_event_kills_when_vitality_runs_out() {
    Ref<SkullKeepController> scene = _scene();
    scene->set_rng(_seeded(4711));
    Ref<CharacterData> character = scene->get_character();
    assert_true(character != nullptr, "kein Charakter im Vorschauzustand"_s);
    character->vitality_max = 200;
    character->vitality = 5;
    character->equipped_armor_id = 0;
    scene->trigger_archdemon_event();
    assert_eq(character->vitality, 0);
    scene->queue_free();
}

// Nr. 507: Z. 301-318 -- Augen gluehen, zwei Sterne fliegen auf die Figur.
// Solange das laeuft, ist noch kein Schaden gefallen und keine Taste gilt.
void TestSkullKeepController::test_the_archdemon_appears_before_the_damage_falls() {
    Ref<SkullKeepController> scene = _scene();
    scene->archdemon_delay_scale = 1.0;
    scene->set_rng(_seeded(4711));
    Ref<CharacterData> character = scene->get_character();
    character->vitality_max = 200;
    character->vitality = 200;
    scene->_player->map_position = Vector2i(18, 6);
    scene->_draw();
    scene->trigger_archdemon_event();
    Ref<SkullKeepArchdemonPicture> picture = cast<SkullKeepArchdemonPicture>(scene->find_child("ArchdemonPicture"_s, true, false));
    assert_true(picture != nullptr, "kein Auftritt"_s);
    assert_eq(character->vitality, 200, "Schaden erst nach dem Blitz (Z. 318)"_s);
    assert_true(scene->_is_transitioning, "waehrenddessen gilt keine Taste"_s);
    scene->queue_free();
}

// `POKEV,352-X*16` und `112-X(J)*I/16`: aus den Augen (15|2) und (18|2) auf
// das Feld der Figur, 17 Lagen.
void TestSkullKeepController::test_the_archdemon_stars_fly_from_the_eyes_to_the_player() {
    Ref<SkullKeepArchdemonPicture> picture = make<SkullKeepArchdemonPicture>();
    Vector2i origin = Vector2i(18, 6) - Vector2i(5, 5);
    picture->_place_stars(0, Vector2i(5, 5), origin);
    assert_eq(picture->get_stars()[0]->position, Vector2(32.0, 16.0));
    assert_eq(picture->get_stars()[1]->position, Vector2(80.0, 16.0));
    picture->_place_stars(8, Vector2i(5, 5), origin);
    assert_eq(picture->get_stars()[0]->position, Vector2(56.0, 48.0));
    picture->_place_stars(16, Vector2i(5, 5), origin);
    for (Ref<Sprite2D> star : picture->get_stars()) {
        assert_eq(star->position, Vector2(80.0, 80.0));
    }
    picture->free();
}

// Nr. 508: das Zeichen des Hiebs (Z. 580 `POKEH,87`) steht auf dem Feld in
// Schlagrichtung, auch wenn dort niemand ist, und solange gilt keine Taste.
void TestSkullKeepController::test_the_strike_shows_its_mark_on_the_target_field() {
    Ref<SkullKeepController> scene = _combat_scene();
    scene->combat_delay_scale = 1.0;
    scene->attack_in_direction(Vector2i::UP);
    Vector2i cell = scene->_player->map_position + Vector2i::UP - scene->_renderer->viewport_origin;
    assert_eq(scene->_actor_layer->get_cell_atlas_coords(cell).x, SkullKeepCombatBeat::TILE_STRIKE);
    assert_true(scene->_is_transitioning);
    scene->queue_free();
}

// --- Tasten der Bewegungsschleife (Z. 120-191) ---------------------------

void TestSkullKeepController::_press(Ref<SkullKeepController> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    scene->_unhandled_input(event);
}

// Z. 129 -> 3500-3552: `W` ist hier kein Buchstabenmenue, sondern eine feste
// Abfrage auf die Zauberschwinge. Ohne sie im Besitz kommt die fuenfzeilige
// Absage; die Taste fehlte im Port vollstaendig.
void TestSkullKeepController::test_w_without_the_zauberschwinge_refuses() {
    Ref<SkullKeepController> scene = _scene();
    Ref<GameStateData> state = _prepared_state(scene);
    state->character->owned_weapon_ids = TypedArray<Int>();
    state->character->equipped_weapon_id = 5;
    _press(scene, KEY_W);
    String message = _message_text(scene);
    assert_true(message.contains("WAFFE BENUTZEN"_s));
    assert_true(message.contains("NOCH NICHT!"_s));
    assert_eq(state->character->equipped_weapon_id, 5, "ohne Besitz aendert sich nichts"_s);
    scene->queue_free();
}

// Z. 3542-3544: mit der Schwinge im Besitz wird sie angelegt UND der Schild
// abgelegt (`SH=0:POKE49167,0`) -- sie ist eine Zweihandwaffe.
void TestSkullKeepController::test_w_with_the_zauberschwinge_equips_it_and_drops_the_shield() {
    Ref<SkullKeepController> scene = _scene();
    Ref<GameStateData> state = _prepared_state(scene);
    state->character->owned_weapon_ids = array_of<Int>({DragonLairCombatService::ZAUBERSCHWINGE_WEAPON_ID});
    state->character->equipped_weapon_id = 5;
    state->character->equipped_shield_id = 1;
    _press(scene, KEY_W);
    assert_true(_message_text(scene).contains("ZAUBERSCHWINGE"_s));
    assert_eq(state->character->equipped_weapon_id, DragonLairCombatService::ZAUBERSCHWINGE_WEAPON_ID);
    assert_eq(state->character->equipped_shield_id, -1, "Z. 3544 legt den Schild ab"_s);
    scene->queue_free();
}

// Z. 190: die Sammelantwort auf jede uebrige Taste.
void TestSkullKeepController::test_an_unknown_key_answers_wie_bitte() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    _press(scene, KEY_X);
    assert_true(_message_text(scene).contains("WIE BITTE..?"_s));
    scene->queue_free();
}

// Z. 130-131 -> 191 und Z. 240-241 bleiben ihre eigenen Antworten, sie
// duerfen nicht in den neuen Sammelzweig fallen.
void TestSkullKeepController::test_the_blocked_keys_keep_their_own_answers() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    _press(scene, KEY_R);
    assert_true(_message_text(scene).contains("DRAUSSEN!"_s));
    _press(scene, KEY_I);
    assert_true(_message_text(scene).contains("DRAUSSEN!"_s));
    _press(scene, KEY_K);
    assert_true(_message_text(scene).contains("KEINEN SINN!"_s));
    scene->queue_free();
}

// Abweichung Nr. 333, am Original gemessen (B, dann `XXXX`):
//
//     ▶BENUTZE - WAS?
//     XXXX
//     DAS HAT HIER
//     KEINEN SINN!
//     ▶
//
// Z. 2060 `SYS5681:PRINT"{96}DAS HAT HIER"` schiebt EINMAL, Z. 105 auch --
// keine Leerzeile, weder unter der Eingabe noch vor dem Cursor. Der Port
// hatte an beiden Stellen eine.
void TestSkullKeepController::test_the_use_refusal_stands_right_below_the_input() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    scene->get_player()->map_position = Vector2i(17, 20);
    scene->set_rng(_seeded(4711));
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    _press(scene, KEY_B);
    for (Int _i = 0; _i < 4; ++_i) {
        _type_letter(scene, "X"_s);
    }
    Array lines = screen->get("_message_lines"_s).to<Array>();
    Int at = lines.rfind("DAS HAT HIER"_s);
    assert_true(at > 1, "war: %s"_s % array({lines}));
    if (at <= 1) {
        scene->queue_free();
        return;
    }
    assert_eq(to_string(lines[at - 1]).strip_edges(), "XXXX"_s, "die Eingabezeile direkt darueber, war: %s"_s % array({lines}));
    assert_eq(
        lines.slice(at, lines.size()), array({"DAS HAT HIER"_s, "KEINEN SINN!"_s, IngameScreen::MOVEMENT_CURSOR}),
        "war: %s"_s % array({lines}));
    scene->queue_free();
}

// Jede dieser Tasten endet im Original auf `GOTO100` und laeuft damit durch
// den Rundenkopf (Z. 100-102) -- der Waechterwurf faellt also auch dann,
// wenn der Spieler stehen bleibt und nur Tasten drueckt. Der Port hat bis
// 2026-08-16 nur nach einer Bewegung gewuerfelt.
void TestSkullKeepController::test_a_non_movement_key_still_rolls_the_ambush() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    _move_player_into_corridor(scene);
    bool started = false;
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        scene->set_rng(_seeded(seed_value));
        _press(scene, KEY_X);
        if (scene->is_in_combat()) {
            started = true;
            break;
        }
    }
    assert_true(started, "eine unbekannte Taste muss den Waechterwurf ausloesen koennen"_s);
    scene->queue_free();
}

// Liefert den GameState, den der Controller tatsaechlich benutzt -- je nach
// Laufumgebung der GameState-Node im Baum oder die Editor-Vorschau.
Ref<GameStateData> TestSkullKeepController::_prepared_state(Ref<SkullKeepController> scene) {
    Ref<GameStateData> state = scene->_get_game_state();
    assert_true(state != nullptr, "der Controller muss einen GameState finden"_s);
    if (state->character == nullptr) {
        state->begin_new_game();
    }
    return state;
}

// Der angezeigte Meldungstext, ohne die Zeilenumbrueche des 16 Zeichen
// breiten Fensters -- `_last_message` selbst wird von `_update_status()`
// sofort nach der Anzeige geleert.
String TestSkullKeepController::_message_text(Ref<SkullKeepController> scene) {
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    assert_true(screen != nullptr, "IngameScreen fehlt"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    assert_true(label != nullptr, "MessageLabel fehlt"_s);
    return label->text.replace("\n"_s, ""_s);
}

// --- Tasten der Waechterkampfschleife (Z. 500-519) -----------------------

// Z. 503 -> 519: die Leertaste ist auch im Kampf ein voller Zug -- sie endet
// wie jede Aktion auf `GOTO1000`, die Waechter sind danach dran.
void TestSkullKeepController::test_space_in_combat_waits_and_hands_the_turn_to_the_guardians() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    _move_player_into_corridor(scene);
    scene->set_rng(_seeded(4242));
    scene->begin_guardian_combat();
    TypedArray<Vector2i> positions_before;
    for (Ref<SkullKeepGuardian> guardian : scene->get_guardians()) {
        positions_before.append(guardian->offset);
    }
    _press(scene, KEY_SPACE);
    assert_true(_message_text(scene).contains("WARTEN..."_s));
    bool moved = false;
    TypedArray<Ref<SkullKeepGuardian>> guardians = scene->get_guardians();
    for (Int i = 0, i_end = guardians.size(); i < i_end; ++i) {
        if (guardians[i]->offset != positions_before[i]) {
            moved = true;
            break;
        }
    }
    assert_true(moved, "nach dem Warten muessen die Waechter gezogen sein"_s);
    scene->queue_free();
}

// Z. 518: dasselbe fuer jede unbekannte Taste.
void TestSkullKeepController::test_an_unknown_key_in_combat_answers_and_costs_the_turn() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    _move_player_into_corridor(scene);
    scene->set_rng(_seeded(99));
    scene->begin_guardian_combat();
    _press(scene, KEY_X);
    assert_true(_message_text(scene).contains("WIE BITTE..?"_s));
    assert_true(scene->is_in_combat(), "der Kampf laeuft weiter"_s);
    scene->queue_free();
}

// Z. 508: `W` ruft im Kampf dasselbe Unterprogramm wie draussen.
void TestSkullKeepController::test_w_in_combat_equips_the_zauberschwinge() {
    Ref<SkullKeepController> scene = _scene();
    Ref<GameStateData> state = _prepared_state(scene);
    state->character->owned_weapon_ids = array_of<Int>({DragonLairCombatService::ZAUBERSCHWINGE_WEAPON_ID});
    state->character->equipped_weapon_id = 3;
    _move_player_into_corridor(scene);
    scene->set_rng(_seeded(31));
    scene->begin_guardian_combat();
    _press(scene, KEY_W);
    assert_eq(state->character->equipped_weapon_id, DragonLairCombatService::ZAUBERSCHWINGE_WEAPON_ID);
    assert_true(_message_text(scene).contains("ZAUBERSCHWINGE"_s));
    scene->queue_free();
}

// Z. 122 -> 200: die Leertaste ausserhalb des Kampfes.
void TestSkullKeepController::test_space_outside_combat_waits() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    _press(scene, KEY_SPACE);
    assert_true(_message_text(scene).contains("WARTEN..."_s));
    scene->queue_free();
}

// Z. 600 -> 570-571: die Absage wegen zu schwacher Waffe endet auf
// `GOTO1000` -- der fehlgeschlagene Angriffsversuch kostet trotzdem den Zug.
void TestSkullKeepController::test_attack_with_a_weak_weapon_still_costs_the_turn() {
    Ref<SkullKeepController> scene = _scene();
    Ref<GameStateData> state = _prepared_state(scene);
    state->character->equipped_weapon_id = 3;
    _move_player_into_corridor(scene);
    scene->set_rng(_seeded(17));
    scene->begin_guardian_combat();
    TypedArray<Vector2i> offsets_before;
    for (Ref<SkullKeepGuardian> guardian : scene->get_guardians()) {
        offsets_before.append(guardian->offset);
    }
    _press(scene, KEY_A);
    assert_true(_message_text(scene).contains("KEINEN SCHADEN"_s));
    bool moved = false;
    TypedArray<Ref<SkullKeepGuardian>> guardians = scene->get_guardians();
    for (Int i = 0, i_end = guardians.size(); i < i_end; ++i) {
        if (guardians[i]->offset != offsets_before[i]) {
            moved = true;
            break;
        }
    }
    assert_true(moved, "Z. 571 endet auf GOTO1000: die Waechter ziehen"_s);
    scene->queue_free();
}

// Z. 607: eine Taste, die keine Richtung ist, bricht die Angriffsabfrage mit
// "KEINE" ab -- ebenfalls auf `GOTO1000`.
void TestSkullKeepController::test_a_non_direction_key_cancels_the_attack_and_costs_the_turn() {
    Ref<SkullKeepController> scene = _scene();
    Ref<GameStateData> state = _prepared_state(scene);
    state->character->equipped_weapon_id = DragonLairCombatService::ZAUBERSCHWINGE_WEAPON_ID;
    _move_player_into_corridor(scene);
    scene->set_rng(_seeded(23));
    scene->begin_guardian_combat();
    _press(scene, KEY_A);
    assert_eq(scene->get_input_mode(), SkullKeepController::InputMode::AWAITING_ATTACK_DIRECTION);
    _press(scene, KEY_X);
    assert_true(_message_text(scene).contains("KEINE"_s));
    assert_eq(scene->get_input_mode(), SkullKeepController::InputMode::GUARDIAN_COMBAT);
    scene->queue_free();
}

// --- Leerlaufzaehler (Z. 105/110/120/200) --------------------------------
//
// Der Zaehler war im Port nie gebaut: `skull_keep_controller.gd` benutzte
// den RoundTimerService gar nicht. Die Dauer ist am laufenden Original
// gemessen (529 Jiffies, docs/idle_loop_measurement_method.md Abschnitt 4).
//
// Alle Tests bleiben am Eingang (17|36) stehen -- die Kachel dort ist 10,
// also weder Hinterhalts- (Z. 102 braucht 11) noch Erzdaemonfeld (Z. 101
// braucht zusaetzlich `Y<9`). Der Rundenkopf laeuft damit ohne Zufallswurf
// durch.

void TestSkullKeepController::test_idle_timer_uses_the_measured_skull_keep_duration() {
    assert_eq(RoundTimerService::SKULL_KEEP_DURATION_JIFFIES, 529);
    assert_true(
        absf(SkullKeepController::IDLE_WAIT_SECONDS - 529.0 / 60.0) < 0.0001,
        "IDLE_WAIT_SECONDS: %f"_s % SkullKeepController::IDLE_WAIT_SECONDS);
}

// Z. 110 -> 200: ohne Eingabe laeuft der Zaehler ab und gibt "WARTEN..."
// aus -- derselbe Ausgang wie die Leertaste.
void TestSkullKeepController::test_idle_timer_triggers_the_wait_action() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    Ref<RoundTimerService> timer = scene->get_round_timer();
    scene->_advance_round_timer(0.0);
    assert_eq(timer->duration_seconds, SkullKeepController::IDLE_WAIT_SECONDS);
    scene->_advance_round_timer(SkullKeepController::IDLE_WAIT_SECONDS + 0.1);
    assert_true(_message_text(scene).contains("WARTEN"_s));
    assert_eq(scene->get_input_mode(), SkullKeepController::InputMode::MOVEMENT);
    scene->queue_free();
}

// Z. 200 endet auf `GOTO100` -- der Zaehlerablauf ist ein voller Zug und
// erhoeht damit den Zugzaehler (`SYS5440` in Z. 100).
void TestSkullKeepController::test_idle_timeout_costs_a_turn() {
    Ref<SkullKeepController> scene = _scene();
    Ref<GameStateData> state = _prepared_state(scene);
    Int before = state->turn_counter_state->turns;
    scene->_advance_round_timer(0.0);
    scene->_advance_round_timer(SkullKeepController::IDLE_WAIT_SECONDS + 0.1);
    assert_eq(state->turn_counter_state->turns, before + 1);
    scene->queue_free();
}

// Das Gegenstueck: kurz vor der Schranke passiert nichts. Ohne diesen
// Positivfall wuerde der Test oben auch bei einem stillgelegten Zaehler
// gruen bleiben.
void TestSkullKeepController::test_idle_timer_stays_silent_before_the_threshold() {
    Ref<SkullKeepController> scene = _scene();
    Ref<GameStateData> state = _prepared_state(scene);
    Int before = state->turn_counter_state->turns;
    scene->_advance_round_timer(0.0);
    scene->_advance_round_timer(SkullKeepController::IDLE_WAIT_SECONDS - 0.5);
    assert_eq(state->turn_counter_state->turns, before);
    assert_false(_message_text(scene).contains("WARTEN"_s));
    scene->queue_free();
}

// Z. 120 liest die Taste und verlaesst die Zaehlschleife; Z. 105 setzt beim
// naechsten Durchlauf `Z=0`. Das gilt auch fuer eine ABGEWIESENE Taste --
// Z. 190/191/240 enden alle auf `GOTO100`.
void TestSkullKeepController::test_any_key_resets_the_counter() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    Ref<RoundTimerService> timer = scene->get_round_timer();
    scene->_advance_round_timer(0.0);
    scene->_advance_round_timer(SkullKeepController::IDLE_WAIT_SECONDS - 0.5);
    assert_true(timer->elapsed_seconds > 0.0);
    // `K` wird abgewiesen (Z. 240-241), zaehlt aber trotzdem als Eingabe.
    _press(scene, KEY_K);
    assert_true(timer->elapsed_seconds < 0.0001, "nach einer Taste steht der Zaehler auf 0, ist aber %f"_s % timer->elapsed_seconds);
    scene->queue_free();
}

// KORRIGIERT 2026-08-19: hier stand, im Kampf zaehle der Port gar nicht --
// richtig, solange die Dauer ungemessen war. Sie ist es seit dem
// 2026-08-19 (641 bzw. 921 Jiffies, am laufenden Kampf gemessen), und
// damit zaehlen alle drei Schleifen des Ortes.
void TestSkullKeepController::test_each_input_loop_carries_its_own_measured_duration() {
    assert_eq(RoundTimerService::SKULL_KEEP_COMBAT_DURATION_JIFFIES, 641);
    assert_eq(RoundTimerService::SKULL_KEEP_ATTACK_PROMPT_DURATION_JIFFIES, 921);
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    _move_player_into_corridor(scene);
    scene->set_rng(_seeded(12345));
    scene->_advance_round_timer(0.0);
    assert_eq(scene->get_round_timer()->duration_seconds, SkullKeepController::IDLE_WAIT_SECONDS);
    scene->begin_guardian_combat();
    scene->_advance_round_timer(0.0);
    scene->_advance_round_timer(0.0);
    assert_eq(scene->get_round_timer()->duration_seconds, SkullKeepController::COMBAT_WAIT_SECONDS);
    scene->queue_free();
}

// Z. 501 -> 519: der abgelaufene Kampfzaehler gibt "WARTEN..." aus und
// endet auf `GOTO1000` -- die Waechter sind danach dran.
void TestSkullKeepController::test_combat_timeout_waits_and_lets_the_guardians_move() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    _move_player_into_corridor(scene);
    scene->set_rng(_seeded(777));
    scene->begin_guardian_combat();
    TypedArray<Vector2i> offsets_before;
    for (Ref<SkullKeepGuardian> guardian : scene->get_guardians()) {
        offsets_before.append(guardian->offset);
    }
    scene->_advance_round_timer(0.0);
    scene->_advance_round_timer(0.0);
    scene->_advance_round_timer(SkullKeepController::COMBAT_WAIT_SECONDS + 0.1);
    assert_true(_message_text(scene).contains("WARTEN"_s));
    bool moved = false;
    TypedArray<Ref<SkullKeepGuardian>> guardians = scene->get_guardians();
    for (Int i = 0, i_end = guardians.size(); i < i_end; ++i) {
        if (guardians[i]->offset != offsets_before[i]) {
            moved = true;
            break;
        }
    }
    assert_true(moved, "Z. 519 endet auf GOTO1000: die Waechter ziehen"_s);
    scene->queue_free();
}

// Das Gegenstueck: die Kampfschleife ist LAENGER als die Erkundung
// (641 gegen 529 Jiffies). Nach der Erkundungsdauer darf im Kampf noch
// nichts passiert sein -- sonst traegt der Port dort die falsche Konstante.
void TestSkullKeepController::test_combat_counter_outlasts_the_exploration_duration() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    _move_player_into_corridor(scene);
    scene->set_rng(_seeded(999));
    scene->begin_guardian_combat();
    scene->_advance_round_timer(0.0);
    scene->_advance_round_timer(0.0);
    scene->_advance_round_timer(SkullKeepController::IDLE_WAIT_SECONDS + 0.1);
    assert_false(_message_text(scene).contains("WARTEN"_s));
    assert_eq(scene->get_input_mode(), SkullKeepController::InputMode::GUARDIAN_COMBAT);
    scene->queue_free();
}

// Z. 602 -> 607: laeuft die Richtungsabfrage ab, antwortet der Ort "KEINE"
// und der Zug ist trotzdem verbraucht.
void TestSkullKeepController::test_attack_prompt_timeout_answers_keine() {
    Ref<SkullKeepController> scene = _scene();
    Ref<GameStateData> state = _prepared_state(scene);
    state->character->equipped_weapon_id = DragonLairCombatService::ZAUBERSCHWINGE_WEAPON_ID;
    _move_player_into_corridor(scene);
    scene->set_rng(_seeded(23));
    scene->begin_guardian_combat();
    _press(scene, KEY_A);
    assert_eq(scene->get_input_mode(), SkullKeepController::InputMode::AWAITING_ATTACK_DIRECTION);
    scene->_advance_round_timer(0.0);
    scene->_advance_round_timer(0.0);
    assert_eq(scene->get_round_timer()->duration_seconds, SkullKeepController::ATTACK_PROMPT_WAIT_SECONDS);
    scene->_advance_round_timer(SkullKeepController::ATTACK_PROMPT_WAIT_SECONDS + 0.1);
    assert_true(_message_text(scene).contains("KEINE"_s));
    assert_eq(scene->get_input_mode(), SkullKeepController::InputMode::GUARDIAN_COMBAT);
    scene->queue_free();
}

// Ein Modus OHNE Vorbild-Zaehler haelt ihn an: die Ausgangsfrage
// (Z. 3300-3302) ist eine reine `GETU$`-Schleife.
void TestSkullKeepController::test_counter_pauses_in_a_loop_without_a_counter() {
    Ref<SkullKeepController> scene = _scene();
    Ref<GameStateData> state = _prepared_state(scene);
    Int before = state->turn_counter_state->turns;
    scene->get_player()->map_position = scene->get_map_data()->get_entry_position() + Vector2i(0, 1);
    scene->_start_exit_confirmation();
    assert_eq(scene->get_input_mode(), SkullKeepController::InputMode::EXIT_CONFIRMATION);
    for (Int i = 0; i < 5; ++i) {
        scene->_advance_round_timer(SkullKeepController::IDLE_WAIT_SECONDS);
    }
    assert_true(scene->get_round_timer()->is_paused());
    assert_eq(state->turn_counter_state->turns, before);
    scene->queue_free();
}

// --- Die waagerechte Bewegungsgrenze (Z. 230/234) ------------------------
//
//     230 PRINT"WESTEN{13}":J=PEEK(891):IFJ>11ORJ<10ORX=.GOTO214
//     234 PRINT"OSTEN{13}":J=PEEK(893):IFJ>11ORJ<10ORX=32GOTO214
//
// `X` ist die SPIELERspalte. Die Schädelfeste ist 35 Spalten breit; Z. 234
// macht die Spalten 33 und 34 unerreichbar, obwohl dort je 15 begehbare
// Zellen liegen. Nord und Süd haben keine solche Grenze (Z. 210/220).
//
// Der Schlüssel `movement_bounds` stand mit Quellenangabe in
// `data/skull_keep/skull_keep.json` und wurde von keinem Skript gelesen
// (Abweichung Nr. 99).

void TestSkullKeepController::test_east_is_blocked_at_column_32() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    Ref<CityPlayerController> player = scene->get_player();
    player->configure(scene->get_map_data(), Vector2i(32, 36));
    String result = player->try_move(Vector2i::RIGHT);
    assert_eq(result, CityPlayerController::RESULT_BLOCKED, "Z. 234 `ORX=32`"_s);
    assert_eq(player->map_position, Vector2i(32, 36));
    scene->queue_free();
}

// Bewegliches Prüfmaß: eine Spalte weiter westlich gilt die Grenze nicht,
// und das Zielfeld (32|34) ist begehbar.
void TestSkullKeepController::test_east_still_works_one_column_before_the_bound() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    Ref<CityPlayerController> player = scene->get_player();
    player->configure(scene->get_map_data(), Vector2i(31, 34));
    String result = player->try_move(Vector2i::RIGHT);
    assert_eq(result, CityPlayerController::RESULT_MOVED);
    assert_eq(player->map_position, Vector2i(32, 34));
    scene->queue_free();
}

// Die Grenze gilt NUR waagerecht -- Z. 210/220 tragen kein `ORX=`.
void TestSkullKeepController::test_the_bound_does_not_touch_north_and_south() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    Ref<CityMapData> map_data = scene->get_map_data();
    Ref<CityPlayerController> player = scene->get_player();
    // Ein senkrechtes Nachbarpaar in Spalte 32 suchen.
    bool found = false;
    for (Int y = 1, y_end = map_data->height - 1; y < y_end; ++y) {
        Vector2i here = Vector2i(32, y);
        Vector2i below = Vector2i(32, y + 1);
        if (map_data->is_walkable(here) && map_data->is_walkable(below)) {
            player->configure(map_data, here);
            assert_eq(player->try_move(Vector2i::DOWN), CityPlayerController::RESULT_MOVED);
            found = true;
            break;
        }
    }
    assert_true(found, "Aufbau taugt nicht: kein senkrechtes Nachbarpaar in Spalte 32"_s);
    scene->queue_free();
}

// Und am Westrand steht dieselbe Sperre (Z. 230 `ORX=.`) -- dort deckt sie
// sich mit der Kartengrenze, ist also nicht getrennt beobachtbar; geprüft
// wird nur, dass sie nichts Falsches tut.
void TestSkullKeepController::test_west_at_column_zero_stays_blocked() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    Ref<CityPlayerController> player = scene->get_player();
    player->configure(scene->get_map_data(), Vector2i(0, 23));
    assert_eq(player->try_move(Vector2i::LEFT), CityPlayerController::RESULT_BLOCKED);
    assert_eq(player->map_position, Vector2i(0, 23));
    scene->queue_free();
}

// Gegenprobe für die anderen Orte: ohne `movement_bounds` in der
// Kartendatei darf die neue Sperre gar nichts bewirken.
void TestSkullKeepController::test_other_locations_have_no_movement_bound() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    Ref<CityMapData> trisdic = loader->load_path("res://data/cities/trisdic.json"_s);
    assert_true(trisdic != nullptr, loader->last_error);
    assert_eq(trisdic->movement_bound_x_min, -1);
    assert_eq(trisdic->movement_bound_x_max, -1);
    assert_true(trisdic->is_horizontal_move_allowed(Vector2i(0, 5), Vector2i::LEFT));
    assert_true(trisdic->is_horizontal_move_allowed(Vector2i(34, 5), Vector2i::RIGHT));
}

// Abweichung Nr. 153. Der Waffenblock der Schaedelfeste sieht dem des
// Drachenhorts zum Verwechseln aehnlich -- bis auf EIN Wort am Zeilenende:
//
//     twnn 3052 …PRINT"NOCH NICHT!{13}":RETURN
//     twnq 3552 …PRINT"NOCH NICHT!{13}
//     twnq 3560 GOSUB990:PRINT"{9E}DU FLIEHST...{13}":FORI=0TO3E3:NEXT:RUN
//
// `twnq` Z. 3552 hat **kein** `RETURN` -- der Block faellt auf Z. 3560
// durch: Wartepunkt, "DU FLIEHST...", und `RUN` startet den Treiber neu.
// Der Spieler steht danach wieder am Eingang (Z. 25 `X=17:Y=36`).
// Der Waechterwurf ist hier stillzulegen. (17|20) traegt Kachel 11 =
// `SkullKeepCombatService.CORRIDOR_TILE`, und Z. 102 wuerfelt einmal je
// Zug auf jeder Gangkachel -- `test_a_non_movement_key_still_rolls_the_ambush`
// belegt, dass auch eine Nicht-Bewegungstaste den Rundenkopf durchlaeuft.
// `W` wuerfelt also mit. Ohne gesetzten Seed nimmt der Controller einen
// unbelegten `RandomNumberGenerator.new()`, und die beiden Tests kippen mit
// 1/16 in den Waechterkampf: im Gesamtlauf vom 2026-08-22 fiel
// `test_w_with_the_weapon_leaves_the_player_where_he_is` mit
// "Expected 0, got 2" -- 2 ist `InputMode.GUARDIAN_COMBAT`.
void TestSkullKeepController::test_w_without_the_weapon_throws_the_player_out() {
    Ref<SkullKeepController> scene = _scene();
    Ref<GameStateData> state = _prepared_state(scene);
    state->character->owned_weapon_ids = TypedArray<Int>();
    scene->get_player()->map_position = Vector2i(17, 20);
    scene->set_rng(_seeded(4711));
    _press(scene, KEY_W);
    assert_true(_message_text(scene).contains("NOCH NICHT!"_s), "Z. 3550/3552"_s);
    assert_eq(
        scene->get_input_mode(), SkullKeepController::InputMode::AWAITING_FLIGHT_KEY,
        "Z. 3560 beginnt mit GOSUB990 -- erst auf eine Taste geht es weiter"_s);
    _press(scene, KEY_SPACE);
    assert_true(_message_text(scene).contains("DU FLIEHST"_s), "Z. 3560"_s);
    assert_eq(scene->get_player()->map_position, scene->get_map_data()->get_entry_position(), "RUN laeuft ueber Z. 25 X=17:Y=36"_s);
    assert_eq(scene->get_input_mode(), SkullKeepController::InputMode::MOVEMENT);
    scene->queue_free();
}

// Abweichung Nr. 332: der Wartepunkt von Z. 3560 ist die Eckmarke (Z. 990),
// und Z. 990 faellt in Z. 999 (`SYS5681:SYS5681`) durch. `DU FLIEHST...`
// steht damit gelb EINE Zeile unter `NOCH NICHT!` -- der Port hatte keine
// Marke und ueberschrieb die letzte Zeile mit `show_message()`.
void TestSkullKeepController::test_the_flight_waits_in_the_corner_and_scrolls_twice() {
    Ref<SkullKeepController> scene = _scene();
    Ref<GameStateData> state = _prepared_state(scene);
    state->character->owned_weapon_ids = TypedArray<Int>();
    scene->get_player()->map_position = Vector2i(17, 20);
    scene->set_rng(_seeded(4711));
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    _press(scene, KEY_W);
    Array lines = screen->get("_message_lines"_s).to<Array>();
    assert_true(screen->has_corner_wait_marker(), "Z. 990: die Marke in Zelle 2023, war: %s"_s % array({lines}));
    _press(scene, KEY_SPACE);
    lines = screen->get("_message_lines"_s).to<Array>();
    Int at = lines.rfind("DU FLIEHST..."_s);
    assert_true(at > 1, "war: %s"_s % array({lines}));
    if (at <= 1) {
        scene->queue_free();
        return;
    }
    // Die geloeschte Marke hinterlaesst ein Leerzeichen in Spalte 39.
    assert_eq(to_string(lines[at - 2]).strip_edges(), "NOCH NICHT!"_s, "keine Cursorzeile, war: %s"_s % array({lines}));
    assert_eq(lines[at - 1], ""_s, "eine Leerzeile, war: %s"_s % array({lines}));
    assert_eq(screen->_message_line_colors[at], IngameScreen::YELLOW_MESSAGE_COLOR(), "{9E}"_s);
    scene->queue_free();
}

// Das bewegliche Pruefmass: MIT der Schwinge passiert nichts dergleichen --
// Z. 3544 hat sein `RETURN`, der Spieler bleibt stehen. Ohne diesen
// Gegenfall waere der Test darueber auch dann gruen, wenn jede W-Taste den
// Ort neu startete.
void TestSkullKeepController::test_w_with_the_weapon_leaves_the_player_where_he_is() {
    Ref<SkullKeepController> scene = _scene();
    Ref<GameStateData> state = _prepared_state(scene);
    state->character->owned_weapon_ids = array_of<Int>({DragonLairCombatService::ZAUBERSCHWINGE_WEAPON_ID});
    scene->get_player()->map_position = Vector2i(17, 20);
    scene->set_rng(_seeded(4711));
    _press(scene, KEY_W);
    assert_eq(scene->get_input_mode(), SkullKeepController::InputMode::MOVEMENT);
    assert_eq(scene->get_player()->map_position, Vector2i(17, 20), "Z. 3544 RETURN"_s);
    scene->queue_free();
}

// --- Der Bildschirmeffekt des BANNBRECHERs (twnq Z. 3026-3030) ----------
//
//   3026 FORI=0TO500:NEXT:POKE51200,15:SYS4361:FORI=0TO500:NEXT:POKE51200,12:SYS4361
//   3028 FORI=0TO500:NEXT:POKE51200,11:SYS4361:FORI=0TO500:NEXT:POKE51200,0:SYS4361
//   3030 POKE51200,1:GOTO100
//
// 51200 ist $C800+0, die Farbtabellenzelle der Kachel 0 -- also des Felses,
// aus dem Z. 3021 die Gaenge schlaegt. Der Spruch blendet die verbliebenen
// Waende aus und stellt sie danach wieder weiss.

void TestSkullKeepController::test_the_bannbrecher_fade_uses_the_four_original_colours() {
    assert_eq(
        SkullKeepController::BANNBRECHER_FADE_COLOR_INDICES(), array_of<Int>({15, 12, 11, 0}),
        "Z. 3026/3028 poken 15, 12, 11 und 0 in dieser Reihenfolge"_s);
    assert_eq(SkullKeepController::ROCK_COLOR_INDEX, 1, "Z. 2 faerbt den Fels weiss, Z. 3030 stellt genau das zurueck"_s);
    assert_eq(SkullKeepController::ROCK_TILE_ID, 0, "Z. 3021 macht aus Kachel 0 die Gangkachel 11"_s);
}

// Bei `0.0` laeuft die Ausblendung ohne jedes `await` durch -- der Test
// sieht deshalb den Endzustand, ohne dass eine Coroutine offen bleibt.
void TestSkullKeepController::test_the_bannbrecher_fade_leaves_the_rock_white() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    scene->bannbrecher_fade_step_seconds = 0.0;
    scene->_ingame_screen->spell_concentration_seconds = 0.0;
    Ref<TileData> tile_data = scene->_rock_tile_data();
    assert_true(tile_data != nullptr, "die Felskachel muss im TileSet stehen"_s);
    // Das bewegliche Pruefmass: der Fels ist ohnehin weiss. Ohne eine
    // Fremdfarbe davor waere dieser Test auch dann gruen, wenn die
    // Ausblendung gar nichts taete.
    tile_data->modulate = Color::RED;
    scene->_play_bannbrecher_wall_fade();
    assert_eq(tile_data->modulate, C64Palette::color(SkullKeepController::ROCK_COLOR_INDEX), "Z. 3030 stellt den Fels auf weiss zurueck"_s);
    scene->queue_free();
}

// `TileData.modulate` gilt fuer ALLE Zellen einer Kachel -- dieselbe
// Reichweite wie `$C800 + tile_id` im Original. Der Test haelt fest, dass
// die Ausblendung nicht etwa eine einzelne Zelle faerbt.
void TestSkullKeepController::test_the_fade_targets_the_tile_not_a_single_cell() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    Ref<TileData> tile_data = scene->_rock_tile_data();
    assert_true(tile_data != nullptr);
    tile_data->modulate = C64Palette::color(0);
    Ref<TileData> again = scene->_rock_tile_data();
    assert_eq(again->modulate, C64Palette::color(0), "derselbe TileData-Eintrag, egal wie oft er geholt wird"_s);
    tile_data->modulate = C64Palette::color(SkullKeepController::ROCK_COLOR_INDEX);
    scene->queue_free();
}

// Die Verdrahtung: nicht nur, dass die Ausblendung existiert, sondern dass
// ein gelungener Spruch sie auch ausloest. Der Zauberwurf (Z. 3018
// `IFRND(TI)*20+1>CH`) ist geseedet und die Charisma hoch, sonst haenge der
// Test an einem Los.
void TestSkullKeepController::test_a_successful_bannbrecher_runs_the_wall_fade() {
    Ref<SkullKeepController> scene = _scene();
    Ref<GameStateData> state = _prepared_state(scene);
    state->character->known_spell_ids = array_of<Int>({5});
    state->character->astral_energy = 100;
    state->character->astral_energy_max = 100;
    state->character->charisma = 21;
    // BLUTFLECHTE (3), TOTENBLUME (5), ALRAUNE (7) -- die G64-Maske des
    // BANNBRECHERs ($A8). Bis zum 2026-08-23 stand hier ZIRBELKRAUT (4)
    // aus der Referenzauflage; siehe AGENTS.md und Abweichung Nr. 168.
    for (Int ingredient_id : array_of<Int>({3, 5, 7})) {
        state->character->set_ingredient_quantity(ingredient_id, 2);
    }
    scene->bannbrecher_fade_step_seconds = 0.0;
    scene->_ingame_screen->spell_concentration_seconds = 0.0;
    scene->begin_bannbrecher_conversation();
    Ref<NonCombatSpellConversation> conversation = scene->get_bannbrecher_conversation();
    assert_true(conversation != nullptr, "der Ort bietet nur diesen einen Spruch an"_s);
    conversation->rng->set_seed(1);
    Ref<TileData> tile_data = scene->_rock_tile_data();
    assert_true(tile_data != nullptr);
    // Fremdfarbe davor, sonst waere der Test auch ohne jede Wirkung gruen.
    tile_data->modulate = Color::RED;
    _press(scene, KEY_J);
    assert_true(
        conversation->state->last_result != nullptr && conversation->state->last_result->success,
        "der Spruch muss gelingen, sonst prueft der Test den falschen Zweig"_s);
    assert_eq(
        tile_data->modulate, C64Palette::color(SkullKeepController::ROCK_COLOR_INDEX),
        "Z. 3026-3030 laufen und hinterlassen den Fels weiss"_s);
    scene->queue_free();
}

// Nr. 511: bis zum Ende der Ausblendung steht der gebannte Fels noch da
// (`SYS4361` faerbt nur), der Rundenkopf wartet, und keine Taste gilt.
void TestSkullKeepController::test_the_rock_stays_visible_until_the_fade_is_over() {
    Ref<SkullKeepController> scene = _scene();
    Ref<GameStateData> state = _prepared_state(scene);
    state->character->known_spell_ids = array_of<Int>({5});
    state->character->astral_energy = 100;
    state->character->charisma = 21;
    for (Int ingredient_id : array_of<Int>({3, 5, 7})) {
        state->character->set_ingredient_quantity(ingredient_id, 2);
    }
    Int turns = state->turn_counter_state->turns;
    Int before = _rock_cells(scene);
    assert_true(before > 0, "am Startfeld muss Fels zu sehen sein"_s);
    scene->begin_bannbrecher_conversation();
    scene->get_bannbrecher_conversation()->rng->set_seed(1);
    _press(scene, KEY_J);
    assert_true(scene->_is_transitioning, "die Bildfolge laeuft"_s);
    assert_eq(_rock_cells(scene), before, "der Fels verschwindet erst nach dem Ausblenden"_s);
    assert_eq(state->turn_counter_state->turns, turns, "Z. 3030 `GOTO100`: der Zug kommt danach"_s);
    _press(scene, KEY_X);
    assert_eq(scene->_held_key != nullptr ? scene->_held_key->keycode : 0, KEY_X, "die Taste wartet im Puffer"_s);
    assert_eq(state->turn_counter_state->turns, turns);
    scene->_is_transitioning = false;
    scene->_replay_held_key();
    assert_eq(state->turn_counter_state->turns, turns + 1, "danach gilt sie"_s);
    assert_true(scene->_held_key == nullptr);
    scene->queue_free();
}

Int TestSkullKeepController::_rock_cells(Ref<SkullKeepController> scene) {
    Int count = 0;
    for (Vector2i cell : scene->_tile_layer->get_used_cells()) {
        if (scene->_tile_layer->get_cell_atlas_coords(cell).x == SkullKeepController::ROCK_TILE_ID) {
            count += 1;
        }
    }
    return count;
}

// ----- Die Farbanimation des Abspanns (Abweichung Nr. 240.7) -------------

// **Die Ebene, auf der es zaehlt.** Die Extraktions- und Ladertests pruefen
// Daten und Schritte; ob der Controller sie ANWENDET, sehen sie nicht. Bis
// zum 2026-09-03 verwarf `_render_credits_steps()` den Rueckgabewert von
// `render()` -- jede `Pause.DELAY` waere liegengeblieben, und die
// Farbanimation waere ohne Wirkung durchgelaufen.
//
// `credits_delay_scale = 0.0` laesst den Abspann ohne jedes `await` laufen,
// der Test kostet also keine vier Sekunden.
void TestSkullKeepController::test_the_credits_paint_the_explosion_colours() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    scene->credits_delay_scale = 0.0;
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    assert_true(screen != nullptr, "IngameScreen fehlt"_s);
    scene->_start_credits();
    // Der Abspann haelt beim ersten Wartepunkt (Z. 5016) an -- bis dahin
    // ist noch keine Farbe gesetzt.
    assert_eq(screen->get_background_color(), Color::BLACK, "vor der Explosion schwarz"_s);
    // Durch alle Tastendrucke bis ans Ende.
    for (Int _step = 0; _step < 40; ++_step) {
        if (scene->_step_renderer->pause != LocationDialogueRenderer::Pause::PAGE_KEY) {
            break;
        }
        Ref<InputEventKey> event = make<InputEventKey>();
        event->physical_keycode = KEY_SPACE;
        event->pressed = true;
        scene->_handle_credits_input(event);
    }
    // Z. 5050 `POKEV+33,0` ist die letzte Farbe der Animation.
    assert_eq(screen->get_background_color(), C64Palette::color(0), "der Abspann endet auf Schwarz (Z. 5050)"_s);
    // Und die Landschaft traegt die letzte Kachelfarbe aus Z. 5038.
    Ref<TileData> tile_data = scene->_tile_data(4);
    assert_true(tile_data != nullptr, "Kachelart 4 fehlt im Atlas"_s);
    assert_eq(tile_data->modulate, C64Palette::color(11), "Z. 5038 POKE51204,11"_s);
    scene->queue_free();
}

// Bewegliches Pruefmass: BEIDE Kachelarten des Originals werden gefaerbt,
// nicht nur die erste. `POKE51204` und `POKE51208` stehen immer als Paar.
void TestSkullKeepController::test_both_landscape_tiles_get_the_same_colour() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    scene->credits_delay_scale = 0.0;
    scene->_apply_credits_screen_color("landscape:7"_s);
    for (Int tile_id : SkullKeepController::LANDSCAPE_TILE_IDS()) {
        Ref<TileData> tile_data = scene->_tile_data(tile_id);
        assert_true(tile_data != nullptr, "Kachelart %d fehlt"_s % tile_id);
        assert_eq(tile_data->modulate, C64Palette::color(7), "Kachel %d"_s % tile_id);
    }
    assert_eq(SkullKeepController::LANDSCAPE_TILE_IDS(), array_of<Int>({4, 8}));
    scene->queue_free();
}

// ----- Der emporgeschleuderte Spieler (Abweichung Nr. 240.8.1) -----------

// **Die Ebene, auf der es zaehlt.** Extraktions- und Ladertests sehen die
// Daten; ob der Controller ein 32x32-Bild an die Stelle setzt, die die
// VIC-Register nennen, sehen sie nicht.
//
// `twnq` Z. 5130 `POKEV,104:POKEV+1,130` -- die VIC-Spritekoordinate zaehlt
// ab dem Rahmenrand, also Bildschirmpixel (104-24|130-50) = (80|80).
void TestSkullKeepController::test_the_flier_sprite_sits_at_eighty_eighty() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    scene->credits_delay_scale = 0.0;
    scene->_start_credits();
    scene->_show_credits_picture("flier_block_63"_s);
    Ref<Sprite2D> sprite = scene->get_credits_sprite();
    assert_true(sprite != nullptr, "Abspannbild fehlt"_s);
    assert_eq(sprite->position, Vector2(80.0, 80.0), "Spriteposition"_s);
    assert_true(sprite->texture != nullptr, "Textur fehlt"_s);
    assert_eq(sprite->texture->get_size(), Vector2(32.0, 32.0), "doppelt hoch und breit"_s);
    assert_true(sprite->visible, "Sprite ist unsichtbar"_s);
    scene->queue_free();
}

// **Bewegliches Pruefmass gegen eine bewusste Kopplung.** Z. 5134 schaltet
// das Sprite mit `POKEV+21,0` aus und druckt im selben Zug den
// Strahlenkranz. Im Port belegen beide DENSELBEN Bildknoten, der Kranz
// verdraengt die Figur also von selbst -- ein eigener Ausblendeschritt
// waere fuer genau diese eine Stelle gebaut worden.
//
// Wenn diese Annahme je bricht (zwei Knoten, ein z_index-Umbau), bleibt die
// Figur ueber dem Kranz stehen und dieser Test faellt.
void TestSkullKeepController::test_the_light_burst_replaces_the_flier() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    scene->credits_delay_scale = 0.0;
    scene->_start_credits();
    for (Int _step = 0; _step < 40; ++_step) {
        if (scene->_step_renderer->pause != LocationDialogueRenderer::Pause::PAGE_KEY) {
            break;
        }
        Ref<InputEventKey> event = make<InputEventKey>();
        event->physical_keycode = KEY_SPACE;
        event->pressed = true;
        scene->_handle_credits_input(event);
    }
    Ref<Sprite2D> sprite = scene->get_credits_sprite();
    assert_true(sprite != nullptr, "Abspannbild fehlt"_s);
    Ref<Texture2D> cyan = cast<Texture2D>(scene->_credits->picture("light_burst_cyan"_s).get("texture"_s, Variant()));
    assert_true(cyan != nullptr, "Strahlenkranz fehlt in den Daten"_s);
    assert_eq(sprite->texture, cyan, "am Ende steht der Strahlenkranz, nicht die Figur"_s);
    scene->queue_free();
}

// ----- Der Sieg am Kristall in Bildern (Nr. 515) ------------------------

Vector2i TestSkullKeepController::_hero_cell(Ref<SkullKeepController> scene) {
    return scene->get_player()->map_position - scene->_renderer->viewport_origin;
}

// Z. 5000-5066, Schritt fuer Schritt: der Kristall glueht, die Augen des
// Schaedels wechseln und verloeschen, die Figur vergeht, die Karte weicht dem
// Meer mit der Festung -- und die bleibt hinter dem emporgeschleuderten Helden.
void TestSkullKeepController::test_the_victory_changes_the_picture_step_by_step() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    scene->credits_delay_scale = 0.0;
    scene->get_player()->map_position = SHOCKWAVE_CRYSTAL;
    scene->_draw();
    Ref<CityMapData> map_data = scene->get_map_data();
    scene->_start_credits();
    Dictionary glow = dict({{Vector2i(-1, 0), 30}, {Vector2i(-2, 0), 23}, {Vector2i(-1, 1), 51}, {Vector2i(-2, 1), 34}});
    for (Vector2i offset : each<Vector2i>(glow.keys())) {
        assert_eq(map_data->get_tile(SHOCKWAVE_CRYSTAL + offset), to_int(glow[offset]), "Z. 5000 %s"_s % array({offset}));
    }
    for (Int tile_id : SkullKeepController::CRYSTAL_TILE_IDS()) {
        assert_eq(scene->_tile_data(tile_id)->modulate, C64Palette::color(1), "Z. 5006, Kachel %d"_s % tile_id);
    }
    scene->_play_dialogue_effect("skull_keep_tiles:-3,-2,8;0,-2,4"_s);
    assert_eq(map_data->get_tile(SHOCKWAVE_CRYSTAL + Vector2i(-3, -2)), 8, "Z. 5018 POKE867,8"_s);
    assert_true(scene->_actor_layer->get_cell_source_id(_hero_cell(scene)) >= 0, "die Figur steht noch"_s);
    scene->_play_dialogue_effect(SkullKeepController::EFFECT_HERO_VANISHES);
    assert_eq(map_data->get_tile(SHOCKWAVE_CRYSTAL), 10, "Z. 5046 POKE892,10"_s);
    assert_eq(scene->_actor_layer->get_cell_source_id(_hero_cell(scene)), -1, "die Figur ist weg"_s);
    scene->_play_dialogue_effect(SkullKeepController::EFFECT_MAP_OFF);
    scene->_draw();
    assert_eq(scene->_tile_layer->get_used_cells().size(), 0, "Z. 5062: der Ausschnitt ist schwarz"_s);
    scene->_show_credits_picture("exploding_crystal"_s);
    scene->_show_credits_picture("flier_block_63"_s);
    Ref<Sprite2D> backdrop = scene->get_credits_backdrop();
    assert_true(backdrop != nullptr && backdrop->visible, "die Festung bleibt hinter der Figur stehen"_s);
    assert_true(backdrop->z_index < scene->get_credits_sprite()->z_index);
    assert_eq(idiv(backdrop->texture->get_width(), backdrop->hframes), 176, "der ganze Kartenausschnitt"_s);
    Ref<Image> flier = scene->get_credits_sprite()->texture->get_image();
    assert_eq(flier->get_pixel(0, 0).a, 0.0, "ein Sprite ist durchsichtig"_s);
    scene->queue_free();
}

TypedArray<Vector2i> TestSkullKeepController::_tiles_with_value(Ref<CityMapData> map_data, Int value) {
    TypedArray<Vector2i> found;
    for (Int y = 0, y_end = map_data->height; y < y_end; ++y) {
        for (Int x = 0, x_end = map_data->width; x < x_end; ++x) {
            if (map_data->get_tile(Vector2i(x, y)) == value) {
                found.append(Vector2i(x, y));
            }
        }
    }
    return found;
}

// **Die Ebene, auf der es zählt.** Die Sequenz kann die fünf Schritte
// tragen und der Controller sie trotzdem verwerfen — bis 2026-09-04 gab es
// den Handler gar nicht, weil die Restliste die Zeile für Farb-RAM hielt.
//
// Kachelart 1 ist der Wall um den Kristall: **28 Zellen** auf der ganzen
// Karte, alle bei y = 1…5. Nach den fünf Durchläufen dürfen genau die zwei
// übrig sein, die links neben der Welle liegen.
void TestSkullKeepController::test_the_shockwave_tears_down_the_wall_around_the_crystal() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    Ref<CityMapData> map_data = scene->get_map_data();
    assert_true(map_data != nullptr, "Karte fehlt"_s);
    scene->get_player()->map_position = SHOCKWAVE_CRYSTAL;
    TypedArray<Vector2i> before = _tiles_with_value(map_data, SkullKeepController::SHOCKWAVE_FROM_TILE);
    assert_eq(before.size(), 28, "der Wall besteht im Original aus 28 Zellen"_s);
    for (Int index = 0; index < 5; ++index) {
        scene->_run_shockwave_row(index);
    }
    TypedArray<Vector2i> after = _tiles_with_value(map_data, SkullKeepController::SHOCKWAVE_FROM_TILE);
    // `FORJ=0TO8` beginnt bei Spalte X−5 = 13, der Wall reicht aber bis 12.
    // Die zwei Zellen dort bleiben im Original stehen.
    assert_eq(
        after, array_of<Vector2i>({Vector2i(12, 4), Vector2i(12, 5)}), "nach der Welle stehen genau die zwei Zellen links davon noch"_s);
    scene->queue_free();
}

// **Bewegliches Prüfmaß gegen die Richtung.** Die Welle läuft von unten
// nach oben (`898-11*I`, I aufsteigend → Y+1 abwärts). Ein vertauschtes
// Vorzeichen fiele einem reinen Endzustandstest nicht auf: nach fünf
// Durchläufen wäre dasselbe weg.
void TestSkullKeepController::test_the_shockwave_runs_bottom_to_top() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    Ref<CityMapData> map_data = scene->get_map_data();
    scene->get_player()->map_position = SHOCKWAVE_CRYSTAL;
    // Erster Durchlauf: Zeile Y+1 = 5. Dort liegt genau eine Wallzelle.
    scene->_run_shockwave_row(0);
    assert_eq(map_data->get_tile(Vector2i(21, 5)), SkullKeepController::SHOCKWAVE_TO_TILE, "I=0 räumt die Zeile UNTER dem Kristall"_s);
    assert_eq(
        map_data->get_tile(Vector2i(14, 1)), SkullKeepController::SHOCKWAVE_FROM_TILE,
        "die oberste Zeile ist beim ersten Durchlauf noch unberührt"_s);
    // Letzter Durchlauf: Zeile Y−3 = 1.
    scene->_run_shockwave_row(4);
    assert_eq(map_data->get_tile(Vector2i(14, 1)), SkullKeepController::SHOCKWAVE_TO_TILE, "I=4 räumt die oberste Zeile"_s);
    scene->queue_free();
}

// Nur Kachelart 1 wird ersetzt (`IFPEEK(K+J)=1`). Der Kristall selbst und
// der Boden rundherum liegen mitten im Wellenbereich und müssen bleiben —
// eine Welle ohne diese Prüfung würde den Kristall wegräumen.
void TestSkullKeepController::test_the_shockwave_leaves_everything_that_is_not_the_wall() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    Ref<CityMapData> map_data = scene->get_map_data();
    scene->get_player()->map_position = SHOCKWAVE_CRYSTAL;
    Dictionary untouched = dict(
        {{Vector2i(15, 2), map_data->get_tile(Vector2i(15, 2))},
         {Vector2i(18, 2), map_data->get_tile(Vector2i(18, 2))},
         {Vector2i(16, 4), map_data->get_tile(Vector2i(16, 4))},
         {Vector2i(17, 4), map_data->get_tile(Vector2i(17, 4))},
         {Vector2i(16, 5), map_data->get_tile(Vector2i(16, 5))}});
    for (Variant position : untouched.keys()) {
        assert_true(
            to_int(untouched[position]) != SkullKeepController::SHOCKWAVE_FROM_TILE, "Testaufbau: %s trägt schon Kachelart 1"_s % position);
    }
    for (Int index = 0; index < 5; ++index) {
        scene->_run_shockwave_row(index);
    }
    for (Variant position : untouched.keys()) {
        assert_eq(map_data->get_tile(position.to<Vector2i>()), to_int(untouched[position]), "%s wurde verändert"_s % position);
    }
    scene->queue_free();
}

// Und der Weg dorthin: der Effekt-Handler muss die fünf Kennungen der
// Sequenz erkennen, statt sie an den Audio-Controller durchzureichen.
void TestSkullKeepController::test_the_effect_handler_recognises_the_shockwave_rows() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    Ref<CityMapData> map_data = scene->get_map_data();
    scene->get_player()->map_position = SHOCKWAVE_CRYSTAL;
    for (Int index = 0; index < 5; ++index) {
        scene->_play_dialogue_effect("%s%d"_s % array({SkullKeepController::SHOCKWAVE_ROW_PREFIX, index}));
    }
    assert_eq(
        _tiles_with_value(map_data, SkullKeepController::SHOCKWAVE_FROM_TILE).size(), 2,
        "der Handler hat die Kennungen nicht ausgeführt"_s);
    scene->queue_free();
}

// ----- Der Sturz ins Nichts (Abweichung Nr. 248) ------------------------

// **Die Ebene, auf der es zählt.** Die Daten können vollständig sein und der
// Controller trotzdem nichts zeichnen. `fall_delay_scale = 0.0` lässt den
// Sturz ohne jedes `await` laufen, `fall_key_after_steps` beendet die
// Warteschleife aus Z. 5222 nach drei Schritten statt auf eine Taste zu
// warten — sonst liefe der Test endlos.
void TestSkullKeepController::_fall_ready(Ref<SkullKeepController> scene) {
    _prepared_state(scene);
    scene->credits_delay_scale = 0.0;
    scene->fall_delay_scale = 0.0;
    scene->fall_key_after_steps = 3;
    scene->_start_credits();
}

// `SYS49440` ($C120): 22 Zeilen zu 22 Zeichen ab Zeile 1, Spalte 1.
Task<void> TestSkullKeepController::test_the_fall_builds_a_twentytwo_row_field() {
    Ref<SkullKeepController> scene = _scene();
    _fall_ready(scene);
    co_await scene->_run_fall_into_nothing();
    // Nach dem letzten Schritt räumt der Sturz auf.
    assert_true(scene->get_fall_rows().is_empty(), "das Feld bleibt stehen"_s);
    scene->queue_free();
}

// Mitten im Sturz: das Feld steht, ist 22 Zeilen hoch, jede Zeile 22
// Zeichen breit, und sitzt auf Zeile 1 / Spalte 1.
void TestSkullKeepController::test_the_fall_field_has_the_original_geometry() {
    Ref<SkullKeepController> scene = _scene();
    _fall_ready(scene);
    Dictionary record = scene->_credits->fall_into_nothing;
    scene->_build_fall_field(record);
    TypedArray<Ref<ColorRect>> rows = scene->get_fall_rows();
    assert_eq(rows.size(), 22, "22 Zeilen"_s);
    for (Int index = 0, index_end = rows.size(); index < index_end; ++index) {
        assert_eq(rows[index]->get_size(), Vector2(22.0 * 8.0, 8.0), "Zeile %d Größe"_s % index);
        assert_eq(rows[index]->position, Vector2(8.0, double((1 + index) * 8)), "Zeile %d Position"_s % index);
    }
    Ref<Sprite2D> figure = scene->get_fall_figure();
    assert_true(figure != nullptr, "die Figur fehlt"_s);
    assert_eq(figure->position, Vector2(88.0, 88.0), "Zeile 11 / Spalte 11"_s);
    scene->queue_free();
}

// **Bewegliches Prüfmaß gegen den Stillstand.** Ein Wirbelschritt muss die
// Farben ÄNDERN — eine Umsetzung, die die Zeiger nicht rotieren lässt,
// bestünde jeden Zähltest und stünde still.
void TestSkullKeepController::test_a_whirl_step_moves_the_bands() {
    Ref<SkullKeepController> scene = _scene();
    _fall_ready(scene);
    Dictionary record = scene->_credits->fall_into_nothing;
    scene->_build_fall_field(record);
    Array table = record.get("colour_table"_s, Array()).to<Array>();
    scene->_fall_step(table, true, 15);
    TypedArray<Color> first;
    for (Ref<ColorRect> rect : scene->get_fall_rows()) {
        first.append(rect->color);
    }
    scene->_fall_step(table, true, 15);
    TypedArray<Color> second;
    for (Ref<ColorRect> rect : scene->get_fall_rows()) {
        second.append(rect->color);
    }
    assert_true(first != second, "die Bänder stehen still"_s);
    // **Und die Richtung.** Der obere Zeiger versorgt die Zeilen 1…11 mit
    // absteigendem Tabellenindex, der untere die Zeilen 22…12; nach dem
    // Schritt sind BEIDE Startzeiger um eins kleiner. Damit trägt Zeile 1
    // danach, was Zeile 2 vorher trug, und Zeile 22, was Zeile 21 trug:
    // **die Bänder laufen aus der Mitte nach außen** — der Tunnel, aus dem
    // der Spieler herausfällt.
    assert_eq(second[0], first[1], "die obere Hälfte läuft nicht nach oben"_s);
    assert_eq(second[21], first[20], "die untere Hälfte läuft nicht nach unten"_s);
    scene->queue_free();
}

// Die Figur überschlägt sich: vier Phasen, dann wieder von vorn. Und sie
// trägt die Farbe aus `$C201` — im Port als `modulate`, weil die Textur
// weiß auf schwarz ist und Schwarz unter Multiplikation Schwarz bleibt.
void TestSkullKeepController::test_the_figure_cycles_four_phases_and_takes_its_colour() {
    Ref<SkullKeepController> scene = _scene();
    _fall_ready(scene);
    Dictionary record = scene->_credits->fall_into_nothing;
    scene->_build_fall_field(record);
    Array table = record.get("colour_table"_s, Array()).to<Array>();
    TypedArray<Ref<Texture2D>> seen;
    for (Int step = 0; step < 4; ++step) {
        scene->_fall_step(table, true, 12);
        seen.append(scene->get_fall_figure()->texture);
    }
    assert_eq(scene->get_fall_figure()->modulate, C64Palette::color(12), "Farbe aus $C201"_s);
    for (Int i = 0, i_end = seen.size(); i < i_end; ++i) {
        for (Int j = i + 1, j_end = seen.size(); j < j_end; ++j) {
            assert_true(seen[i] != seen[j], "Phase %d und %d sind gleich"_s % array({i, j}));
        }
    }
    // Der fünfte Schritt kehrt zur ersten Phase zurück (`AND #$03`).
    scene->_fall_step(table, true, 12);
    assert_eq(scene->get_fall_figure()->texture, seen[0], "der Zähler läuft nicht modulo 4"_s);
    scene->queue_free();
}

// Ab Z. 5230 ist die Figur weg (`SYS49440` am Ende von Z. 5228).
void TestSkullKeepController::test_the_figure_disappears_for_the_last_two_stages() {
    Ref<SkullKeepController> scene = _scene();
    _fall_ready(scene);
    Dictionary record = scene->_credits->fall_into_nothing;
    scene->_build_fall_field(record);
    Array table = record.get("colour_table"_s, Array()).to<Array>();
    scene->_fall_step(table, true, 11);
    assert_true(scene->get_fall_figure()->visible, "die Figur fehlt in Stufe 3"_s);
    scene->_fall_step(table, false, 11);
    assert_false(scene->get_fall_figure()->visible, "die Figur bleibt sichtbar"_s);
    scene->queue_free();
}

// Der Abspann muss NACH dem Sturz weiterlaufen — Z. 5232 endet, dann folgt
// Z. 5240 („WO DU WOHL LANDEN WIRST?"). Wer `Pause.EXTERNAL` nicht
// behandelt, bleibt hier für immer stehen.
void TestSkullKeepController::test_the_credits_continue_after_the_fall() {
    Ref<SkullKeepController> scene = _scene();
    _fall_ready(scene);
    for (Int _step = 0; _step < 60; ++_step) {
        if (scene->_step_renderer->pause != LocationDialogueRenderer::Pause::PAGE_KEY) {
            break;
        }
        Ref<InputEventKey> event = make<InputEventKey>();
        event->physical_keycode = KEY_SPACE;
        event->pressed = true;
        scene->_handle_credits_input(event);
    }
    assert_true(scene->get_fall_rows().is_empty(), "das Sturzfeld steht noch"_s);
    assert_eq(scene->_step_renderer->pause, LocationDialogueRenderer::Pause::ENDED, "der Abspann ist nicht durchgelaufen"_s);
    scene->queue_free();
}

// ----- Der wachsende Golem (Abweichung Nr. 254.1) ------------------------

// Sucht einen Startwert, der den gewuenschten Waechtertyp wuerfelt. `MA`
// faellt in Z. 410 als Erstes, ein paar Versuche reichen also immer.
void TestSkullKeepController::_combat_with_kind(Ref<SkullKeepController> scene, Int kind) {
    // Ohne Karte (headless, ohne Szene) hat die Suche keinen Sinn -- und
    // sechzig Fehlversuche wuerden sechzig Rueckverfolgungsbloecke ins
    // Protokoll schreiben.
    if (scene->get_map_data() == nullptr) {
        assert_true(false, "ohne geladene Karte gibt es keinen Waechterkampf"_s);
        return;
    }
    _move_player_into_corridor(scene);
    for (Int seed_value = 1; seed_value < 60; ++seed_value) {
        scene->set_rng(_seeded(seed_value));
        scene->begin_guardian_combat();
        TypedArray<Ref<SkullKeepGuardian>> guardians = scene->get_guardians();
        if (!guardians.is_empty() && guardians[0]->kind == kind) {
            return;
        }
    }
    assert_true(false, "kein Startwert lieferte den Waechtertyp %d"_s % kind);
}

Vector2i TestSkullKeepController::_guardian_cell(Ref<SkullKeepController> scene) {
    TypedArray<Ref<SkullKeepGuardian>> guardians = scene->get_guardians();
    assert_true(!guardians.is_empty(), "ohne Waechter gibt es nichts zu zeichnen"_s);
    return scene->get_player()->map_position + guardians[0]->offset - scene->_renderer->viewport_origin;
}

// Die Folge haengt als EIGENE Atlasquelle am TileSet -- die 17 Bilder sind
// keine Kachelarten des Ortes und gehoeren deshalb nicht in Quelle 0.
void TestSkullKeepController::test_the_growth_frames_hang_at_the_tileset_as_their_own_source() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    Ref<TileSet> tile_set = scene->_actor_layer->tile_set;
    assert_true(tile_set != nullptr, "ActorLayer ohne TileSet"_s);
    assert_true(tile_set->has_source(SkullKeepController::GOLEM_GROWTH_SOURCE_ID), "die Wachstumsquelle fehlt"_s);
    Ref<TileSetAtlasSource> source = cast<TileSetAtlasSource>(tile_set->get_source(SkullKeepController::GOLEM_GROWTH_SOURCE_ID));
    assert_true(source != nullptr);
    assert_eq(source->get_tiles_count(), 17, "16 Schritte plus den Zustand davor"_s);
    assert_true(
        source != tile_set->get_source(CityMapRenderer::SOURCE_ID), "bewegliches Pruefmass: nicht dieselbe Quelle wie der Kachelatlas"_s);
    scene->queue_free();
}

// **Die Ebene, auf der es zaehlt.** Nicht nur, dass die Folge existiert,
// sondern dass der Waechter aus ihr gezeichnet wird -- und nicht aus dem
// Atlaseintrag der Kachel 40, der uninitialisiertes Zeichenrauschen ist.
void TestSkullKeepController::test_a_standing_golem_is_drawn_from_the_last_growth_frame() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    _combat_with_kind(scene, SkullKeepGuardian::Kind::GOLEM);
    Vector2i cell = _guardian_cell(scene);
    assert_eq(
        scene->_actor_layer->get_cell_source_id(cell), SkullKeepController::GOLEM_GROWTH_SOURCE_ID,
        "der Golem kommt aus der Wachstumsquelle, nicht aus dem Kachelatlas"_s);
    assert_eq(scene->_actor_layer->get_cell_atlas_coords(cell), Vector2i(16, 0), "ausserhalb der Animation steht das letzte Bild"_s);
    scene->queue_free();
}

// Z. 410/424: gesetzt sind die Waechter sofort, zu sehen sind sie noch
// nicht -- Kachel 40 traegt in Bild 0 die Zeichen der Gangkachel.
void TestSkullKeepController::test_the_growth_starts_at_the_corridor_frame() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    _combat_with_kind(scene, SkullKeepGuardian::Kind::GOLEM);
    Vector2i cell = _guardian_cell(scene);
    // Der Zustand, den Z. 424 `SYS4361` hinterlaesst, bevor Z. 426 den
    // ersten Streifen kopiert: Kachel 40 traegt die Zeichen der Gangkachel.
    scene->_golem_growth_frame = 0;
    scene->_draw_guardians();
    assert_eq(scene->_actor_layer->get_cell_source_id(cell), SkullKeepController::GOLEM_GROWTH_SOURCE_ID);
    assert_eq(
        scene->_actor_layer->get_cell_atlas_coords(cell), Vector2i(0, 0), "vor dem ersten Schritt steht der Waechter auf der Gangkachel"_s);
    scene->queue_free();
}

// **Bewegliches Pruefmass gegen ein Durchspringen.** Mit einer Schrittdauer,
// die im Test nie ablaeuft, muss die Animation nach dem ersten Kopierschritt
// stehenbleiben -- Bild 1, nicht Bild 16. Die Pause steht im Original HINTER
// dem Schritt (Z. 428 `...:FORK=0TO5:NEXTK,J,I`), Bild 1 ist also schon
// sichtbar, wenn gewartet wird.
void TestSkullKeepController::test_the_growth_stops_at_the_first_step_while_it_waits() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    _combat_with_kind(scene, SkullKeepGuardian::Kind::GOLEM);
    Vector2i cell = _guardian_cell(scene);
    // Kurz, aber groesser als null: die Funktion setzt Bild 1 und haelt am
    // ersten `await` an. Die Pruefung laeuft synchron dahinter, ist also
    // nicht vom Timer abhaengig -- und die Coroutine ist nach einem
    // Sekundenbruchteil von selbst durch, statt bis zum naechsten
    // Skript-Neuladen offen zu stehen.
    scene->golem_growth_step_seconds = 0.02;
    scene->_golem_growth_frame = 0;
    scene->_draw_guardians();
    scene->_play_golem_growth();
    assert_eq(
        scene->_actor_layer->get_cell_atlas_coords(cell), Vector2i(1, 0), "nach dem ersten Schritt haelt die Animation an der Pause an"_s);
    scene->queue_free();
}

// Nr. 516, Z. 400-428: waehrend des Klangs steht noch die alte Karte, der
// Rest des Textes fehlt, und keine Taste wirkt.
void TestSkullKeepController::test_the_ambush_starts_with_the_warning_alone() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    _move_player_into_corridor(scene);
    scene->ambush_delay_scale = 1.0;
    Int kinds = _count_tile_kinds(scene);
    scene->begin_guardian_combat();
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    assert_eq(lines[lines.size() - 1], SkullKeepCombatService::AMBUSH_LINES()[-1], "war: %s"_s % array({lines}));
    assert_false(lines.has(SkullKeepCombatService::CONFLICT_LINE), "der Kampftext kommt erst nach dem Klang"_s);
    assert_eq(_count_tile_kinds(scene), kinds, "noch die alte Karte"_s);
    assert_true(scene->_is_transitioning, "waehrenddessen wirkt keine Taste"_s);
    scene->queue_free();
}

// Z. 424 `IFMA=.GOTO500`: Phantome ueberspringen Z. 426/428 -- sie bleiben
// die Gangkachel und werden im Port gar nicht erst gezeichnet.
void TestSkullKeepController::test_phantoms_do_not_grow_and_are_not_drawn() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    _combat_with_kind(scene, SkullKeepGuardian::Kind::PHANTOM);
    Vector2i cell = _guardian_cell(scene);
    assert_eq(scene->_actor_layer->get_cell_source_id(cell), -1, "ein Phantom hinterlaesst keine Zelle auf der Akteursebene"_s);
    scene->queue_free();
}

// Die gemessene Dauer, gegen die Rechnung aus den Rohzahlen gehalten --
// nicht gegen eine zweite Literalkopie.
void TestSkullKeepController::test_the_growth_step_carries_the_measured_duration() {
    // 50 Durchlaeufe 2776 Jiffies, leere Zaehlschleife 3, 16 Schritte.
    double measured = (2776.0 - 3.0) / 50.0 / 16.0 / 60.0;
    assert_true(
        absf(SkullKeepController::GOLEM_GROWTH_STEP_SECONDS - measured) < 0.0001,
        "je Schritt (2776-3)/50/16 Jiffies = %f, eingetragen %f"_s % array({measured, SkullKeepController::GOLEM_GROWTH_STEP_SECONDS}));
    assert_true(
        absf(SkullKeepController::GOLEM_GROWTH_STEP_SECONDS * 16.0 - 0.9243) < 0.001,
        "die ganze Animation dauert gut neun Zehntelsekunden"_s);
    // Bewegliches Pruefmass gegen ein stilles Abschalten.
    assert_true(SkullKeepController::GOLEM_GROWTH_STEP_SECONDS > 0.0);
}

// ----- Die Untergangssequenz nach TROFNIH (Abweichung Nr. 254.2) ---------

// Stellt den Spieler mit dem Splitter an den Kristall und tippt das falsche
// Wort. Danach steht die Sequenz unmittelbar bevor.
// Die Schaedelfeste liest `unicode`, nicht den Tastencode (Z. 2020/2240
// lassen auch Umlaute zu) -- `_press()` allein reicht hier nicht.
void TestSkullKeepController::_type_letter(Ref<SkullKeepController> scene, String letter) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->physical_keycode = letter.unicode_at(0);
    event->keycode = letter.unicode_at(0);
    event->unicode = letter.unicode_at(0);
    event->pressed = true;
    scene->_unhandled_input(event);
}

void TestSkullKeepController::_speak_the_doom_word(Ref<SkullKeepController> scene) {
    if (scene->get_map_data() == nullptr) {
        assert_true(false, "ohne geladene Karte gibt es kein Kristall-Raetsel"_s);
        return;
    }
    Ref<GameStateData> state = _prepared_state(scene);
    state->quest_item_state->grant_quest_item(SkullKeepCrystalConversation::SHARD_ITEM_ID);
    scene->get_player()->map_position = SkullKeepCrystalConversation::CRYSTAL_POSITION;
    scene->begin_crystal_conversation();
    for (String letter : array_of<String>({"K"_s, "R"_s, "I"_s, "S"_s})) {
        _type_letter(scene, letter);
    }
    // Bis zur freien Texteingabe durchblaettern. Der Modus allein taugt
    // dafuer nicht: `_process_item_keyword()` setzt ihn schon in Z. 2130,
    // der Wartepunkt hinter "GLEICH WIRD SICH DEIN SCHICKSAL ERFUELLEN."
    // kommt aber erst danach -- der erste getippte Buchstabe waere sonst
    // als Seitenwechsel verbraucht.
    for (Int _page = 0; _page < 20; ++_page) {
        if (scene->_step_renderer->pause != LocationDialogueRenderer::Pause::PAGE_KEY) {
            break;
        }
        _press(scene, KEY_SPACE);
    }
    // KORRIGIERT 2026-09-09 (Abweichung Nr. 291): hier stand `Pause.NONE`,
    // und **das war der Fehler selbst.** `NONE` heisst laut Enum "alle
    // Schritte abgearbeitet, OHNE Wartepunkt" -- der Zustand entstand nur,
    // weil `Kind.TEXT_INPUT` gar keinen Zweig im Renderer hatte und
    // stillschweigend durchfiel. Das Pruefmass hat die Luecke damit
    // festgeschrieben, statt sie zu melden.
    assert_eq(
        scene->_step_renderer->pause, LocationDialogueRenderer::Pause::TEXT_INPUT, "die freie Texteingabe aus Z. 2200 muss offen sein"_s);
    assert_eq(scene->_crystal->mode, SkullKeepCrystalConversation::Mode::AWAITING_SHOUT);
    for (Int index = 0, index_end = SkullKeepCrystalConversation::DOOM_WORD.length(); index < index_end; ++index) {
        _type_letter(scene, SkullKeepCrystalConversation::DOOM_WORD[index]);
    }
    _press(scene, KEY_ENTER);
    // Der Effektschritt steht hinter zwei Wartepunkten (Z. 2300/2316).
    // Weitergeblaettert wird nur BIS die Sequenz gelaufen ist -- danach
    // folgen noch drei Textseiten, und am Ende steht der Spieltod, der den
    // Ort verlaesst und den Bildschirm mitnimmt.
    for (Int _page = 0; _page < 20; ++_page) {
        if (!scene->get_doom_figures().is_empty()) {
            break;
        }
        _press(scene, KEY_SPACE);
    }
    assert_true(!scene->get_doom_figures().is_empty(), "die Untergangssequenz muss vor dem Text gelaufen sein"_s);
}

// **Die Ebene, auf der es zaehlt.** Ohne diesen Test wuerde ein
// `_render_crystal_steps()` ohne Schleife die Sequenz zwar starten, aber
// den Text dahinter nie zeigen -- genau der Fehler, den der Abspann am
// 2026-09-03 hatte.
void TestSkullKeepController::test_the_doom_sequence_runs_and_the_text_follows() {
    Ref<SkullKeepController> scene = _scene();
    scene->doom_delay_scale = 0.0;
    _speak_the_doom_word(scene);
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    assert_true(screen != nullptr, "IngameScreen fehlt"_s);
    // Z. 2426 ist die letzte Farbe der Blinkfolge. Schwarz ist zugleich die
    // Grundfarbe des Ortes -- das bewegliche Pruefmass steht deshalb
    // weiter unten in `test_the_doom_sequence_lights_up_before_it_darkens`.
    assert_eq(screen->get_background_color(), C64Palette::color(0), "die Sequenz endet auf Schwarz (Z. 2426)"_s);
    // Z. 2428-2440 drucken vierzehn Zeilen am Stueck; das Meldungsfenster
    // fasst zwoelf, "WAS HAST DU" ist also schon hochgescrollt. Sichtbar
    // ist der Schluss des Blocks -- und dass er ueberhaupt da ist, heisst:
    // der Renderer ist nach der Sequenz weitergelaufen.
    assert_true(_message_text(scene).contains("VERLOREN!"_s), "Z. 2440 steht hinter der Sequenz, nicht statt ihrer"_s);
    assert_false(_message_text(scene).contains("HERABSAUSEN"_s), "bewegliches Pruefmass: der Text VOR der Sequenz ist weitergescrollt"_s);
    scene->queue_free();
}

// Z. 2404 `POKE892,26` und Z. 2410/2411 `POKE890/891/901/902,10`: die
// Spielerzelle wird zur Explosion, der Kristall daneben zu Lava.
void TestSkullKeepController::test_the_doom_sequence_burns_the_crystal_into_lava() {
    Ref<SkullKeepController> scene = _scene();
    scene->doom_delay_scale = 0.0;
    _speak_the_doom_word(scene);
    Ref<CityMapData> map_data = scene->get_map_data();
    Vector2i centre = SkullKeepCrystalConversation::CRYSTAL_POSITION;
    // Nr. 513: `POKE892,26` legt die Figur auf ihr Feld -- auch wenn der
    // Ausschnitt spaeter noch einmal gezeichnet wird.
    scene->_draw();
    assert_eq(
        scene->_actor_layer->get_cell_atlas_coords(centre - scene->_renderer->viewport_origin),
        scene->_catalog->get_atlas_coords(map_data->city_id, SkullKeepController::FALLEN_PLAYER_TILE),
        "Z. 2404 POKE892,26 -- die Zelle des Spielers"_s);
    for (Vector2i offset : SkullKeepController::DOOM_LAVA_OFFSETS()) {
        assert_eq(map_data->get_tile(centre + offset), SkullKeepController::DOOM_LAVA_TILE, "Lava bei %s"_s % offset);
    }
    // Bewegliches Pruefmass: eine Nachbarzelle, die NICHT im 2x2-Block
    // liegt, darf unveraendert sein.
    assert_ne(map_data->get_tile(centre + Vector2i(1, 0)), SkullKeepController::DOOM_LAVA_TILE, "oestlich des Spielers steht kein POKE"_s);
    scene->queue_free();
}

// Z. 2406-2426: **zwei** Sprites auf derselben Stelle. Der Abspann kommt
// mit einem Knoten aus, weil er den Zeiger umschaltet; hier zeigt Z. 2410
// mit `POKEV+21,3` beide gemeinsam.
void TestSkullKeepController::test_the_doom_sequence_places_two_sprites_on_the_same_spot() {
    Ref<SkullKeepController> scene = _scene();
    scene->doom_delay_scale = 0.0;
    _speak_the_doom_word(scene);
    TypedArray<Ref<Sprite2D>> figures = scene->get_doom_figures();
    assert_eq(figures.size(), 2, "Sprite 0 (Block 15) und Sprite 1 (Block 63)"_s);
    for (Int index = 0, index_end = figures.size(); index < index_end; ++index) {
        Ref<Sprite2D> sprite = figures[index];
        assert_true(sprite != nullptr, "Sprite %d fehlt"_s % index);
        assert_eq(
            sprite->position, SkullKeepController::DOOM_FIGURE_POSITION, "Z. 2406/2408 POKEV,80:POKEV+1,138 -- Bildschirmpixel (56|88)"_s);
        assert_eq(sprite->texture->get_size(), Vector2(32.0, 32.0), "Z. 2406 POKEV+23,3:POKEV+29,3 -- doppelt hoch und breit"_s);
        assert_eq(sprite->texture, load(SkullKeepController::DOOM_FIGURE_PATHS()[index]), "Sprite %d traegt den falschen Block"_s % index);
    }
    assert_ne(figures[0]->texture, figures[1]->texture, "bewegliches Pruefmass: die zwei Bloecke muessen verschieden sein"_s);
    scene->queue_free();
}

// Z. 2428 `POKEV+21,0` -- am Ende sind beide aus.
void TestSkullKeepController::test_the_doom_sequence_switches_both_sprites_off_at_the_end() {
    Ref<SkullKeepController> scene = _scene();
    scene->doom_delay_scale = 0.0;
    _speak_the_doom_word(scene);
    for (Ref<Sprite2D> sprite : scene->get_doom_figures()) {
        assert_false(sprite->visible, "Z. 2428 schaltet beide Sprites aus"_s);
    }
    scene->queue_free();
}

// **`_show_doom_figures()` ist `$D015`.** Bit 0 ist Sprite 0 (Block 15),
// Bit 1 ist Sprite 1 (Block 63) -- und der Wert 3 aus Z. 2410 muss BEIDE
// zeigen. Genau das konnte der Port vor dem 2026-09-04 nicht: er hatte
// einen Bildknoten, dessen Textur gewechselt wurde, und haette die halbe
// Sekunde aus Z. 2410 mit nur einer Figur bestritten.
void TestSkullKeepController::test_the_sprite_enable_mask_is_the_original_register() {
    Ref<SkullKeepController> scene = _scene();
    scene->doom_delay_scale = 0.0;
    _speak_the_doom_word(scene);
    TypedArray<Ref<Sprite2D>> figures = scene->get_doom_figures();
    assert_eq(figures.size(), 2);
    Dictionary erwartet =
        dict({{0, array({false, false})}, {1, array({true, false})}, {2, array({false, true})}, {3, array({true, true})}});
    for (Variant mask : erwartet.keys()) {
        scene->_show_doom_figures(to_int(mask));
        Array soll = erwartet[mask].to<Array>();
        assert_eq(figures[0]->visible, truthy(soll[0]), "POKEV+21,%d -- Sprite 0"_s % mask);
        assert_eq(figures[1]->visible, truthy(soll[1]), "POKEV+21,%d -- Sprite 1"_s % mask);
    }
    scene->queue_free();
}

// Die Blinkfolge selbst: `K=2` vor der Schleife, `K=3-K` im Rumpf, vier
// Farben zu fuenf Schritten. Nachgerechnet ergibt das zwanzig Schritte,
// die mit Sprite 0 beginnen und mit Sprite 1 enden.
void TestSkullKeepController::test_the_blink_alternates_twenty_times_starting_with_sprite_zero() {
    Int mask = 2;
    TypedArray<Int> folge;
    for (Int _color : SkullKeepController::DOOM_BLINK_COLOR_INDICES()) {
        for (Int _step = 0; _step < SkullKeepController::DOOM_BLINK_STEPS_PER_COLOR; ++_step) {
            mask = 3 - mask;
            folge.append(mask);
        }
    }
    assert_eq(folge.size(), 20, "vier Farben zu fuenf Schritten"_s);
    assert_eq(folge[0], 1, "der erste Schritt zeigt Sprite 0 (Block 15)"_s);
    assert_eq(folge[19], 2, "der zwanzigste zeigt Sprite 1 (Block 63)"_s);
    // Und nie beide gleichzeitig -- das ist der Unterschied zu Z. 2410.
    for (Int wert : folge) {
        assert_true(wert == 1 || wert == 2, "im Blinken steht immer nur einer"_s);
    }
}

// Die Zahlen der Sequenz, gegen das Original gehalten statt gegen eine
// zweite Literalkopie.
void TestSkullKeepController::test_the_doom_sequence_carries_the_original_numbers() {
    assert_eq(
        SkullKeepController::DOOM_BLINK_COLOR_INDICES(), array_of<Int>({2, 9, 11, 0}), "Z. 2420/2422/2424/2426 poken 2, 9, 11 und 0"_s);
    assert_eq(SkullKeepController::DOOM_BLINK_STEPS_PER_COLOR, 5, "FORI=0TO4 -- fuenf Schritte je Farbe"_s);
    assert_eq(SkullKeepController::DOOM_BACKGROUND_WHITE, 1, "Z. 2402"_s);
    assert_eq(SkullKeepController::DOOM_BACKGROUND_YELLOW, 7, "Z. 2406"_s);
    assert_eq(SkullKeepController::DOOM_BACKGROUND_LIGHT_RED, 10, "Z. 2410"_s);
    assert_eq(SkullKeepController::DOOM_LAVA_OFFSETS().size(), 4, "890, 891, 901 und 902 -- vier Zellen"_s);
    // Die gemessenen Dauern aus den Rohzahlen, nicht aus einer Kopie.
    assert_true(
        absf(SkullKeepController::DOOM_WAIT_LONG_SECONDS - 647.0 / 20.0 / 60.0) < 0.0005,
        "FORI=0TO500:NEXT -- 647 Jiffies auf 20 Durchlaeufe"_s);
    assert_true(
        absf(SkullKeepController::DOOM_WAIT_SHORT_SECONDS - 532.0 / 20.0 / 60.0) < 0.0005,
        "FORI=0TO400:NEXT -- 532 Jiffies auf 20 Durchlaeufe"_s);
    assert_true(
        absf(SkullKeepController::DOOM_BLINK_STEP_SECONDS - (5738.0 - 2.0) / 20.0 / 20.0 / 60.0) < 0.0005,
        "Z. 2420-2426 -- (5738-2) Jiffies auf 20 Durchlaeufe zu 20 Schritten"_s);
    // Die ganze Sequenz, wie sie der Spieler erlebt.
    double total = SkullKeepController::DOOM_WAIT_LONG_SECONDS + 2.0 * SkullKeepController::DOOM_WAIT_SHORT_SECONDS
                   + 20.0 * SkullKeepController::DOOM_BLINK_STEP_SECONDS;
    assert_true(absf(total - 6.204) < 0.01, "gut sechs Sekunden, gemessen %f"_s % total);
}

// **Bewegliches Pruefmass gegen ein stilles Nichtstun.** Schwarz ist auch
// die Grundfarbe des Ortes; ein Test, der nur den Endzustand prueft, waere
// auch dann gruen, wenn die Sequenz gar nichts faerbte. Mit einer
// Schrittdauer, die im Test nicht ablaeuft, muss die erste Farbe aus
// Z. 2402 stehen -- Weiss.
void TestSkullKeepController::test_the_doom_sequence_lights_up_before_it_darkens() {
    Ref<SkullKeepController> scene = _scene();
    // Der Aufbau bis zur Sequenz laeuft ohne Pausen ...
    scene->doom_delay_scale = 0.0;
    Ref<GameStateData> state = _prepared_state(scene);
    state->quest_item_state->grant_quest_item(SkullKeepCrystalConversation::SHARD_ITEM_ID);
    scene->get_player()->map_position = SkullKeepCrystalConversation::CRYSTAL_POSITION;
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    assert_true(screen != nullptr, "IngameScreen fehlt"_s);
    // ... die Sequenz selbst wird von Hand gestartet und haelt am ersten
    // `await` an, also unmittelbar hinter `POKEV+33,1`.
    scene->doom_delay_scale = 1.0;
    scene->_run_doom_sequence();
    assert_eq(
        screen->get_background_color(), C64Palette::color(SkullKeepController::DOOM_BACKGROUND_WHITE),
        "Z. 2402 POKEV+33,1 -- die Sequenz beginnt weiss"_s);
    assert_ne(screen->get_background_color(), C64Palette::color(0), "und Weiss ist nicht die Grundfarbe des Ortes"_s);
    scene->queue_free();
}

const Dictionary& TestSkullKeepController::RUNTIME_BASE_COLOURS() {
    static const Dictionary value =
        dict({{0, 1}, {1, 11}, {4, 2}, {8, 2}, {22, 14}, {23, 10}, {26, 11}, {30, 1}, {34, 1}, {51, 1}, {87, 1}});
    return value;
}

Ref<SkullKeepTileCatalog> TestSkullKeepController::_loaded_catalog() {
    Ref<SkullKeepTileCatalog> catalog = make<SkullKeepTileCatalog>();
    assert_true(catalog->load_default(), catalog->last_error);
    return catalog;
}

void TestSkullKeepController::test_the_catalog_knows_the_base_colour_of_every_white_tile() {
    Dictionary base_colors = _loaded_catalog()->get_base_color_indices(SkullKeepTileCatalog::LOCATION_ID);
    assert_eq(base_colors.size(), RUNTIME_BASE_COLOURS().size(), "elf Kacheln faerbt `twnq` zur Laufzeit um"_s);
    for (Variant tile_id : RUNTIME_BASE_COLOURS().keys()) {
        assert_true(base_colors.has(tile_id), "Kachel %d fehlt"_s % tile_id);
        assert_eq(
            to_int(base_colors[tile_id]), RUNTIME_BASE_COLOURS()[tile_id].to<Int>(), "Kachel %d traegt die falsche Grundfarbe"_s % tile_id);
    }
}

// **Der Schutz gegen den weissen Fleck.** Ohne `apply_base_colors()` steht
// jede dieser Kacheln unveraendert weiss auf der Karte -- und Weiss ist
// fuer sechs von elf die falsche Farbe.
void TestSkullKeepController::test_the_tileset_carries_the_base_colours_after_loading() {
    Ref<SkullKeepTileCatalog> catalog = _loaded_catalog();
    Ref<CityMapRenderer> renderer = make<CityMapRenderer>();
    Ref<TileSet> tile_set =
        renderer->build_tileset(SkullKeepTileCatalog::TILE_SIZE, SkullKeepTileCatalog::ATLAS_PATH, SkullKeepTileCatalog::TILE_COUNT);
    assert_true(tile_set != nullptr, renderer->last_error);
    Int applied = catalog->apply_base_colors(tile_set, SkullKeepTileCatalog::LOCATION_ID, CityMapRenderer::SOURCE_ID);
    assert_eq(applied, RUNTIME_BASE_COLOURS().size());
    Ref<TileSetAtlasSource> source = cast<TileSetAtlasSource>(tile_set->get_source(CityMapRenderer::SOURCE_ID));
    for (Variant tile_id : RUNTIME_BASE_COLOURS().keys()) {
        Ref<TileData> tile_data = source->get_tile_data(Vector2i(to_int(tile_id), 0), 0);
        assert_eq(
            tile_data->modulate, C64Palette::color(RUNTIME_BASE_COLOURS()[tile_id].to<Int>()), "Kachel %d im Ruhezustand"_s % tile_id);
    }
}

// Und das bewegliche Pruefmass dazu: sechs der elf Grundfarben sind NICHT
// Weiss. Ohne diese Zeile waere der Test oben auch fuer einen Aufruf gruen,
// der `modulate` gar nicht anfasst.
void TestSkullKeepController::test_most_base_colours_are_not_white_at_all() {
    Int tinted = 0;
    for (Variant tile_id : RUNTIME_BASE_COLOURS().keys()) {
        if (RUNTIME_BASE_COLOURS()[tile_id].to<Int>() != 1) {
            tinted += 1;
        }
    }
    assert_eq(tinted, 6, "Kacheln 1, 4, 8, 22, 23 und 26 tragen eine Farbe"_s);
}

// Der Grund fuer die Abweichung: von einer getoenten Kachel aus ist die
// Zielfarbe multiplikativ nicht erreichbar. Weiss trifft alle sechs Stufen
// der Explosion (Z. 5032-5038) exakt.
void TestSkullKeepController::test_the_credits_explosion_hits_every_step_from_white() {
    Color white = C64Palette::color(1);
    for (Int colour_index : array_of<Int>({10, 7, 10, 2, 9, 11})) {
        Color target = C64Palette::color(colour_index);
        assert_eq(white * target, target, "Stufe %d"_s % colour_index);
    }
    // Die Gegenprobe mit der Farbe, die die Kacheln 4 und 8 bis zum
    // 2026-09-05 im Atlas trugen: Rot trifft keine einzige Stufe.
    Color red = C64Palette::color(2);
    for (Int colour_index : array_of<Int>({10, 7, 9, 11})) {
        Color target = C64Palette::color(colour_index);
        assert_ne(red * target, target, "Rot duerfte Stufe %d nicht treffen"_s % colour_index);
    }
}

// Die Rueckstellung nach der Bannbrecher-Ausblendung (Z. 3030
// `POKE51200,1`) muss dieselbe Farbe setzen, die der Katalog als
// Grundfarbe fuehrt -- sonst laufen Konstante und Atlas auseinander.
void TestSkullKeepController::test_the_rock_returns_to_the_colour_the_catalog_carries() {
    Dictionary base_colors = _loaded_catalog()->get_base_color_indices(SkullKeepTileCatalog::LOCATION_ID);
    assert_eq(
        to_int(base_colors[SkullKeepController::ROCK_TILE_ID]), SkullKeepController::ROCK_COLOR_INDEX,
        "Z. 3030 stellt den Fels auf die Farbe zurueck, die er im Ruhezustand hat"_s);
}

// **Die Ebene, auf der es zaehlt.** Die drei Pruefmasse oben sehen den
// Katalog und ein von Hand gebautes TileSet -- ob der Controller den
// Aufruf beim Laden wirklich macht, sehen sie nicht. Ohne ihn steht die
// halbe Karte weiss.
void TestSkullKeepController::test_the_loaded_scene_shows_the_tiles_in_their_base_colour() {
    Ref<SkullKeepController> scene = _scene();
    for (Variant tile_id : RUNTIME_BASE_COLOURS().keys()) {
        Ref<TileData> tile_data = scene->_tile_data(to_int(tile_id));
        assert_true(tile_data != nullptr, "Kachelart %d fehlt"_s % tile_id);
        assert_eq(
            tile_data->modulate, C64Palette::color(RUNTIME_BASE_COLOURS()[tile_id].to<Int>()),
            "Kachel %d steht nach dem Laden in der falschen Farbe"_s % tile_id);
    }
    scene->queue_free();
}

// --- Nr. 317: der Waechterkampf, am G64-Original gemessen ---

Ref<SkullKeepController> TestSkullKeepController::_combat_scene() {
    Ref<SkullKeepController> scene = _scene();
    Ref<GameStateData> state = _prepared_state(scene);
    state->character->equipped_weapon_id = DragonLairCombatService::ZAUBERSCHWINGE_WEAPON_ID;
    _move_player_into_corridor(scene);
    scene->set_rng(_seeded(23));
    Ref<CharacterData> character = _prepared_state(scene)->character;
    character->vitality_max = 999;
    character->vitality = 999;
    scene->begin_guardian_combat();
    return scene;
}

// `▶ATTACKE` / `-RICHTUNG? ` (gelb) -- dann haengt die Antwort an der
// Abfrage: `-RICHTUNG? KEINE`, danach der Cursor.
void TestSkullKeepController::test_the_attack_prompt_and_its_answer_share_one_line() {
    Ref<SkullKeepController> scene = _combat_scene();
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    _press(scene, KEY_A);
    TypedArray<String> lines = screen->_message_lines;
    Int n = lines.size();
    assert_eq(lines[n - 2], IngameScreen::MOVEMENT_CURSOR + SkullKeepController::ATTACK_HEADER, "war: %s"_s % array({lines}));
    assert_eq(lines[n - 1], SkullKeepController::ATTACK_DIRECTION_PROMPT, "war: %s"_s % array({lines}));
    assert_eq(screen->_message_line_colors[n - 1], IngameScreen::PROMPT_COLOR());
    _press(scene, KEY_X);
    lines = screen->_message_lines;
    assert_true(lines.has(SkullKeepController::ATTACK_DIRECTION_PROMPT + "KEINE"_s), "war: %s"_s % array({lines}));
    assert_eq(lines[lines.size() - 1], IngameScreen::MOVEMENT_CURSOR, "war: %s"_s % array({lines}));
    scene->queue_free();
}

// `-RICHTUNG? NORD`, dann Ergebnis und Waechterzug auf eigenen Zeilen.
void TestSkullKeepController::test_the_attack_direction_is_appended_to_the_prompt() {
    Ref<SkullKeepController> scene = _combat_scene();
    _press(scene, KEY_A);
    _press(scene, KEY_UP);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    assert_true(lines.has(SkullKeepController::ATTACK_DIRECTION_PROMPT + "NORD"_s), "war: %s"_s % array({lines}));
    assert_eq(lines[lines.size() - 1], IngameScreen::MOVEMENT_CURSOR, "war: %s"_s % array({lines}));
    scene->queue_free();
}

// Die Farben erben wie im Original: `SCHWER`/`GETROFFEN!` hinter
// `GOLEM HAT DICH` hellrot, der Zustand hinter `GOLEM IST` hellgruen.
void TestSkullKeepController::test_the_combat_colours_are_inherited_like_the_original() {
    Ref<SkullKeepController> scene = _scene();
    TypedArray<Color> colours = scene->_combat_line_colours(
        array_of<String>(
            {"GOLEM HAT DICH"_s, "SCHWER"_s, "GETROFFEN!"_s, "DU PARIERST!"_s, "GUTER TREFFER!"_s, "GOLEM IST"_s, "VERWUNDET"_s}));
    assert_eq(colours[0], IngameScreen::BLOCKED_MESSAGE_COLOR());
    assert_eq(colours[1], IngameScreen::BLOCKED_MESSAGE_COLOR(), "erbt"_s);
    assert_eq(colours[2], IngameScreen::BLOCKED_MESSAGE_COLOR(), "erbt"_s);
    assert_eq(colours[3], IngameScreen::PARRY_MESSAGE_COLOR());
    assert_eq(colours[4], IngameScreen::CYAN_MESSAGE_COLOR());
    assert_eq(colours[5], IngameScreen::LIGHT_GREEN_MESSAGE_COLOR());
    assert_eq(colours[6], IngameScreen::LIGHT_GREEN_MESSAGE_COLOR(), "erbt"_s);
    scene->queue_free();
}

// Nr. 318, am G64-Original gemessen (der letzte Golem faellt):
//   GOLEM IST / GETÖTET! / leer / DU ERHÄLST / 10 PUNKTE. / leer / leer /
//   ---- SIEG! ---- / leer / ▶
void TestSkullKeepController::test_the_last_kill_and_the_victory_carry_the_measured_blank_lines() {
    Ref<SkullKeepController> scene = _combat_scene();
    TypedArray<Ref<SkullKeepGuardian>> guardians = scene->get_guardians();
    Ref<SkullKeepGuardian> golem = SkullKeepGuardian::create(SkullKeepGuardian::Kind::GOLEM, Vector2i::UP);
    golem->hit_points = 0;
    for (Ref<SkullKeepGuardian> guardian : guardians) {
        guardian->hit_points = 0;
    }
    TypedArray<String> lines = array_of<String>({"GOLEM IST"_s, "GETÖTET!"_s});
    lines.append_array(scene->_grant_experience(golem));
    scene->_finish_combat_turn(lines, TypedArray<String>());
    TypedArray<String> shown = scene->get_ingame_screen()->_message_lines;
    TypedArray<String> tail = shown.slice(shown.size() - 10);
    assert_eq(
        tail,
        array(
            {"GOLEM IST"_s, "GETÖTET!"_s, ""_s, "DU ERHÄLST"_s, "10 PUNKTE."_s, ""_s, ""_s, "---- SIEG! ----"_s, ""_s,
             IngameScreen::MOVEMENT_CURSOR}),
        "war: %s"_s % array({shown}));
    scene->queue_free();
}

// ----- Der Schriftzug scrollt mit dem Fenster (Abweichung Nr. 335) -----

// Am Original gemessen: an Wartepunkt Z. 5024 steht der fuenfzeilige
// Schriftzug in Zeile 17-21 -- die zwei Vorschuebe von `GOSUB999` haben ihn
// zwei Zeilen ueber den Fensterboden getragen. Danach wandert er mit jedem
// `SYS5681` weiter und verlaesst oben das Fenster.
void TestSkullKeepController::test_the_demon_scream_scrolls_with_the_window() {
    Ref<SkullKeepController> scene = _scene();
    _prepared_state(scene);
    scene->credits_delay_scale = 0.0;
    scene->_start_credits();
    scene->_show_credits_picture("demon_scream"_s);
    Ref<Sprite2D> sprite = scene->get_credits_sprite();
    assert_true(sprite != nullptr, "Abspannbild fehlt"_s);
    if (sprite == nullptr) {
        scene->queue_free();
        return;
    }
    double start = sprite->position.y;
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    screen->push_blank_line();
    screen->push_blank_line();
    assert_eq(sprite->position.y, start - 2.0 * IngameScreen::CHAR_SIZE.y, "zwei Vorschuebe, zwei Zeilen"_s);
    for (Int _i = 0; _i < IngameScreen::MESSAGE_LOG_LINE_COUNT; ++_i) {
        screen->push_blank_line();
    }
    assert_false(sprite->visible, "aus dem Fenster gescrollt"_s);
    scene->queue_free();
}

// --- Nr. 395: Z. 402 `POKE2,11:SYS5782` -- der Kampf laeuft auf freiem Feld ---

// Ein Gangfeld, dessen noerdlicher Nachbar eine Wand ist.
void TestSkullKeepController::_stand_below_a_wall(Ref<SkullKeepController> scene) {
    Ref<CityMapData> map_data = scene->get_map_data();
    for (Int y = 6, y_end = map_data->height - 6; y < y_end; ++y) {
        for (Int x = 6, x_end = map_data->width - 6; x < x_end; ++x) {
            if (map_data->get_tile(Vector2i(x, y)) == SkullKeepCombatService::CORRIDOR_TILE
                && map_data->get_tile(Vector2i(x, y - 1)) != SkullKeepCombatService::CORRIDOR_TILE) {
                scene->get_player()->map_position = Vector2i(x, y);
                return;
            }
        }
    }
    assert_true(false, "kein Gangfeld unter einer Wand"_s);
}

Int TestSkullKeepController::_count_tile_kinds(Ref<SkullKeepController> scene) {
    Dictionary kinds;
    for (Int y = 0, y_end = CityMapRenderer::VIEWPORT_SIZE.y; y < y_end; ++y) {
        for (Int x = 0, x_end = CityMapRenderer::VIEWPORT_SIZE.x; x < x_end; ++x) {
            kinds.set(scene->_tile_layer->get_cell_atlas_coords(Vector2i(x, y)), true);
        }
    }
    return kinds.size();
}

void TestSkullKeepController::test_the_guardian_fight_takes_place_on_open_floor() {
    Ref<SkullKeepController> scene = _scene();
    _stand_below_a_wall(scene);
    scene->_draw();
    assert_gt(_count_tile_kinds(scene), 1, "auf der Karte sind Waende zu sehen"_s);
    scene->set_rng(_seeded(12345));
    scene->begin_guardian_combat();
    assert_eq(_count_tile_kinds(scene), 1, "im Kampf nur Boden"_s);
    for (Ref<SkullKeepGuardian> guardian : scene->get_guardians()) {
        guardian->offset = Vector2i(4, 4);
    }
    assert_true(scene->_is_free_combat_cell(Vector2i::UP), "wo die Karte eine Wand hat"_s);
    assert_false(scene->_is_free_combat_cell(Vector2i(6, 0)), "ausserhalb des Fensters"_s);
    scene->step_in_combat(Vector2i::UP);
    assert_false(scene->get_ingame_screen()->get("_message_lines"_s).to<Array>().has("BLOCKIERT!"_s));
    scene->queue_free();
}

void TestSkullKeepController::test_the_map_returns_after_the_victory() {
    Ref<SkullKeepController> scene = _scene();
    _stand_below_a_wall(scene);
    scene->set_rng(_seeded(12345));
    scene->begin_guardian_combat();
    for (Ref<SkullKeepGuardian> guardian : scene->get_guardians()) {
        guardian->hit_points = 0;
    }
    scene->_finish_combat_turn(TypedArray<String>(), TypedArray<String>());
    assert_gt(_count_tile_kinds(scene), 1);
    scene->queue_free();
}

// ----- Nr. 466-469: am schnellen Originalkern verglichen (festung.py) -----

Ref<SkullKeepController> TestSkullKeepController::_scene_at(Vector2i position) {
    Ref<SkullKeepController> scene = _scene();
    Ref<CharacterData> character = _prepared_state(scene)->character;
    character->vitality_max = 999;
    character->vitality = 999;
    scene->get_player()->map_position = position;
    scene->_draw();
    return scene;
}

Color TestSkullKeepController::_color_of(Ref<SkullKeepController> scene, String text) {
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    Int at = screen->_message_lines.rfind(text);
    assert_true(at >= 0, "%s fehlt: %s"_s % array({text, str(screen->_message_lines)}));
    return at >= 0 ? screen->_message_line_colors[at] : Color::TRANSPARENT;
}

// Nr. 466: Z. 191 `{9E}`, Z. 240 `{96}`, Z. 3542 `{9E}`.
void TestSkullKeepController::test_the_refusals_carry_the_original_colours() {
    Ref<SkullKeepController> scene = _scene_at(Vector2i(17, 34));
    _prepared_state(scene)->character->owned_weapon_ids.append(DragonLairCombatService::ZAUBERSCHWINGE_WEAPON_ID);
    _press(scene, KEY_I);
    assert_eq(_color_of(scene, "MACH DAS"_s), IngameScreen::YELLOW_MESSAGE_COLOR());
    assert_eq(_color_of(scene, "DRAUSSEN!"_s), IngameScreen::YELLOW_MESSAGE_COLOR());
    _press(scene, KEY_K);
    assert_eq(_color_of(scene, "DAS HAT HIER"_s), IngameScreen::BLOCKED_MESSAGE_COLOR());
    assert_eq(_color_of(scene, "KEINEN SINN!"_s), IngameScreen::BLOCKED_MESSAGE_COLOR());
    _press(scene, KEY_W);
    assert_eq(_color_of(scene, "ZAUBERSCHWINGE"_s), IngameScreen::YELLOW_MESSAGE_COLOR());
    assert_eq(_color_of(scene, "BEREIT!"_s), IngameScreen::YELLOW_MESSAGE_COLOR());
    scene->queue_free();
}

// Nr. 467: Z. 101 springt vor Z. 105 ab -- zwischen Antwort und Ruf steht
// keine leere Befehlszeile.
void TestSkullKeepController::test_the_archdemon_interrupts_without_an_empty_command_line() {
    Ref<SkullKeepController> scene = _scene_at(Vector2i(17, 7));
    _press(scene, KEY_I);
    Array lines = scene->get_ingame_screen()->_message_lines;
    Int at = lines.rfind("DER ERZDÄMON"_s);
    assert_true(at > 0, "war: %s"_s % array({lines}));
    assert_eq(lines[at - 1], "DRAUSSEN!"_s, "war: %s"_s % array({lines}));
    assert_eq(lines.back(), IngameScreen::MOVEMENT_CURSOR);
    scene->queue_free();
}

// Nr. 468: Z. 1010 endet auf `GOTO100`.
void TestSkullKeepController::test_the_victory_costs_a_turn() {
    Ref<SkullKeepController> scene = _combat_scene();
    Ref<TurnCounterState> turns = _prepared_state(scene)->turn_counter_state;
    for (Ref<SkullKeepGuardian> guardian : scene->get_guardians()) {
        guardian->hit_points = 0;
    }
    Int before = turns->turns;
    scene->_finish_combat_turn(TypedArray<String>(), TypedArray<String>());
    assert_eq(turns->turns, before + 1);
    scene->queue_free();
}

// Nr. 469: Z. 214 endet auf `GOTO100` -- auch der blockierte Schritt zaehlt,
// und im Thronsaal schlaegt der Erzdaemon zu.
void TestSkullKeepController::test_a_blocked_step_runs_the_turn_head() {
    Ref<SkullKeepController> scene = _scene_at(Vector2i(20, 7));
    Ref<TurnCounterState> turns = _prepared_state(scene)->turn_counter_state;
    Int before = turns->turns;
    _press(scene, KEY_DOWN);
    Array lines = scene->get_ingame_screen()->_message_lines;
    assert_true(lines.has("BLOCKIERT!"_s), "war: %s"_s % array({lines}));
    assert_true(lines.has("DER ERZDÄMON"_s), "war: %s"_s % array({lines}));
    assert_eq(turns->turns, before + 1);
    scene->queue_free();
}

// Nr. 469: Z. 222 -> 100 -> 105 -> 3300, dann `N` -> 100: zwei Zuege.
void TestSkullKeepController::test_the_exit_question_costs_two_turns() {
    Ref<SkullKeepController> scene = _scene_at(Vector2i(17, 36));
    Ref<TurnCounterState> turns = _prepared_state(scene)->turn_counter_state;
    Int before = turns->turns;
    _press(scene, KEY_DOWN);
    _press(scene, KEY_N);
    assert_eq(turns->turns, before + 2);
    scene->queue_free();
}

// Abweichung Nr. 481: `twnq` Z. 13130 deckelt die Erfahrung bei 999999.
void TestSkullKeepController::test_the_guardian_points_stop_at_the_cap() {
    Ref<SkullKeepController> scene = _combat_scene();
    scene->_get_character()->experience = 999995;
    scene->_grant_experience(SkullKeepGuardian::create(SkullKeepGuardian::Kind::GOLEM, Vector2i::UP));
    assert_eq(scene->_get_character()->experience, 999999);
    scene->queue_free();
}

// Nr. 523: Z. 222 -> 6100 -- der Schritt auf den Ausgang klingt wie jeder andere.
void TestSkullKeepController::test_the_step_onto_the_exit_sounds() {
    Ref<SkullKeepController> scene = _scene_at(Vector2i(17, 36));
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    audio->reset_event_chain();
    audio->effect_state->last_audio_id = ""_s;
    _press(scene, KEY_DOWN);
    assert_eq(audio->effect_state->last_audio_id, audio->event_catalog->get_effect_id("location_step"_s));
    scene->queue_free();
}

static const ClassBinder<TestSkullKeepController> binder_TestSkullKeepController(
    "TestSkullKeepController", "res://tests/test_skull_keep_controller.gd", [](ClassInfo& c) {
        c.test("test_loads_via_the_generic_city_map_loader", &TestSkullKeepController::test_loads_via_the_generic_city_map_loader);
        c.test("test_player_starts_at_the_original_entry", &TestSkullKeepController::test_player_starts_at_the_original_entry);
        c.test(
            "test_exit_is_one_row_south_of_the_entry_and_asks_back",
            &TestSkullKeepController::test_exit_is_one_row_south_of_the_entry_and_asks_back);
        c.test(
            "test_collision_matches_the_original_movement_rule",
            &TestSkullKeepController::test_collision_matches_the_original_movement_rule);
        c.test("test_location_has_no_npcs", &TestSkullKeepController::test_location_has_no_npcs);
        c.test("test_entry_has_at_least_one_walkable_neighbour", &TestSkullKeepController::test_entry_has_at_least_one_walkable_neighbour);
        c.test("test_trigger_cells_are_walkable", &TestSkullKeepController::test_trigger_cells_are_walkable);
        c.test("test_tile_catalog_knows_the_location", &TestSkullKeepController::test_tile_catalog_knows_the_location);
        c.test(
            "test_combat_starts_with_guardians_and_switches_input_mode",
            &TestSkullKeepController::test_combat_starts_with_guardians_and_switches_input_mode);
        c.test(
            "test_the_ambush_keeps_the_direction_line_and_its_blank_lines",
            &TestSkullKeepController::test_the_ambush_keeps_the_direction_line_and_its_blank_lines);
        c.test("test_an_adjacent_guardian_blocks_the_step", &TestSkullKeepController::test_an_adjacent_guardian_blocks_the_step);
        c.test(
            "test_step_in_combat_moves_guardians_not_the_player",
            &TestSkullKeepController::test_step_in_combat_moves_guardians_not_the_player);
        c.test(
            "test_every_action_hands_the_turn_to_the_guardians",
            &TestSkullKeepController::test_every_action_hands_the_turn_to_the_guardians);
        c.test(
            "test_attack_into_empty_direction_stays_in_combat", &TestSkullKeepController::test_attack_into_empty_direction_stays_in_combat);
        c.test("test_combat_ends_when_every_guardian_is_dead", &TestSkullKeepController::test_combat_ends_when_every_guardian_is_dead);
        c.test(
            "test_archdemon_trigger_covers_the_extracted_cells",
            &TestSkullKeepController::test_archdemon_trigger_covers_the_extracted_cells);
        c.test(
            "test_archdemon_and_guardian_triggers_never_overlap",
            &TestSkullKeepController::test_archdemon_and_guardian_triggers_never_overlap);
        c.test(
            "test_archdemon_event_costs_vitality_and_keeps_playing",
            &TestSkullKeepController::test_archdemon_event_costs_vitality_and_keeps_playing);
        c.test(
            "test_archdemon_event_kills_when_vitality_runs_out",
            &TestSkullKeepController::test_archdemon_event_kills_when_vitality_runs_out);
        c.test(
            "test_the_archdemon_appears_before_the_damage_falls",
            &TestSkullKeepController::test_the_archdemon_appears_before_the_damage_falls);
        c.test(
            "test_the_archdemon_stars_fly_from_the_eyes_to_the_player",
            &TestSkullKeepController::test_the_archdemon_stars_fly_from_the_eyes_to_the_player);
        c.test(
            "test_the_strike_shows_its_mark_on_the_target_field",
            &TestSkullKeepController::test_the_strike_shows_its_mark_on_the_target_field);
        c.test("test_w_without_the_zauberschwinge_refuses", &TestSkullKeepController::test_w_without_the_zauberschwinge_refuses);
        c.test(
            "test_w_with_the_zauberschwinge_equips_it_and_drops_the_shield",
            &TestSkullKeepController::test_w_with_the_zauberschwinge_equips_it_and_drops_the_shield);
        c.test("test_an_unknown_key_answers_wie_bitte", &TestSkullKeepController::test_an_unknown_key_answers_wie_bitte);
        c.test("test_the_blocked_keys_keep_their_own_answers", &TestSkullKeepController::test_the_blocked_keys_keep_their_own_answers);
        c.test(
            "test_the_use_refusal_stands_right_below_the_input",
            &TestSkullKeepController::test_the_use_refusal_stands_right_below_the_input);
        c.test("test_a_non_movement_key_still_rolls_the_ambush", &TestSkullKeepController::test_a_non_movement_key_still_rolls_the_ambush);
        c.test(
            "test_space_in_combat_waits_and_hands_the_turn_to_the_guardians",
            &TestSkullKeepController::test_space_in_combat_waits_and_hands_the_turn_to_the_guardians);
        c.test(
            "test_an_unknown_key_in_combat_answers_and_costs_the_turn",
            &TestSkullKeepController::test_an_unknown_key_in_combat_answers_and_costs_the_turn);
        c.test("test_w_in_combat_equips_the_zauberschwinge", &TestSkullKeepController::test_w_in_combat_equips_the_zauberschwinge);
        c.test("test_space_outside_combat_waits", &TestSkullKeepController::test_space_outside_combat_waits);
        c.test(
            "test_attack_with_a_weak_weapon_still_costs_the_turn",
            &TestSkullKeepController::test_attack_with_a_weak_weapon_still_costs_the_turn);
        c.test(
            "test_a_non_direction_key_cancels_the_attack_and_costs_the_turn",
            &TestSkullKeepController::test_a_non_direction_key_cancels_the_attack_and_costs_the_turn);
        c.test(
            "test_idle_timer_uses_the_measured_skull_keep_duration",
            &TestSkullKeepController::test_idle_timer_uses_the_measured_skull_keep_duration);
        c.test("test_idle_timer_triggers_the_wait_action", &TestSkullKeepController::test_idle_timer_triggers_the_wait_action);
        c.test("test_idle_timeout_costs_a_turn", &TestSkullKeepController::test_idle_timeout_costs_a_turn);
        c.test(
            "test_idle_timer_stays_silent_before_the_threshold",
            &TestSkullKeepController::test_idle_timer_stays_silent_before_the_threshold);
        c.test("test_any_key_resets_the_counter", &TestSkullKeepController::test_any_key_resets_the_counter);
        c.test(
            "test_each_input_loop_carries_its_own_measured_duration",
            &TestSkullKeepController::test_each_input_loop_carries_its_own_measured_duration);
        c.test(
            "test_combat_timeout_waits_and_lets_the_guardians_move",
            &TestSkullKeepController::test_combat_timeout_waits_and_lets_the_guardians_move);
        c.test(
            "test_combat_counter_outlasts_the_exploration_duration",
            &TestSkullKeepController::test_combat_counter_outlasts_the_exploration_duration);
        c.test("test_attack_prompt_timeout_answers_keine", &TestSkullKeepController::test_attack_prompt_timeout_answers_keine);
        c.test(
            "test_counter_pauses_in_a_loop_without_a_counter", &TestSkullKeepController::test_counter_pauses_in_a_loop_without_a_counter);
        c.test("test_east_is_blocked_at_column_32", &TestSkullKeepController::test_east_is_blocked_at_column_32);
        c.test(
            "test_east_still_works_one_column_before_the_bound",
            &TestSkullKeepController::test_east_still_works_one_column_before_the_bound);
        c.test("test_the_bound_does_not_touch_north_and_south", &TestSkullKeepController::test_the_bound_does_not_touch_north_and_south);
        c.test("test_west_at_column_zero_stays_blocked", &TestSkullKeepController::test_west_at_column_zero_stays_blocked);
        c.test("test_other_locations_have_no_movement_bound", &TestSkullKeepController::test_other_locations_have_no_movement_bound);
        c.test(
            "test_w_without_the_weapon_throws_the_player_out", &TestSkullKeepController::test_w_without_the_weapon_throws_the_player_out);
        c.test(
            "test_the_flight_waits_in_the_corner_and_scrolls_twice",
            &TestSkullKeepController::test_the_flight_waits_in_the_corner_and_scrolls_twice);
        c.test(
            "test_w_with_the_weapon_leaves_the_player_where_he_is",
            &TestSkullKeepController::test_w_with_the_weapon_leaves_the_player_where_he_is);
        c.test(
            "test_the_bannbrecher_fade_uses_the_four_original_colours",
            &TestSkullKeepController::test_the_bannbrecher_fade_uses_the_four_original_colours);
        c.test(
            "test_the_bannbrecher_fade_leaves_the_rock_white", &TestSkullKeepController::test_the_bannbrecher_fade_leaves_the_rock_white);
        c.test(
            "test_the_fade_targets_the_tile_not_a_single_cell", &TestSkullKeepController::test_the_fade_targets_the_tile_not_a_single_cell);
        c.test(
            "test_a_successful_bannbrecher_runs_the_wall_fade", &TestSkullKeepController::test_a_successful_bannbrecher_runs_the_wall_fade);
        c.test(
            "test_the_rock_stays_visible_until_the_fade_is_over",
            &TestSkullKeepController::test_the_rock_stays_visible_until_the_fade_is_over);
        c.test("test_the_credits_paint_the_explosion_colours", &TestSkullKeepController::test_the_credits_paint_the_explosion_colours);
        c.test("test_both_landscape_tiles_get_the_same_colour", &TestSkullKeepController::test_both_landscape_tiles_get_the_same_colour);
        c.test("test_the_flier_sprite_sits_at_eighty_eighty", &TestSkullKeepController::test_the_flier_sprite_sits_at_eighty_eighty);
        c.test("test_the_light_burst_replaces_the_flier", &TestSkullKeepController::test_the_light_burst_replaces_the_flier);
        c.test(
            "test_the_victory_changes_the_picture_step_by_step",
            &TestSkullKeepController::test_the_victory_changes_the_picture_step_by_step);
        c.test(
            "test_the_shockwave_tears_down_the_wall_around_the_crystal",
            &TestSkullKeepController::test_the_shockwave_tears_down_the_wall_around_the_crystal);
        c.test("test_the_shockwave_runs_bottom_to_top", &TestSkullKeepController::test_the_shockwave_runs_bottom_to_top);
        c.test(
            "test_the_shockwave_leaves_everything_that_is_not_the_wall",
            &TestSkullKeepController::test_the_shockwave_leaves_everything_that_is_not_the_wall);
        c.test(
            "test_the_effect_handler_recognises_the_shockwave_rows",
            &TestSkullKeepController::test_the_effect_handler_recognises_the_shockwave_rows);
        c.test("test_the_fall_builds_a_twentytwo_row_field", &TestSkullKeepController::test_the_fall_builds_a_twentytwo_row_field);
        c.test("test_the_fall_field_has_the_original_geometry", &TestSkullKeepController::test_the_fall_field_has_the_original_geometry);
        c.test("test_a_whirl_step_moves_the_bands", &TestSkullKeepController::test_a_whirl_step_moves_the_bands);
        c.test(
            "test_the_figure_cycles_four_phases_and_takes_its_colour",
            &TestSkullKeepController::test_the_figure_cycles_four_phases_and_takes_its_colour);
        c.test(
            "test_the_figure_disappears_for_the_last_two_stages",
            &TestSkullKeepController::test_the_figure_disappears_for_the_last_two_stages);
        c.test("test_the_credits_continue_after_the_fall", &TestSkullKeepController::test_the_credits_continue_after_the_fall);
        c.test(
            "test_the_growth_frames_hang_at_the_tileset_as_their_own_source",
            &TestSkullKeepController::test_the_growth_frames_hang_at_the_tileset_as_their_own_source);
        c.test(
            "test_a_standing_golem_is_drawn_from_the_last_growth_frame",
            &TestSkullKeepController::test_a_standing_golem_is_drawn_from_the_last_growth_frame);
        c.test("test_the_growth_starts_at_the_corridor_frame", &TestSkullKeepController::test_the_growth_starts_at_the_corridor_frame);
        c.test(
            "test_the_growth_stops_at_the_first_step_while_it_waits",
            &TestSkullKeepController::test_the_growth_stops_at_the_first_step_while_it_waits);
        c.test("test_the_ambush_starts_with_the_warning_alone", &TestSkullKeepController::test_the_ambush_starts_with_the_warning_alone);
        c.test("test_phantoms_do_not_grow_and_are_not_drawn", &TestSkullKeepController::test_phantoms_do_not_grow_and_are_not_drawn);
        c.test(
            "test_the_growth_step_carries_the_measured_duration",
            &TestSkullKeepController::test_the_growth_step_carries_the_measured_duration);
        c.test(
            "test_the_doom_sequence_runs_and_the_text_follows", &TestSkullKeepController::test_the_doom_sequence_runs_and_the_text_follows);
        c.test(
            "test_the_doom_sequence_burns_the_crystal_into_lava",
            &TestSkullKeepController::test_the_doom_sequence_burns_the_crystal_into_lava);
        c.test(
            "test_the_doom_sequence_places_two_sprites_on_the_same_spot",
            &TestSkullKeepController::test_the_doom_sequence_places_two_sprites_on_the_same_spot);
        c.test(
            "test_the_doom_sequence_switches_both_sprites_off_at_the_end",
            &TestSkullKeepController::test_the_doom_sequence_switches_both_sprites_off_at_the_end);
        c.test(
            "test_the_sprite_enable_mask_is_the_original_register",
            &TestSkullKeepController::test_the_sprite_enable_mask_is_the_original_register);
        c.test(
            "test_the_blink_alternates_twenty_times_starting_with_sprite_zero",
            &TestSkullKeepController::test_the_blink_alternates_twenty_times_starting_with_sprite_zero);
        c.test(
            "test_the_doom_sequence_carries_the_original_numbers",
            &TestSkullKeepController::test_the_doom_sequence_carries_the_original_numbers);
        c.test(
            "test_the_doom_sequence_lights_up_before_it_darkens",
            &TestSkullKeepController::test_the_doom_sequence_lights_up_before_it_darkens);
        c.test(
            "test_the_catalog_knows_the_base_colour_of_every_white_tile",
            &TestSkullKeepController::test_the_catalog_knows_the_base_colour_of_every_white_tile);
        c.test(
            "test_the_tileset_carries_the_base_colours_after_loading",
            &TestSkullKeepController::test_the_tileset_carries_the_base_colours_after_loading);
        c.test("test_most_base_colours_are_not_white_at_all", &TestSkullKeepController::test_most_base_colours_are_not_white_at_all);
        c.test(
            "test_the_credits_explosion_hits_every_step_from_white",
            &TestSkullKeepController::test_the_credits_explosion_hits_every_step_from_white);
        c.test(
            "test_the_rock_returns_to_the_colour_the_catalog_carries",
            &TestSkullKeepController::test_the_rock_returns_to_the_colour_the_catalog_carries);
        c.test(
            "test_the_loaded_scene_shows_the_tiles_in_their_base_colour",
            &TestSkullKeepController::test_the_loaded_scene_shows_the_tiles_in_their_base_colour);
        c.test(
            "test_the_attack_prompt_and_its_answer_share_one_line",
            &TestSkullKeepController::test_the_attack_prompt_and_its_answer_share_one_line);
        c.test(
            "test_the_attack_direction_is_appended_to_the_prompt",
            &TestSkullKeepController::test_the_attack_direction_is_appended_to_the_prompt);
        c.test(
            "test_the_combat_colours_are_inherited_like_the_original",
            &TestSkullKeepController::test_the_combat_colours_are_inherited_like_the_original);
        c.test(
            "test_the_last_kill_and_the_victory_carry_the_measured_blank_lines",
            &TestSkullKeepController::test_the_last_kill_and_the_victory_carry_the_measured_blank_lines);
        c.test("test_the_demon_scream_scrolls_with_the_window", &TestSkullKeepController::test_the_demon_scream_scrolls_with_the_window);
        c.test(
            "test_the_guardian_fight_takes_place_on_open_floor",
            &TestSkullKeepController::test_the_guardian_fight_takes_place_on_open_floor);
        c.test("test_the_map_returns_after_the_victory", &TestSkullKeepController::test_the_map_returns_after_the_victory);
        c.test("test_the_refusals_carry_the_original_colours", &TestSkullKeepController::test_the_refusals_carry_the_original_colours);
        c.test(
            "test_the_archdemon_interrupts_without_an_empty_command_line",
            &TestSkullKeepController::test_the_archdemon_interrupts_without_an_empty_command_line);
        c.test("test_the_victory_costs_a_turn", &TestSkullKeepController::test_the_victory_costs_a_turn);
        c.test("test_a_blocked_step_runs_the_turn_head", &TestSkullKeepController::test_a_blocked_step_runs_the_turn_head);
        c.test("test_the_exit_question_costs_two_turns", &TestSkullKeepController::test_the_exit_question_costs_two_turns);
        c.test("test_the_guardian_points_stop_at_the_cap", &TestSkullKeepController::test_the_guardian_points_stop_at_the_cap);
        c.test("test_the_step_onto_the_exit_sounds", &TestSkullKeepController::test_the_step_onto_the_exit_sounds);
    });

}  // namespace ddd
