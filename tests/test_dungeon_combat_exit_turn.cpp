// Uebersetzt aus tests/test_dungeon_combat_exit_turn.gd
#include "tests/suite.h"

#include "game/audio/original_audio_controller.h"
#include "game/audio/original_sound_effect_catalog.h"
#include "game/audio/original_sound_effect_state.h"
#include "game/character/character_creation_rules.h"
#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/death/death_cause_data.h"
#include "game/death/death_state.h"
#include "game/dungeon3d/dungeon_combat_state.h"
#include "game/dungeon3d/dungeon_flash_timing.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/dungeon_stamp_renderer.h"
#include "game/dungeon3d/dungeon_turn_processor.h"
#include "game/dungeon3d/dungeon_turn_result.h"
#include "game/magic/non_combat_spell_conversation.h"
#include "game/magic/non_combat_spell_conversation_state.h"
#include "game/magic/spell_cast_result.h"
#include "game/magic/spell_casting_service.h"
#include "game/world/turn_counter_state.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Der Rundenkopf hinter dem Dungeonkampf (Abweichung Nr. 94b).
//
// `twnm`/`twnp` verlassen die Kampfschleife bei Flucht und Sieg mit
// `GOTO99` -- und Z. 99 endet ohne Sprung:
//
//   1830 L=-L:SYS5681:J=99:GOSUB13130:…:GOSUB300:GOTO99   (Flucht)
//   3200 …"----- SIEG -----"…:IFL<1ORPEEK(50820+M)=.GOTO99
//   3230 POKE49243,…:GOSUB10000:GOTO99                    (Sieg mit Beute)
//     99 FORI=0TO6:POKE49279+I,1:NEXT:GOSUB3500
//    100 SYS5440:WH=PEEK(49157):KP=.:IFPEEK(49245)THENIFFNR(3)=1ANDU$="@"…
//
// Ein Kampfausgang kostet also einen Zug. Der Port lief bis zum 2026-08-20
// direkt zurück in die Eingabe.
class TestDungeonCombatExitTurn : public McpTestSuite {
    DDD_CLASS(TestDungeonCombatExitTurn, McpTestSuite)
public:
    inline static const String SCENE_PATH = "res://scenes/dungeon3d/schatzhoehle.tscn"_s;
    // Nenner, bei dem `randi_range(1, n) == 1` praktisch nie eintritt -- legt
    // die Begegnungs- und Fallenwuerfe dieser Szeneninstanz still (gleiches
    // Muster wie test_dungeon_3d_controller.gd).
    static constexpr Int NO_RANDOM_EVENT_DENOMINATOR = Int(1) << 30;

    Ref<GameStateData> _created_game_state;
    Ref<Node> _created_scene;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup();
    Ref<Node> _load_scene(String scene_path = SCENE_PATH);
    Ref<DungeonCombatState> _begin_almost_won_combat(Ref<Node> scene);
    void _press(Ref<Node> scene, Int keycode);
    void test_winning_a_dungeon_combat_costs_a_turn();
    void test_a_combat_round_that_does_not_end_costs_no_exploration_turn();
    void test_the_own_blow_rings_out_before_the_enemy_sounds();
    void test_a_deadly_blow_after_a_failed_spell_still_sounds();
    void test_the_hunger_sounds_after_the_combat();
    void test_the_spell_sounds_lead_the_combat_steps();
    void test_each_flash_has_its_own_duration();
    void test_the_command_word_joins_the_cursor_line();
    void test_retreating_turns_the_player_around();
    void test_the_crypt_costs_its_turn_on_the_way_out();
    void test_the_encounter_is_announced_before_the_conflict();
    void test_the_trap_strikes_in_front_of_the_new_view();
    void _place_in_front_of_an_open_cell(Ref<Node> scene, Ref<DungeonRuntimeState> runtime);
    void test_the_victory_gold_follows_the_original_cell_pointer();
    void test_the_monster_stays_in_view_until_the_retreat_has_sounded();
    void test_a_deadly_trap_reports_the_turns_before_the_round_head();
};

String TestDungeonCombatExitTurn::suite_name() {
    return "dungeon_combat_exit_turn"_s;
}

Ref<SceneTree> TestDungeonCombatExitTurn::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestDungeonCombatExitTurn::_game_state() {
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

Ref<GameStateData> TestDungeonCombatExitTurn::_reset_state() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    state->character->vitality = 200;
    state->character->vitality_max = 200;
    state->character->attack = 30;
    state->character->level = 3;
    // Ohne Rationen wuerfelt Z. 3280 in jedem Rundenkopf "DU HUNGERST!".
    state->character->food = CharacterCreationRules::START_FOOD;
    state->turn_counter_state->reset();
    return state;
}

void TestDungeonCombatExitTurn::_cleanup() {
    if (_created_scene != nullptr) {
        _created_scene->queue_free();
        _created_scene = nullptr;
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<Node> TestDungeonCombatExitTurn::_load_scene(String scene_path) {
    // CACHE_MODE_IGNORE_DEEP: sonst misst die Suite in einer langlaufenden
    // Editorsitzung die Vorgaengerfassung des Controllers.
    Ref<PackedScene> packed = cast<PackedScene>(ResourceLoader::load(scene_path, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "schatzhoehle.tscn konnte nicht geladen werden"_s);
    Ref<Node> scene = packed->instantiate();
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
    _created_scene = scene;
    invoke(scene, "_load_and_start"_s);
    // Ohne das bleibt nach jedem Kampfschritt eine haengende Coroutine
    // (`_play_sound_steps()` wartet auf den Blitz), die eine spaetere Suite
    // mit "Canceling suspended execution" im Editorlog abbricht.
    set_prop(scene, "combat_flash_seconds"_s, 0.0);
    // Zufallsbegegnungen und Fallen dieser Instanz stilllegen (Muster aus
    // test_dungeon_3d_controller.gd) -- diese Suite prueft den Zugzaehler,
    // nicht den Wuerfel.
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260820);
    set_prop(scene, "_rng"_s, rng);
    Ref<DungeonMapData> map_data = prop(scene, "_map_data"_s).to<DungeonMapData>();
    assert_true(map_data != nullptr, "Kartendaten muessen nach _load_and_start() vorliegen"_s);
    map_data->encounter_chance_denominator = NO_RANDOM_EVENT_DENOMINATOR;
    map_data->trap_chance_denominator = NO_RANDOM_EVENT_DENOMINATOR;
    return scene;
}

// Startet einen Kampf und setzt das Monster auf einen Trefferpunkt, damit
// der naechste Angriff ihn sicher toetet.
Ref<DungeonCombatState> TestDungeonCombatExitTurn::_begin_almost_won_combat(Ref<Node> scene) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("dungeon_exit_turn"_s);
    encounter->dungeon_monster_index = 1;
    encounter->dungeon_level_number = 3;
    invoke(scene, "_begin_encounter"_s, encounter);
    Ref<DungeonCombatState> combat = invoke(scene, "get_dungeon_combat"_s).to<DungeonCombatState>();
    assert_true(combat != nullptr, "Vorbedingung: der Kampf laeuft"_s);
    combat->monster_vitality = 1;
    combat->monster_vitality_max = 1;
    return combat;
}

void TestDungeonCombatExitTurn::_press(Ref<Node> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

void TestDungeonCombatExitTurn::test_winning_a_dungeon_combat_costs_a_turn() {
    Ref<GameStateData> state = _reset_state();
    Ref<Node> scene = _load_scene();
    Ref<DungeonCombatState> combat = _begin_almost_won_combat(scene);
    Int turns_before = state->turn_counter_state->turns;
    // So lange angreifen, bis ein Treffer sitzt -- der Trefferwurf haengt am
    // RNG des Kampfes. Der Rundenkopf darf dabei GENAU EINMAL laufen, naemlich
    // am Ende: Z. 2000-2050 kehren nach Z. 1100 zurueck, nicht nach Z. 100.
    Int attacks = 0;
    while (!combat->combat_finished && attacks < 40) {
        _press(scene, KEY_A);
        attacks += 1;
    }
    assert_true(combat->combat_finished, "Vorbedingung: der Kampf ist beendet"_s);
    assert_false(combat->defeat, "Vorbedingung: es war ein Sieg, keine Niederlage"_s);
    assert_eq(
        state->turn_counter_state->turns, turns_before + 1,
        "genau ein Zug: Z. 3200/3230 springen nach Z. 99, und Z. 99 faellt auf Z. 100 durch"_s);
    _cleanup();
}

// Bewegliches Pruefmass: solange der Kampf LAEUFT, zieht kein Rundenkopf
// mit -- Z. 1100-2050 kehren zu Z. 1100 zurueck, nicht zu Z. 100.
void TestDungeonCombatExitTurn::test_a_combat_round_that_does_not_end_costs_no_exploration_turn() {
    Ref<GameStateData> state = _reset_state();
    Ref<Node> scene = _load_scene();
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("dungeon_exit_turn"_s);
    encounter->dungeon_monster_index = 1;
    encounter->dungeon_level_number = 3;
    invoke(scene, "_begin_encounter"_s, encounter);
    Ref<DungeonCombatState> combat = invoke(scene, "get_dungeon_combat"_s).to<DungeonCombatState>();
    assert_true(combat != nullptr);
    combat->monster_vitality = 9999;
    combat->monster_vitality_max = 9999;
    Int turns_before = state->turn_counter_state->turns;
    _press(scene, KEY_A);
    assert_false(combat->combat_finished, "Vorbedingung: der Kampf laeuft weiter"_s);
    assert_eq(state->turn_counter_state->turns, turns_before, "eine Kampfrunde ist kein Erkundungszug"_s);
    _cleanup();
}

// Nr. 353: im Kampf klingt der eigene Schlag aus, bevor der Gegner klingt.
// Bis dahin lag zwischen zwei Schritten nur der Blitz (0,08 s), ohne Blitz
// nichts -- der zweite Klang schnitt den ersten im selben Bild ab. Fallen
// (`let_ring` aus) klappern weiter ohne Wartezeit.
void TestDungeonCombatExitTurn::test_the_own_blow_rings_out_before_the_enemy_sounds() {
    _reset_state();
    Ref<Node> scene = _load_scene();
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    if (audio == nullptr || !audio->effect_catalog->has_effect("twnm_l30050"_s)) {
        skip("ohne Klangcontroller ist nichts zu messen -- braucht den Editor"_s);
        return;
    }
    TypedArray<Dictionary> steps = array_of<Dictionary>(
        {dict({{"sound_event_id"_s, "dungeon_combat_player_miss"_s}, {"flash_color_index"_s, -1}}),
         dict({{"sound_event_id"_s, "dungeon_combat_enemy_parries"_s}, {"flash_color_index"_s, -1}})});
    invoke(scene, "_play_sound_steps"_s, steps);
    String without_ringing = audio->effect_state->last_audio_id;
    set_prop(scene, "combat_flash_seconds"_s, 0.08);
    invoke(scene, "_play_sound_steps"_s, steps, true);
    assert_eq(audio->effect_state->last_audio_id, "twnm_l30050"_s, "der erste Klang laeuft noch, der zweite wartet"_s);
    assert_eq(without_ringing, "twnm_l30052"_s, "Gegenprobe: ohne let_ring sofort der letzte"_s);
    _cleanup();
}

// Nr. 548: scheitert der Zauber und toetet der Gegenschlag, klingt dieser
// Schlag noch, bevor der Todesbildschirm kommt.
void TestDungeonCombatExitTurn::test_a_deadly_blow_after_a_failed_spell_still_sounds() {
    _reset_state();
    Ref<Node> scene = _load_scene();
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    TypedArray<Dictionary> steps = array_of<Dictionary>(
        {dict({{"sound_event_id"_s, "dungeon_spell_fails"_s}, {"flash_color_index"_s, -1}}),
         dict({{"sound_event_id"_s, "dungeon_combat_enemy_hits"_s}, {"flash_color_index"_s, 2}})});
    set_prop(scene, "combat_flash_seconds"_s, 1.0);
    assert_true(scene->has_method("seconds_until_turn_end"_s), "der Todesablauf fragt danach"_s);
    if (scene->has_method("seconds_until_turn_end"_s)) {
        invoke(scene, "_play_sound_steps"_s, steps, true);
        assert_true(
            invoke(scene, "seconds_until_turn_end"_s) > audio->get_event_chain_seconds(array({"dungeon_spell_fails"_s})),
            "gewartet wird ueber den ersten Klang hinaus"_s);
    }
    set_prop(scene, "combat_flash_seconds"_s, 0.0);
    invoke(scene, "_play_sound_steps"_s, steps);
    _cleanup();
}

// Nr. 525: Hunger und Gift des Rundenkopfs (Z. 100/102) klingen erst, wenn die
// Klaenge des Kampfes durch sind -- sie schnitten den letzten Schlag ab.
void TestDungeonCombatExitTurn::test_the_hunger_sounds_after_the_combat() {
    Ref<GameStateData> state = _reset_state();
    Ref<Node> scene = _load_scene();
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    state->character->food = 0;
    state->character->vitality = 500;
    TypedArray<Dictionary> steps = array_of<Dictionary>(
        {dict({{"sound_event_id"_s, "dungeon_combat_player_miss"_s}, {"flash_color_index"_s, -1}}),
         dict({{"sound_event_id"_s, "dungeon_combat_enemy_parries"_s}, {"flash_color_index"_s, -1}})});
    set_prop(scene, "combat_flash_seconds"_s, 0.08);
    invoke(scene, "_play_sound_steps"_s, steps, true);
    invoke(scene, "_run_idle_turn"_s);
    assert_eq(audio->effect_state->last_audio_id, "twnm_l30050"_s, "der Kampf klingt noch"_s);
    assert_eq(invoke(prop(scene, "_sounds_after_steps"_s), "size"_s), 1, "der Hunger wartet dahinter"_s);
    set_prop(scene, "combat_flash_seconds"_s, 0.0);
    invoke(scene, "_play_sound_steps"_s, steps);
    invoke(scene, "_run_idle_turn"_s);
    assert_eq(audio->effect_state->last_audio_id, "twnm_l30054"_s, "ohne laufende Schritte sofort"_s);
    _cleanup();
}

// Nr. 510: Z. 4126 faerbt den Schirm waehrend der neun Anschlaege gelb, und
// der Zauber steht VOR den Schritten der Kampfrunde in derselben Liste --
// ein eigener Aufruf wurde vom ersten Kampfklang abgeschnitten.
void TestDungeonCombatExitTurn::test_the_spell_sounds_lead_the_combat_steps() {
    _reset_state();
    Ref<Node> scene = _load_scene();
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    set_prop(scene, "_non_combat_spell_conversation"_s, conversation);
    Ref<SpellCastResult> result = make<SpellCastResult>();
    result->sound_event_ids.assign(SpellCastingService::dungeon_cast_sound_events(1));
    conversation->state->last_result = result;
    Array steps = invoke(scene, "_spell_sound_steps"_s).to<Array>();
    assert_eq(steps.size(), 9);
    for (Dictionary step : each<Dictionary>(steps)) {
        assert_eq(to_int(step["flash_color_index"_s]), 7);
    }
    result->sound_event_ids.clear();
    result->sound_event_id = "dungeon_spell_feuerball"_s;
    steps = invoke(scene, "_spell_sound_steps"_s).to<Array>();
    assert_eq(steps, array({dict({{"sound_event_id"_s, "dungeon_spell_feuerball"_s}, {"flash_color_index"_s, -1}})}));
    set_prop(scene, "_non_combat_spell_conversation"_s, Variant());
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("zauberklang"_s);
    encounter->dungeon_monster_index = 1;
    encounter->dungeon_level_number = 1;
    invoke(scene, "_begin_encounter"_s, encounter);
    invoke(
        prop(prop(scene, "_dungeon_combat"_s), "last_combat_steps"_s), "assign"_s,
        array({dict({{"sound_event_id"_s, "dungeon_combat_player_hits"_s}, {"flash_color_index"_s, 5}})}));
    invoke(prop(scene, "_spell_steps_before_combat"_s), "assign"_s, steps);
    invoke(scene, "_after_combat_step"_s, TypedArray<String>());
    assert_true(
        invoke(prop(scene, "_spell_steps_before_combat"_s), "is_empty"_s).to<bool>(),
        "der Zauber klingt sonst in der naechsten Runde noch einmal"_s);
    assert_eq(
        to_float(invoke(steps[0], "get"_s, "gap_after_loop"_s, 0.0)), DungeonFlashTiming::SPELL_TO_HIT_SECONDS,
        "der Treffer wartet nicht auf den Ausklang"_s);
    _cleanup();
}

// Die Dauer der Blitze, zyklengenau in `twnm` gemessen.
void TestDungeonCombatExitTurn::test_each_flash_has_its_own_duration() {
    assert_eq(DungeonFlashTiming::seconds_for(dict({{"sound_event_id"_s, "dungeon_combat_enemy_hits"_s}})), 0.296);
    assert_eq(DungeonFlashTiming::seconds_for(dict({{"sound_event_id"_s, "dungeon_combat_player_hits"_s}})), 0.164);
    assert_eq(
        DungeonFlashTiming::seconds_for(dict({{"sound_event_id"_s, "dungeon_combat_enemy_casts_spell"_s}, {"flash_seconds"_s, 0.21}})),
        0.21);
    assert_eq(DungeonFlashTiming::seconds_for(dict({{"sound_event_id"_s, "unbekannt"_s}})), DungeonFlashTiming::DEFAULT_SECONDS);
}

// Nr. 383: das Befehlswort steht hinter dem Cursordreieck (Z. 1109 druckt den
// Cursor ohne Zeilenende), davor bleibt keine leere Cursorzeile stehen.
void TestDungeonCombatExitTurn::test_the_command_word_joins_the_cursor_line() {
    _reset_state();
    Ref<Node> scene = _load_scene();
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("zeilen"_s);
    encounter->dungeon_monster_index = 1;
    encounter->dungeon_level_number = 1;
    invoke(scene, "_begin_encounter"_s, encounter);
    assert_true(invoke(prop(scene, "_ingame_screen"_s), "is_idle_cursor_showing"_s).to<bool>());
    invoke(scene, "_after_combat_step"_s, invoke(prop(scene, "_dungeon_combat"_s), "attempt_unknown_command"_s));
    Array lines = prop(prop(scene, "_ingame_screen"_s), "_message_lines"_s).to<Array>();
    assert_true(lines.has("▶WIE BITTE..?"_s));
    assert_eq(lines.count("▶"_s), 1, "nur die neue Eingabezeile ist leer"_s);
    _cleanup();
}

// Z. 1830 `A=A+2+4*(A>1):T=.` (Nr. 455): wer sich zurueckzieht, steht danach
// mit dem Ruecken zum Gegner, und der Passierschein der Tuer ist weg.
void TestDungeonCombatExitTurn::test_retreating_turns_the_player_around() {
    Ref<GameStateData> state = _reset_state();
    Ref<Node> scene = _load_scene();
    _begin_almost_won_combat(scene);
    Ref<DungeonRuntimeState> runtime = state->dungeon_runtime_state;
    Int before = runtime->facing;
    runtime->door_arch_state = 1;
    _press(scene, KEY_DOWN);
    assert_eq(runtime->facing, DungeonRuntimeState::turn_about(before));
    assert_eq(runtime->door_arch_state, 0);
    _cleanup();
}

// Nr. 461: in der Gruft des Grafen laeuft der Rundenkopf erst beim Verlassen
// (Z. 5700 `GOTO100`), nicht schon beim Eintritt (Z. 5618 -> 5620).
void TestDungeonCombatExitTurn::test_the_crypt_costs_its_turn_on_the_way_out() {
    Ref<GameStateData> state = _reset_state();
    Ref<Node> scene = _load_scene("res://scenes/dungeon3d/kroloc_castle.tscn"_s);
    Ref<DungeonRuntimeState> runtime = state->dungeon_runtime_state;
    runtime->level_index = 3;
    runtime->row = 1;
    runtime->col = 15;
    runtime->facing = DungeonRuntimeState::Facing::EAST;
    runtime->door_pass_flag = true;
    Int turns_before = state->turn_counter_state->turns;
    Ref<DungeonTurnResult> entry = invoke(
                                       prop(scene, "_turn_processor"_s), "process_action"_s, prop(scene, "_map_data"_s), runtime,
                                       state->character, DungeonTurnProcessor::Action::MOVE_FORWARD, prop(scene, "_rng"_s))
                                       .to<DungeonTurnResult>();
    assert_true(entry->crypt_combat_active, "Vorbedingung: der Spieler steht in der Gruft"_s);
    assert_eq(state->turn_counter_state->turns, turns_before);
    set_prop(scene, "_is_in_crypt_combat"_s, true);
    invoke(scene, "_run_crypt_action"_s, "flee"_s);
    assert_eq(state->turn_counter_state->turns, turns_before + 1);
    _cleanup();
}

// Nr. 517: Z. 1010 druckt Name und "GREIFT AN!", Z. 1012/1016 klingen fast
// eine Sekunde, erst Z. 1070 meldet den Konflikt. Bis dahin wirkt keine Taste.
void TestDungeonCombatExitTurn::test_the_encounter_is_announced_before_the_conflict() {
    _reset_state();
    Ref<Node> scene = _load_scene();
    set_prop(scene, "combat_flash_seconds"_s, 1.0);
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("dungeon_announcement"_s);
    encounter->dungeon_monster_index = 1;
    encounter->dungeon_level_number = 1;
    invoke(scene, "_begin_encounter"_s, encounter);
    TypedArray<String> lines = prop(prop(scene, "_ingame_screen"_s), "_message_lines"_s).to<TypedArray<String>>();
    assert_true(lines.has("GREIFT AN!"_s), "war: %s"_s % array({lines}));
    assert_false(lines.has("--- KONFLIKT ---"_s), "der Klang laeuft noch"_s);
    Int vitality = prop(invoke(scene, "get_dungeon_combat"_s), "monster_vitality"_s).to<Int>();
    _press(scene, KEY_A);
    assert_eq(prop(invoke(scene, "get_dungeon_combat"_s), "monster_vitality"_s), vitality);
    assert_false(
        invoke(prop(prop(scene, "_ingame_screen"_s), "_message_lines"_s), "has"_s, "ATTACKE MIT"_s).to<bool>(), "die Taste verfaellt"_s);
    _cleanup();
}

// Nr. 517: Z. 230 `GOSUB300:IFFNR(6)=1GOTO5200` -- der neue Blick steht,
// bevor die Falle blitzt.
void TestDungeonCombatExitTurn::test_the_trap_strikes_in_front_of_the_new_view() {
    Ref<GameStateData> state = _reset_state();
    Ref<Node> scene = _load_scene();
    Ref<DungeonRuntimeState> runtime = state->dungeon_runtime_state;
    set_prop(prop(scene, "_map_data"_s), "trap_chance_denominator"_s, 1);
    set_prop(scene, "combat_flash_seconds"_s, 1.0);
    bool checked = false;
    for (Int seed_value = 0; seed_value < 60; ++seed_value) {
        _place_in_front_of_an_open_cell(scene, runtime);
        invoke(scene, "_apply_darkness"_s, runtime);
        Array before = DungeonStampRenderer::get_last_char_grid().duplicate(true);
        set_prop(prop(scene, "_rng"_s), "seed"_s, seed_value);
        set_prop(scene, "_is_searching"_s, false);
        invoke(scene, "_run_action"_s, DungeonTurnProcessor::Action::MOVE_FORWARD);
        if (truthy(prop(scene, "_is_searching"_s)) && truthy(invoke(prop(scene, "_last_result"_s), "has_staged_trap"_s))) {
            assert_ne(DungeonStampRenderer::get_last_char_grid(), before, "noch der alte Blick"_s);
            checked = true;
            break;
        }
    }
    assert_true(checked, "Vorbedingung: eine Falle, die das Spiel festhaelt"_s);
    _cleanup();
}

void TestDungeonCombatExitTurn::_place_in_front_of_an_open_cell(Ref<Node> scene, Ref<DungeonRuntimeState> runtime) {
    runtime->level_index = 1;
    runtime->light_source = DungeonRuntimeState::LightSource::LAMP;
    Ref<DungeonLevelData> level = invoke(prop(scene, "_map_data"_s), "get_level"_s, 1).to<DungeonLevelData>();
    for (Int row = 1, row_end = level->height; row < row_end; ++row) {
        for (Int col = 0, col_end = level->width; col < col_end; ++col) {
            if (level->get_tile_code(row, col) == 0 && level->get_tile_code(row - 1, col) == 0) {
                runtime->row = row;
                runtime->col = col;
                runtime->facing = DungeonRuntimeState::Facing::NORTH;
                return;
            }
        }
    }
}

// Z. 1710 `INT((P-6178)/144)` steht wortgleich in `twnm` und `twnp`. In Burg
// Kroloc haben die Ebenen 400 Felder, das Siegesgold waechst dort deshalb
// schon innerhalb einer Ebene (Nr. 531). Felder je Ebene/Zeile/Spalte und die
// Stufe, von Hand aus P = 6323 + Ebene*Groesse + Zeile*Breite + Spalte.
void TestDungeonCombatExitTurn::test_the_victory_gold_follows_the_original_cell_pointer() {
    Dictionary cases = dict(
        {{"res://scenes/dungeon3d/kroloc_castle.tscn"_s,
          array(
              {array({0, 0, 0, 1}), array({0, 7, 2, 1}), array({0, 7, 3, 2}), array({0, 14, 7, 3}), array({0, 18, 18, 3}),
               array({1, 1, 1, 3}), array({2, 18, 18, 9})})},
         {"res://scenes/dungeon3d/schatzhoehle.tscn"_s,
          array({array({0, 1, 1, 1}), array({0, 10, 10, 1}), array({1, 1, 1, 2}), array({8, 10, 10, 9})})}});
    for (String path : each<String>(cases.keys())) {
        for (Array case_ : each<Array>(cases[path])) {
            Ref<GameStateData> state = _reset_state();
            Ref<Node> scene = _load_scene(path);
            Ref<DungeonRuntimeState> runtime = state->dungeon_runtime_state;
            runtime->level_index = case_[0].to<Int>();
            runtime->row = case_[1].to<Int>();
            runtime->col = case_[2].to<Int>();
            Ref<WorldEncounterData> encounter = make<WorldEncounterData>("siegesgold"_s);
            encounter->dungeon_monster_index = 1;
            encounter->dungeon_level_number = to_int(case_[0]) + 1;
            invoke(scene, "_begin_encounter"_s, encounter);
            assert_eq(prop(invoke(scene, "get_dungeon_combat"_s), "gold_level"_s), case_[3], "%s %s"_s % array({path.get_file(), case_}));
            _cleanup();
        }
    }
}

// Nr. 535: Z. 1800-1830 spielt den Rueckzug und druckt die Strafe, erst
// `GOSUB300` am Ende malt die Ansicht neu. Bis dahin steht das Monster da.
void TestDungeonCombatExitTurn::test_the_monster_stays_in_view_until_the_retreat_has_sounded() {
    Ref<GameStateData> state = _reset_state();
    Ref<Node> scene = _load_scene();
    if (OriginalAudioController::find_shared() == nullptr) {
        skip("ohne Klangcontroller gibt es keinen Klang, auf den zu warten waere"_s);
        return;
    }
    set_prop(scene, "combat_flash_seconds"_s, 0.0);
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("dungeon_retreat"_s);
    encounter->dungeon_monster_index = 1;
    encounter->dungeon_level_number = 1;
    invoke(scene, "_begin_encounter"_s, encounter);
    set_prop(scene, "combat_flash_seconds"_s, 1.0);
    Int facing = state->dungeon_runtime_state->facing;
    assert_true(invoke(prop(scene, "_dungeon_view"_s), "is_combat_monster_visible"_s).to<bool>(), "Vorbedingung: das Monster steht da"_s);
    invoke(scene, "_after_combat_step"_s, invoke(invoke(scene, "get_dungeon_combat"_s), "flee"_s));
    assert_true(invoke(prop(scene, "_dungeon_view"_s), "is_combat_monster_visible"_s).to<bool>(), "der Rueckzug klingt noch"_s);
    assert_eq(state->dungeon_runtime_state->facing, facing, "die Ansicht dreht sich erst danach"_s);
    assert_true(prop(scene, "_is_searching"_s).to<bool>(), "bis dahin wirkt keine Taste"_s);
    _cleanup();
}

// Nr. 549: `SYS5440` zaehlt erst am Rundenkopf (Z. 100). Gift und Hunger
// toeten dahinter, die Falle (Z. 5225) davor -- sie nennt einen Zug weniger.
void TestDungeonCombatExitTurn::test_a_deadly_trap_reports_the_turns_before_the_round_head() {
    for (Array case_ :
         array_of<Array>({array_of<Int>({DungeonTurnProcessor::TRAP_DEATH_CAUSE, 7}), array_of<Int>({DeathCauseData::Cause::POISON, 8})})) {
        Ref<GameStateData> state = _reset_state();
        Ref<Node> scene = _load_scene();
        state->turn_counter_state->set_turns(7);
        state->character->vitality = 0;
        state->death_state = make<DeathState>();
        Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
        result->is_dead = true;
        result->death_cause = case_[0].to<Int>();
        invoke(scene, "_handle_turn_death"_s, state, result);
        assert_eq(state->death_state->turns_played, case_[1], DeathCauseData::get_display_text(case_[0].to<Int>()));
        state->death_state = make<DeathState>();
        _cleanup();
    }
}

static const ClassBinder<TestDungeonCombatExitTurn> binder_TestDungeonCombatExitTurn(
    "TestDungeonCombatExitTurn", "res://tests/test_dungeon_combat_exit_turn.gd", [](ClassInfo& c) {
        c.test("test_winning_a_dungeon_combat_costs_a_turn", &TestDungeonCombatExitTurn::test_winning_a_dungeon_combat_costs_a_turn);
        c.test(
            "test_a_combat_round_that_does_not_end_costs_no_exploration_turn",
            &TestDungeonCombatExitTurn::test_a_combat_round_that_does_not_end_costs_no_exploration_turn);
        c.test(
            "test_the_own_blow_rings_out_before_the_enemy_sounds",
            &TestDungeonCombatExitTurn::test_the_own_blow_rings_out_before_the_enemy_sounds);
        c.test(
            "test_a_deadly_blow_after_a_failed_spell_still_sounds",
            &TestDungeonCombatExitTurn::test_a_deadly_blow_after_a_failed_spell_still_sounds);
        c.test("test_the_hunger_sounds_after_the_combat", &TestDungeonCombatExitTurn::test_the_hunger_sounds_after_the_combat);
        c.test("test_the_spell_sounds_lead_the_combat_steps", &TestDungeonCombatExitTurn::test_the_spell_sounds_lead_the_combat_steps);
        c.test("test_each_flash_has_its_own_duration", &TestDungeonCombatExitTurn::test_each_flash_has_its_own_duration);
        c.test("test_the_command_word_joins_the_cursor_line", &TestDungeonCombatExitTurn::test_the_command_word_joins_the_cursor_line);
        c.test("test_retreating_turns_the_player_around", &TestDungeonCombatExitTurn::test_retreating_turns_the_player_around);
        c.test("test_the_crypt_costs_its_turn_on_the_way_out", &TestDungeonCombatExitTurn::test_the_crypt_costs_its_turn_on_the_way_out);
        c.test(
            "test_the_encounter_is_announced_before_the_conflict",
            &TestDungeonCombatExitTurn::test_the_encounter_is_announced_before_the_conflict);
        c.test(
            "test_the_trap_strikes_in_front_of_the_new_view", &TestDungeonCombatExitTurn::test_the_trap_strikes_in_front_of_the_new_view);
        c.test(
            "test_the_victory_gold_follows_the_original_cell_pointer",
            &TestDungeonCombatExitTurn::test_the_victory_gold_follows_the_original_cell_pointer);
        c.test(
            "test_the_monster_stays_in_view_until_the_retreat_has_sounded",
            &TestDungeonCombatExitTurn::test_the_monster_stays_in_view_until_the_retreat_has_sounded);
        c.test(
            "test_a_deadly_trap_reports_the_turns_before_the_round_head",
            &TestDungeonCombatExitTurn::test_a_deadly_trap_reports_the_turns_before_the_round_head);
    });

}  // namespace ddd
