// Uebersetzt aus tests/test_fire_castle_lava_and_lizard.gd
#include "tests/suite.h"

#include "game/audio/original_audio_controller.h"
#include "game/audio/original_sound_effect_state.h"
#include "game/audio/sound_effect_event_catalog.h"
#include "game/character/character_data.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_map_renderer.h"
#include "game/cities/city_player_controller.h"
#include "game/core/game_state.h"
#include "game/fire_castle/fire_castle_controller.h"
#include "game/fire_castle/fire_castle_tile_catalog.h"
#include "game/fire_castle/lava_hazard_result.h"
#include "game/fire_castle/lava_hazard_service.h"
#include "game/map/world_tile_types.h"
#include "game/quests/game_flag_state.h"
#include "game/ui/ddd_bitmap_font.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Lava, Feuerring und Feuerechse in Burg Fulgar
// (ddd.twno.prg Z. 102, 210, 2500-2520, 6200-6240, 6300-6324).
// Siehe docs/fire_castle_analysis.md Abschnitt 4/5.
class TestFireCastleLavaAndLizard : public McpTestSuite {
    DDD_CLASS(TestFireCastleLavaAndLizard, McpTestSuite)
public:
    inline static const String SCENE_PATH = "res://scenes/locations/fire_castle.tscn"_s;
    static constexpr Vector2i FIRE_LIZARD_CELL = Vector2i(29, 28);
    // --- Klaenge (twno Z. 2506/6210/6314) ---
    //
    // Drei Ereignisse, und alle drei haengen an Stellen, die dieser Ort allein
    // hat: das Aufsitzen auf die Feuerechse, die Lava der Feuerburg (die NICHT
    // toetet, anders als die der Weltkarte) und die Rettung durch den
    // Feuerdaemon.

    static const Dictionary& FIRE_CASTLE_SOUND_EVENTS();

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    void test_lava_does_nothing_on_other_tiles();
    void test_fire_ring_makes_lava_harmless();
    void test_lava_without_ring_burns_thirty_and_pushes_back();
    void test_lava_never_kills_but_rescues_to_thirty();
    void test_the_lava_death_keeps_its_blank_lines();
    void test_the_death_line_is_framed_like_z_6300_to_6302();
    void test_every_frame_character_is_in_the_ingame_font();
    void test_a_plain_burn_has_a_blank_line_on_either_side();
    void test_no_push_back_without_a_direction_key();
    void test_exactly_thirty_vitality_is_burned_to_zero_and_rescued();
    void test_thirty_one_vitality_survives_without_rescue();
    void test_walking_into_lava_burns_and_bounces_back();
    void test_the_player_burns_on_the_lava_before_being_pushed_back();
    void test_keys_typed_while_burning_are_read_afterwards();
    void test_fire_ring_lets_the_player_stand_in_lava();
    void test_stepping_north_onto_the_fire_lizard_mounts_and_leaves();
    void test_fire_lizard_does_not_reappear_after_it_was_taken();
    void test_fire_lizard_is_present_on_a_first_visit();
    Array _texts(Ref<LavaHazardResult> result);
    Dictionary _find_lava_step(Ref<CityMapData> map_data);
    Int _key_for_direction(Vector2i direction);
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup(Ref<Node> scene);
    Ref<FireCastleController> _load_scene();
    void _press(Ref<FireCastleController> scene, Int keycode);
    Array _lines(Ref<FireCastleController> scene);
    void _teleport(Ref<FireCastleController> scene, Vector2i position);
    void test_the_three_sound_events_are_mapped_to_their_original_lines();
    void test_mounting_the_lizard_sounds_three_times();
    void test_the_castle_lava_sounds_differently_than_the_world_lava();
    void test_the_demon_only_sounds_when_it_rescues();
    void test_all_three_events_produce_a_sound();
};

String TestFireCastleLavaAndLizard::suite_name() {
    return "fire_castle_lava_and_lizard"_s;
}

// --- reine Serviceregeln (ohne Szene) ---------------------------------------

void TestFireCastleLavaAndLizard::test_lava_does_nothing_on_other_tiles() {
    Ref<LavaHazardResult> result = make<LavaHazardService>()->evaluate(11, false, 99, Vector2i(5, 5), Vector2i::UP);
    assert_false(result->triggered);
    assert_eq(result->vitality_after, 99);
    assert_eq(result->position_after, Vector2i(5, 5));
}

// Z. 102: `IFQ=10ANDPEEK(49348)=.` -- mit Feuerring passiert nichts.
void TestFireCastleLavaAndLizard::test_fire_ring_makes_lava_harmless() {
    Ref<LavaHazardResult> result = make<LavaHazardService>()->evaluate(10, true, 99, Vector2i(5, 5), Vector2i::UP);
    assert_false(result->triggered);
    assert_eq(result->vitality_after, 99);
    assert_eq(result->position_after, Vector2i(5, 5));
}

// Z. 6210/6230: 30 Punkte Schaden und ein Feld zurueck.
void TestFireCastleLavaAndLizard::test_lava_without_ring_burns_thirty_and_pushes_back() {
    Ref<LavaHazardResult> result = make<LavaHazardService>()->evaluate(10, false, 99, Vector2i(5, 5), Vector2i::UP);
    assert_true(result->triggered);
    assert_eq(result->damage, 30);
    assert_eq(result->vitality_after, 69);
    assert_false(result->rescued);
    assert_eq(result->push_back_direction, Vector2i::DOWN);
    assert_eq(result->position_after, Vector2i(5, 6));
    assert_contains(_texts(result), "HEISSE LAVA"_s);
    assert_contains(_texts(result), "VERBRENNT DICH!"_s);
}

// Z. 6210/6320: bei 0 Punkten laeuft der Todesbildschirm -- und danach
// rettet Fulgars Magie auf genau 30. Sterben kann man hier nicht.
void TestFireCastleLavaAndLizard::test_lava_never_kills_but_rescues_to_thirty() {
    Ref<LavaHazardResult> result = make<LavaHazardService>()->evaluate(10, false, 12, Vector2i(5, 5), Vector2i::LEFT);
    assert_true(result->triggered);
    assert_true(result->rescued);
    assert_eq(result->vitality_after, 30);
    Array texts = _texts(result);
    assert_contains(texts, "║ DU BIST TOT! ║"_s);
    assert_contains(texts, "ODER DOCH NICHT?"_s);
    assert_contains(texts, "DIE MAGIE DES"_s);
    assert_contains(texts, "RETTET DICH."_s);
    assert_eq(result->push_back_direction, Vector2i::RIGHT);
}

// Abweichung Nr. 330 (aus dem Quelltext, Zeilenmodell aus Nr. 326-329):
// die Leerzeilen des Lavatods -- je zwei `SYS5681` ohne `PRINT` dazwischen.
void TestFireCastleLavaAndLizard::test_the_lava_death_keeps_its_blank_lines() {
    Ref<LavaHazardResult> result = make<LavaHazardService>()->evaluate(10, false, 12, Vector2i(5, 5), Vector2i::LEFT);
    assert_eq(
        _texts(result), array(
                            {""_s, "HEISSE LAVA"_s, "VERBRENNT DICH!"_s, ""_s, "╔══════════════╗"_s, "║ DU BIST TOT! ║"_s,
                             "╚══════════════╝"_s, ""_s, "ODER DOCH NICHT?"_s, ""_s, "DU FÜHLST EINE"_s, "STARKE MAGIE..."_s, ""_s,
                             "DIE MAGIE DES"_s, "FEUERDÄMONS"_s, "RETTET DICH."_s}));
}

// Abweichung Nr. 341: Z. 6300-6302 rahmen "DU BIST TOT!" ein -- drei
// Zeilen zu je 16 Zeichen (die volle Fensterbreite), Ecken $B0/$AE/$AD/$BD,
// Waagerechte $C0, Senkrechte `#`. Gelb nur zwischen `{9E}` (Spalte 2) und
// `{05}` (Spalte 14).
void TestFireCastleLavaAndLizard::test_the_death_line_is_framed_like_z_6300_to_6302() {
    Ref<LavaHazardResult> result = make<LavaHazardService>()->evaluate(10, false, 12, Vector2i(5, 5), Vector2i::LEFT);
    Array frame;
    for (Dictionary line : result->lines) {
        String role = to_string(line["role"_s]);
        if (role == LavaHazardService::LINE_ROLE_DEATH || role == LavaHazardService::LINE_ROLE_DEATH_FRAME) {
            frame.append(line);
        }
    }
    assert_eq(frame.size(), 3);
    if (frame.size() != 3) {
        return;
    }
    assert_eq(to_string(frame[0]["text"_s]), "╔"_s + "═"_s.repeat(14) + "╗"_s);
    assert_eq(to_string(frame[1]["text"_s]), "║ DU BIST TOT! ║"_s);
    assert_eq(to_string(frame[2]["text"_s]), "╚"_s + "═"_s.repeat(14) + "╝"_s);
    for (Dictionary line : each<Dictionary>(frame)) {
        assert_eq(to_string(line["text"_s]).length(), IngameScreen::MESSAGE_LOG_LINE_WIDTH);
    }
    assert_eq(to_string(frame[0]["role"_s]), LavaHazardService::LINE_ROLE_DEATH_FRAME);
    assert_eq(to_string(frame[2]["role"_s]), LavaHazardService::LINE_ROLE_DEATH_FRAME);
    assert_eq(to_int(frame[1]["inset_start"_s]), 2);
    assert_eq(to_int(frame[1]["inset_end"_s]), 14);
    assert_eq(to_string(frame[1]["text"_s]).substr(2, 12), "DU BIST TOT!"_s);
}

// Nr. 341: jedes Rahmenzeichen muss im Ingame-Font stehen -- sonst zeigte
// das Fenster den Platzhalter `?`.
void TestFireCastleLavaAndLizard::test_every_frame_character_is_in_the_ingame_font() {
    Ref<DddBitmapFont> font = make<DddBitmapFont>();
    assert_true(font->load_from_files(), font->last_error);
    String text = LavaHazardService::DEATH_FRAME_TOP + LavaHazardService::DEATH_LINES()[0] + LavaHazardService::DEATH_FRAME_BOTTOM;
    for (Int index = 0, index_end = text.length(); index < index_end; ++index) {
        assert_true(font->has_codepoint(text.unicode_at(index)), "fehlt: 0x%04X"_s % text.unicode_at(index));
    }
}

void TestFireCastleLavaAndLizard::test_a_plain_burn_has_a_blank_line_on_either_side() {
    Ref<LavaHazardResult> result = make<LavaHazardService>()->evaluate(10, false, 99, Vector2i(5, 5), Vector2i::UP);
    assert_eq(_texts(result), array({""_s, "HEISSE LAVA"_s, "VERBRENNT DICH!"_s, ""_s}));
}

// Z. 6230-6236 pruefen `U$` gegen die vier Richtungszeichen -- war die
// letzte Taste keine Richtung, bleibt der Spieler stehen.
void TestFireCastleLavaAndLizard::test_no_push_back_without_a_direction_key() {
    Ref<LavaHazardResult> result = make<LavaHazardService>()->evaluate(10, false, 99, Vector2i(5, 5), Vector2i::ZERO);
    assert_true(result->triggered);
    assert_eq(result->vitality_after, 69);
    assert_eq(result->push_back_direction, Vector2i::ZERO);
    assert_eq(result->position_after, Vector2i(5, 5));
}

void TestFireCastleLavaAndLizard::test_exactly_thirty_vitality_is_burned_to_zero_and_rescued() {
    Ref<LavaHazardResult> result = make<LavaHazardService>()->evaluate(10, false, 30, Vector2i(5, 5), Vector2i::UP);
    assert_true(result->rescued);
    assert_eq(result->vitality_after, 30);
}

void TestFireCastleLavaAndLizard::test_thirty_one_vitality_survives_without_rescue() {
    Ref<LavaHazardResult> result = make<LavaHazardService>()->evaluate(10, false, 31, Vector2i(5, 5), Vector2i::UP);
    assert_false(result->rescued);
    assert_eq(result->vitality_after, 1);
}

// --- im laufenden Ortstreiber ------------------------------------------------

void TestFireCastleLavaAndLizard::test_walking_into_lava_burns_and_bounces_back() {
    Ref<GameStateData> state = _reset_state();
    Ref<FireCastleController> scene = _load_scene();
    Dictionary lava = _find_lava_step(scene->get_map_data());
    assert_ne(lava["from"_s], Vector2i(-1, -1), "Kein begehbares Feld neben Lava gefunden."_s);
    state->character->vitality_max = 99;
    state->character->vitality = 99;
    _teleport(scene, lava["from"_s].to<Vector2i>());
    _press(scene, _key_for_direction(lava["direction"_s].to<Vector2i>()));
    scene->finish_timed_steps_for_test();
    assert_eq(state->character->vitality, 69);
    assert_eq(scene->get_player()->map_position, lava["from"_s]);
    Array lines = _lines(scene);
    assert_contains(lines, "HEISSE LAVA"_s);
    assert_contains(lines, "VERBRENNT DICH!"_s);
    // Nr. 330: `▶NORDEN` / leer / HEISSE LAVA / VERBRENNT DICH! / leer / `▶`.
    Int at = lines.rfind("HEISSE LAVA"_s);
    assert_true(at >= 2, "war: %s"_s % array({lines}));
    if (at >= 2) {
        assert_eq(lines[at - 1], ""_s, "Z. 100 + Z. 6200: zwei SYS5681, war: %s"_s % array({lines}));
        assert_true(to_string(lines[at - 2]).begins_with(IngameScreen::MOVEMENT_CURSOR), "war: %s"_s % array({lines}));
        assert_eq(lines.slice(at + 1, at + 3), array({"VERBRENNT DICH!"_s, ""_s}), "war: %s"_s % array({lines}));
        assert_eq(to_string(lines[lines.size() - 1]).strip_edges(), IngameScreen::MOVEMENT_CURSOR, "war: %s"_s % array({lines}));
    }
    _cleanup(scene);
}

// Nr. 538, im laufenden `twno` gemessen: Schrittklang, dann steht die Figur
// als Brandzeichen (Kachel 22) auf dem Lavafeld, solange es zischt; erst
// danach neue Vitalitaet, Rueckstoss und der zweite Schrittklang (Z. 6240
// `GOTO6100`).
void TestFireCastleLavaAndLizard::test_the_player_burns_on_the_lava_before_being_pushed_back() {
    Ref<GameStateData> state = _reset_state();
    Ref<FireCastleController> scene = _load_scene();
    Dictionary lava = _find_lava_step(scene->get_map_data());
    state->character->vitality_max = 99;
    state->character->vitality = 99;
    _teleport(scene, lava["from"_s].to<Vector2i>());
    TypedArray<String> sounds;
    Callable listener = lambda(this, [=, this](String effect_id) mutable -> void { sounds.append(effect_id); });
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    audio->effect_started.connect(listener);
    audio->reset_event_chain();
    _press(scene, _key_for_direction(lava["direction"_s].to<Vector2i>()));
    assert_eq(scene->get_input_mode(), FireCastleController::InputMode::LAVA_BURN);
    assert_eq(scene->get_player()->map_position, lava["from"_s] + lava["direction"_s], "noch auf der Lava"_s);
    assert_eq(state->character->vitality, 99, "Z. 6240 GOSUB10000 kommt nach dem Klang"_s);
    assert_contains(_lines(scene), "VERBRENNT DICH!"_s);
    Vector2i cell = scene->get_player()->map_position - scene->_renderer->viewport_origin;
    assert_eq(scene->_actor_layer->get_cell_source_id(cell), -1, "die Figur ist nicht zu sehen"_s);
    assert_eq(
        scene->_tile_layer->get_cell_atlas_coords(cell),
        scene->_catalog->get_atlas_coords(scene->get_map_data()->city_id, FireCastleController::BURNING_PLAYER_TILE),
        "Z. 6200 POKE892,22"_s);
    audio->_process(1.0);
    scene->skip_timed_wait_for_test();
    audio->effect_started.disconnect(listener);
    assert_eq(scene->get_input_mode(), FireCastleController::InputMode::MOVEMENT);
    assert_eq(scene->get_player()->map_position, lava["from"_s]);
    assert_eq(state->character->vitality, 69);
    String step = audio->event_catalog->get_effect_id("location_step"_s);
    assert_eq(sounds, array_of<String>({step, audio->event_catalog->get_effect_id("fire_castle_lava_burns"_s), step}));
    _cleanup(scene);
}

// Nr. 537/538: der KERNAL sammelt waehrend des Zischens weiter.
void TestFireCastleLavaAndLizard::test_keys_typed_while_burning_are_read_afterwards() {
    Ref<GameStateData> state = _reset_state();
    Ref<FireCastleController> scene = _load_scene();
    Dictionary lava = _find_lava_step(scene->get_map_data());
    state->character->vitality = 99;
    _teleport(scene, lava["from"_s].to<Vector2i>());
    _press(scene, _key_for_direction(lava["direction"_s].to<Vector2i>()));
    _press(scene, KEY_K);
    assert_eq(scene->get_input_mode(), FireCastleController::InputMode::LAVA_BURN);
    scene->skip_timed_wait_for_test();
    assert_eq(scene->get_input_mode(), FireCastleController::InputMode::AWAITING_TALK_DIRECTION);
    _cleanup(scene);
}

void TestFireCastleLavaAndLizard::test_fire_ring_lets_the_player_stand_in_lava() {
    Ref<GameStateData> state = _reset_state();
    state->game_flag_state->set_flag(FireCastleController::FIRE_RING_FLAG(), true);
    Ref<FireCastleController> scene = _load_scene();
    Dictionary lava = _find_lava_step(scene->get_map_data());
    state->character->vitality_max = 99;
    state->character->vitality = 99;
    _teleport(scene, lava["from"_s].to<Vector2i>());
    _press(scene, _key_for_direction(lava["direction"_s].to<Vector2i>()));
    assert_eq(state->character->vitality, 99);
    assert_eq(scene->get_player()->map_position, lava["from"_s] + lava["direction"_s]);
    assert_false(scene->get_last_lava_result()->triggered);
    _cleanup(scene);
}

// Z. 210/2500: der Schritt nach Norden auf Kachel 18 sitzt auf und
// verlaesst die Burg sofort -- ohne Nachfrage.
void TestFireCastleLavaAndLizard::test_stepping_north_onto_the_fire_lizard_mounts_and_leaves() {
    Ref<GameStateData> state = _reset_state();
    Ref<FireCastleController> scene = _load_scene();
    _teleport(scene, FIRE_LIZARD_CELL + Vector2i::DOWN);
    _press(scene, KEY_UP);
    assert_eq(state->get_travel_mode(), WorldTileTypes::TravelMode::FLIGHT);
    assert_true(state->game_flag_state->get_value(FireCastleController::FLIGHT_MOUNT_FLAG).to<bool>());
    // Nr. 381: erst fliegt die Echse neun Felder weit, dann ist die Burg verlassen.
    assert_eq(scene->get_input_mode(), FireCastleController::InputMode::LIZARD_FLIGHT);
    assert_eq(scene->get_pending_timed_steps(), FireCastleController::LIZARD_FLIGHT_FRAMES + 1);
    assert_true(state->is_in_location(), "waehrend des Fluges noch in der Burg"_s);
    scene->finish_timed_steps_for_test();
    assert_eq(scene->get_player()->map_position, FIRE_LIZARD_CELL + Vector2i(0, FireCastleController::LIZARD_FLIGHT_FRAMES));
    assert_true(scene->is_transitioning_to_overworld());
    assert_false(state->is_in_location());
    Array lines = _lines(scene);
    assert_contains(lines, "DU SCHWINGST"_s);
    assert_contains(lines, "FEUERECHSE!"_s);
    _cleanup(scene);
}

// Z. 2: wer die Echse geholt hat, findet sie beim naechsten Besuch nicht
// wieder -- die Kachel ist dann normaler Boden.
void TestFireCastleLavaAndLizard::test_fire_lizard_does_not_reappear_after_it_was_taken() {
    Ref<GameStateData> state = _reset_state();
    state->game_flag_state->set_flag(FireCastleController::FLIGHT_MOUNT_FLAG, true);
    Ref<FireCastleController> scene = _load_scene();
    assert_eq(scene->get_map_data()->get_tile(FIRE_LIZARD_CELL), 11);
    assert_eq(scene->get_map_data()->get_collision(FIRE_LIZARD_CELL), "walkable"_s);
    _cleanup(scene);
}

void TestFireCastleLavaAndLizard::test_fire_lizard_is_present_on_a_first_visit() {
    _reset_state();
    Ref<FireCastleController> scene = _load_scene();
    assert_eq(scene->get_map_data()->get_tile(FIRE_LIZARD_CELL), 18);
    _cleanup(scene);
}

// --- Hilfsfunktionen ---------------------------------------------------------

Array TestFireCastleLavaAndLizard::_texts(Ref<LavaHazardResult> result) {
    Array texts;
    for (Dictionary line : result->lines) {
        texts.append(to_string(line.get("text"_s, ""_s)));
    }
    return texts;
}

// Liefert ein begehbares Nicht-Lava-Feld samt Richtung auf ein Lavafeld.
Dictionary TestFireCastleLavaAndLizard::_find_lava_step(Ref<CityMapData> map_data) {
    for (Int y = 0, y_end = map_data->height; y < y_end; ++y) {
        for (Int x = 0, x_end = map_data->width; x < x_end; ++x) {
            Vector2i from = Vector2i(x, y);
            if (map_data->get_tile(from) != 11) {
                continue;
            }
            TypedArray<Vector2i> directions = array_of<Vector2i>({Vector2i::UP, Vector2i::DOWN, Vector2i::LEFT, Vector2i::RIGHT});
            for (Vector2i direction : directions) {
                Vector2i target = from + direction;
                if (map_data->is_inside(target) && map_data->get_tile(target) == 10) {
                    if (map_data->get_npc_at(target).is_empty()) {
                        return dict({{"from"_s, from}, {"direction"_s, direction}});
                    }
                }
            }
        }
    }
    return dict({{"from"_s, Vector2i(-1, -1)}, {"direction"_s, Vector2i::ZERO}});
}

Int TestFireCastleLavaAndLizard::_key_for_direction(Vector2i direction) {
    if (direction == Vector2i::UP) {
        return KEY_UP;
    } else if (direction == Vector2i::DOWN) {
        return KEY_DOWN;
    } else if (direction == Vector2i::LEFT) {
        return KEY_LEFT;
    }
    return KEY_RIGHT;
}

Ref<SceneTree> TestFireCastleLavaAndLizard::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestFireCastleLavaAndLizard::_game_state() {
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

Ref<GameStateData> TestFireCastleLavaAndLizard::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    state->begin_new_game();
    state->enter_location(14, Vector2i(17, 36));
    return state;
}

void TestFireCastleLavaAndLizard::_cleanup(Ref<Node> scene) {
    if (scene != nullptr) {
        scene->queue_free();
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<FireCastleController> TestFireCastleLavaAndLizard::_load_scene() {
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

void TestFireCastleLavaAndLizard::_press(Ref<FireCastleController> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

Array TestFireCastleLavaAndLizard::_lines(Ref<FireCastleController> scene) {
    return scene->get_ingame_screen()->get("_message_lines"_s).to<Array>();
}

void TestFireCastleLavaAndLizard::_teleport(Ref<FireCastleController> scene, Vector2i position) {
    scene->get_player()->configure(scene->get_map_data(), position);
    scene->_draw();
}

const Dictionary& TestFireCastleLavaAndLizard::FIRE_CASTLE_SOUND_EVENTS() {
    static const Dictionary value = dict(
        {{"fire_castle_mount_lizard"_s, "twno Z. 2506"_s},
         {"fire_castle_lava_burns"_s, "twno Z. 6210"_s},
         {"fire_castle_demon_revives_player"_s, "twno Z. 6314"_s}});
    return value;
}

void TestFireCastleLavaAndLizard::test_the_three_sound_events_are_mapped_to_their_original_lines() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    for (String event_id : each<String>(FIRE_CASTLE_SOUND_EVENTS().keys())) {
        assert_true(events->has_event(event_id), "%s fehlt im Katalog"_s % event_id);
        assert_eq(
            events->get_source_line(event_id), FIRE_CASTLE_SOUND_EVENTS()[event_id].to<String>(),
            "falsche Quellzeile fuer %s"_s % event_id);
    }
}

// Z. 2504-2506: `FORI=0TO8 ... IFI/4=INT(I/4)THEN...` -- der Klang faellt auf
// jeden VIERTEN Durchlauf, also dreimal (I=0, 4, 8).
void TestFireCastleLavaAndLizard::test_mounting_the_lizard_sounds_three_times() {
    Int sounds = 0;
    for (Int frame = 0; frame < FireCastleController::LIZARD_FLIGHT_FRAMES; ++frame) {
        if (imod(frame, FireCastleController::MOUNT_LIZARD_SOUND_EVERY) == 0) {
            sounds += 1;
        }
    }
    assert_eq(sounds, 3, "Bild 0, 4 und 8"_s);
}

// Die Lava der Feuerburg ist eine ANDERE Klangstelle als die der Weltkarte
// -- und eine andere Regel: hier toetet sie nicht.
void TestFireCastleLavaAndLizard::test_the_castle_lava_sounds_differently_than_the_world_lava() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    assert_true(
        [&] {
            const String part1 = events->get_effect_id("fire_castle_lava_burns"_s);
            const String part2 = events->get_effect_id("world_lava_burns"_s);
            return part1 != part2;
        }(),
        "zwei Orte, zwei Klangstellen"_s);
}

// Die Rettung klingt nur, wenn die Lava toedlich gewesen WAERE (Z. 6300 ff.).
void TestFireCastleLavaAndLizard::test_the_demon_only_sounds_when_it_rescues() {
    Ref<LavaHazardService> service = make<LavaHazardService>();
    Ref<LavaHazardResult> survivable = service->evaluate(LavaHazardService::LAVA_TILE_VALUE, false, 500, Vector2i(5, 5), Vector2i::UP);
    assert_true(survivable->triggered);
    assert_false(survivable->rescued, "mit 500 Vitalitaet ueberlebt der Held"_s);
    Ref<LavaHazardResult> lethal = service->evaluate(LavaHazardService::LAVA_TILE_VALUE, false, 10, Vector2i(5, 5), Vector2i::UP);
    assert_true(lethal->rescued, "unter 30 Punkten greift der Feuerdaemon ein"_s);
    String source = FileAccess::get_file_as_string("res://scripts/fire_castle/fire_castle_controller.gd"_s);
    assert_true(source.contains("if result.rescued:"_s), "der Rettungsklang haengt am rescued-Zweig"_s);
}

void TestFireCastleLavaAndLizard::test_all_three_events_produce_a_sound() {
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    assert_true(audio != nullptr, "Autoload OriginalAudio fehlt"_s);
    audio->event_catalog->load_from_file();
    audio->reset_event_chain();
    for (String event_id : each<String>(FIRE_CASTLE_SOUND_EVENTS().keys())) {
        audio->effect_state->last_audio_id = ""_s;
        assert_true(audio->play_event(event_id), "%s bleibt stumm: %s"_s % array({event_id, audio->last_warning}));
        assert_false(audio->effect_state->last_audio_id.is_empty());
    }
}

static const ClassBinder<TestFireCastleLavaAndLizard> binder_TestFireCastleLavaAndLizard(
    "TestFireCastleLavaAndLizard", "res://tests/test_fire_castle_lava_and_lizard.gd", [](ClassInfo& c) {
        c.test("test_lava_does_nothing_on_other_tiles", &TestFireCastleLavaAndLizard::test_lava_does_nothing_on_other_tiles);
        c.test("test_fire_ring_makes_lava_harmless", &TestFireCastleLavaAndLizard::test_fire_ring_makes_lava_harmless);
        c.test(
            "test_lava_without_ring_burns_thirty_and_pushes_back",
            &TestFireCastleLavaAndLizard::test_lava_without_ring_burns_thirty_and_pushes_back);
        c.test("test_lava_never_kills_but_rescues_to_thirty", &TestFireCastleLavaAndLizard::test_lava_never_kills_but_rescues_to_thirty);
        c.test("test_the_lava_death_keeps_its_blank_lines", &TestFireCastleLavaAndLizard::test_the_lava_death_keeps_its_blank_lines);
        c.test(
            "test_the_death_line_is_framed_like_z_6300_to_6302",
            &TestFireCastleLavaAndLizard::test_the_death_line_is_framed_like_z_6300_to_6302);
        c.test(
            "test_every_frame_character_is_in_the_ingame_font",
            &TestFireCastleLavaAndLizard::test_every_frame_character_is_in_the_ingame_font);
        c.test(
            "test_a_plain_burn_has_a_blank_line_on_either_side",
            &TestFireCastleLavaAndLizard::test_a_plain_burn_has_a_blank_line_on_either_side);
        c.test("test_no_push_back_without_a_direction_key", &TestFireCastleLavaAndLizard::test_no_push_back_without_a_direction_key);
        c.test(
            "test_exactly_thirty_vitality_is_burned_to_zero_and_rescued",
            &TestFireCastleLavaAndLizard::test_exactly_thirty_vitality_is_burned_to_zero_and_rescued);
        c.test(
            "test_thirty_one_vitality_survives_without_rescue",
            &TestFireCastleLavaAndLizard::test_thirty_one_vitality_survives_without_rescue);
        c.test(
            "test_walking_into_lava_burns_and_bounces_back", &TestFireCastleLavaAndLizard::test_walking_into_lava_burns_and_bounces_back);
        c.test(
            "test_the_player_burns_on_the_lava_before_being_pushed_back",
            &TestFireCastleLavaAndLizard::test_the_player_burns_on_the_lava_before_being_pushed_back);
        c.test(
            "test_keys_typed_while_burning_are_read_afterwards",
            &TestFireCastleLavaAndLizard::test_keys_typed_while_burning_are_read_afterwards);
        c.test("test_fire_ring_lets_the_player_stand_in_lava", &TestFireCastleLavaAndLizard::test_fire_ring_lets_the_player_stand_in_lava);
        c.test(
            "test_stepping_north_onto_the_fire_lizard_mounts_and_leaves",
            &TestFireCastleLavaAndLizard::test_stepping_north_onto_the_fire_lizard_mounts_and_leaves);
        c.test(
            "test_fire_lizard_does_not_reappear_after_it_was_taken",
            &TestFireCastleLavaAndLizard::test_fire_lizard_does_not_reappear_after_it_was_taken);
        c.test("test_fire_lizard_is_present_on_a_first_visit", &TestFireCastleLavaAndLizard::test_fire_lizard_is_present_on_a_first_visit);
        c.test(
            "test_the_three_sound_events_are_mapped_to_their_original_lines",
            &TestFireCastleLavaAndLizard::test_the_three_sound_events_are_mapped_to_their_original_lines);
        c.test("test_mounting_the_lizard_sounds_three_times", &TestFireCastleLavaAndLizard::test_mounting_the_lizard_sounds_three_times);
        c.test(
            "test_the_castle_lava_sounds_differently_than_the_world_lava",
            &TestFireCastleLavaAndLizard::test_the_castle_lava_sounds_differently_than_the_world_lava);
        c.test("test_the_demon_only_sounds_when_it_rescues", &TestFireCastleLavaAndLizard::test_the_demon_only_sounds_when_it_rescues);
        c.test("test_all_three_events_produce_a_sound", &TestFireCastleLavaAndLizard::test_all_three_events_produce_a_sound);
    });

}  // namespace ddd
