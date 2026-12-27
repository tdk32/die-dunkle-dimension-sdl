// Uebersetzt aus tests/test_combat_sound_waits_for_its_graphic.gd
#include "tests/suite.h"

#include "game/audio/original_audio_controller.h"
#include "game/audio/original_sound_effect_catalog.h"
#include "game/audio/original_sound_effect_state.h"
#include "game/audio/sound_effect_event_catalog.h"
#include "game/character/character_data.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_action_result.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_field_controller.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_state.h"
#include "game/core/game_state.h"
#include "game/map/world_tile_types.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Abweichung Nr. 302 — **der Kampfklang wartet auf seine Grafik.**
//
// Am Gerät gemeldet (2026-09-13): *„bei prüfstelle 3 passt der flug der axt
// und die animationen. allerdings ist der sound nicht mit den
// treffergrafiken oder verfehlt grafiken übereinstimmend."*
//
// ## Im Original steht jeder Klang neben seinem Zeichen
//
// Alle vier Klangstellen des Spielerangriffs liegen **hinter** der
// Bahnschleife Z. 116-119:
//
// ```
// 121 GOSUB590:SYS5681:PRINT"{96}DANEBEN!{13}":SYS4361:GOTO281
// 126 SYS5681:PRINT"VERFEHLT!{13}";:GOSUB590:POKEH,HQ:SYS4361:GOTO281
// 131 GOSUB591:SYS5681:PRINT"HAT PARIERT.{13}":POKEH,HQ:SYS4361:GOTO281
// 133 POKE51223,10:POKEH,23:SYS4361:GOSUB592:K=PEEK(50512+WA):…
// ```
//
// `GOSUB590` ist der Fehlschlag, `591` die Parade, `592` der Treffer
// (Z. 590-592: `SYS6041:POKES+5,…:POKES+1,…:POKES+4,…:RETURN`).
//
// Z. 133 ist die schärfste Stelle: erst `POKEH,23` (der Treffer-Doppelkreis),
// dann `SYS4361` (rendern), **dann** der Klang. Bild und Ton fallen
// zusammen.
//
// ## Was der Port tat
//
// `_perform_player_action()` gab die ganze Klangkette im Augenblick des
// Tastendrucks aus, während das Geschoss noch flog. Die MELDUNGEN warteten
// seit Nr. 288 bereits auf die Bahn — `_show_action_messages()` bekommt
// dafür zwei Pausen. Die KLÄNGE sind damals nicht mitgewandert: bei einer
// Bahn über fünf Felder lag der Treffergong rund eine Sekunde vor dem
// Doppelkreis.
//
// **Was diese Suite NICHT prüfen kann:** dass der Zeitgeber später auch
// wirklich auslöst. Der Testläufer ruft jede Prüfmethode synchron auf
// (`suite.call(method_name)`), es vergeht keine Zeit. Geprüft wird deshalb
// beides von der sicheren Seite: dass ein Zug MIT Bahn sofort nach dem
// Tastendruck noch stumm ist, und dass ein Zug OHNE Bahn (Bewegung) genauso
// sofort klingt wie vorher — der zweite Fall läuft durch dieselbe
// Ausgabestelle und schliesst aus, dass die Kette generell verlorengeht.
class TestCombatSoundWaitsForItsGraphic : public McpTestSuite {
    DDD_CLASS(TestCombatSoundWaitsForItsGraphic, McpTestSuite)
public:
    // Ein Kampf mit einem Gegner **vier Felder entfernt** und freier Bahn
    // dorthin -- nur so entsteht ueberhaupt eine Flugstrecke, auf die der Klang
    // warten kann. Liefert die Richtungstaste dazu; `KEY_NONE`, wenn kein
    // Kampffeld aufgebaut wurde.
    static constexpr Int SHOT_DISTANCE = 4;

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    void teardown() override;
    Ref<WorldEncounterData> _encounter();
    Ref<CombatFieldController> _load_combat_field();
    void _press(Ref<CombatFieldController> scene, Int keycode);
    Ref<OriginalAudioController> _silenced_audio();
    Ref<CombatState> _combat_with_adjacent_enemy(Ref<CombatFieldController> scene);
    Int _combat_with_a_distant_enemy(Ref<CombatFieldController> scene);
    void test_the_attack_is_still_silent_while_the_shot_is_in_the_air();
    void test_a_turn_without_a_flight_still_sounds_at_once();
    void test_the_delay_is_the_moment_of_the_character_not_the_end_of_the_animation();
    void test_an_area_spell_strikes_with_its_first_mark();
    void test_the_enemy_moment_is_its_first_mark();
    void test_the_message_does_not_wait_for_the_impact();
    void test_no_letter_shows_ahead_of_a_waiting_message();
    void test_the_turn_lasts_until_flight_and_sound_are_over();
    void test_a_killed_enemy_stays_on_the_field_until_the_impact();
};

String TestCombatSoundWaitsForItsGraphic::suite_name() {
    return "combat_sound_waits_for_its_graphic"_s;
}

Ref<SceneTree> TestCombatSoundWaitsForItsGraphic::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestCombatSoundWaitsForItsGraphic::_game_state() {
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

void TestCombatSoundWaitsForItsGraphic::teardown() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<WorldEncounterData> TestCombatSoundWaitsForItsGraphic::_encounter() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("sound_timing"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->world_monster_index = 22;
    encounter->enemy_original_id = 22;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(70, 70);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    encounter->return_scene = "res://scenes/combat/combat_field.tscn"_s;
    return encounter;
}

Ref<CombatFieldController> TestCombatSoundWaitsForItsGraphic::_load_combat_field() {
    // `CACHE_MODE_IGNORE_DEEP`: der Editor haelt sonst das alte Skript fest.
    Ref<PackedScene> packed_scene =
        cast<PackedScene>(ResourceLoader::load("res://scenes/combat/combat_field.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed_scene != nullptr, "combat_field.tscn konnte nicht geladen werden"_s);
    if (packed_scene == nullptr) {
        return nullptr;
    }
    Ref<CombatFieldController> scene = cast<CombatFieldController>(packed_scene->instantiate());
    assert_true(scene != nullptr, "combat_field.tscn hat kein CombatFieldController-Skript"_s);
    if (scene == nullptr) {
        return nullptr;
    }
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    scene->set_rng(rng);
    _scene_tree()->root->add_child(scene);
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    return scene;
}

void TestCombatSoundWaitsForItsGraphic::_press(Ref<CombatFieldController> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

// Setzt den geteilten Klangcontroller so zurück, dass `last_audio_id` eine
// saubere Messgrösse ist: leer heisst "seitdem hat nichts geklungen".
Ref<OriginalAudioController> TestCombatSoundWaitsForItsGraphic::_silenced_audio() {
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    if (audio == nullptr) {
        return nullptr;
    }
    audio->event_catalog->load_from_file();
    audio->reset_event_chain();
    audio->effect_state->last_audio_id = ""_s;
    return audio;
}

// Ein Kampf mit einem Gegner unmittelbar rechts vom Spieler. `null`, wenn
// der Läufer kein Kampffeld aufbaut (headless-Ersatzläufer).
Ref<CombatState> TestCombatSoundWaitsForItsGraphic::_combat_with_adjacent_enemy(Ref<CombatFieldController> scene) {
    Ref<CombatState> combat = scene->_get_active_combat();
    if (combat == nullptr) {
        return nullptr;
    }
    combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i::RIGHT;
    return combat;
}

Int TestCombatSoundWaitsForItsGraphic::_combat_with_a_distant_enemy(Ref<CombatFieldController> scene) {
    Ref<CombatState> combat = scene->_get_active_combat();
    if (combat == nullptr) {
        return KEY_NONE;
    }
    Vector2i origin = combat->player_actor->position;
    Vector2i direction = Vector2i::RIGHT;
    Int key = KEY_RIGHT;
    if (origin.x + SHOT_DISTANCE >= CombatMapData::WIDTH) {
        direction = Vector2i::LEFT;
        key = KEY_LEFT;
    }
    if (origin.x + direction.x * SHOT_DISTANCE < 0) {
        return KEY_NONE;
    }
    combat->enemy_actors[0]->position = origin + direction * SHOT_DISTANCE;
    // Die Bahn freiraeumen: die Hindernisse des Kampffelds sind gewuerfelt,
    // und ein Hindernis auf Feld 1 wuerde die Strecke auf null verkuerzen --
    // dann klaenge der Fehlschlag zu Recht sofort und der Test maesse nichts.
    if (combat->map_data != nullptr) {
        combat->map_data->projectile_blocking_cells.clear();
        for (Int step = 1, step_end = SHOT_DISTANCE + 1; step < step_end; ++step) {
            combat->map_data->blocked_cells.erase(origin + direction * step);
        }
    }
    return key;
}

// --- Die Messung am echten Weg ------------------------------------------------

// Der Tastendruck löst den Angriff aus; die Bahn fliegt. In DIESEM
// Augenblick darf noch nichts geklungen haben — vor dem Bau klang hier die
// ganze Kette auf einmal.
void TestCombatSoundWaitsForItsGraphic::test_the_attack_is_still_silent_while_the_shot_is_in_the_air() {
    Ref<GameStateData> state = _game_state();
    if (state == nullptr) {
        return;
    }
    state->reset_for_tests();
    state->begin_new_game();
    // Die MAGISCHE AXT (Index 16) -- die einzige Fernwaffe ohne
    // Nachladezwang, also in JEDEM Zug ein Schuss und damit eine Bahn.
    // Muss VOR dem Szenenaufbau stehen: `_ready()` baut den Kampf, und
    // `_apply_ranged_attack()` liest die Waffe aus dem Charakter.
    state->character->equipped_weapon_id = 16;
    state->begin_encounter(_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    if (scene == nullptr) {
        return;
    }
    if (scene->_get_active_combat() == nullptr) {
        skip("ohne aufgebautes Kampffeld ist nichts zu messen -- braucht den Editor"_s);
        scene->queue_free();
        return;
    }
    Ref<OriginalAudioController> audio = _silenced_audio();
    if (audio == nullptr) {
        skip("Autoload OriginalAudio fehlt -- ohne Klangcontroller ist nichts zu messen"_s);
        scene->queue_free();
        return;
    }
    assert_true(scene->projectile_step_seconds > 0.0, "ohne Schrittdauer gaebe es keine Bahn, auf die der Klang warten koennte"_s);
    Int direction_key = _combat_with_a_distant_enemy(scene);
    if (direction_key == KEY_NONE) {
        skip("kein Platz fuer eine Flugstrecke auf diesem Kampffeld"_s);
        scene->queue_free();
        return;
    }
    _press(scene, KEY_A);
    _press(scene, direction_key);
    assert_true(scene->_attack_animation_running, "Vorbedingung: die Bahn laeuft (Nr. 288)"_s);
    assert_eq(
        audio->effect_state->last_audio_id, ""_s,
        "Z. 121/126/131/133: jeder Klang steht HINTER der Bahnschleife -- "_s
            + "waehrend des Flugs ist es still, es klang aber: %s"_s % audio->effect_state->last_audio_id);
    scene->queue_free();
}

// Die Gegenprobe am selben Weg: ein Zug OHNE Bahn geht durch dieselbe
// Ausgabestelle und muss sofort klingen. Ohne diesen Test bliebe offen, ob
// der Umbau die Kette schlicht verschluckt.
void TestCombatSoundWaitsForItsGraphic::test_a_turn_without_a_flight_still_sounds_at_once() {
    Ref<GameStateData> state = _game_state();
    if (state == nullptr) {
        return;
    }
    state->reset_for_tests();
    state->begin_new_game();
    state->begin_encounter(_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    if (scene == nullptr) {
        return;
    }
    Ref<CombatState> combat = _combat_with_adjacent_enemy(scene);
    if (combat == nullptr) {
        skip("ohne aufgebautes Kampffeld ist nichts zu messen -- braucht den Editor"_s);
        scene->queue_free();
        return;
    }
    Ref<OriginalAudioController> audio = _silenced_audio();
    if (audio == nullptr) {
        skip("Autoload OriginalAudio fehlt"_s);
        scene->queue_free();
        return;
    }
    // Ein Schritt nach oben -- Z. 90 `GOSUB584`, der Schrittklang.
    _press(scene, KEY_UP);
    assert_true(audio->effect_state->last_audio_id != ""_s, "ein Zug ohne Bahn klingt unveraendert sofort (Z. 90 GOSUB584)"_s);
    scene->queue_free();
}

// --- Der Augenblick selbst ----------------------------------------------------

// `_player_sound_delay_seconds()` muss GENAU den Augenblick liefern, in dem
// das Zeichen erscheint — nicht das Ende der Animation.
//
// * Treffer (Z. 133): Bahn **plus** Markerfeld, denn erst danach steht der
//   Doppelkreis.
// * Fehlschlag (Z. 121/126/131): Bahn allein, der Klang faellt mit dem
//   Markerzeichen am Bahnende zusammen.
//
// Gemessen wird gegen `_player_animation_seconds()`, das dieselben
// Konstanten benutzt — verschiebt jemand die Schrittdauer, wandern beide.
void TestCombatSoundWaitsForItsGraphic::test_the_delay_is_the_moment_of_the_character_not_the_end_of_the_animation() {
    Ref<GameStateData> state = _game_state();
    if (state == nullptr) {
        return;
    }
    state->reset_for_tests();
    state->begin_new_game();
    state->begin_encounter(_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    if (scene == nullptr) {
        return;
    }
    Ref<CombatAction> action = make<CombatAction>();
    action->action_type = CombatAction::Type::RANGED_ATTACK;
    Ref<CombatActionResult> hit = make<CombatActionResult>();
    hit->projectile_path = array_of<Vector2i>({Vector2i(1, 0), Vector2i(2, 0), Vector2i(3, 0)});
    hit->projectile_end_position = Vector2i(4, 0);
    hit->target_actor_id = "enemy_0"_s;
    hit->messages = array_of<String>({"IST"_s, "VERWUNDET."_s});
    double flight = 3.0 * scene->projectile_step_seconds;
    assert_true(
        absf(scene->_player_sound_delay_seconds(action, hit) - (flight + CombatFieldController::ATTACK_MARKER_DISPLAY_SECONDS)) < 0.0001,
        "Z. 133: der Treffergong faellt mit dem Doppelkreis zusammen, also hinter das Markerfeld"_s);
    // Und er liegt VOR dem Ende der Animation -- der Doppelkreis steht ja
    // noch, wenn er klingt.
    assert_true(
        [&] {
            const double part1 = scene->_player_sound_delay_seconds(action, hit);
            const double part2 = scene->_player_animation_seconds(action, hit);
            return part1 < part2;
        }(),
        "der Klang gehoert an den Anfang des Doppelkreises, nicht hinter sein Ende"_s);
    Ref<CombatActionResult> miss = make<CombatActionResult>();
    miss->projectile_path = array_of<Vector2i>({Vector2i(1, 0), Vector2i(2, 0), Vector2i(3, 0)});
    miss->projectile_end_position = Vector2i(4, 0);
    miss->target_actor_id = "enemy_0"_s;
    miss->messages = array_of<String>({"VERFEHLT!"_s});
    assert_true(
        absf(scene->_player_sound_delay_seconds(action, miss) - flight) < 0.0001,
        "Z. 126: VERFEHLT! klingt mit dem Markerzeichen am Bahnende"_s);
    Ref<CombatAction> step = make<CombatAction>();
    step->action_type = CombatAction::Type::MOVE;
    assert_eq(scene->_player_sound_delay_seconds(step, make<CombatActionResult>()), 0.0, "ein Zug ohne Bahn wartet auf nichts"_s);
    scene->queue_free();
}

// Nr. 528: MAG. BOMBE und TOTENBANN fliegen nicht. Der erste Schlag klingt
// mit dem ersten Zeichen, und die Gegner sind erst dran, wenn alle
// angeschlagen haben -- sonst loescht ihre Kette die des Zaubers.
void TestCombatSoundWaitsForItsGraphic::test_an_area_spell_strikes_with_its_first_mark() {
    Ref<CombatFieldController> scene = make<CombatFieldController>();
    Ref<OriginalAudioController> audio = make<OriginalAudioController>();
    audio->event_catalog->load_from_file();
    audio->effect_catalog->load_from_file();
    scene->_audio_controller = audio;
    Ref<CombatAction> action = make<CombatAction>();
    action->action_type = CombatAction::Type::CAST_SPELL;
    Ref<CombatActionResult> bomb = make<CombatActionResult>();
    bomb->area_strikes = true;
    bomb->cast_sound_event_id = "world_spell_mag_bombe"_s;
    bomb->projectile_path = array_of<Vector2i>({Vector2i(1, 0), Vector2i(2, 0), Vector2i(5, 5)});
    bomb->sound_event_ids = array_of<String>(
        {"world_combat_enemy_hit_by_spell"_s, "world_combat_enemy_hit_by_spell"_s, "world_combat_player_hit_by_own_spell"_s});
    double cast = scene->_cast_sound_seconds(bomb);
    assert_eq(scene->_player_sound_delay_seconds(action, bomb), cast, "sofort hinter dem Zauberklang"_s);
    Ref<SoundEffectEventCatalog> catalog = audio->event_catalog;
    double strikes = 2.0 * catalog->get_strike_seconds("world_combat_enemy_hit_by_spell"_s)
                     + catalog->get_strike_seconds("world_combat_player_hit_by_own_spell"_s);
    assert_true(strikes > 1.0, "die gemessenen Abstaende stehen im Katalog"_s);
    assert_true(
        absf(scene->_player_animation_seconds(action, bomb) - cast - strikes) < 0.0001,
        "der Gegnerzug wartet, bis der letzte Klang seine Zeit hatte"_s);
    [&] {
        const double part1 = scene->_turn_seconds(action, bomb, make<CombatState>());
        const double part2 = scene->_player_animation_seconds(action, bomb);
        return assert_eq(part1, part2, "aber nicht auf sein Ausklingen"_s);
    }();
    audio->free();
    scene->free();
}

// Nr. 352: der Augenblick des ersten Gegnerzeichens (Z. 182-187).
void TestCombatSoundWaitsForItsGraphic::test_the_enemy_moment_is_its_first_mark() {
    Ref<CombatFieldController> scene = make<CombatFieldController>();
    Ref<CombatState> combat = make<CombatState>();
    assert_eq(scene->_enemy_impact_seconds(combat), 0.0, "ohne Angriff keine Wartezeit"_s);
    combat->last_enemy_attack_animations = array_of<Dictionary>(
        {dict({{"path"_s, array({Vector2i(1, 0), Vector2i(2, 0)})}, {"position"_s, Vector2i(3, 0)}, {"hit"_s, true}}),
         dict({{"path"_s, Array()}, {"position"_s, Vector2i(3, 0)}, {"hit"_s, true}})});
    double flight = 2.0 * scene->projectile_step_seconds;
    assert_true(
        absf(scene->_enemy_impact_seconds(combat) - (flight + CombatFieldController::ATTACK_MARKER_DISPLAY_SECONDS)) < 0.0001,
        "Z. 187: mit dem Doppelkreis des ERSTEN Angriffs"_s);
    combat->last_enemy_attack_animations[0].set("hit"_s, false);
    assert_true(absf(scene->_enemy_impact_seconds(combat) - flight) < 0.0001, "Z. 184/186: mit dem Marker am Bahnende"_s);
    scene->free();
}

// Nr. 386, Auftraggeberwunsch (2026-12-25): der Text wird sofort und am
// Stueck geschrieben, Geschoss und Klang laufen daneben.
void TestCombatSoundWaitsForItsGraphic::test_the_message_does_not_wait_for_the_impact() {
    Ref<GameStateData> state = _game_state();
    if (state == nullptr) {
        return;
    }
    state->reset_for_tests();
    state->begin_new_game();
    state->begin_encounter(_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    if (scene == nullptr) {
        return;
    }
    if (scene->_get_active_combat() == nullptr) {
        skip("ohne aufgebautes Kampffeld ist nichts zu messen -- braucht den Editor"_s);
        scene->queue_free();
        return;
    }
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    screen->finish_text_reveal();
    Ref<CombatActionResult> result = make<CombatActionResult>();
    result->messages = array_of<String>({"IST"_s, "VERWUNDET."_s});
    TypedArray<String> enemy_messages = array_of<String>({"TROLL HAT"_s, "DICH LEICHT"_s, "GETROFFEN!"_s});
    scene->_hold_turn_for(2.0);
    scene->_show_action_messages(result, enemy_messages);
    scene->_pause_reveal_until(scene->_remaining_turn_seconds());
    screen->show_idle_cursor();
    screen->_process(0.3);
    assert_eq(screen->get_hidden_character_count(), 1, "nur die Cursorzeile steht noch aus"_s);
    screen->_process(1.5);
    assert_eq(screen->get_hidden_character_count(), 1, "der Cursor wartet auf das Zugende"_s);
    screen->_process(0.4);
    assert_eq(screen->get_hidden_character_count(), 0, "danach steht er da"_s);
    scene->queue_free();
}

// Der eine Buchstabe, der vorauseilte: das Cursorzeichen steht im Text,
// aber nicht in der Zaehlung der verborgenen Zeichen.
void TestCombatSoundWaitsForItsGraphic::test_no_letter_shows_ahead_of_a_waiting_message() {
    Ref<IngameScreen> screen = cast<IngameScreen>(cast<PackedScene>(load("res://scenes/ui/ingame_screen.tscn"_s))->instantiate());
    _scene_tree()->root->add_child(screen);
    if (!screen->is_node_ready()) {
        screen->propagate_notification(Node::NOTIFICATION_READY);
    }
    screen->finish_text_reveal();
    screen->queue_reveal_pause(1.0);
    screen->append_new_lines(array_of<String>({"TROLL"_s}));
    screen->show_idle_cursor();
    assert_eq(screen->_message_label->hidden_tail_characters, "TROLL"_s.length() + 2, "TROLL, das Dreieck und der Cursor sind verborgen"_s);
    screen->_process(2.0);
    assert_eq(screen->_message_label->hidden_tail_characters, 0);
    screen->queue_free();
}

// Der Zug endet mit der letzten Bahn ODER dem letzten Klang.
void TestCombatSoundWaitsForItsGraphic::test_the_turn_lasts_until_flight_and_sound_are_over() {
    Ref<CombatFieldController> scene = make<CombatFieldController>();
    Ref<CombatState> combat = make<CombatState>();
    Ref<CombatAction> action = make<CombatAction>();
    action->action_type = CombatAction::Type::RANGED_ATTACK;
    Ref<CombatActionResult> hit = make<CombatActionResult>();
    hit->projectile_path = array_of<Vector2i>({Vector2i(1, 0), Vector2i(2, 0)});
    hit->projectile_end_position = Vector2i(3, 0);
    hit->target_actor_id = "enemy_0"_s;
    [&] {
        const double part1 = scene->_turn_seconds(action, hit, combat);
        const double part2 = scene->_player_animation_seconds(action, hit);
        return assert_eq(part1, part2, "stumm: so lang wie die Bahn"_s);
    }();
    Ref<OriginalAudioController> audio = make<OriginalAudioController>();
    audio->event_catalog->load_from_file();
    audio->effect_catalog->load_from_file();
    scene->_audio_controller = audio;
    hit->sound_event_ids = array_of<String>(
        {"world_combat_player_poisoned"_s, "world_combat_player_poisoned"_s, "world_combat_player_poisoned"_s,
         "world_combat_player_poisoned"_s});
    double sound = scene->_sound_seconds(hit->sound_event_ids);
    assert_true(sound > 0.0, "Vorbedingung: der Klang ist hoerbar"_s);
    assert_true(
        absf([&] {
            const double part1 = scene->_turn_seconds(action, hit, combat);
            const double part2 = [&] {
                const double part_1 = scene->_player_animation_seconds(action, hit);
                const double part_2 = scene->_player_sound_delay_seconds(action, hit) + sound;
                return maxf(part_1, part_2);
            }();
            return part1 - part2;
        }()) < 0.0001,
        "ein langer Klang haelt den Zug auf"_s);
    action->action_type = CombatAction::Type::MOVE;
    assert_eq(scene->_turn_seconds(action, make<CombatActionResult>(), combat), 0.0, "ein Schritt wartet auf nichts"_s);
    combat->last_enemy_turn_sound_events = array_of<String>({"world_combat_enemy_steps"_s});
    assert_eq(scene->_turn_seconds(action, make<CombatActionResult>(), combat), 0.0, "auch auf die Schritte der Gegner nicht"_s);
    audio->free();
    scene->free();
}

// Der getoetete Gegner steht im Bild, bis das Geschoss bei ihm war.
void TestCombatSoundWaitsForItsGraphic::test_a_killed_enemy_stays_on_the_field_until_the_impact() {
    Ref<GameStateData> state = _game_state();
    if (state == nullptr) {
        return;
    }
    state->reset_for_tests();
    state->begin_new_game();
    state->begin_encounter(_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    if (scene == nullptr) {
        return;
    }
    Ref<CombatState> combat = scene->_get_active_combat();
    if (combat == nullptr) {
        skip("ohne aufgebautes Kampffeld ist nichts zu messen -- braucht den Editor"_s);
        scene->queue_free();
        return;
    }
    TypedArray<Ref<CombatActorState>> standing = scene->_visible_enemies(combat);
    Ref<CombatActorState> fallen = combat->enemy_actors[0];
    combat->enemy_actors.erase(fallen);
    scene->_draw_combat_field();
    assert_eq(scene->_actor_layer->get_cell_source_id(fallen->position), -1, "der Zustand kennt ihn nicht mehr"_s);
    scene->_keep_falling_enemies(standing, combat);
    assert_true(scene->_actor_layer->get_cell_source_id(fallen->position) >= 0, "das Bild zeigt ihn noch"_s);
    scene->_clear_fallen_enemies();
    assert_eq(scene->_actor_layer->get_cell_source_id(fallen->position), -1, "nach dem Einschlag ist er weg"_s);
    scene->queue_free();
}

static const ClassBinder<TestCombatSoundWaitsForItsGraphic> binder_TestCombatSoundWaitsForItsGraphic(
    "TestCombatSoundWaitsForItsGraphic", "res://tests/test_combat_sound_waits_for_its_graphic.gd", [](ClassInfo& c) {
        c.test(
            "test_the_attack_is_still_silent_while_the_shot_is_in_the_air",
            &TestCombatSoundWaitsForItsGraphic::test_the_attack_is_still_silent_while_the_shot_is_in_the_air);
        c.test(
            "test_a_turn_without_a_flight_still_sounds_at_once",
            &TestCombatSoundWaitsForItsGraphic::test_a_turn_without_a_flight_still_sounds_at_once);
        c.test(
            "test_the_delay_is_the_moment_of_the_character_not_the_end_of_the_animation",
            &TestCombatSoundWaitsForItsGraphic::test_the_delay_is_the_moment_of_the_character_not_the_end_of_the_animation);
        c.test(
            "test_an_area_spell_strikes_with_its_first_mark",
            &TestCombatSoundWaitsForItsGraphic::test_an_area_spell_strikes_with_its_first_mark);
        c.test("test_the_enemy_moment_is_its_first_mark", &TestCombatSoundWaitsForItsGraphic::test_the_enemy_moment_is_its_first_mark);
        c.test(
            "test_the_message_does_not_wait_for_the_impact",
            &TestCombatSoundWaitsForItsGraphic::test_the_message_does_not_wait_for_the_impact);
        c.test(
            "test_no_letter_shows_ahead_of_a_waiting_message",
            &TestCombatSoundWaitsForItsGraphic::test_no_letter_shows_ahead_of_a_waiting_message);
        c.test(
            "test_the_turn_lasts_until_flight_and_sound_are_over",
            &TestCombatSoundWaitsForItsGraphic::test_the_turn_lasts_until_flight_and_sound_are_over);
        c.test(
            "test_a_killed_enemy_stays_on_the_field_until_the_impact",
            &TestCombatSoundWaitsForItsGraphic::test_a_killed_enemy_stays_on_the_field_until_the_impact);
    });

}  // namespace ddd
