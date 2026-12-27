// Uebersetzt aus tests/test_world_step_sound.gd
#include "tests/suite.h"

#include "game/audio/original_audio_controller.h"
#include "game/audio/original_sound_effect_state.h"
#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/map/world_map_view.h"
#include "game/map/world_player.h"
#include "game/world/travel_state.h"
#include "game/world/world_encounter_roller.h"

namespace ddd {

// Prueft, WANN der Schrittklang der Weltkarte erklingt (Stufe A4, siehe
// docs/sound_effect_event_mapping_implementation.md Abschnitt 3).
//
// Der erste Anlauf hing ihn an die Zugverarbeitung -- und die laeuft auch
// beim Warten und nach einem Zauber. Im Original fuehren dagegen NUR die vier
// Bewegungstasten nach Z. 582, und auch die nur bei erfolgreichem Schritt:
//
//   15 IFU$="@"THENPRINT"NORDEN":SYS4877:IFPEEK(182)=0THENSYS4563:GOTO582
//   20 IFU$=" "GOTO34            <- WARTEN geht NICHT ueber 582
//
// Beobachtet wird `effect_state.last_audio_id` am geteilten Controller. Die
// Wiedergabe selbst ist im Editor gebremst (OriginalAudioController._start()),
// der Zustand wird aber gesetzt -- deshalb ist das hier ueberhaupt pruefbar.
class TestWorldStepSound : public McpTestSuite {
    DDD_CLASS(TestWorldStepSound, McpTestSuite)
public:
    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<OriginalAudioController> _audio();
    Ref<OriginalAudioController> _arm();
    Ref<WorldMapView> _load_world_scene();
    void _silence_encounters(Ref<WorldMapView> scene);
    Vector2i _free_direction(Ref<WorldMapView> scene);
    void _press_key(Ref<WorldMapView> scene, Int keycode);
    Ref<GameStateData> _start_on_land();
    void test_a_step_on_foot_plays_the_first_jump_target();
    void test_waiting_is_silent();
    void test_a_blocked_step_stays_silent();
    Int _keycode_for(Vector2i direction);
};

String TestWorldStepSound::suite_name() {
    return "world_step_sound"_s;
}

Ref<SceneTree> TestWorldStepSound::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestWorldStepSound::_game_state() {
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

Ref<OriginalAudioController> TestWorldStepSound::_audio() {
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    assert_true(audio != nullptr, "Autoload OriginalAudio fehlt"_s);
    return audio;
}

// Setzt den beobachteten Zustand zurueck, damit ein Rest aus einem frueheren
// Test nicht als Treffer durchgeht.
Ref<OriginalAudioController> TestWorldStepSound::_arm() {
    Ref<OriginalAudioController> audio = _audio();
    audio->effect_state->last_audio_id = ""_s;
    return audio;
}

Ref<WorldMapView> TestWorldStepSound::_load_world_scene() {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/map/world_map.tscn"_s));
    Ref<WorldMapView> scene = cast<WorldMapView>(packed_scene->instantiate());
    assert_true(scene != nullptr, "world_map.tscn hat kein WorldMapView-Skript"_s);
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
    _silence_encounters(scene);
    return scene;
}

// Stilllegemuster nach tests/test_round_timer_auto_wait.gd: WorldMapView
// wuerfelt nach jeder Bewegung UND nach jedem Warten eine Begegnung. Loest
// sie aus, wechselt die Szene in den Kampf -- und dessen _ready() spielt
// `world_combat_encounter_starts`. Genau dieser Klang landete sonst in
// `last_audio_id` und liesse den "WARTEN ist stumm"-Test zufaellig umfallen.
void TestWorldStepSound::_silence_encounters(Ref<WorldMapView> scene) {
    Ref<GameStateData> state = _game_state();
    Int terrain_id = scene->get_player()->get_current_tile_id();
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        Ref<WorldEncounterRoller> probe = make<WorldEncounterRoller>();
        probe->rng->set_seed(seed_value);
        Variant rolled = probe->roll(state->player_map_position, terrain_id, state->character, state->travel_state->mode);
        if (rolled != nullptr) {
            continue;
        }
        Ref<WorldEncounterRoller> roller = make<WorldEncounterRoller>();
        roller->rng->set_seed(seed_value);
        scene->set_encounter_roller(roller);
        return;
    }
    assert_true(false, "kein begegnungsfreier Wuerfelstand gefunden"_s);
}

// Eine Richtung, in die der Spieler tatsaechlich gehen kann. Ohne diese Probe
// haengt der Test an der Begehbarkeit einer festen Position -- an (48|138)
// ist nicht jede Richtung frei, und zu Pferd gar keine (deshalb prueft die
// Modusauswahl die Suite `sound_effect_event_mapping` am Katalog, nicht hier).
Vector2i TestWorldStepSound::_free_direction(Ref<WorldMapView> scene) {
    Ref<WorldPlayer> player = scene->get_player();
    Vector2i origin = player->map_position;
    for (Vector2i direction : array_of<Vector2i>({Vector2i::UP, Vector2i::DOWN, Vector2i::LEFT, Vector2i::RIGHT})) {
        if (player->try_move(direction) == WorldPlayer::RESULT_MOVED) {
            player->map_position = origin;
            return direction;
        }
    }
    return Vector2i::ZERO;
}

void TestWorldStepSound::_press_key(Ref<WorldMapView> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

Ref<GameStateData> TestWorldStepSound::_start_on_land() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    // Feste, begehbare Landposition -- dieselbe wie in test_world_map_search
    // fuer den "gewoehnlichen Ort"-Fall.
    state->player_map_position = Vector2i(48, 138);
    state->travel_state->mode = TravelState::Mode::ON_FOOT;
    // Die Zugverarbeitung selbst KLINGT seit 2026-08-10 auch: Giftschaden
    // (twna Z. 259) und Hungerschaden (Z. 263) spielen `twna_l592` und
    // ueberschreiben damit `last_audio_id`. Beide wuerfeln 1 zu 3 -- ohne
    // Stilllegung faellt diese Suite sporadisch um, und zwar an einer Stelle,
    // die mit dem Schrittklang gar nichts zu tun hat.
    //
    // Stillgelegt wird ueber die Vorbedingungen, nicht ueber den Wuerfel:
    // `WorldTurnProcessor` verlaesst den Giftzweig bei `poison_level == 0` und
    // den Hungerzweig bei `food > 0`, beides vor dem Wurf. Die Landposition
    // ist weder Sumpf noch Lava, also schweigt auch der Rest des Zuges.
    state->character->food = 99;
    state->character->poison_level = 0;
    return state;
}

void TestWorldStepSound::test_a_step_on_foot_plays_the_first_jump_target() {
    Ref<GameStateData> state = _start_on_land();
    Ref<WorldMapView> scene = _load_world_scene();
    Vector2i direction = _free_direction(scene);
    assert_true(direction != Vector2i::ZERO, "keine begehbare Richtung an der Startposition"_s);
    Ref<OriginalAudioController> audio = _arm();
    _press_key(scene, _keycode_for(direction));
    assert_eq(audio->effect_state->last_audio_id, "twna_l584"_s, "zu Fuss ist es das erste Ziel der Liste aus twna Z. 582"_s);
    scene->queue_free();
}

// twna Z. 20: die Leertaste geht nach Z. 34, nicht nach Z. 582.
void TestWorldStepSound::test_waiting_is_silent() {
    _start_on_land();
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<OriginalAudioController> audio = _arm();
    Vector2i before = scene->get_player()->map_position;
    _press_key(scene, KEY_SPACE);
    Vector2i after = scene->get_player()->map_position;
    assert_eq(before, after, "die Leertaste darf den Spieler nicht bewegen"_s);
    assert_eq(
        audio->effect_state->last_audio_id, ""_s,
        "WARTEN darf keinen Schrittklang ausloesen (war: '%s')"_s % audio->effect_state->last_audio_id);
    scene->queue_free();
}

// Ein blockierter Schritt bewegt nichts -- im Original wird Z. 582 nur bei
// `PEEK(182)=0` erreicht, also nach einem tatsaechlich ausgefuehrten Zug.
void TestWorldStepSound::test_a_blocked_step_stays_silent() {
    Ref<GameStateData> state = _start_on_land();
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<WorldPlayer> player = scene->get_player();
    assert_true(player != nullptr);
    // Eine Richtung suchen, in die der Spieler NICHT kann.
    Vector2i blocked_direction = Vector2i::ZERO;
    for (Vector2i direction : array_of<Vector2i>({Vector2i::UP, Vector2i::DOWN, Vector2i::LEFT, Vector2i::RIGHT})) {
        Vector2i before = player->map_position;
        if (player->try_move(direction) != WorldPlayer::RESULT_MOVED) {
            blocked_direction = direction;
            break;
        }
        player->map_position = before;
    }
    assert_true(blocked_direction != Vector2i::ZERO, "an dieser Position ist keine Richtung blockiert -- Testposition anpassen"_s);
    player->map_position = state->player_map_position;
    Ref<OriginalAudioController> audio = _arm();
    _press_key(scene, _keycode_for(blocked_direction));
    assert_eq(audio->effect_state->last_audio_id, ""_s, "ein blockierter Schritt darf keinen Klang ausloesen"_s);
    scene->queue_free();
}

Int TestWorldStepSound::_keycode_for(Vector2i direction) {
    if (direction == Vector2i::UP) {
        return KEY_UP;
    } else if (direction == Vector2i::DOWN) {
        return KEY_DOWN;
    } else if (direction == Vector2i::LEFT) {
        return KEY_LEFT;
    } else {
        return KEY_RIGHT;
    }
}

static const ClassBinder<TestWorldStepSound> binder_TestWorldStepSound(
    "TestWorldStepSound", "res://tests/test_world_step_sound.gd", [](ClassInfo& c) {
        c.test("test_a_step_on_foot_plays_the_first_jump_target", &TestWorldStepSound::test_a_step_on_foot_plays_the_first_jump_target);
        c.test("test_waiting_is_silent", &TestWorldStepSound::test_waiting_is_silent);
        c.test("test_a_blocked_step_stays_silent", &TestWorldStepSound::test_a_blocked_step_stays_silent);
    });

}  // namespace ddd
