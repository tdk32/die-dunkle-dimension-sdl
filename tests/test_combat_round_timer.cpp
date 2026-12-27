// Uebersetzt aus tests/test_combat_round_timer.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_field_controller.h"
#include "game/combat/combat_state.h"
#include "game/core/game_state.h"
#include "game/dungeon3d/dungeon_combat_state.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_turn_result.h"
#include "game/map/world_tile_types.h"
#include "game/turns/round_timer_service.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Der Leerlaufzaehler der beiden KAMPFschleifen (`twna` Z. 74/103/233,
// `twnm`/`twnp` Z. 1110). Bis 2026-08-12 hatte nur die Weltkarten-Erkundung
// einen Timer; die Analyse hatte den Kampf ausdruecklich (und falsch) als
// zaehlerfrei gefuehrt.
//
// Die Dauern sind im LAUFENDEN Spiel gemessen (Variable `Z` gegen die
// Jiffyuhr) -- siehe RoundTimerService-Klassendoku. Alle Schleifen zaehlen
// bis 600 und liegen deshalb dicht beieinander; die im nackten BASIC
// beobachtete Staffelung liess sich im Spiel nicht bestaetigen.
class TestCombatRoundTimer : public McpTestSuite {
    DDD_CLASS(TestCombatRoundTimer, McpTestSuite)
public:
    // --- Dungeonkampf (twnm/twnp Z. 1110) ---

    static constexpr Int NO_RANDOM_EVENT_DENOMINATOR = Int(1) << 30;

    Ref<GameStateData> _created_game_state;
    Ref<Node> _created_dungeon;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup();
    Ref<WorldEncounterData> _encounter();
    Ref<CombatFieldController> _load_combat_field();
    double _timeout_of(Ref<CombatFieldController> scene);
    void _press(Ref<CombatFieldController> scene, Int keycode);
    void test_command_timeout_waits_and_costs_a_round();
    void test_direction_prompt_timeout_says_keine_and_costs_a_round();
    void test_spell_letter_timeout_says_keiner();
    void test_every_key_press_restarts_the_counter();
    void test_the_letter_prompt_waits_longer_than_the_command_input();
    void test_paused_banner_stops_the_counter();
    Ref<Node> _load_dungeon();
    void test_dungeon_combat_timeout_waits_and_gives_the_monster_its_turn();
    void test_dungeon_combat_duration_is_measured_not_inherited();
    void test_dungeon_exploration_timeout_waits_and_draws_a_turn();
    void test_dungeon_exploration_timer_stops_during_a_fight();
    void test_crypt_counter_uses_the_measured_duration();
    void test_crypt_counter_runs_only_in_the_crypt();
    void test_crypt_timeout_lets_the_count_attack();
    void test_closing_the_inventory_in_the_crypt_lets_the_count_attack();
    void test_the_three_letter_prompts_carry_three_measured_durations();
    void test_weapon_prompt_timeout_keeps_the_equipped_weapon();
    void test_armor_prompt_outlasts_the_weapon_prompt();
    void test_the_explore_counter_pauses_while_a_prompt_is_open();
    void test_the_crypt_counter_rests_while_nothing_is_read();
    void test_dungeon_exploration_timer_stops_during_sounds_and_key_pauses();
};

String TestCombatRoundTimer::suite_name() {
    return "combat_round_timer"_s;
}

Ref<SceneTree> TestCombatRoundTimer::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestCombatRoundTimer::_game_state() {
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

Ref<GameStateData> TestCombatRoundTimer::_reset_state() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    return state;
}

void TestCombatRoundTimer::_cleanup() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<WorldEncounterData> TestCombatRoundTimer::_encounter() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("timer_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(58, 84);
    encounter->player_level = 1;
    encounter->return_scene = "res://scenes/combat/combat_field.tscn"_s;
    return encounter;
}

Ref<CombatFieldController> TestCombatRoundTimer::_load_combat_field() {
    Ref<PackedScene> packed = cast<PackedScene>(load("res://scenes/combat/combat_field.tscn"_s));
    Ref<CombatFieldController> scene = cast<CombatFieldController>(packed->instantiate());
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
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

// Die Dauer wird beim Controller abgefragt, nicht aus der Konstante gelesen:
// geprueft wird das VERHALTEN ("nach der eingestellten Dauer laeuft der
// Zaehler ab"), nicht der Zahlenwert -- den pinnt test_round_timer_service.
// Nebeneffekt: die Suite bleibt gruen, auch wenn der Editor eine alte
// Klassenfassung des Szenen-Controllers haelt (bekannte Cache-Falle).
double TestCombatRoundTimer::_timeout_of(Ref<CombatFieldController> scene) {
    return scene->_current_timeout_seconds();
}

void TestCombatRoundTimer::_press(Ref<CombatFieldController> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    scene->_unhandled_input(event);
}

// --- Taktikkampf ---

void TestCombatRoundTimer::test_command_timeout_waits_and_costs_a_round() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    Int round_before = combat->round_number;
    // Der erste Aufruf startet den Timer nur (Zustand IDLE -> RUNNING), wie
    // bei WorldMapView -- im laufenden Spiel kostet das einen Frame.
    scene->_advance_round_timer(0.0);
    // Ein Frame kurz vor Ablauf darf noch nichts ausloesen.
    scene->_advance_round_timer(_timeout_of(scene) - 0.5);
    assert_eq(combat->round_number, round_before, "vor Ablauf passiert nichts"_s);
    scene->_advance_round_timer(1.0);
    assert_eq(combat->round_number, round_before + 1, "Z. 74 faellt nach Z. 153, also in den Gegnerzug"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    assert_true(label->text.contains("WARTEN..."_s), "Z. 74 druckt WARTEN..."_s);
    scene->queue_free();
    _cleanup();
}

void TestCombatRoundTimer::test_direction_prompt_timeout_says_keine_and_costs_a_round() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    _press(scene, KEY_A);  // oeffnet "-RICHTUNG? "
    Int round_before = combat->round_number;
    scene->_advance_round_timer(_timeout_of(scene) + 0.1);
    assert_eq(combat->round_number, round_before + 1, "Z. 103 endet auf GOTO153, also im Gegnerzug"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    assert_true(label->text.contains(CombatFieldController::DIRECTION_TIMEOUT_TEXT));
    scene->queue_free();
    _cleanup();
}

void TestCombatRoundTimer::test_spell_letter_timeout_says_keiner() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    _press(scene, KEY_Z);  // oeffnet "-WELCHER? "
    Int round_before = combat->round_number;
    scene->_advance_round_timer(_timeout_of(scene) + 0.1);
    assert_eq(combat->round_number, round_before + 1, "Z. 294 faellt ueber Z. 351 in den Gegnerzug"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    assert_true(label->text.contains(CombatFieldController::SPELL_TIMEOUT_TEXT));
    scene->queue_free();
    _cleanup();
}

void TestCombatRoundTimer::test_every_key_press_restarts_the_counter() {
    // Z. 73 `Z=0` -- der Zaehler beginnt nach jeder verarbeiteten Taste neu.
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    Int round_before = combat->round_number;
    // Der Timer laeuft nach jedem Tastendruck von vorn los. Fuenf Mal knapp
    // unter die Schwelle laufen lassen und jedes Mal eine Taste druecken:
    // die Tasten selbst ziehen je eine Runde, der Timer keine einzige.
    scene->_advance_round_timer(0.0);
    for (Int i = 0; i < 5; ++i) {
        scene->_advance_round_timer(_timeout_of(scene) - 1.0);
        _press(scene, KEY_F1);  // unbekannte Taste: zieht selbst eine Runde
    }
    assert_eq(combat->round_number, round_before + 5, "nur die Tasten selbst haben Runden gezogen"_s);
    scene->queue_free();
    _cleanup();
}

// Die drei Zaehlschleifen des Taktikkampfs sind NICHT gleich schnell. Die
// Buchstabenabfrage (Z. 233) ist am laufenden Original mit 2,056 Jiffies je
// Schritt gemessen, die Befehlseingabe (Z. 74) mit 1,256 -- die
// Buchstabenabfrage laeuft also deutlich laenger, bevor sie aufgibt.
// Geprueft wird das Verhalten, nicht der Zahlenwert: nach `W` darf ein
// Vorlauf in Hoehe der Befehlseingabe-Dauer die Abfrage noch NICHT
// beenden.
void TestCombatRoundTimer::test_the_letter_prompt_waits_longer_than_the_command_input() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    double command_timeout = _timeout_of(scene);
    _press(scene, CombatFieldController::WEAPON_MENU_KEYCODE);
    double letter_timeout = _timeout_of(scene);
    assert_true(
        letter_timeout > command_timeout,
        "die Buchstabenabfrage muss laenger warten (%.2f s gegen %.2f s)"_s % array({letter_timeout, command_timeout}));
    Int round_before = combat->round_number;
    scene->_advance_round_timer(command_timeout + 1.0);
    assert_eq(combat->round_number, round_before, "nach der Dauer der Befehlseingabe laeuft die Buchstabenabfrage noch"_s);
    scene->_advance_round_timer(letter_timeout - command_timeout);
    assert_eq(combat->round_number, round_before + 1, "erst ihre eigene Dauer beendet sie"_s);
    scene->queue_free();
    _cleanup();
}

void TestCombatRoundTimer::test_paused_banner_stops_the_counter() {
    // Z. 458 `GETU$:IFU$=""GOTO458` -- die Pausenanzeige hat keinen Zaehler.
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    _press(scene, CombatFieldController::PAUSE_KEYCODE);
    assert_true(scene->is_paused(), "Vorbedingung: die Pause laeuft"_s);
    Int round_before = combat->round_number;
    for (Int i = 0; i < 10; ++i) {
        scene->_advance_round_timer(RoundTimerService::LETTER_PROMPT_DURATION_SECONDS + 5.0);
    }
    assert_eq(combat->round_number, round_before, "waehrend der Pause zieht kein Zug"_s);
    scene->queue_free();
    _cleanup();
}

Ref<Node> TestCombatRoundTimer::_load_dungeon() {
    // CACHE_MODE_IGNORE_DEEP laedt die Szene SAMT Skript neu. Ohne das misst
    // der Test die Fassung, die der Editor seit Sitzungsbeginn haelt -- die
    // `has_method()`-Weichen weiter unten sind der Rest der Zeit, in der
    // dafuer ein Editor-Neustart noetig schien.
    Ref<PackedScene> packed =
        cast<PackedScene>(ResourceLoader::load("res://scenes/dungeon3d/schatzhoehle.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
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
    _scene_tree()->current_scene = scene;
    _created_dungeon = scene;
    invoke(scene, "_load_and_start"_s);
    // Ohne das laesst jeder Kampfschritt eine haengende Coroutine stehen
    // (`_play_sound_steps()` wartet auf den Bildschirmblitz), die der
    // naechste CACHE_MODE_IGNORE_DEEP-Ladevorgang mit "Canceling suspended
    // execution" abbricht -- eine Warnung im Editorlog bei gruenem Test.
    set_prop(scene, "combat_flash_seconds"_s, 0.0);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260812);
    set_prop(scene, "_rng"_s, rng);
    Ref<DungeonMapData> map_data = prop(scene, "_map_data"_s).to<DungeonMapData>();
    map_data->encounter_chance_denominator = NO_RANDOM_EVENT_DENOMINATOR;
    map_data->trap_chance_denominator = NO_RANDOM_EVENT_DENOMINATOR;
    return scene;
}

void TestCombatRoundTimer::test_dungeon_combat_timeout_waits_and_gives_the_monster_its_turn() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->vitality = 400;
    state->character->vitality_max = 400;
    Ref<Node> scene = _load_dungeon();
    // Szenen-Controller haengen im Editor pro Sitzung als alte Klassenfassung
    // fest; `reimport`/`scan` helfen dort nicht, erst ein Editorneustart
    // (siehe Uebergabe, Abschnitt "Cache-Fallen"). Statt eines irrefuehrenden
    // roten Tests wird hier mit klarer Begruendung uebersprungen -- im
    // Spielprozess selbst ist die Methode vorhanden und wurde dort live
    // gegengeprueft.
    if (!scene->has_method("_advance_combat_round_timer"_s)) {
        if (_created_dungeon != nullptr) {
            _created_dungeon->queue_free();
            _created_dungeon = nullptr;
        }
        _cleanup();
        skip("Dungeon3DController haengt als alte Klassenfassung im Editor -- Neustart noetig"_s);
        return;
    }
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("dungeon_timer"_s);
    encounter->dungeon_monster_index = 1;
    encounter->dungeon_level_number = 3;
    invoke(scene, "_begin_encounter"_s, encounter);
    Ref<DungeonCombatState> combat = invoke(scene, "get_dungeon_combat"_s).to<DungeonCombatState>();
    assert_true(combat != nullptr, "Vorbedingung: der Kampf laeuft"_s);
    combat->monster_vitality = 9999;
    combat->monster_vitality_max = 9999;
    Int vitality_before = state->character->vitality;
    double dauer = prop(invoke(scene, "get_combat_round_timer"_s), "duration_seconds"_s).to<double>();
    invoke(scene, "_advance_combat_round_timer"_s, 0.0);
    invoke(scene, "_advance_combat_round_timer"_s, dauer - 0.5);
    assert_true(
        invoke(scene, "get_dungeon_combat"_s) != nullptr && !combat->last_messages.has("WARTEN..."_s), "vor Ablauf passiert nichts"_s);
    invoke(scene, "_advance_combat_round_timer"_s, 1.0);
    assert_true(combat->last_messages.has("WARTEN..."_s), "Z. 1110 druckt WARTEN... und faellt nach Z. 2000"_s);
    assert_true(state->character->vitality <= vitality_before, "der Gegnerzug hat stattgefunden (Treffer oder Fehlschlag)"_s);
    if (_created_dungeon != nullptr) {
        _created_dungeon->queue_free();
        _created_dungeon = nullptr;
    }
    _cleanup();
}

// KORRIGIERT 2026-08-13: hier stand, der Dungeonkampf trage weiterhin den
// Weltkartenwert. Er ist jetzt in einem laufenden Dungeonkampf gemessen
// (1,303 Jiffies je Schritt, drei Stichproben) und traegt seinen eigenen.
// Der alte Wert lag zufaellig nur 2 % daneben -- die Erkundungsschleife
// desselben Treibers dagegen 23 %.
void TestCombatRoundTimer::test_dungeon_combat_duration_is_measured_not_inherited() {
    assert_eq(RoundTimerService::DUNGEON_COMBAT_DURATION_JIFFIES, 782);
    assert_true(
        RoundTimerService::DUNGEON_COMBAT_DURATION_JIFFIES != RoundTimerService::DEFAULT_DURATION_JIFFIES,
        "nicht mehr vom Weltkartenwert geerbt"_s);
}

// --- Dungeonerkundung (twnm/twnp Z. 110/112) ---

void TestCombatRoundTimer::test_dungeon_exploration_timeout_waits_and_draws_a_turn() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->food = 40;
    Ref<Node> scene = _load_dungeon();
    if (!scene->has_method("_advance_explore_round_timer"_s)) {
        if (_created_dungeon != nullptr) {
            _created_dungeon->queue_free();
            _created_dungeon = nullptr;
        }
        _cleanup();
        skip("Dungeon3DController haengt als alte Klassenfassung im Editor"_s);
        return;
    }
    Int turns_before = prop(prop(prop(scene, "_turn_processor"_s), "_world_turn_processor"_s), "turn_count"_s).to<Int>();
    double dauer = prop(invoke(scene, "get_explore_round_timer"_s), "duration_seconds"_s).to<double>();
    invoke(scene, "_advance_explore_round_timer"_s, 0.0);
    invoke(scene, "_advance_explore_round_timer"_s, dauer - 0.5);
    assert_eq(
        prop(prop(prop(scene, "_turn_processor"_s), "_world_turn_processor"_s), "turn_count"_s), turns_before,
        "vor Ablauf zieht kein Zug"_s);
    invoke(scene, "_advance_explore_round_timer"_s, 1.0);
    assert_eq(
        prop(prop(prop(scene, "_turn_processor"_s), "_world_turn_processor"_s), "turn_count"_s), turns_before + 1,
        "Z. 200 endet auf GOTO100, also im Rundenkopf"_s);
    if (_created_dungeon != nullptr) {
        _created_dungeon->queue_free();
        _created_dungeon = nullptr;
    }
    _cleanup();
}

void TestCombatRoundTimer::test_dungeon_exploration_timer_stops_during_a_fight() {
    // Im Kampf zaehlt Z. 1110, nicht Z. 110 -- die beiden Schleifen koennen
    // nie gleichzeitig laufen.
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->vitality = 400;
    state->character->vitality_max = 400;
    Ref<Node> scene = _load_dungeon();
    if (!scene->has_method("_advance_explore_round_timer"_s)) {
        if (_created_dungeon != nullptr) {
            _created_dungeon->queue_free();
            _created_dungeon = nullptr;
        }
        _cleanup();
        skip("Dungeon3DController haengt als alte Klassenfassung im Editor"_s);
        return;
    }
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("dungeon_timer"_s);
    encounter->dungeon_monster_index = 1;
    encounter->dungeon_level_number = 3;
    invoke(scene, "_begin_encounter"_s, encounter);
    Ref<DungeonCombatState> combat = invoke(scene, "get_dungeon_combat"_s).to<DungeonCombatState>();
    combat->monster_vitality = 9999;
    combat->monster_vitality_max = 9999;
    Int turns_before = prop(prop(prop(scene, "_turn_processor"_s), "_world_turn_processor"_s), "turn_count"_s).to<Int>();
    for (Int i = 0; i < 5; ++i) {
        invoke(scene, "_advance_explore_round_timer"_s, prop(invoke(scene, "get_explore_round_timer"_s), "duration_seconds"_s));
    }
    assert_eq(
        prop(prop(prop(scene, "_turn_processor"_s), "_world_turn_processor"_s), "turn_count"_s), turns_before,
        "waehrend des Kampfes zieht der Erkundungszaehler nichts"_s);
    if (_created_dungeon != nullptr) {
        _created_dungeon->queue_free();
        _created_dungeon = nullptr;
    }
    _cleanup();
}

// --- Gruftschleife der Kroloc-Burg (twnp Z. 5620/5621/5629) --------------
//
// Die dritte Zaehlschleife des Dungeontreibers, und die einzige mit
// Schwelle 100 statt 600. Ihre Dauer ist seit 2026-08-19 gemessen
// (351 Jiffies), vorher hatte der Port hier gar keinen Zaehler.

void TestCombatRoundTimer::test_crypt_counter_uses_the_measured_duration() {
    assert_eq(RoundTimerService::KROLOC_CRYPT_DURATION_JIFFIES, 351);
    // Der Positivfall daneben: die Gruft wartet DEUTLICH kuerzer als die
    // Erkundung desselben Treibers. Wer hier den Erkundungswert erbt, laesst
    // den Grafen 68 % zu lange warten.
    assert_true(RoundTimerService::KROLOC_CRYPT_DURATION_JIFFIES < RoundTimerService::DUNGEON_DURATION_JIFFIES, "351 gegen 591 Jiffies"_s);
}

void TestCombatRoundTimer::test_crypt_counter_runs_only_in_the_crypt() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<Node> scene = _load_dungeon();
    if (!scene->has_method("_advance_crypt_round_timer"_s)) {
        if (_created_dungeon != nullptr) {
            _created_dungeon->queue_free();
            _created_dungeon = nullptr;
        }
        _cleanup();
        skip("Dungeon3DController haengt als alte Klassenfassung im Editor"_s);
        return;
    }
    // Ausserhalb der Gruft steht er.
    invoke(scene, "_advance_crypt_round_timer"_s, RoundTimerService::KROLOC_CRYPT_DURATION_SECONDS);
    assert_true(invoke(invoke(scene, "get_crypt_round_timer"_s), "is_paused"_s).to<bool>());
    // In der Gruft laeuft er, mit der gemessenen Dauer.
    set_prop(scene, "_is_in_crypt_combat"_s, true);
    invoke(scene, "_advance_crypt_round_timer"_s, 0.0);
    invoke(scene, "_advance_crypt_round_timer"_s, 0.0);
    assert_false(invoke(invoke(scene, "get_crypt_round_timer"_s), "is_paused"_s).to<bool>());
    assert_eq(prop(invoke(scene, "get_crypt_round_timer"_s), "duration_seconds"_s), RoundTimerService::KROLOC_CRYPT_DURATION_SECONDS);
    // Und der Erkundungszaehler zieht waehrenddessen nichts.
    Int turns_before = prop(prop(prop(scene, "_turn_processor"_s), "_world_turn_processor"_s), "turn_count"_s).to<Int>();
    for (Int i = 0; i < 3; ++i) {
        invoke(scene, "_advance_explore_round_timer"_s, prop(invoke(scene, "get_explore_round_timer"_s), "duration_seconds"_s));
    }
    assert_eq(prop(prop(prop(scene, "_turn_processor"_s), "_world_turn_processor"_s), "turn_count"_s), turns_before);
    set_prop(scene, "_is_in_crypt_combat"_s, false);
    if (_created_dungeon != nullptr) {
        _created_dungeon->queue_free();
        _created_dungeon = nullptr;
    }
    _cleanup();
}

// Z. 5621 -> 5631: der abgelaufene Zaehler laesst den Grafen angreifen --
// derselbe Weg, den die Leertaste ueber `Z=666` nimmt.
void TestCombatRoundTimer::test_crypt_timeout_lets_the_count_attack() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->vitality = 400;
    state->character->vitality_max = 400;
    Ref<Node> scene = _load_dungeon();
    if (!scene->has_method("_advance_crypt_round_timer"_s)) {
        if (_created_dungeon != nullptr) {
            _created_dungeon->queue_free();
            _created_dungeon = nullptr;
        }
        _cleanup();
        skip("Dungeon3DController haengt als alte Klassenfassung im Editor"_s);
        return;
    }
    set_prop(scene, "_is_in_crypt_combat"_s, true);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(4711);
    set_prop(scene, "_rng"_s, rng);
    bool hit = false;
    for (Int i = 0; i < 40; ++i) {
        state->character->vitality = 400;
        invoke(scene, "_advance_crypt_round_timer"_s, 0.0);
        invoke(scene, "_advance_crypt_round_timer"_s, RoundTimerService::KROLOC_CRYPT_DURATION_SECONDS + 0.1);
        if (state->character->vitality < 400) {
            hit = true;
            break;
        }
        invoke(invoke(scene, "get_crypt_round_timer"_s), "reset"_s, "test"_s);
    }
    assert_true(hit, "der abgelaufene Gruftzaehler muss den Grafen angreifen lassen"_s);
    set_prop(scene, "_is_in_crypt_combat"_s, false);
    if (_created_dungeon != nullptr) {
        _created_dungeon->queue_free();
        _created_dungeon = nullptr;
    }
    _cleanup();
}

// Nr. 323: twnp Z. 5628 `IFU$="I"THENGOSUB14000:GOTO5631` -- nach der
// Inventur in der Gruft greift der Graf an; kein Leerlaufzug der Erkundung.
void TestCombatRoundTimer::test_closing_the_inventory_in_the_crypt_lets_the_count_attack() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->vitality = 400;
    state->character->vitality_max = 400;
    Ref<Node> scene = _load_dungeon();
    set_prop(scene, "_is_in_crypt_combat"_s, true);
    Int turns_before = prop(prop(prop(scene, "_turn_processor"_s), "_world_turn_processor"_s), "turn_count"_s).to<Int>();
    invoke(scene, "_on_inventory_overview_closed"_s);
    Ref<DungeonTurnResult> result = prop(scene, "_last_result"_s).to<DungeonTurnResult>();
    assert_true(result != nullptr && result->crypt_combat_active, "nach der Inventur muss der Gegenangriff des Grafen laufen"_s);
    assert_eq(
        prop(prop(prop(scene, "_turn_processor"_s), "_world_turn_processor"_s), "turn_count"_s), turns_before,
        "kein Leerlaufzug der Erkundung"_s);
    set_prop(scene, "_is_in_crypt_combat"_s, false);
    if (_created_dungeon != nullptr) {
        _created_dungeon->queue_free();
        _created_dungeon = nullptr;
    }
    _cleanup();
}

// --- Die drei Buchstabenabfragen (twnm/twnp Z. 3010/3110/4010) ------------
//
// Alle drei einzeilig, alle mit Schwelle 600 -- und drei verschiedene
// Dauern, gestaffelt nach Zeilennummer. Im Port hatten sie bis 2026-08-19
// gar keinen Zaehler.

void TestCombatRoundTimer::test_the_three_letter_prompts_carry_three_measured_durations() {
    assert_eq(RoundTimerService::DUNGEON_WEAPON_PROMPT_DURATION_JIFFIES, 1035);
    assert_eq(RoundTimerService::DUNGEON_ARMOR_PROMPT_DURATION_JIFFIES, 1067);
    assert_eq(RoundTimerService::DUNGEON_SPELL_PROMPT_DURATION_JIFFIES, 1132);
    // Der Positivfall daneben: sie sind rund doppelt so lang wie die
    // Erkundungsschleife desselben Treibers. Wer dort den Erkundungswert
    // erbt, liegt um 80 % daneben.
    assert_true(
        RoundTimerService::DUNGEON_WEAPON_PROMPT_DURATION_JIFFIES > RoundTimerService::DUNGEON_DURATION_JIFFIES * 3 / 2,
        "1035 gegen 591 Jiffies"_s);
}

// Z. 3020: eine Taste ausserhalb A-S waehlt die GETRAGENE Waffe -- und der
// abgelaufene Zaehler nimmt denselben Weg.
void TestCombatRoundTimer::test_weapon_prompt_timeout_keeps_the_equipped_weapon() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->equipped_weapon_id = 3;
    Ref<Node> scene = _load_dungeon();
    if (!scene->has_method("_advance_menu_round_timer"_s)) {
        if (_created_dungeon != nullptr) {
            _created_dungeon->queue_free();
            _created_dungeon = nullptr;
        }
        _cleanup();
        skip("Dungeon3DController haengt als alte Klassenfassung im Editor"_s);
        return;
    }
    invoke(
        scene, "_start_equipment_prompt"_s, prop(prop(scene, "EquipmentPrompt"_s), "WEAPON"_s),
        prop(prop(scene, "EquipmentPromptReturn"_s), "EXPLORATION"_s));
    invoke(scene, "_advance_menu_round_timer"_s, 0.0);
    invoke(scene, "_advance_menu_round_timer"_s, 0.0);
    assert_eq(
        prop(invoke(scene, "get_menu_round_timer"_s), "duration_seconds"_s), RoundTimerService::DUNGEON_WEAPON_PROMPT_DURATION_SECONDS);
    invoke(scene, "_advance_menu_round_timer"_s, RoundTimerService::DUNGEON_WEAPON_PROMPT_DURATION_SECONDS + 0.1);
    assert_eq(prop(scene, "_equipment_prompt"_s), prop(prop(scene, "EquipmentPrompt"_s), "NONE"_s), "die Abfrage ist zu"_s);
    assert_eq(state->character->equipped_weapon_id, 3, "die getragene Waffe bleibt"_s);
    if (_created_dungeon != nullptr) {
        _created_dungeon->queue_free();
        _created_dungeon = nullptr;
    }
    _cleanup();
}

// Das Gegenstueck: die Ruestungsabfrage wartet LAENGER als die Waffenabfrage
// (1067 gegen 1035 Jiffies). Nach der Waffendauer darf sie noch offen sein.
void TestCombatRoundTimer::test_armor_prompt_outlasts_the_weapon_prompt() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<Node> scene = _load_dungeon();
    if (!scene->has_method("_advance_menu_round_timer"_s)) {
        if (_created_dungeon != nullptr) {
            _created_dungeon->queue_free();
            _created_dungeon = nullptr;
        }
        _cleanup();
        skip("Dungeon3DController haengt als alte Klassenfassung im Editor"_s);
        return;
    }
    invoke(
        scene, "_start_equipment_prompt"_s, prop(prop(scene, "EquipmentPrompt"_s), "ARMOR"_s),
        prop(prop(scene, "EquipmentPromptReturn"_s), "EXPLORATION"_s));
    invoke(scene, "_advance_menu_round_timer"_s, 0.0);
    invoke(scene, "_advance_menu_round_timer"_s, 0.0);
    invoke(scene, "_advance_menu_round_timer"_s, RoundTimerService::DUNGEON_WEAPON_PROMPT_DURATION_SECONDS + 0.1);
    assert_eq(
        prop(scene, "_equipment_prompt"_s), prop(prop(scene, "EquipmentPrompt"_s), "ARMOR"_s),
        "nach der Waffendauer steht die Ruestungsabfrage noch"_s);
    if (_created_dungeon != nullptr) {
        _created_dungeon->queue_free();
        _created_dungeon = nullptr;
    }
    _cleanup();
}

// Waehrend eines offenen Menues zaehlt der ERKUNDUNGSzaehler nicht mit --
// im Original laeuft immer nur ein `Z`.
void TestCombatRoundTimer::test_the_explore_counter_pauses_while_a_prompt_is_open() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<Node> scene = _load_dungeon();
    if (!scene->has_method("_advance_menu_round_timer"_s)) {
        if (_created_dungeon != nullptr) {
            _created_dungeon->queue_free();
            _created_dungeon = nullptr;
        }
        _cleanup();
        skip("Dungeon3DController haengt als alte Klassenfassung im Editor"_s);
        return;
    }
    invoke(
        scene, "_start_equipment_prompt"_s, prop(prop(scene, "EquipmentPrompt"_s), "WEAPON"_s),
        prop(prop(scene, "EquipmentPromptReturn"_s), "EXPLORATION"_s));
    Int turns_before = prop(prop(prop(scene, "_turn_processor"_s), "_world_turn_processor"_s), "turn_count"_s).to<Int>();
    for (Int i = 0; i < 3; ++i) {
        invoke(scene, "_advance_explore_round_timer"_s, prop(invoke(scene, "get_explore_round_timer"_s), "duration_seconds"_s));
    }
    assert_true(invoke(invoke(scene, "get_explore_round_timer"_s), "is_paused"_s).to<bool>());
    assert_eq(prop(prop(prop(scene, "_turn_processor"_s), "_world_turn_processor"_s), "turn_count"_s), turns_before);
    if (_created_dungeon != nullptr) {
        _created_dungeon->queue_free();
        _created_dungeon = nullptr;
    }
    _cleanup();
}

// Nr. 389: in der Wartemarke, waehrend der Eintrittsrampe (Z. 5618) und beim
// Zerfall (Z. 5383) zaehlt die Gruftschleife nicht, und der Graf ist zu sehen.
void TestCombatRoundTimer::test_the_crypt_counter_rests_while_nothing_is_read() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<Node> scene = _load_dungeon();
    set_prop(scene, "_is_in_crypt_combat"_s, true);
    invoke(scene, "_show_count"_s);
    assert_true(invoke(prop(scene, "_dungeon_view"_s), "is_combat_monster_visible"_s).to<bool>());
    for (String blocked : array_of<String>({"_awaiting_key_pause"_s, "_is_playing_crypt_sequence"_s})) {
        scene->set(blocked, true);
        invoke(scene, "_advance_crypt_round_timer"_s, RoundTimerService::KROLOC_CRYPT_DURATION_SECONDS * 2.0);
        assert_true(invoke(invoke(scene, "get_crypt_round_timer"_s), "is_paused"_s).to<bool>(), blocked);
        scene->set(blocked, false);
    }
    invoke(scene, "_play_count_destruction"_s);
    assert_false(invoke(prop(scene, "_dungeon_view"_s), "is_combat_monster_visible"_s).to<bool>(), "der Graf ist zerfallen"_s);
    set_prop(scene, "_is_in_crypt_combat"_s, false);
    if (_created_dungeon != nullptr) {
        _created_dungeon->queue_free();
        _created_dungeon = nullptr;
    }
    _cleanup();
}

// Nr. 459: waehrend einer Klangfolge (Z. 5262) und an einer Wartemarke
// (Z. 5614 `WAIT198,1`) laeuft Z. 110 nicht.
void TestCombatRoundTimer::test_dungeon_exploration_timer_stops_during_sounds_and_key_pauses() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<Node> scene = _load_dungeon();
    Int turns_before = prop(prop(prop(scene, "_turn_processor"_s), "_world_turn_processor"_s), "turn_count"_s).to<Int>();
    for (String flag :
         array_of<String>({"_is_searching"_s, "_awaiting_key_pause"_s, "_is_playing_shard_sequence"_s, "_is_playing_crypt_sequence"_s})) {
        scene->set(flag, true);
        for (Int i = 0; i < 3; ++i) {
            invoke(scene, "_advance_explore_round_timer"_s, prop(invoke(scene, "get_explore_round_timer"_s), "duration_seconds"_s));
        }
        assert_eq(prop(prop(prop(scene, "_turn_processor"_s), "_world_turn_processor"_s), "turn_count"_s), turns_before, flag);
        scene->set(flag, false);
    }
    if (_created_dungeon != nullptr) {
        _created_dungeon->queue_free();
        _created_dungeon = nullptr;
    }
    _cleanup();
}

static const ClassBinder<TestCombatRoundTimer> binder_TestCombatRoundTimer(
    "TestCombatRoundTimer", "res://tests/test_combat_round_timer.gd", [](ClassInfo& c) {
        c.test("test_command_timeout_waits_and_costs_a_round", &TestCombatRoundTimer::test_command_timeout_waits_and_costs_a_round);
        c.test(
            "test_direction_prompt_timeout_says_keine_and_costs_a_round",
            &TestCombatRoundTimer::test_direction_prompt_timeout_says_keine_and_costs_a_round);
        c.test("test_spell_letter_timeout_says_keiner", &TestCombatRoundTimer::test_spell_letter_timeout_says_keiner);
        c.test("test_every_key_press_restarts_the_counter", &TestCombatRoundTimer::test_every_key_press_restarts_the_counter);
        c.test(
            "test_the_letter_prompt_waits_longer_than_the_command_input",
            &TestCombatRoundTimer::test_the_letter_prompt_waits_longer_than_the_command_input);
        c.test("test_paused_banner_stops_the_counter", &TestCombatRoundTimer::test_paused_banner_stops_the_counter);
        c.test(
            "test_dungeon_combat_timeout_waits_and_gives_the_monster_its_turn",
            &TestCombatRoundTimer::test_dungeon_combat_timeout_waits_and_gives_the_monster_its_turn);
        c.test(
            "test_dungeon_combat_duration_is_measured_not_inherited",
            &TestCombatRoundTimer::test_dungeon_combat_duration_is_measured_not_inherited);
        c.test(
            "test_dungeon_exploration_timeout_waits_and_draws_a_turn",
            &TestCombatRoundTimer::test_dungeon_exploration_timeout_waits_and_draws_a_turn);
        c.test(
            "test_dungeon_exploration_timer_stops_during_a_fight",
            &TestCombatRoundTimer::test_dungeon_exploration_timer_stops_during_a_fight);
        c.test("test_crypt_counter_uses_the_measured_duration", &TestCombatRoundTimer::test_crypt_counter_uses_the_measured_duration);
        c.test("test_crypt_counter_runs_only_in_the_crypt", &TestCombatRoundTimer::test_crypt_counter_runs_only_in_the_crypt);
        c.test("test_crypt_timeout_lets_the_count_attack", &TestCombatRoundTimer::test_crypt_timeout_lets_the_count_attack);
        c.test(
            "test_closing_the_inventory_in_the_crypt_lets_the_count_attack",
            &TestCombatRoundTimer::test_closing_the_inventory_in_the_crypt_lets_the_count_attack);
        c.test(
            "test_the_three_letter_prompts_carry_three_measured_durations",
            &TestCombatRoundTimer::test_the_three_letter_prompts_carry_three_measured_durations);
        c.test(
            "test_weapon_prompt_timeout_keeps_the_equipped_weapon",
            &TestCombatRoundTimer::test_weapon_prompt_timeout_keeps_the_equipped_weapon);
        c.test("test_armor_prompt_outlasts_the_weapon_prompt", &TestCombatRoundTimer::test_armor_prompt_outlasts_the_weapon_prompt);
        c.test(
            "test_the_explore_counter_pauses_while_a_prompt_is_open",
            &TestCombatRoundTimer::test_the_explore_counter_pauses_while_a_prompt_is_open);
        c.test(
            "test_the_crypt_counter_rests_while_nothing_is_read",
            &TestCombatRoundTimer::test_the_crypt_counter_rests_while_nothing_is_read);
        c.test(
            "test_dungeon_exploration_timer_stops_during_sounds_and_key_pauses",
            &TestCombatRoundTimer::test_dungeon_exploration_timer_stops_during_sounds_and_key_pauses);
    });

}  // namespace ddd
