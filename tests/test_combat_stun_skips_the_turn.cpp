// Uebersetzt aus tests/test_combat_stun_skips_the_turn.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_field_controller.h"
#include "game/core/game_state.h"
#include "game/dungeon3d/dungeon_combat_state.h"
#include "game/map/world_tile_types.h"
#include "game/ui/c64_palette.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Die Betäubungssperre steht am RUNDENKOPF, nicht in der Eingabeschleife
// (Abweichung Nr. 230).
//
// Original `twna`:
//
//     71 KP=1:GOSUB275:SYS5681:IFQ=6THENGOSUB271
//     72 IFPEEK(49279)THENPRINT"{9C}DU BIST BETÄUBT.":GOTO153
//     73 PRINT"{05}@{C7}{9D}";:Z=0:POKEP,27:SYS4361
//     74 Z=Z+1:IFZ>600THENPRINT"WARTEN...":GOTO153
//     75 GETU$:IFU$=""GOTO74
//
// Z. 72 steht **vor** Z. 73 -- also vor dem Zeichnen der Eingabezeile und
// vor dem `GETU$` in Z. 75. Ein betäubter Spieler kommt gar nicht bis zur
// Tastenabfrage: die Runde läuft von selbst weiter zu Z. 153, der Gegner
// zieht, und der nächste Rundenkopf beginnt.
//
// Der Zähler wird dabei **im Rundenkopf** heruntergezählt, nicht am Zugende:
// `GOSUB275` führt über Z. 275-279 alle fünf Effektzähler, darunter
// `279 J=PEEK(49279):IFJTHENPOKE49279,J-1`. Erst danach prüft Z. 72. Eine
// Betäubung von N Runden kostet also genau N Runden -- ohne einen einzigen
// Tastendruck.
//
// Der Port hat bis zum 2026-08-29 auf eine Taste gewartet: die Sperre lag in
// `CombatFieldController._unhandled_input()`, und der Zähler lief in
// `CombatState.apply_player_action()` -- beides hängt am Tastendruck. Die
// Runden vergingen deshalb erst, wenn der Spieler etwas drückte. Begründet
// war das mit „der Port hat keine Zählschleife"; die hat er längst, und sie
// ersetzt den Sprung auch nicht (rund 12,5 s gegen sofort).
//
// Dasselbe gilt im Dungeonkampf, `twnm`/`twnp` Z. 1108 -> 2000.
class TestCombatStunSkipsTheTurn : public McpTestSuite {
    DDD_CLASS(TestCombatStunSkipsTheTurn, McpTestSuite)
public:
    inline static const String STUN_MESSAGE = "DU BIST BETÄUBT."_s;

    Ref<GameStateData> _created_game_state;
    TypedArray<Ref<Node>> _created_scenes;
    // --- Dungeonkampf (`twnm`/`twnp` Z. 1108 -> 2000) -------------------------
    //
    // Dieselbe Originalregel, zweite Umsetzung. Der Countdown lag hier von
    // Anfang an richtig (`_begin_player_turn()` haengt am Ende von
    // `_process_monster_turn()`), nur der SPRUNG hing an der Taste.

    Ref<Node> _created_dungeon;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    void teardown() override;
    Ref<WorldEncounterData> _make_encounter();
    Ref<CombatFieldController> _load_combat(Int rng_seed = 1);
    Ref<CombatFieldController> _start_combat();
    void _stun(Ref<CombatFieldController> scene, Int turns);
    String _message_text(Ref<CombatFieldController> scene);
    void test_a_stun_expires_without_any_keypress();
    void test_every_blocked_round_reports_itself();
    void test_an_unstunned_turn_is_not_consumed();
    void test_the_stun_costs_exactly_as_many_rounds_as_it_has();
    void test_a_single_stun_round_costs_one_round();
    void test_the_turn_end_resolves_the_rest_without_further_input();
    Ref<Node> _load_dungeon();
    Ref<Node> _start_dungeon_combat();
    void _free_dungeon();
    void test_dungeon_stun_expires_without_any_keypress();
    void test_an_unstunned_dungeon_turn_is_not_consumed();
    void test_stunned_rounds_leave_no_empty_command_line();
    void test_the_next_stunned_round_waits_for_the_running_turn();
    void test_the_stun_message_is_purple();
};

String TestCombatStunSkipsTheTurn::suite_name() {
    return "combat_stun_skips_the_turn"_s;
}

Ref<SceneTree> TestCombatStunSkipsTheTurn::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestCombatStunSkipsTheTurn::_game_state() {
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

void TestCombatStunSkipsTheTurn::teardown() {
    for (Ref<Node> scene : _created_scenes) {
        if (scene != nullptr) {
            scene->queue_free();
        }
    }
    _created_scenes.clear();
    // Auch wenn ein Test vorzeitig abbricht -- sonst haelt die Dungeonszene
    // den naechsten Ladevorgang fest.
    _free_dungeon();
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<WorldEncounterData> TestCombatStunSkipsTheTurn::_make_encounter() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("stun_test_encounter"_s);
    encounter->enemy_name = "Moorleichen"_s;
    encounter->enemy_count = 2;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_SWAMP;
    encounter->world_position = Vector2i(58, 84);
    encounter->player_level = 1;
    encounter->is_special_encounter = true;
    encounter->special_encounter_type = "MOORLEICHEN"_s;
    encounter->return_scene = "res://scenes/combat/combat_field.tscn"_s;
    return encounter;
}

// `CACHE_MODE_IGNORE_DEEP`: der Editor haelt das Skript einer instanzierten
// Szene sonst ueber die ganze Sitzung fest, und der Test misst dann die
// Vorgaengerfassung des Controllers (siehe
// `feedback_godot_editor_script_cache_staleness`; dieselbe Falle hat in der
// 46. Sitzung dreizehn Suiten getroffen).
Ref<CombatFieldController> TestCombatStunSkipsTheTurn::_load_combat(Int rng_seed) {
    Ref<PackedScene> packed =
        cast<PackedScene>(ResourceLoader::load("res://scenes/combat/combat_field.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "combat_field.tscn konnte nicht geladen werden"_s);
    Ref<CombatFieldController> scene = cast<CombatFieldController>(packed->instantiate());
    assert_true(scene != nullptr, "combat_field.tscn hat kein CombatFieldController-Skript"_s);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(rng_seed);
    scene->set_rng(rng);
    // Hier zaehlen die Runden, nicht ihre Dauer (Nr. 390).
    scene->stunned_rounds_wait = false;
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
    _created_scenes.append(scene);
    return scene;
}

Ref<CombatFieldController> TestCombatStunSkipsTheTurn::_start_combat() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    // Genug Vitalität, damit die automatisch ablaufenden Gegnerzüge den
    // Charakter nicht töten und der Kampf offen bleibt.
    state->character->vitality = 9999;
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter());
    return _load_combat();
}

void TestCombatStunSkipsTheTurn::_stun(Ref<CombatFieldController> scene, Int turns) {
    Ref<CharacterData> character = _game_state()->character;
    character->stun_turns_remaining = turns;
    character->stunned = true;
}

String TestCombatStunSkipsTheTurn::_message_text(Ref<CombatFieldController> scene) {
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    assert_true(label != nullptr, "MessageLabel fehlt"_s);
    return label->text.replace("\n"_s, ""_s);
}

// Der Kern: eine Betäubung läuft OHNE Tastendruck ab.
void TestCombatStunSkipsTheTurn::test_a_stun_expires_without_any_keypress() {
    Ref<CombatFieldController> scene = _start_combat();
    Ref<CharacterData> character = _game_state()->character;
    _stun(scene, 3);
    // Der Zugbeginn muss die Runden von selbst verbrauchen -- hier wird
    // bewusst KEIN Eingabeereignis geschickt.
    scene->resolve_stunned_turns();
    assert_eq(character->stun_turns_remaining, 0, "die Betäubung muss ohne Tastendruck ablaufen (twna Z. 72 -> 153)"_s);
    assert_false(character->stunned);
}

// Und sie meldet sich dabei -- Z. 72 druckt in jeder gesperrten Runde.
void TestCombatStunSkipsTheTurn::test_every_blocked_round_reports_itself() {
    Ref<CombatFieldController> scene = _start_combat();
    _stun(scene, 2);
    scene->resolve_stunned_turns();
    assert_contains(_message_text(scene), STUN_MESSAGE);
}

// Das bewegliche Prüfmaß: ohne Betäubung darf der Zugbeginn NICHTS
// verbrauchen. Ohne diesen Test bliebe die Suite auch dann grün, wenn
// `resolve_stunned_turns()` jede Runde durchlaufen würde.
void TestCombatStunSkipsTheTurn::test_an_unstunned_turn_is_not_consumed() {
    Ref<CombatFieldController> scene = _start_combat();
    assert_eq(scene->resolve_stunned_turns(), 0, "kein Zug ohne Betäubung"_s);
    assert_false(_message_text(scene).contains(STUN_MESSAGE));
}

// Der Zähler wird im RUNDENKOPF heruntergezählt (Z. 279 in `GOSUB275`),
// nicht am Zugende -- eine Betäubung von N kostet genau N Runden.
void TestCombatStunSkipsTheTurn::test_the_stun_costs_exactly_as_many_rounds_as_it_has() {
    Ref<CombatFieldController> scene = _start_combat();
    _stun(scene, 3);
    assert_eq(scene->resolve_stunned_turns(), 3, "drei Runden Betäubung kosten genau drei Runden"_s);
}

// Und eine Betäubung von genau 1 kostet genau eine Runde -- die Gegenprobe
// dazu, dass der Zähler VOR der Prüfung heruntergezählt wird und nicht
// danach (sonst wären es null oder zwei).
void TestCombatStunSkipsTheTurn::test_a_single_stun_round_costs_one_round() {
    Ref<CombatFieldController> scene = _start_combat();
    _stun(scene, 1);
    assert_eq(scene->resolve_stunned_turns(), 1);
    assert_eq(_game_state()->character->stun_turns_remaining, 0);
}

// **Die Verdrahtung**, und das ist der eigentliche Nachweis: die Tests oben
// rufen `resolve_stunned_turns()` selbst auf und zeigen damit nur, dass die
// Methode funktioniert -- nicht, dass sie im Spielablauf haengt (ein Katalog
// ist nicht die Abspielkette).
//
// Hier laeuft der echte Weg: ein Tastendruck loest EINEN Zug aus, und an
// dessen Ende muss der Rundenkopf die restlichen betaeubten Runden von
// selbst verbrauchen. Vor Nr. 230 blieb nach dem Tastendruck genau eine
// Runde weniger uebrig; jetzt ist die Betaeubung ganz weg.
void TestCombatStunSkipsTheTurn::test_the_turn_end_resolves_the_rest_without_further_input() {
    Ref<CombatFieldController> scene = _start_combat();
    Ref<CharacterData> character = _game_state()->character;
    _stun(scene, 3);
    // Ein einziger Tastendruck (Leertaste = WARTEN, twna Z. 85).
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = KEY_SPACE;
    event->physical_keycode = KEY_SPACE;
    event->pressed = true;
    scene->_unhandled_input(event);
    assert_eq(character->stun_turns_remaining, 0, "nach EINEM Tastendruck muss die ganze Betaeubung abgelaufen sein"_s);
    assert_false(character->stunned);
}

Ref<Node> TestCombatStunSkipsTheTurn::_load_dungeon() {
    Ref<PackedScene> packed =
        cast<PackedScene>(ResourceLoader::load("res://scenes/dungeon3d/schatzhoehle.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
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
    _scene_tree()->current_scene = scene;
    _created_dungeon = scene;
    invoke(scene, "_load_and_start"_s);
    // Sonst bleibt nach jedem Kampfschritt eine haengende Coroutine stehen
    // (der Bildschirmblitz), die der naechste Ladevorgang abbricht.
    set_prop(scene, "combat_flash_seconds"_s, 0.0);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260829);
    set_prop(scene, "_rng"_s, rng);
    return scene;
}

Ref<Node> TestCombatStunSkipsTheTurn::_start_dungeon_combat() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    state->character->vitality = 9999;
    state->character->vitality_max = 9999;
    Ref<Node> scene = _load_dungeon();
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("dungeon_stun"_s);
    encounter->dungeon_monster_index = 1;
    encounter->dungeon_level_number = 3;
    invoke(scene, "_begin_encounter"_s, encounter);
    Ref<DungeonCombatState> combat = invoke(scene, "get_dungeon_combat"_s).to<DungeonCombatState>();
    assert_true(combat != nullptr, "Vorbedingung: der Dungeonkampf laeuft"_s);
    combat->monster_vitality = 9999;
    combat->monster_vitality_max = 9999;
    return scene;
}

void TestCombatStunSkipsTheTurn::_free_dungeon() {
    if (_created_dungeon != nullptr) {
        _created_dungeon->queue_free();
        _created_dungeon = nullptr;
    }
}

// Auch im Dungeon laeuft die Betaeubung ohne Tastendruck ab.
void TestCombatStunSkipsTheTurn::test_dungeon_stun_expires_without_any_keypress() {
    Ref<Node> scene = _start_dungeon_combat();
    Ref<CharacterData> character = _game_state()->character;
    character->stun_turns_remaining = 3;
    character->stunned = true;
    Int rounds = invoke(scene, "resolve_stunned_combat_turns"_s).to<Int>();
    assert_eq(rounds, 3, "drei Runden Betaeubung kosten genau drei Runden"_s);
    assert_eq(character->stun_turns_remaining, 0);
    assert_false(character->stunned);
    _free_dungeon();
}

// Und das bewegliche Pruefmass dazu.
void TestCombatStunSkipsTheTurn::test_an_unstunned_dungeon_turn_is_not_consumed() {
    Ref<Node> scene = _start_dungeon_combat();
    assert_eq(invoke(scene, "resolve_stunned_combat_turns"_s), 0, "kein Zug ohne Betaeubung"_s);
    _free_dungeon();
}

// Nr. 387: Z. 72 steht vor dem Cursor aus Z. 73. Zwischen zwei betaeubten
// Runden gibt es keine leere Befehlszeile, danach genau eine.
void TestCombatStunSkipsTheTurn::test_stunned_rounds_leave_no_empty_command_line() {
    Ref<CombatFieldController> scene = _start_combat();
    if (scene == nullptr) {
        return;
    }
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    for (Int _i = 0; _i < IngameScreen::MESSAGE_LOG_LINE_COUNT; ++_i) {
        screen->push_blank_line();
    }
    _stun(scene, 2);
    scene->resolve_stunned_turns();
    Int cursors = 0;
    for (Variant line : screen->snapshot_message_lines()) {
        if (to_string(line["text"_s]) == IngameScreen::MOVEMENT_CURSOR) {
            cursors += 1;
        }
    }
    assert_eq(cursors, 1, "nur die Eingabezeile des naechsten Zuges"_s);
    assert_true(screen->is_idle_cursor_showing());
}

// Nr. 390: im Spiel beginnt die naechste betaeubte Runde erst, wenn die
// vorige ausgeklungen ist; solange gilt keine Taste.
void TestCombatStunSkipsTheTurn::test_the_next_stunned_round_waits_for_the_running_turn() {
    Ref<CombatFieldController> scene = _start_combat();
    if (scene == nullptr) {
        return;
    }
    scene->stunned_rounds_wait = true;
    _stun(scene, 2);
    scene->_hold_turn_for(30.0);
    scene->_run_stunned_turns();
    assert_true(scene->_awaiting_stunned_round);
    assert_eq(_game_state()->character->stun_turns_remaining, 2, "noch keine Runde verbraucht"_s);
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = KEY_SPACE;
    event->physical_keycode = KEY_SPACE;
    event->pressed = true;
    scene->_unhandled_input(event);
    assert_eq(_game_state()->character->stun_turns_remaining, 2, "die Taste verfaellt"_s);
}

// Nr. 449: Z. 72 `PRINT"{9C}DU BIST BETÄUBT."` -- violett.
void TestCombatStunSkipsTheTurn::test_the_stun_message_is_purple() {
    Ref<CombatFieldController> scene = _start_combat();
    _stun(scene, 1);
    scene->resolve_stunned_turns();
    scene->get_ingame_screen()->finish_text_reveal();
    Int seen = 0;
    for (Dictionary entry : each<Dictionary>(scene->get_ingame_screen()->snapshot_message_lines())) {
        if (to_string(entry["text"_s]) == STUN_MESSAGE) {
            seen += 1;
            assert_eq(entry["color"_s], C64Palette::color(4));
        }
    }
    assert_eq(seen, 1);
}

static const ClassBinder<TestCombatStunSkipsTheTurn> binder_TestCombatStunSkipsTheTurn(
    "TestCombatStunSkipsTheTurn", "res://tests/test_combat_stun_skips_the_turn.gd", [](ClassInfo& c) {
        c.test("test_a_stun_expires_without_any_keypress", &TestCombatStunSkipsTheTurn::test_a_stun_expires_without_any_keypress);
        c.test("test_every_blocked_round_reports_itself", &TestCombatStunSkipsTheTurn::test_every_blocked_round_reports_itself);
        c.test("test_an_unstunned_turn_is_not_consumed", &TestCombatStunSkipsTheTurn::test_an_unstunned_turn_is_not_consumed);
        c.test(
            "test_the_stun_costs_exactly_as_many_rounds_as_it_has",
            &TestCombatStunSkipsTheTurn::test_the_stun_costs_exactly_as_many_rounds_as_it_has);
        c.test("test_a_single_stun_round_costs_one_round", &TestCombatStunSkipsTheTurn::test_a_single_stun_round_costs_one_round);
        c.test(
            "test_the_turn_end_resolves_the_rest_without_further_input",
            &TestCombatStunSkipsTheTurn::test_the_turn_end_resolves_the_rest_without_further_input);
        c.test(
            "test_dungeon_stun_expires_without_any_keypress", &TestCombatStunSkipsTheTurn::test_dungeon_stun_expires_without_any_keypress);
        c.test(
            "test_an_unstunned_dungeon_turn_is_not_consumed", &TestCombatStunSkipsTheTurn::test_an_unstunned_dungeon_turn_is_not_consumed);
        c.test(
            "test_stunned_rounds_leave_no_empty_command_line",
            &TestCombatStunSkipsTheTurn::test_stunned_rounds_leave_no_empty_command_line);
        c.test(
            "test_the_next_stunned_round_waits_for_the_running_turn",
            &TestCombatStunSkipsTheTurn::test_the_next_stunned_round_waits_for_the_running_turn);
        c.test("test_the_stun_message_is_purple", &TestCombatStunSkipsTheTurn::test_the_stun_message_is_purple);
    });

}  // namespace ddd
