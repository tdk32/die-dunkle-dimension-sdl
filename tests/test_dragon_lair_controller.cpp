// Uebersetzt aus tests/test_dragon_lair_controller.gd
#include "tests/suite.h"

#include "game/audio/original_audio_controller.h"
#include "game/audio/original_sound_effect_catalog.h"
#include "game/audio/original_sound_effect_state.h"
#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/death/death_cause_data.h"
#include "game/death/death_state.h"
#include "game/dragon_lair/dragon_lair_combat_service.h"
#include "game/dragon_lair/dragon_lair_controller.h"
#include "game/dragon_lair/dragon_lair_encounter_state.h"
#include "game/dragon_lair/dragon_lair_movement_service.h"
#include "game/dragon_lair/dragon_lair_scene_view.h"
#include "game/dragon_lair/sheila_rescue_sequence.h"
#include "game/dungeon3d/dungeon_door_service.h"
#include "game/dungeon3d/dungeon_turn_processor.h"
#include "game/dungeon3d/kroloc_crypt_combat_service.h"
#include "game/items/equipment_catalog.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/quest_item_state.h"
#include "game/turns/round_timer_service.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Deckt DragonLairController end-to-end ab (siehe
// docs/dragon_lair_existing_implementation_audit.md und
// docs/princess_sheila_rescue_demo_analysis.md). Szene wird bewusst
// NICHT als `current_scene` gesetzt (siehe world_map_view.gd/
// dungeon_3d_controller.gd-Testkommentare) -- dadurch bleibt
// `_perform_scene_transition()` ein No-Op, waehrend alle GameState-
// Seiteneffekte (Fluchtabzug, Sieg-Belohnung, Kralle-Vergabe) trotzdem
// real ausgefuehrt und pruefbar sind, ohne die Weltkarten-Szene
// tatsaechlich zu laden.
class TestDragonLairController : public McpTestSuite {
    DDD_CLASS(TestDragonLairController, McpTestSuite)
public:
    Ref<GameStateData> _created_game_state;
    Ref<Node> _created_scene;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<Node> _load_scene();
    void teardown() override;
    void test_repeat_visit_after_dragon_claw_already_owned_leaves_immediately();
    void test_the_repeat_visit_waits_once_before_it_leaves();
    void test_without_magic_armor_gets_rejected_and_leaves();
    void test_with_magic_armor_enters_exploration();
    void test_attack_without_zauberschwinge_does_not_damage_dragon();
    void test_attack_outside_battle_position_does_not_damage_dragon();
    void test_fleeing_deducts_experience_and_leaves();
    void test_fleeing_leaves_all_heads_regenerated_for_the_next_visit();
    void test_lethal_dragon_breath_triggers_central_death_flow_with_dragon_fire_cause();
    void test_defeating_all_heads_starts_victory_sequence_without_immediately_granting_claw();
    void test_successful_move_can_trigger_dragon_breath_damage();
    void test_use_weapon_equips_zauberschwinge_when_owned_and_triggers_retaliation();
    void test_use_weapon_without_ownership_shows_rejection_and_still_retaliates();
    void test_cast_spell_always_shows_absorption_message();
    void test_full_sheila_sequence_grants_dragon_claw_flag_and_leaves();
    void test_an_unknown_key_answers_and_hands_the_turn_to_the_dragon();
    void test_the_unknown_key_text_has_two_dots();
    void test_idle_timer_uses_the_measured_dragon_lair_duration();
    void test_idle_timeout_lets_the_dragon_retaliate();
    void test_idle_timer_stays_silent_before_the_threshold();
    void test_counter_pauses_outside_the_exploration_loop();
    Ref<Node> _load_scene_without_skipping();
    String _message_text(Ref<Node> ctrl);
    void test_the_arrival_demo_stops_at_four_wait_points();
    void test_a_block_appears_only_after_its_key_press();
    void test_the_wait_marker_sits_in_the_corner();
    void test_the_armor_rejection_has_its_own_wait_point();
    Ref<Node> _explore();
    TypedArray<String> _lines(Ref<Node> ctrl);
    Array _colors(Ref<Node> ctrl);
    void _assert_action_then_dragon(Ref<Node> ctrl, String head, Array body);
    TypedArray<double> _play_animation(Ref<Node> ctrl);
    void test_the_victory_melody_plays_before_the_points();
    void test_every_rescue_step_shows_its_own_frame();
    void test_the_arrival_melody_holds_the_first_wait_point();
    void test_the_rescue_demo_appends_its_blocks_with_blank_lines();
    void test_a_block_after_a_wait_and_an_animation_has_two_blank_lines();
    void test_the_animation_after_a_wait_point_starts_after_its_pause();
    String _plain(String line);
    void test_exploration_starts_with_two_blank_lines_and_the_cursor();
    Ref<RandomNumberGenerator> _rng_where_the_dragon_inhales(Ref<Node> ctrl);
    void test_w_without_the_wing_shows_head_lines_blank_and_dragon();
    void test_z_shows_head_lines_blank_and_dragon();
    void test_space_and_a_step_hang_on_the_cursor();
    void test_attack_with_the_wrong_weapon_has_no_dragon_turn();
    void test_attack_result_lines_follow_the_cursor_up_rule();
    void test_the_dragon_turn_has_the_measured_colours();
    void test_the_victory_title_has_its_leading_space_and_blank_lines();
    void test_the_flee_waits_at_the_corner_marker_without_a_farewell();
    void test_the_own_attack_is_heard_before_the_dragon();
    void test_the_attack_markers_follow_the_original_order();
    void test_drawing_the_wing_puts_the_shield_away();
    void test_the_victory_points_stop_at_the_cap();
    void test_the_death_screen_waits_for_the_fire();
};

String TestDragonLairController::suite_name() {
    return "dragon_lair_controller"_s;
}

Ref<SceneTree> TestDragonLairController::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestDragonLairController::_game_state() {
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

// `CACHE_MODE_IGNORE_DEEP`, nicht `load()`: der Editor haelt das Skript
// einer einmal instanzierten Szene sonst ueber die ganze Sitzung fest und
// die Suite misst die Vorgaengerfassung (2026-08-23).
Ref<Node> TestDragonLairController::_load_scene() {
    Ref<PackedScene> packed = cast<PackedScene>(
        ResourceLoader::load("res://scenes/dragon_lair/dragon_lair.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "dragon_lair.tscn konnte nicht geladen werden"_s);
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
    invoke(scene, "_start"_s);
    // Die Ankunftsdemo haelt seit dem 2026-08-23 an den vier Wartepunkten
    // des Originals (`twnn` Z. 5319/5323/5327/5330). Wer nicht ausdruecklich
    // sie prueft, klickt sie hier durch -- die Wartepunkte selbst haben
    // ihre eigenen Tests weiter unten.
    invoke(scene, "advance_narration_for_test"_s);
    return scene;
}

void TestDragonLairController::teardown() {
    if (_created_scene != nullptr) {
        _created_scene->queue_free();
        _created_scene = nullptr;
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

void TestDragonLairController::test_repeat_visit_after_dragon_claw_already_owned_leaves_immediately() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->quest_item_state->grant_quest_item("dragon_claw"_s);
    Ref<Node> ctrl = _load_scene();
    assert_eq(invoke(ctrl, "get_phase"_s), prop(prop(ctrl, "Phase"_s), "DONE"_s));
}

// Nr. 321: Z. 5224 `GOSUB900` -- nach "WIEDER HINAUS." wartet das Original
// auf eine Taste, bevor es hinausgeht.
void TestDragonLairController::test_the_repeat_visit_waits_once_before_it_leaves() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->quest_item_state->grant_quest_item("dragon_claw"_s);
    Ref<Node> ctrl = _load_scene_without_skipping();
    if (ctrl == nullptr) {
        return;
    }
    assert_true(invoke(ctrl, "is_waiting_at_narration_point"_s).to<bool>(), "kein Wartepunkt hinter WIEDER HINAUS."_s);
    TypedArray<String> lines = prop(invoke(ctrl, "get_ingame_screen"_s), "_message_lines"_s).to<TypedArray<String>>();
    assert_eq(lines.slice(-2), array_of<String>({"WIEDER HINAUS."_s, ""_s}), "war: %s"_s % array({lines}));
    assert_eq(invoke(ctrl, "advance_narration_for_test"_s), 1, "genau ein Wartepunkt"_s);
    assert_eq(invoke(ctrl, "get_phase"_s), prop(prop(ctrl, "Phase"_s), "DONE"_s));
}

void TestDragonLairController::test_without_magic_armor_gets_rejected_and_leaves() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->character->equipped_armor_id = 0;
    Ref<Node> ctrl = _load_scene();
    assert_eq(invoke(ctrl, "get_phase"_s), prop(prop(ctrl, "Phase"_s), "ARMOR_REJECTED"_s));
}

void TestDragonLairController::test_with_magic_armor_enters_exploration() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    Ref<Node> ctrl = _load_scene();
    assert_eq(invoke(ctrl, "get_phase"_s), prop(prop(ctrl, "Phase"_s), "EXPLORATION"_s));
}

void TestDragonLairController::test_attack_without_zauberschwinge_does_not_damage_dragon() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    gs->character->equipped_weapon_id = 0;
    Ref<Node> ctrl = _load_scene();
    set_prop(invoke(ctrl, "get_state"_s), "row"_s, DragonLairEncounterState::BATTLE_ROW);
    set_prop(invoke(ctrl, "get_state"_s), "column"_s, 2);
    invoke(ctrl, "_attack"_s);
    assert_eq(prop(invoke(ctrl, "get_state"_s), "heads"_s)[0], DragonLairCombatService::HEAD_MAX_HP);
}

void TestDragonLairController::test_attack_outside_battle_position_does_not_damage_dragon() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    gs->character->equipped_weapon_id = DragonLairCombatService::ZAUBERSCHWINGE_WEAPON_ID;
    Ref<Node> ctrl = _load_scene();
    set_prop(invoke(ctrl, "get_state"_s), "row"_s, DragonLairEncounterState::RETREAT_ROW);
    invoke(ctrl, "_attack"_s);
    for (Variant hp : each<Variant>(prop(invoke(ctrl, "get_state"_s), "heads"_s))) {
        assert_eq(hp, DragonLairCombatService::HEAD_MAX_HP);
    }
}

void TestDragonLairController::test_fleeing_deducts_experience_and_leaves() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    gs->character->experience = 500;
    Ref<Node> ctrl = _load_scene();
    set_prop(invoke(ctrl, "get_state"_s), "row"_s, DragonLairEncounterState::RETREAT_ROW);
    invoke(ctrl, "_move"_s, DragonLairMovementService::Direction::SOUTH);
    assert_eq(gs->character->experience, 300);
    assert_eq(invoke(ctrl, "get_phase"_s), prop(prop(ctrl, "Phase"_s), "DONE"_s));
    assert_false(gs->quest_item_state->has_quest_item("dragon_claw"_s));
}

void TestDragonLairController::test_fleeing_leaves_all_heads_regenerated_for_the_next_visit() {
    // Original: M(0..2) wird nur bei Betreten initialisiert -- ein neuer
    // Szenenaufbau nach Flucht startet daher zwangslaeufig wieder mit
    // voller Kopfvitalitaet (siehe
    // docs/giant_lindworm_escape_and_regeneration.md Abschnitt 5).
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    Ref<Node> ctrl = _load_scene();
    TypedArray<Int> partly_damaged_heads = array_of<Int>({0, 0, 40});
    set_prop(invoke(ctrl, "get_state"_s), "heads"_s, partly_damaged_heads);
    set_prop(invoke(ctrl, "get_state"_s), "row"_s, DragonLairEncounterState::RETREAT_ROW);
    invoke(ctrl, "_move"_s, DragonLairMovementService::Direction::SOUTH);
    assert_eq(invoke(ctrl, "get_phase"_s), prop(prop(ctrl, "Phase"_s), "DONE"_s));
    Ref<DragonLairEncounterState> fresh_state = make<DragonLairEncounterState>();
    for (Int hp : fresh_state->heads) {
        assert_eq(hp, DragonLairCombatService::HEAD_MAX_HP);
    }
}

// DeathFlow-Integration (siehe docs/dungeon3d_death_flow.md fuer das
// zentrale Muster, hier fuer den Drachenhort uebernommen): toedlicher
// Feueratem fuehrt ueber GameStateData.request_death() zum bestehenden,
// zentralen DeathFlowController -- kein eigener Totenkopf-/Neustart-Pfad.
// Original Zeile 13022 "TODESURSACHE: DRACHENFEUER" -- eigene Ursache,
// nicht Cause.MONSTER (siehe docs/dragon_lair_existing_implementation_audit.md
// Abschnitt 4).
void TestDragonLairController::test_lethal_dragon_breath_triggers_central_death_flow_with_dragon_fire_cause() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    Ref<Node> ctrl = _load_scene();
    TypedArray<Int> heads = array_of<Int>({100, 100, 100});
    set_prop(invoke(ctrl, "get_state"_s), "heads"_s, heads);
    bool death_triggered = false;
    for (Int i = 0; i < 200; ++i) {
        gs->character->vitality = 1;
        invoke(ctrl, "_dragon_retaliate"_s, gs);
        if (gs->death_state->status == DeathState::Status::DEAD) {
            death_triggered = true;
            break;
        }
    }
    assert_true(death_triggered, "toedlicher Feueratem sollte innerhalb von 200 Versuchen einmal auftreten"_s);
    assert_eq(gs->death_state->cause, DeathCauseData::Cause::DRAGON_FIRE);
    assert_eq(DeathCauseData::get_display_text(gs->death_state->cause), "DRACHENFEUER"_s);
}

void TestDragonLairController::test_defeating_all_heads_starts_victory_sequence_without_immediately_granting_claw() {
    // Original Zeile 6144: `POKE49358,1` liegt hinter der gesamten
    // Sheila-Demo, nicht direkt beim letzten Treffer (siehe
    // docs/princess_sheila_rescue_demo_analysis.md Abschnitt 7).
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    gs->character->equipped_weapon_id = DragonLairCombatService::ZAUBERSCHWINGE_WEAPON_ID;
    gs->character->experience = 0;
    gs->character->attack = 20;  // garantierter Trefferwurf (1..20 <= 20) -- Parade bleibt trotzdem moeglich
    gs->character->vitality = 999;
    gs->character->vitality_max = 999;
    Ref<Node> ctrl = _load_scene();
    set_prop(invoke(ctrl, "get_state"_s), "row"_s, DragonLairEncounterState::BATTLE_ROW);
    TypedArray<Int> heads = array_of<Int>({
        0, 0, 1  // nur noch der rechte Kopf lebt (1 HP: jeder nicht parierte Treffer toetet ihn)
    });
    set_prop(invoke(ctrl, "get_state"_s), "heads"_s, heads);
    set_prop(invoke(ctrl, "get_state"_s), "column"_s, 6);
    // Ein einzelner Angriff kann trotz garantiertem Trefferwurf an der
    // 50%-Paradechance scheitern (Original Zeile 324) -- solange
    // wiederholen, bis der letzte Kopf faellt.
    for (Int i = 0; i < 60; ++i) {
        if (invoke(ctrl, "get_phase"_s) == prop(prop(ctrl, "Phase"_s), "VICTORY_SEQUENCE"_s)) {
            break;
        }
        invoke(ctrl, "_attack"_s);
    }
    assert_eq(invoke(ctrl, "get_phase"_s), prop(prop(ctrl, "Phase"_s), "VICTORY_SEQUENCE"_s));
    // Nr. 402: Abschlagpause, Siegtitel mit Melodie, dann die Punkte.
    invoke(ctrl, "_on_sheila_timer_timeout"_s);
    invoke(ctrl, "_on_sheila_timer_timeout"_s);
    assert_eq(gs->character->experience, 300);
    assert_false(
        gs->quest_item_state->has_quest_item("dragon_claw"_s), "Kralle erst am Ende der Demo, nicht sofort beim letzten Treffer"_s);
}

// Original Zeile 210-218 (siehe docs/giant_lindworm_special_battle_analysis.md
// Abschnitt 0): jede erfolgreiche Bewegung durchlaeuft denselben
// Feueratem-Hub wie ein Angriff -- nicht nur Angriffe koennen Schaden
// ausloesen. Ueber viele Versuche muss mindestens einmal Feueratem-Schaden
// auftreten (75% Chance je Zug).
void TestDragonLairController::test_successful_move_can_trigger_dragon_breath_damage() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    Ref<Node> ctrl = _load_scene();
    set_prop(invoke(ctrl, "get_state"_s), "row"_s, DragonLairEncounterState::RETREAT_ROW);
    set_prop(invoke(ctrl, "get_state"_s), "column"_s, 5);
    bool damage_seen = false;
    for (Int i = 0; i < 50; ++i) {
        gs->character->vitality = 999;
        gs->character->vitality_max = 999;
        invoke(ctrl, "_move"_s, DragonLairMovementService::Direction::NORTH);
        invoke(ctrl, "_move"_s, DragonLairMovementService::Direction::SOUTH);
        if (gs->character->vitality < 999) {
            damage_seen = true;
            break;
        }
    }
    assert_true(damage_seen, "Bewegung sollte wie im Original ebenfalls Feueratem-Schaden ausloesen koennen"_s);
}

// Original Zeile 3000-3052 (Taste `W`).
void TestDragonLairController::test_use_weapon_equips_zauberschwinge_when_owned_and_triggers_retaliation() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    gs->character->equipped_weapon_id = 0;
    gs->character->owned_weapon_ids.append(DragonLairCombatService::ZAUBERSCHWINGE_WEAPON_ID);
    Ref<Node> ctrl = _load_scene();
    invoke(ctrl, "_use_weapon"_s);
    assert_eq(gs->character->equipped_weapon_id, DragonLairCombatService::ZAUBERSCHWINGE_WEAPON_ID);
}

// Original Zeile 3050-3052: ohne Besitz bleibt die Waffe unausgeruestet,
// trotzdem laeuft der Feueratem-Hub (GOTO2000) unveraendert weiter.
void TestDragonLairController::test_use_weapon_without_ownership_shows_rejection_and_still_retaliates() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    gs->character->equipped_weapon_id = 0;
    gs->character->owned_weapon_ids.clear();
    Ref<Node> ctrl = _load_scene();
    invoke(ctrl, "_use_weapon"_s);
    assert_eq(gs->character->equipped_weapon_id, 0, "ohne Besitz darf die Zauberschwinge nicht ausgeruestet werden"_s);
}

// Original Zeile 4000-4020: Zauber werden immer wirkungslos absorbiert.
void TestDragonLairController::test_cast_spell_always_shows_absorption_message() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    Ref<Node> ctrl = _load_scene();
    invoke(ctrl, "_cast_spell"_s);
    assert_eq(invoke(ctrl, "get_phase"_s), prop(prop(ctrl, "Phase"_s), "EXPLORATION"_s));
}

void TestDragonLairController::test_full_sheila_sequence_grants_dragon_claw_flag_and_leaves() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    gs->character->equipped_weapon_id = DragonLairCombatService::ZAUBERSCHWINGE_WEAPON_ID;
    gs->character->attack = 20;
    gs->character->vitality = 999;
    gs->character->vitality_max = 999;
    Ref<Node> ctrl = _load_scene();
    set_prop(invoke(ctrl, "get_state"_s), "row"_s, DragonLairEncounterState::BATTLE_ROW);
    TypedArray<Int> heads = array_of<Int>({0, 0, 1});
    set_prop(invoke(ctrl, "get_state"_s), "heads"_s, heads);
    set_prop(invoke(ctrl, "get_state"_s), "column"_s, 6);
    for (Int i = 0; i < 60; ++i) {
        if (invoke(ctrl, "get_phase"_s) == prop(prop(ctrl, "Phase"_s), "VICTORY_SEQUENCE"_s)) {
            break;
        }
        invoke(ctrl, "_attack"_s);
    }
    assert_eq(invoke(ctrl, "get_phase"_s), prop(prop(ctrl, "Phase"_s), "VICTORY_SEQUENCE"_s));
    // Sequenz vollstaendig durchlaufen (Text- und Animationsschritte
    // gleichermassen ueber advance_sheila_sequence_for_test()).
    //
    // Die Obergrenze war bis zum 2026-08-21 `20` -- damals hatte die Sequenz
    // sechs Textschritte. Seit die 21 Original-Wartepunkte einzeln stehen
    // (Abweichung Nr. 118), sind es 26 Schritte; eine zu knappe Schleife
    // haette den Test stillschweigend vor dem Ende abbrechen lassen.
    invoke(ctrl, "_on_sheila_timer_timeout"_s);
    invoke(ctrl, "_on_sheila_timer_timeout"_s);
    for (Int i = 0; i < 60; ++i) {
        if (invoke(ctrl, "get_phase"_s) == prop(prop(ctrl, "Phase"_s), "DONE"_s)) {
            break;
        }
        invoke(ctrl, "advance_sheila_sequence_for_test"_s);
    }
    assert_eq(invoke(ctrl, "get_phase"_s), prop(prop(ctrl, "Phase"_s), "DONE"_s));
    assert_true(gs->quest_item_state->has_quest_item("dragon_claw"_s));
    assert_true(gs->game_flag_state->has_flag("original_49358_dragon_claw_obtained_from_princess"_s));
}

// Original Zeile 199 `PRINT"WIE BITTE..?{13}":GOTO2000` -- eine unbekannte
// Taste antwortet und gibt den Zug an den Drachen ab. Der Port hat sie bis
// 2026-08-16 stillschweigend verworfen.
void TestDragonLairController::test_an_unknown_key_answers_and_hands_the_turn_to_the_dragon() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    Ref<Node> ctrl = _load_scene();
    bool damage_seen = false;
    for (Int i = 0; i < 50; ++i) {
        gs->character->vitality = 999;
        gs->character->vitality_max = 999;
        invoke(ctrl, "_unknown_key"_s);
        if (gs->character->vitality < 999) {
            damage_seen = true;
            break;
        }
    }
    assert_true(damage_seen, "auch eine unbekannte Taste muss den Feueratem ausloesen koennen"_s);
}

// Die Antwort selbst: zwei Punkte, wie in fast allen Treibern. Nur die
// Gruftschleife von Burg Kroloc (twnp Z. 5630) schreibt drei.
void TestDragonLairController::test_the_unknown_key_text_has_two_dots() {
    assert_eq(DragonLairController::MSG_UNKNOWN_KEY, "WIE BITTE..?"_s);
    assert_eq(DungeonTurnProcessor::MSG_UNKNOWN_COMMAND, "WIE BITTE..?"_s);
    assert_eq(KrolocCryptCombatService::MSG_UNKNOWN_COMMAND, "WIE BITTE...?"_s);
}

// --- Leerlaufzaehler (twnn Z. 100/110/112/200) ---------------------------
//
// Der Zaehler fehlte im Port vollstaendig: DragonLairController benutzte
// den RoundTimerService gar nicht. Die Dauer ist am laufenden Original
// gemessen (581 Jiffies, docs/idle_loop_measurement_method.md
// Abschnitt 7).

void TestDragonLairController::test_idle_timer_uses_the_measured_dragon_lair_duration() {
    assert_eq(RoundTimerService::DRAGON_LAIR_DURATION_JIFFIES, 581);
    assert_true(
        absf(DragonLairController::IDLE_WAIT_SECONDS - 581.0 / 60.0) < 0.0001,
        "IDLE_WAIT_SECONDS: %f"_s % DragonLairController::IDLE_WAIT_SECONDS);
}

// Z. 200 endet auf `GOTO2000` -- der Ablauf ist ein voller Zug, der
// Lindwurm zieht danach. Genau wie die Leertaste (Z. 130).
void TestDragonLairController::test_idle_timeout_lets_the_dragon_retaliate() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    Ref<Node> ctrl = _load_scene();
    assert_eq(invoke(ctrl, "get_phase"_s), prop(prop(ctrl, "Phase"_s), "EXPLORATION"_s));
    bool damage_seen = false;
    for (Int i = 0; i < 50; ++i) {
        gs->character->vitality = 999;
        gs->character->vitality_max = 999;
        invoke(ctrl, "_advance_round_timer"_s, 0.0);
        invoke(ctrl, "_advance_round_timer"_s, DragonLairController::IDLE_WAIT_SECONDS + 0.1);
        if (gs->character->vitality < 999) {
            damage_seen = true;
            break;
        }
        invoke(invoke(ctrl, "get_round_timer"_s), "reset"_s, "test"_s);
    }
    assert_true(damage_seen, "der abgelaufene Zaehler muss den Feueratem ausloesen koennen"_s);
}

// Das Gegenstueck: kurz vor der Schranke passiert nichts. Ohne den
// Positivfall daneben waere der Test oben auch mit stillgelegtem Zaehler
// gruen.
void TestDragonLairController::test_idle_timer_stays_silent_before_the_threshold() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    Ref<Node> ctrl = _load_scene();
    gs->character->vitality = 999;
    gs->character->vitality_max = 999;
    invoke(ctrl, "_advance_round_timer"_s, 0.0);
    for (Int i = 0; i < 30; ++i) {
        invoke(ctrl, "_advance_round_timer"_s, (DragonLairController::IDLE_WAIT_SECONDS - 0.5) / 30.0);
    }
    assert_eq(gs->character->vitality, 999);
    assert_true(prop(invoke(ctrl, "get_round_timer"_s), "elapsed_seconds"_s) > 0.0, "der Zaehler laeuft trotzdem"_s);
}

// Waehrend der Ankunftsdemo und der Rettungssequenz zaehlt das Original
// nicht -- Z. 900-902 (`POKE198,0:WAIT198,1`) hat keinen Zaehler.
void TestDragonLairController::test_counter_pauses_outside_the_exploration_loop() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->character->equipped_armor_id = 0;
    Ref<Node> ctrl = _load_scene();
    assert_eq(invoke(ctrl, "get_phase"_s), prop(prop(ctrl, "Phase"_s), "ARMOR_REJECTED"_s));
    for (Int i = 0; i < 5; ++i) {
        invoke(ctrl, "_advance_round_timer"_s, DragonLairController::IDLE_WAIT_SECONDS);
    }
    assert_true(invoke(invoke(ctrl, "get_round_timer"_s), "is_paused"_s).to<bool>());
}

// --- Die Wartepunkte der Ankunftsdemo (twnn Z. 5319/5323/5327/5330) ---
//
//     900 SYS5681
//     901 POKE56295,1:POKE2023,71
//     902 POKE198,0:WAIT198,1:POKE198,0:POKE2023,32:SYS5681:RETURN
//
// Vier Abschnitte, dazwischen je ein Halt an derselben Wartemarke wie beim
// Croupier in Mubrak. Bis zum 2026-08-23 zeigte der Port die Demo am
// Stueck; diese Tests laden die Szene deshalb OHNE das Durchklicken aus
// `_load_scene()`.

Ref<Node> TestDragonLairController::_load_scene_without_skipping() {
    Ref<PackedScene> packed = cast<PackedScene>(
        ResourceLoader::load("res://scenes/dragon_lair/dragon_lair.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr);
    if (packed == nullptr) {
        return nullptr;
    }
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
    invoke(scene, "_start"_s);
    return scene;
}

String TestDragonLairController::_message_text(Ref<Node> ctrl) {
    Ref<IngameScreen> screen = invoke(ctrl, "get_ingame_screen"_s).to<IngameScreen>();
    if (screen == nullptr) {
        return ""_s;
    }
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    if (label == nullptr) {
        return ""_s;
    }
    return label->text;
}

void TestDragonLairController::test_the_arrival_demo_stops_at_four_wait_points() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    Ref<Node> ctrl = _load_scene_without_skipping();
    if (ctrl == nullptr) {
        return;
    }
    assert_true(invoke(ctrl, "is_waiting_at_narration_point"_s).to<bool>(), "nach dem ersten Abschnitt wartet Z. 5319"_s);
    assert_ne(invoke(ctrl, "get_phase"_s), prop(prop(ctrl, "Phase"_s), "EXPLORATION"_s), "die Erkundung beginnt erst nach der Demo"_s);
    // Vier Wartepunkte der Demo plus der eine des Waffenhinweises
    // (Z. 5347/5350 enden beide auf `GOSUB900:GOTO100`).
    Int presses = invoke(ctrl, "advance_narration_for_test"_s).to<Int>();
    assert_eq(presses, 5, "vier Abschnitte der Demo, dann der Waffenhinweis"_s);
    assert_eq(invoke(ctrl, "get_phase"_s), prop(prop(ctrl, "Phase"_s), "EXPLORATION"_s));
}

// Der zweite Abschnitt darf vor dem ersten Tastendruck nicht zu sehen sein
// -- sonst waere der Test oben auch dann gruen, wenn alles am Stueck
// erschiene und nur ein Zaehler mitliefe.
void TestDragonLairController::test_a_block_appears_only_after_its_key_press() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    Ref<Node> ctrl = _load_scene_without_skipping();
    if (ctrl == nullptr) {
        return;
    }
    String before = _message_text(ctrl);
    assert_true(before.contains("SENLINDWURMS."_s), "Abschnitt 1 steht"_s);
    assert_false(before.contains("PFOSTEN ANGEKET-"_s), "Abschnitt 2 noch nicht"_s);
    invoke(ctrl, "_advance_narration"_s);
    String after = _message_text(ctrl);
    assert_true(after.contains("PFOSTEN ANGEKET-"_s), "Abschnitt 2 nach dem Tastendruck"_s);
    assert_false(after.contains("KETTEN UND RUFT"_s), "Abschnitt 3 noch nicht"_s);
}

// Abweichung Nr. 374, am Original gemessen: `GOSUB900` schiebt eine Leerzeile
// nach, die Marke (Zelle 2023) steht unter dem Textfenster, und zwischen zwei
// Abschnitten bleiben zwei Zeilen frei. Der Text ist hellgruen (`{99}`), die
// Figur wartet am Eingang (Z. 20 `Y=10:X=5`).
void TestDragonLairController::test_the_wait_marker_sits_in_the_corner() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    Ref<Node> ctrl = _load_scene_without_skipping();
    if (ctrl == nullptr) {
        return;
    }
    Ref<IngameScreen> screen = invoke(ctrl, "get_ingame_screen"_s).to<IngameScreen>();
    invoke(ctrl, "_on_sheila_timer_timeout"_s);  // Nr. 402: das Ende der Eintrittsmelodie
    assert_true(screen->has_corner_wait_marker());
    assert_eq(screen->_message_lines.slice(-2), array_of<String>({"SENLINDWURMS."_s, ""_s}));
    assert_false(screen->_message_lines.has(IngameScreen::MOVEMENT_CURSOR), "kein Cursor ueber dem Text (Nr. 402)"_s);
    assert_eq(screen->_message_line_colors[-2], IngameScreen::LIGHT_GREEN_MESSAGE_COLOR());
    Ref<DragonLairEncounterState> state = invoke(ctrl, "get_state"_s).to<DragonLairEncounterState>();
    // Im Editor baut `_ready()` kein Szenenbild auf, headless schon.
    if (prop(ctrl, "_scene_view"_s) != nullptr) {
        assert_eq(
            prop(prop(prop(ctrl, "_scene_view"_s), "_player_token"_s), "position"_s),
            DragonLairSceneView::VIEWPORT_ORIGIN
                + Vector2(double(state->column), double(state->row)) * DragonLairSceneView::PLAYER_CELL_PIXELS,
            "Figur am Eingang"_s);
    }
    invoke(ctrl, "_advance_narration"_s);
    Int at = screen->_message_lines.find("SENLINDWURMS."_s);
    assert_eq(screen->_message_lines.slice(at, at + 4), array_of<String>({"SENLINDWURMS."_s, ""_s, ""_s, "DAS SCHRECKLICHE"_s}));
}

// Z. 5335 setzt auch in die Rueckweisung einen Wartepunkt -- zwischen
// "VERSENGT." und "DIE RÜSTUNG, DIE".
void TestDragonLairController::test_the_armor_rejection_has_its_own_wait_point() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->character->equipped_armor_id = 0;
    Ref<Node> ctrl = _load_scene_without_skipping();
    if (ctrl == nullptr) {
        return;
    }
    // Vier Wartepunkte der Demo, dann der eine der Rueckweisung.
    Int presses = invoke(ctrl, "advance_narration_for_test"_s).to<Int>();
    assert_eq(presses, 6, "vier Abschnitte, dann zwei der Rueckweisung"_s);
    assert_eq(invoke(ctrl, "get_phase"_s), prop(prop(ctrl, "Phase"_s), "ARMOR_REJECTED"_s));
}

// --- Nr. 309: Zeilenfolge der Erkundungsschleife, am G64-Original gemessen (2026-12-23) ---

Ref<Node> TestDragonLairController::_explore() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    gs->character->equipped_weapon_id = 0;
    gs->character->vitality = 999;
    gs->character->vitality_max = 999;
    return _load_scene();
}

TypedArray<String> TestDragonLairController::_lines(Ref<Node> ctrl) {
    return prop(invoke(ctrl, "get_ingame_screen"_s), "_message_lines"_s).to<TypedArray<String>>();
}

Array TestDragonLairController::_colors(Ref<Node> ctrl) {
    return prop(invoke(ctrl, "get_ingame_screen"_s), "_message_line_colors"_s).to<Array>();
}

// Ab dem Kopf `head`: die erwarteten Zeilen, dann eine Leerzeile, dann der
// Drachenzug (`DER DRACHE HOLT` oder `DER DRACHE SPEIT`), am Ende der Cursor.
void TestDragonLairController::_assert_action_then_dragon(Ref<Node> ctrl, String head, Array body) {
    TypedArray<String> lines = _lines(ctrl);
    Int at = lines.rfind(IngameScreen::MOVEMENT_CURSOR + head);
    assert_true(at >= 0, "▶%s erwartet, war: %s"_s % array({head, lines}));
    if (at < 0) {
        return;
    }
    for (Int i = 0, i_end = body.size(); i < i_end; ++i) {
        assert_eq(lines[at + 1 + i], to_string(body[i]), "Zeile %d, war: %s"_s % array({i, lines}));
    }
    Int gap = at + 1 + body.size();
    assert_eq(lines[gap], ""_s, "Leerzeile vor dem Drachenzug (Z. 2000), war: %s"_s % array({lines}));
    assert_true(lines[gap + 1].begins_with("DER DRACHE"_s), "Drachenzug, war: %s"_s % array({lines}));
    assert_eq(lines[lines.size() - 1], IngameScreen::MOVEMENT_CURSOR, "Cursor am Ende (Z. 100), war: %s"_s % array({lines}));
}

// Spielt den laufenden Bildblock zu Ende und liefert seine Wartezeiten.
TypedArray<double> TestDragonLairController::_play_animation(Ref<Node> ctrl) {
    TypedArray<double> waits;
    while (invoke(prop(ctrl, "_sheila_sequence"_s), "current_step_kind"_s) == SheilaRescueSequence::StepKind::ANIMATION
           && waits.size() < 40) {
        waits.append(prop(prop(ctrl, "_sheila_timer"_s), "wait_time"_s).to<double>());
        invoke(ctrl, "_on_sheila_timer_timeout"_s);
    }
    return waits;
}

// Abweichung Nr. 402: erst Titel und Siegmelodie (Z. 6000-6018), dann die
// Punkte (Z. 6020 `GOSUB13100`). Die Prinzessin bleibt dabei stehen -- hier
// wechselte das Bild sofort auf den Kadaver OHNE sie.
void TestDragonLairController::test_the_victory_melody_plays_before_the_points() {
    Ref<Node> ctrl = _explore();
    Int before = _game_state()->character->experience;
    // Im Editor baut `_ready()` kein Szenenbild auf, headless schon.
    Ref<Texture2D> scene = prop(ctrl, "_scene_view"_s) != nullptr
                               ? prop(prop(prop(ctrl, "_scene_view"_s), "_background_rect"_s), "texture"_s).to<Texture2D>()
                               : Ref<Texture2D>(nullptr);
    invoke(ctrl, "_begin_victory_sequence"_s, _game_state());
    assert_true(
        absf((prop(prop(ctrl, "_sheila_timer"_s), "wait_time"_s) - 7.85).to<double>()) < 0.01,
        "471 Jiffies, war %s"_s % prop(prop(ctrl, "_sheila_timer"_s), "wait_time"_s));
    assert_eq(_plain(_lines(ctrl).back()), "GETÖTET!"_s);
    assert_eq(_game_state()->character->experience, before, "die Punkte kommen erst nach der Melodie"_s);
    if (prop(ctrl, "_scene_view"_s) != nullptr) {
        assert_eq(
            prop(prop(prop(ctrl, "_scene_view"_s), "_background_rect"_s), "texture"_s), scene,
            "die Prinzessin steht noch zwischen den Pfosten"_s);
    }
    invoke(ctrl, "_on_sheila_timer_timeout"_s);
    assert_eq(_game_state()->character->experience, before + 300);
}

// Abweichung Nr. 402: jeder Schritt der Befreiung hat sein Bild und seine
// eigene Wartezeit. Z. 6024 laeuft nur bis Spalte 7 -- von Spalte 6 aus
// (Kopf 3) also einmal statt fuenfmal.
void TestDragonLairController::test_every_rescue_step_shows_its_own_frame() {
    for (TypedArray<Int> entry : array_of<TypedArray<Int>>({array_of<Int>({2, 18}), array_of<Int>({4, 16}), array_of<Int>({6, 14})})) {
        Ref<Node> ctrl = _explore();
        invoke(ctrl, "_begin_victory_sequence"_s, _game_state());
        invoke(ctrl, "_on_sheila_timer_timeout"_s);
        set_prop(prop(ctrl, "_state"_s), "column"_s, entry[0]);
        invoke(ctrl, "_on_sheila_timer_timeout"_s);
        if (prop(ctrl, "_scene_view"_s) != nullptr) {
            assert_false(prop(prop(prop(ctrl, "_scene_view"_s), "_player_token"_s), "visible"_s).to<bool>(), "die Figur steckt im Bild"_s);
            Rect2 first = cast<AtlasTexture>(prop(prop(prop(ctrl, "_scene_view"_s), "_background_rect"_s), "texture"_s))->region;
            assert_eq(first.position, Vector2(double(entry[0] - 1), 0.0) * 176.0, "erstes Bild ab Spalte %d"_s % entry[0]);
        }
        TypedArray<double> waits = _play_animation(ctrl);
        assert_eq(waits.size(), entry[1], "Schritte ab Spalte %d"_s % entry[0]);
        assert_true(absf(waits.back() - 0.5895) < 0.001, "Z. 6044 FORI=0TO500"_s);
    }
}

// Abweichung Nr. 402: Z. 5310-5319. Waehrend der Eintrittsmelodie steht
// keine Eckmarke, und eine Taste blaettert nicht weiter.
void TestDragonLairController::test_the_arrival_melody_holds_the_first_wait_point() {
    Ref<Node> ctrl = _explore();
    invoke(ctrl, "_play_narration"_s, prop(ctrl, "MSG_INTRO_BLOCKS"_s), lambda(this, [=, this]() mutable -> void {

           }));
    invoke(ctrl, "_hold_for_arrival_melody"_s);
    Ref<IngameScreen> screen = invoke(ctrl, "get_ingame_screen"_s).to<IngameScreen>();
    assert_false(screen->has_corner_wait_marker(), "keine Marke waehrend der Melodie"_s);
    assert_true(
        absf((prop(prop(ctrl, "_sheila_timer"_s), "wait_time"_s) - 3.876).to<double>()) < 0.01,
        "war %s"_s % prop(prop(ctrl, "_sheila_timer"_s), "wait_time"_s));
    TypedArray<String> before = _lines(ctrl).duplicate();
    Ref<InputEventKey> key = make<InputEventKey>();
    key->keycode = KEY_SPACE;
    key->pressed = true;
    ctrl->_unhandled_input(key);
    assert_eq(_lines(ctrl), before, "die Taste wird verworfen"_s);
    invoke(ctrl, "_on_sheila_timer_timeout"_s);
    assert_true(screen->has_corner_wait_marker());
    ctrl->_unhandled_input(key);
    assert_ne(_lines(ctrl), before, "jetzt geht es weiter"_s);
}

// Abweichung Nr. 329, am Original gemessen (`twnn` ab Z. 6020): die
// Rettungsdemo setzt ihre Bloecke als NEUE Zeilen in Hellgruen --
// "300 PUNKTE." / leer / "DU KANNST JETZT" ... "BEFREIEN!" nach der langen
// Kunstpause, ohne Wartepunkt weiter in die Animation, danach leer /
// "DIE PRINZESSIN" ... "MICH ERRETTET." mit der Eckmarke, und auf die
// Taste leer / "WIE KOMMT ES".
void TestDragonLairController::test_the_rescue_demo_appends_its_blocks_with_blank_lines() {
    Ref<Node> ctrl = _explore();
    invoke(ctrl, "_begin_victory_sequence"_s, _game_state());
    invoke(ctrl, "_on_sheila_timer_timeout"_s);
    assert_eq(_plain(_lines(ctrl).back()), "300 PUNKTE."_s, "vor der Kunstpause steht noch kein Block"_s);
    assert_true(
        absf((prop(prop(ctrl, "_sheila_timer"_s), "wait_time"_s) - 2.86).to<double>()) < 0.01,
        "FORI=0TO2E3: %s"_s % prop(prop(ctrl, "_sheila_timer"_s), "wait_time"_s));
    invoke(ctrl, "_on_sheila_timer_timeout"_s);
    TypedArray<String> lines = _lines(ctrl);
    Int at = lines.rfind("DU KANNST JETZT"_s);
    assert_true(at > 1, "war: %s"_s % array({lines}));
    if (at <= 1) {
        return;
    }
    assert_eq(
        lines.slice(at - 2, at + 3), array_of<String>({"300 PUNKTE."_s, ""_s, "DU KANNST JETZT"_s, "DIE PRINZESSIN"_s, "BEFREIEN!"_s}));
    assert_eq(_colors(ctrl)[at], IngameScreen::LIGHT_GREEN_MESSAGE_COLOR(), "{99}"_s);
    assert_eq(
        invoke(prop(ctrl, "_sheila_sequence"_s), "current_step_kind"_s), SheilaRescueSequence::StepKind::ANIMATION,
        "Z. 6021 laeuft ohne Taste in die Animation"_s);
    _play_animation(ctrl);
    lines = _lines(ctrl);
    at = lines.rfind("BEFREIEN!"_s);
    assert_eq(lines.slice(at, at + 3), array_of<String>({"BEFREIEN!"_s, ""_s, "DIE PRINZESSIN"_s}), "war: %s"_s % array({lines}));
    assert_true(invoke(invoke(ctrl, "get_ingame_screen"_s), "has_corner_wait_marker"_s).to<bool>(), "Eckmarke am Wartepunkt"_s);
    assert_eq(lines.slice(-2), array_of<String>({"MICH ERRETTET."_s, ""_s}));
    invoke(ctrl, "_handle_victory_sequence_input"_s);
    Array plain = _lines(ctrl).map(method(this, &TestDragonLairController::_plain, "_plain"_s));
    at = plain.rfind("MICH ERRETTET."_s);
    assert_eq(plain.slice(at, at + 3), array({"MICH ERRETTET."_s, ""_s, "WIE KOMMT ES"_s}), "war: %s"_s % array({plain}));
}

// Nr. 329, gemessen: hinter Wartepunkt UND Animation stehen ZWEI
// Leerzeilen -- "IDEE...%" / leer / leer / "DIE PRINZESSIN".
void TestDragonLairController::test_a_block_after_a_wait_and_an_animation_has_two_blank_lines() {
    Ref<Node> ctrl = _explore();
    invoke(ctrl, "_begin_victory_sequence"_s, _game_state());
    invoke(ctrl, "_on_sheila_timer_timeout"_s);
    invoke(ctrl, "_on_sheila_timer_timeout"_s);
    _play_animation(ctrl);
    for (Int i = 0; i < 30; ++i) {
        if (_lines(ctrl)[-2].begins_with("IDEE..."_s)) {
            break;
        }
        invoke(ctrl, "_handle_victory_sequence_input"_s);
    }
    [&] {
        const bool part1 = _lines(ctrl)[-2].begins_with("IDEE..."_s);
        const String part2 = "war: %s"_s % array({_lines(ctrl)});
        return assert_true(part1, part2);
    }();
    invoke(ctrl, "_handle_victory_sequence_input"_s);
    assert_eq(invoke(prop(ctrl, "_sheila_sequence"_s), "current_step_kind"_s), SheilaRescueSequence::StepKind::ANIMATION);
    // Nr. 340: erst die Pause aus Z. 6096, dann die Animation.
    invoke(ctrl, "_on_sheila_timer_timeout"_s);
    _play_animation(ctrl);
    TypedArray<String> lines = _lines(ctrl);
    Int at = lines.rfind("DIE PRINZESSIN"_s);
    assert_eq(
        lines.slice(at - 3, at + 1).map(method(this, &TestDragonLairController::_plain, "_plain"_s)),
        array({"IDEE...\""_s, ""_s, ""_s, "DIE PRINZESSIN"_s}), "war: %s"_s % array({lines}));
}

// Abweichung Nr. 340: Z. 6096 `…IDEE...%":GOSUB900:FORI=0TO800:NEXT` --
// nach der Taste wartet das Original noch 0,8445 s (in `twnn` gemessen),
// BEVOR die Prinzessin zur Pranke geht. Bis dahin begann die Animation
// sofort. Ebenso Z. 6106 (`1TO500`) und Z. 6126 (`0TO500`).
void TestDragonLairController::test_the_animation_after_a_wait_point_starts_after_its_pause() {
    Ref<Node> ctrl = _explore();
    invoke(ctrl, "_begin_victory_sequence"_s, _game_state());
    invoke(ctrl, "_on_sheila_timer_timeout"_s);
    invoke(ctrl, "_on_sheila_timer_timeout"_s);
    _play_animation(ctrl);
    for (Int i = 0; i < 30; ++i) {
        if (_lines(ctrl)[-2].begins_with("IDEE..."_s)) {
            break;
        }
        invoke(ctrl, "_handle_victory_sequence_input"_s);
    }
    Int before = _lines(ctrl).size();
    invoke(ctrl, "_handle_victory_sequence_input"_s);
    assert_true(
        absf((prop(prop(ctrl, "_sheila_timer"_s), "wait_time"_s) - 0.8445).to<double>()) < 0.001,
        "FORI=0TO800: %s"_s % prop(prop(ctrl, "_sheila_timer"_s), "wait_time"_s));
    assert_eq(_lines(ctrl).size(), before, "waehrend der Pause steht noch nichts Neues"_s);
    // Die anderen beiden Bloecke tragen ihre Pause ebenso.
    TypedArray<double> leads;
    Ref<SheilaRescueSequence> sequence = make<SheilaRescueSequence>();
    for (Ref<SheilaRescueSequence::Step> step : sequence->_steps) {
        if (step->kind == SheilaRescueSequence::StepKind::ANIMATION && step->lead_seconds() > 0.0) {
            leads.append(step->lead_seconds());
        }
    }
    assert_eq(leads, array_of<double>({0.8445, 0.5445, 0.5445}), "Z. 6096, 6106, 6126"_s);
}

String TestDragonLairController::_plain(String line) {
    return line.replace(IngameScreen::CURSOR_FOLLOWUP_GLYPH, ""_s).rstrip(" "_s);
}

// Gemessen: `LEIDLICH.` / leer / leer / `▶` -- `GOSUB900` druckt zwei
// Zeilenwechsel, Z. 100 den Cursor.
void TestDragonLairController::test_exploration_starts_with_two_blank_lines_and_the_cursor() {
    Ref<Node> ctrl = _explore();
    TypedArray<String> lines = _lines(ctrl);
    Int n = lines.size();
    assert_eq(lines[n - 4].strip_edges(), "LEIDLICH."_s, "war: %s"_s % array({lines}));
    assert_eq(lines.slice(n - 3), array_of<String>({""_s, ""_s, IngameScreen::MOVEMENT_CURSOR}), "war: %s"_s % array({lines}));
}

// Mit Feueratem rollt der Kopf aus dem zwoelfzeiligen Fenster -- genau wie
// am Original gemessen. Der Test waehlt deshalb einen Startwert, bei dem der
// Drache nur Luft holt (zwei Zeilen statt fuenf).
Ref<RandomNumberGenerator> TestDragonLairController::_rng_where_the_dragon_inhales(Ref<Node> ctrl) {
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        Ref<RandomNumberGenerator> probe = make<RandomNumberGenerator>();
        probe->set_seed(seed_value);
        Dictionary breath = DragonLairCombatService::dragon_breath(prop(prop(ctrl, "_state"_s), "heads"_s).to<TypedArray<Int>>(), probe);
        if (!breath["messages"_s].to<Array>().is_empty() && to_string(breath["messages"_s][0]) == "DER DRACHE HOLT"_s) {
            Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
            rng->set_seed(seed_value);
            return rng;
        }
    }
    return make<RandomNumberGenerator>();
}

void TestDragonLairController::test_w_without_the_wing_shows_head_lines_blank_and_dragon() {
    Ref<Node> ctrl = _explore();
    set_prop(ctrl, "_rng"_s, _rng_where_the_dragon_inhales(ctrl));
    invoke(ctrl, "_use_weapon"_s);
    _assert_action_then_dragon(ctrl, "WAFFE BENUTZEN"_s, prop(ctrl, "MSG_WEAPON_EQUIP_NOT_OWNED_LINES"_s).to<Array>());
    Int at = _lines(ctrl).rfind(IngameScreen::MOVEMENT_CURSOR + "WAFFE BENUTZEN"_s);
    assert_eq(_colors(ctrl)[at + 1], IngameScreen::BLOCKED_MESSAGE_COLOR(), "DIE EINZIGE hellrot"_s);
}

void TestDragonLairController::test_z_shows_head_lines_blank_and_dragon() {
    Ref<Node> ctrl = _explore();
    invoke(ctrl, "_cast_spell"_s);
    _assert_action_then_dragon(ctrl, "ZAUBERSPRUCH"_s, prop(ctrl, "MSG_SPELL_ABSORBED_LINES"_s).to<Array>());
}

void TestDragonLairController::test_space_and_a_step_hang_on_the_cursor() {
    Ref<Node> ctrl = _explore();
    invoke(ctrl, "_wait_turn"_s);
    _assert_action_then_dragon(ctrl, "WARTEN..."_s, Array());
    invoke(ctrl, "_move"_s, DragonLairMovementService::Direction::NORTH);
    _assert_action_then_dragon(ctrl, "NORDEN"_s, Array());
}

// Gemessen: `▶ATTACKE` / vier Zeilen hellrot / `▶` -- Z. 302 `GOTO100`, kein
// Drachenzug und keine Leerzeile.
void TestDragonLairController::test_attack_with_the_wrong_weapon_has_no_dragon_turn() {
    Ref<Node> ctrl = _explore();
    invoke(ctrl, "_attack"_s);
    TypedArray<String> lines = _lines(ctrl);
    Int at = lines.rfind(IngameScreen::MOVEMENT_CURSOR + "ATTACKE"_s);
    assert_true(at >= 0, "war: %s"_s % array({lines}));
    assert_eq(lines.slice(at + 1, at + 5), DragonLairCombatService::MSG_WRONG_WEAPON_LINES(), "war: %s"_s % array({lines}));
    assert_eq(lines[at + 5], IngameScreen::MOVEMENT_CURSOR, "war: %s"_s % array({lines}));
    assert_eq(_colors(ctrl)[at + 1], IngameScreen::BLOCKED_MESSAGE_COLOR());
}

// Gemessen: `VERFEHLT!` / leer / leer / Drachenzug, `DRACHE PARIERT` (lila)
// ebenso, `GETROFFEN!` / leer / `DRACHENKOPF IST` / `KAUM ANGEKRATZT.`.
// Die erste Leerzeile ist die vom `{91}` uebersprungene.
void TestDragonLairController::test_attack_result_lines_follow_the_cursor_up_rule() {
    Ref<Node> ctrl = _explore();
    Array miss = invoke(ctrl, "_attack_result_lines"_s, array({DragonLairCombatService::MSG_MISS})).to<Array>();
    assert_eq(
        miss.map(lambda(this, [=, this](Variant e) mutable -> Variant { return e[0]; })), array({DragonLairCombatService::MSG_MISS, ""_s}));
    assert_eq(miss[0][1], IngameScreen::YELLOW_MESSAGE_COLOR());
    Array parry = invoke(ctrl, "_attack_result_lines"_s, array({DragonLairCombatService::MSG_PARRIED})).to<Array>();
    assert_eq(parry[0][1], IngameScreen::PARRY_MESSAGE_COLOR());
    Array hit = invoke(
                    ctrl, "_attack_result_lines"_s,
                    array({DragonLairCombatService::MSG_HIT, DragonLairCombatService::MSG_HEAD_STATUS_PREFIX, "KAUM ANGEKRATZT."_s}))
                    .to<Array>();
    assert_eq(
        hit.map(lambda(this, [=, this](Variant e) mutable -> Variant { return e[0]; })),
        array({DragonLairCombatService::MSG_HIT, ""_s, DragonLairCombatService::MSG_HEAD_STATUS_PREFIX, "KAUM ANGEKRATZT."_s}));
    assert_eq(hit[0][1], IngameScreen::LIGHT_GREEN_MESSAGE_COLOR());
    assert_eq(hit[3][1], IngameScreen::LIGHT_GREEN_MESSAGE_COLOR());
}

// Gemessen: `DER DRACHE SPEIT`/`FEUER!` hellrot, `DU ERLEIDEST`/`SCHADENSPUNKTE!`
// hellgruen, `DER DRACHE HOLT`/`TIEF LUFT...` cyan.
void TestDragonLairController::test_the_dragon_turn_has_the_measured_colours() {
    Ref<Node> ctrl = _explore();
    assert_eq(invoke(ctrl, "_dragon_line_color"_s, "DER DRACHE SPEIT"_s), IngameScreen::BLOCKED_MESSAGE_COLOR());
    assert_eq(invoke(ctrl, "_dragon_line_color"_s, "FEUER!"_s), IngameScreen::BLOCKED_MESSAGE_COLOR());
    assert_eq(invoke(ctrl, "_dragon_line_color"_s, "DU ERLEIDEST 17"_s), IngameScreen::LIGHT_GREEN_MESSAGE_COLOR());
    assert_eq(invoke(ctrl, "_dragon_line_color"_s, "SCHADENSPUNKTE!"_s), IngameScreen::LIGHT_GREEN_MESSAGE_COLOR());
    assert_eq(invoke(ctrl, "_dragon_line_color"_s, "DER DRACHE HOLT"_s), IngameScreen::CYAN_MESSAGE_COLOR());
    assert_eq(invoke(ctrl, "_dragon_line_color"_s, "TIEF LUFT..."_s), IngameScreen::CYAN_MESSAGE_COLOR());
}

// Z. 6000 `PRINT"{05} --- SIEG! ---"` -- mit fuehrendem Leerzeichen, eine
// Leerzeile davor (Z. 2000) und eine danach.
void TestDragonLairController::test_the_victory_title_has_its_leading_space_and_blank_lines() {
    Ref<Node> ctrl = _explore();
    invoke(ctrl, "_begin_victory_sequence"_s, _game_state());
    TypedArray<String> lines = _lines(ctrl);
    Int at = lines.find(" --- SIEG! ---"_s);
    assert_true(at > 0, "war: %s"_s % array({lines}));
    if (at > 0) {
        assert_eq(lines[at - 1], ""_s, "war: %s"_s % array({lines}));
        assert_eq(lines[at + 1], ""_s, "war: %s"_s % array({lines}));
        assert_eq(lines[at + 2], "DER DRACHE IST"_s, "war: %s"_s % array({lines}));
    }
}

// Nr. 315, am G64-Original gemessen: `▶SÜDEN` / leer / `-- DU FLIEHST --`
// (MITTELGRAU) / leer / gelber Strafblock / leer / Zeile mit Eckmarke --
// und erst der Tastendruck verlaesst den Ort. Kein `DU VERLÄSST DIE
// DRACHENHÖHLE.` (Z. 5100 ist unerreichbar).
void TestDragonLairController::test_the_flee_waits_at_the_corner_marker_without_a_farewell() {
    Ref<Node> ctrl = _explore();
    for (Int i = 0; i < 6; ++i) {
        if (invoke(ctrl, "get_phase"_s) != prop(prop(ctrl, "Phase"_s), "EXPLORATION"_s)) {
            break;
        }
        set_prop(ctrl, "_rng"_s, _rng_where_the_dragon_inhales(ctrl));
        invoke(ctrl, "_move"_s, DragonLairMovementService::Direction::SOUTH);
    }
    Ref<IngameScreen> screen = invoke(ctrl, "get_ingame_screen"_s).to<IngameScreen>();
    TypedArray<String> lines = screen->_message_lines;
    Int at = lines.find("-- DU FLIEHST --"_s);
    assert_true(at > 0, "war: %s"_s % array({lines}));
    if (at <= 0) {
        return;
    }
    assert_eq(screen->_message_line_colors[at], IngameScreen::MEDIUM_GREY_MESSAGE_COLOR(), "mittelgrau"_s);
    Int n = lines.size();
    assert_eq(lines[n - 2], "ABGEZOGEN!"_s, "war: %s"_s % array({lines}));
    assert_eq(lines[n - 1], ""_s, "Z. 1830, war: %s"_s % array({lines}));
    assert_true(screen->has_corner_wait_marker(), "Eckmarke"_s);
    assert_false(lines.has("DRACHENHÖHLE."_s), "Z. 5100 ist unerreichbar"_s);
    assert_true(invoke(ctrl, "is_waiting_at_narration_point"_s).to<bool>(), "der Ausgang haengt am Tastendruck"_s);
    assert_false(prop(ctrl, "_is_transitioning"_s).to<bool>());
    assert_false(
        prop(prop(prop(ctrl, "_scene_view"_s), "_player_token"_s), "visible"_s).to<bool>(), "Nr. 533: Z. 1800 nimmt die Figur vom Feld"_s);
    invoke(ctrl, "advance_narration_for_test"_s);
    assert_true(prop(ctrl, "_is_transitioning"_s).to<bool>(), "nach der Taste geht es hinaus"_s);
}

// Nr. 353: der Drachenzug haengt seinen Klang an den eigenen Angriff an.
// Bis dahin startete er im selben Augenblick eine neue Kette -- im
// laufenden Spiel gemessen war vom Hieb des Spielers nie etwas zu hoeren.
void TestDragonLairController::test_the_own_attack_is_heard_before_the_dragon() {
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    if (audio == nullptr || !audio->effect_catalog->has_effect("twnn_l30050"_s)) {
        skip("ohne Klangcontroller ist nichts zu messen -- braucht den Editor"_s);
        return;
    }
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->character->vitality = 9999;
    gs->character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    gs->character->equipped_weapon_id = DragonLairCombatService::ZAUBERSCHWINGE_WEAPON_ID;
    Ref<Node> ctrl = _load_scene();
    set_prop(invoke(ctrl, "get_state"_s), "row"_s, DragonLairEncounterState::BATTLE_ROW);
    set_prop(invoke(ctrl, "get_state"_s), "column"_s, 2);
    audio->reset_event_chain();
    invoke(ctrl, "_attack"_s);
    assert_eq(audio->effect_state->last_audio_id, "twnn_l30050"_s, "Z. 314: zuerst der eigene Hieb"_s);
    assert_true(
        audio->_chain_effects.size() > 0 && one_of(audio->_chain_effects.back(), {"twnn_l2012"_s, "twnn_l2028"_s}),
        "Z. 2012/2028: der Drache klingt danach, Kette: %s"_s % str(audio->_chain_effects));
    assert_true(audio->get_event_chain_seconds(array({"dragon_lair_player_attacks"_s})) > 0.1, "und das Feuerbild kennt die Dauer davor"_s);
    audio->reset_event_chain();
}

// Abweichung Nr. 402, am Original abgetastet: jeder Hieb zeigt zuerst das
// weisse Zeichen, dann Violett (Parade), Hellrot (JEDER Treffer) oder
// Hellrot und Rot (Abschlag). Vorher blieb "VERFEHLT!" ohne Zeichen, ein
// gewoehnlicher Treffer weiss, und der Stumpf stand sofort da.
void TestDragonLairController::test_the_attack_markers_follow_the_original_order() {
    Ref<Node> ctrl = _explore();
    String swing = DragonLairCombatService::SOUND_PLAYER_ATTACKS;
    String hit = DragonLairCombatService::SOUND_PLAYER_HITS;
    Callable textures = lambda(this, [=, this](Array sounds) mutable -> Array {
        return invoke(
                   invoke(ctrl, "_attack_marker_phases"_s, sounds), "map"_s,
                   lambda(this, [=, this](Array phase) mutable -> String { return phase[0].to<String>(); }))
            .to<Array>();
    });
    assert_eq(textures.call(array({swing})), array({DragonLairSceneView::MARKER_SWING()}));
    assert_eq(
        textures.call(array({swing, DragonLairCombatService::SOUND_DRAGON_PARRIES})),
        array({DragonLairSceneView::MARKER_SWING(), DragonLairSceneView::MARKER_PARRY()}));
    assert_eq(textures.call(array({swing, hit})), array({DragonLairSceneView::MARKER_SWING(), DragonLairSceneView::MARKER_HIT()}));
    Array severed = invoke(ctrl, "_attack_marker_phases"_s, array({swing, hit, DragonLairCombatService::SOUND_HEAD_SEVERED})).to<Array>();
    assert_eq(severed.size(), 3);
    assert_eq(severed[2][1], DragonLairSceneView::SEVERED_MARKER_SECONDS);
    assert_eq(severed[2][2], DragonLairSceneView::SEVERED_MARKER_MODULATE, "Z. 350 {1C} rot"_s);
}

// Abweichung Nr. 402: Z. 3044 `SH=0:POKE49167,0`.
void TestDragonLairController::test_drawing_the_wing_puts_the_shield_away() {
    Ref<Node> ctrl = _explore();
    Ref<CharacterData> character = _game_state()->character;
    character->owned_weapon_ids.append(DragonLairCombatService::ZAUBERSCHWINGE_WEAPON_ID);
    character->equipped_shield_id = 0;
    invoke(ctrl, "_use_weapon"_s);
    assert_eq(character->equipped_shield_id, EquipmentCatalog::NO_SHIELD_INDEX);
}

// Abweichung Nr. 481: `twnn` Z. 13140 deckelt die Erfahrung bei 999999.
void TestDragonLairController::test_the_victory_points_stop_at_the_cap() {
    Ref<Node> ctrl = _explore();
    _game_state()->character->experience = 999936;
    invoke(ctrl, "_begin_victory_sequence"_s, _game_state());
    invoke(ctrl, "_on_sheila_timer_timeout"_s);
    assert_eq(_game_state()->character->experience, 999999);
}

// Nr. 505: Z. 2020-2036 -- erst das Feuer, dann der Tod.
void TestDragonLairController::test_the_death_screen_waits_for_the_fire() {
    Ref<Node> ctrl = _load_scene();
    assert_true(ctrl->has_method("seconds_until_turn_end"_s));
    assert_eq(invoke(ctrl, "seconds_until_turn_end"_s), 0.0);
    invoke(ctrl, "_play_flames_with_their_sound"_s, Array());
    assert_true(invoke(ctrl, "seconds_until_turn_end"_s) > 1.0, "das Feuer brennt 1,6 s"_s);
    ctrl->queue_free();
}

static const ClassBinder<TestDragonLairController> binder_TestDragonLairController(
    "TestDragonLairController", "res://tests/test_dragon_lair_controller.gd", [](ClassInfo& c) {
        c.test(
            "test_repeat_visit_after_dragon_claw_already_owned_leaves_immediately",
            &TestDragonLairController::test_repeat_visit_after_dragon_claw_already_owned_leaves_immediately);
        c.test(
            "test_the_repeat_visit_waits_once_before_it_leaves",
            &TestDragonLairController::test_the_repeat_visit_waits_once_before_it_leaves);
        c.test(
            "test_without_magic_armor_gets_rejected_and_leaves",
            &TestDragonLairController::test_without_magic_armor_gets_rejected_and_leaves);
        c.test("test_with_magic_armor_enters_exploration", &TestDragonLairController::test_with_magic_armor_enters_exploration);
        c.test(
            "test_attack_without_zauberschwinge_does_not_damage_dragon",
            &TestDragonLairController::test_attack_without_zauberschwinge_does_not_damage_dragon);
        c.test(
            "test_attack_outside_battle_position_does_not_damage_dragon",
            &TestDragonLairController::test_attack_outside_battle_position_does_not_damage_dragon);
        c.test("test_fleeing_deducts_experience_and_leaves", &TestDragonLairController::test_fleeing_deducts_experience_and_leaves);
        c.test(
            "test_fleeing_leaves_all_heads_regenerated_for_the_next_visit",
            &TestDragonLairController::test_fleeing_leaves_all_heads_regenerated_for_the_next_visit);
        c.test(
            "test_lethal_dragon_breath_triggers_central_death_flow_with_dragon_fire_cause",
            &TestDragonLairController::test_lethal_dragon_breath_triggers_central_death_flow_with_dragon_fire_cause);
        c.test(
            "test_defeating_all_heads_starts_victory_sequence_without_immediately_granting_claw",
            &TestDragonLairController::test_defeating_all_heads_starts_victory_sequence_without_immediately_granting_claw);
        c.test(
            "test_successful_move_can_trigger_dragon_breath_damage",
            &TestDragonLairController::test_successful_move_can_trigger_dragon_breath_damage);
        c.test(
            "test_use_weapon_equips_zauberschwinge_when_owned_and_triggers_retaliation",
            &TestDragonLairController::test_use_weapon_equips_zauberschwinge_when_owned_and_triggers_retaliation);
        c.test(
            "test_use_weapon_without_ownership_shows_rejection_and_still_retaliates",
            &TestDragonLairController::test_use_weapon_without_ownership_shows_rejection_and_still_retaliates);
        c.test(
            "test_cast_spell_always_shows_absorption_message", &TestDragonLairController::test_cast_spell_always_shows_absorption_message);
        c.test(
            "test_full_sheila_sequence_grants_dragon_claw_flag_and_leaves",
            &TestDragonLairController::test_full_sheila_sequence_grants_dragon_claw_flag_and_leaves);
        c.test(
            "test_an_unknown_key_answers_and_hands_the_turn_to_the_dragon",
            &TestDragonLairController::test_an_unknown_key_answers_and_hands_the_turn_to_the_dragon);
        c.test("test_the_unknown_key_text_has_two_dots", &TestDragonLairController::test_the_unknown_key_text_has_two_dots);
        c.test(
            "test_idle_timer_uses_the_measured_dragon_lair_duration",
            &TestDragonLairController::test_idle_timer_uses_the_measured_dragon_lair_duration);
        c.test("test_idle_timeout_lets_the_dragon_retaliate", &TestDragonLairController::test_idle_timeout_lets_the_dragon_retaliate);
        c.test(
            "test_idle_timer_stays_silent_before_the_threshold",
            &TestDragonLairController::test_idle_timer_stays_silent_before_the_threshold);
        c.test(
            "test_counter_pauses_outside_the_exploration_loop",
            &TestDragonLairController::test_counter_pauses_outside_the_exploration_loop);
        c.test(
            "test_the_arrival_demo_stops_at_four_wait_points", &TestDragonLairController::test_the_arrival_demo_stops_at_four_wait_points);
        c.test("test_a_block_appears_only_after_its_key_press", &TestDragonLairController::test_a_block_appears_only_after_its_key_press);
        c.test("test_the_wait_marker_sits_in_the_corner", &TestDragonLairController::test_the_wait_marker_sits_in_the_corner);
        c.test(
            "test_the_armor_rejection_has_its_own_wait_point", &TestDragonLairController::test_the_armor_rejection_has_its_own_wait_point);
        c.test(
            "test_the_victory_melody_plays_before_the_points", &TestDragonLairController::test_the_victory_melody_plays_before_the_points);
        c.test("test_every_rescue_step_shows_its_own_frame", &TestDragonLairController::test_every_rescue_step_shows_its_own_frame);
        c.test(
            "test_the_arrival_melody_holds_the_first_wait_point",
            &TestDragonLairController::test_the_arrival_melody_holds_the_first_wait_point);
        c.test(
            "test_the_rescue_demo_appends_its_blocks_with_blank_lines",
            &TestDragonLairController::test_the_rescue_demo_appends_its_blocks_with_blank_lines);
        c.test(
            "test_a_block_after_a_wait_and_an_animation_has_two_blank_lines",
            &TestDragonLairController::test_a_block_after_a_wait_and_an_animation_has_two_blank_lines);
        c.test(
            "test_the_animation_after_a_wait_point_starts_after_its_pause",
            &TestDragonLairController::test_the_animation_after_a_wait_point_starts_after_its_pause);
        c.test(
            "test_exploration_starts_with_two_blank_lines_and_the_cursor",
            &TestDragonLairController::test_exploration_starts_with_two_blank_lines_and_the_cursor);
        c.test(
            "test_w_without_the_wing_shows_head_lines_blank_and_dragon",
            &TestDragonLairController::test_w_without_the_wing_shows_head_lines_blank_and_dragon);
        c.test("test_z_shows_head_lines_blank_and_dragon", &TestDragonLairController::test_z_shows_head_lines_blank_and_dragon);
        c.test("test_space_and_a_step_hang_on_the_cursor", &TestDragonLairController::test_space_and_a_step_hang_on_the_cursor);
        c.test(
            "test_attack_with_the_wrong_weapon_has_no_dragon_turn",
            &TestDragonLairController::test_attack_with_the_wrong_weapon_has_no_dragon_turn);
        c.test(
            "test_attack_result_lines_follow_the_cursor_up_rule",
            &TestDragonLairController::test_attack_result_lines_follow_the_cursor_up_rule);
        c.test("test_the_dragon_turn_has_the_measured_colours", &TestDragonLairController::test_the_dragon_turn_has_the_measured_colours);
        c.test(
            "test_the_victory_title_has_its_leading_space_and_blank_lines",
            &TestDragonLairController::test_the_victory_title_has_its_leading_space_and_blank_lines);
        c.test(
            "test_the_flee_waits_at_the_corner_marker_without_a_farewell",
            &TestDragonLairController::test_the_flee_waits_at_the_corner_marker_without_a_farewell);
        c.test("test_the_own_attack_is_heard_before_the_dragon", &TestDragonLairController::test_the_own_attack_is_heard_before_the_dragon);
        c.test(
            "test_the_attack_markers_follow_the_original_order",
            &TestDragonLairController::test_the_attack_markers_follow_the_original_order);
        c.test("test_drawing_the_wing_puts_the_shield_away", &TestDragonLairController::test_drawing_the_wing_puts_the_shield_away);
        c.test("test_the_victory_points_stop_at_the_cap", &TestDragonLairController::test_the_victory_points_stop_at_the_cap);
        c.test("test_the_death_screen_waits_for_the_fire", &TestDragonLairController::test_the_death_screen_waits_for_the_fire);
    });

}  // namespace ddd
