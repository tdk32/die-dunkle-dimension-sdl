// Uebersetzt aus tests/test_dungeon_input_cursor.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dungeon3d/dungeon_door_service.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_movement_service.h"
#include "game/dungeon3d/dungeon_turn_processor.h"
#include "game/dungeon3d/dungeon_turn_result.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Abweichung Nr. 179.2 -- der Eingabecursor der beiden Ego-3D-Dungeons.
//
// `ddd.twnm.prg`/`ddd.twnp.prg` Z. 106 druckt das Cursordreieck auf eine
// frische Zeile:
//
//   106 Z=0:SYS5681:PRINT"{05}@{C7}{9D}";
//
// Die Zeile ist wortgleich mit `twna` Z. 9, wo der Port seit Abweichung
// Nr. 165 `▶NORDEN` schreibt. Jedes Aktionswort der Erkundungsschleife
// druckt OHNE eigenes `SYS5681` und haengt sich damit hinter das Dreieck:
//
//   122/124/126 UMDREHEN / RECHTS DREHEN / LINKS DREHEN
//   199         WIE BITTE..?
//   200         WARTEN...
//   210         VORWÄRTS
//   800         ENTZÜNDE
//   900         KLETTERN
//   4000        ZAUBERSPRUCH
//   5300        BENUTZE
//   5700        DU VERLÄSST
//   6000        SUCHEN
//
// Erst die Folgezeilen beginnen mit `SYS5681` -- Z. 212 `RUMMS!`, Z. 214/216
// die Tuerzeilen, Z. 220 das verbrauchte Licht. Beide Auflagen fuehren
// Z. 106-220 wortgleich; `twnp` (Burg Kroloc) ist die Gegenprobe und weicht
// in diesem Block nur in Z. 143/144 (kein `B`) und in den Konstanten der
// Z. 230/240 ab.
//
// Der Port druckte statt dessen ueber `IngameScreen.show_message()`, das die
// unterste Zeile ERSETZT -- und damit das Dreieck loeschte.
class TestDungeonInputCursor : public McpTestSuite {
    DDD_CLASS(TestDungeonInputCursor, McpTestSuite)
public:
    static constexpr Int NO_RANDOM_EVENT_DENOMINATOR = Int(1) << 30;
    static const String& CURSOR();

    Ref<GameStateData> _created_game_state;
    Ref<Node> _created_scene;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<Node> _prepare();
    void teardown() override;
    void _send_key(Ref<Node> ctrl, Int keycode);
    PackedStringArray _screen_lines(Ref<Node> ctrl);
    Int _find_prefix(PackedStringArray lines, String prefix);
    void test_a_step_forward_hangs_on_the_input_cursor();
    void test_a_turn_hangs_on_the_input_cursor();
    void test_the_wait_message_hangs_on_the_input_cursor();
    void test_an_unknown_key_hangs_on_the_input_cursor();
    void test_the_search_word_hangs_on_the_input_cursor();
    void test_the_torch_action_hangs_on_the_input_cursor();
    void test_the_spell_menu_splits_action_word_and_prompt();
    void test_the_use_prompt_splits_action_word_and_prompt();
    void test_the_follow_up_line_starts_a_new_line();
    void test_the_follow_up_line_keeps_its_colour();
    void test_embedded_line_breaks_are_still_split();
    void test_a_result_that_is_not_at_the_cursor_leaves_the_triangle_alone();
    void test_every_exploration_action_reports_at_the_cursor();
    void test_the_use_item_result_starts_a_new_line();
    void test_the_crypt_counterattack_only_result_starts_a_new_line();
    void test_the_crypt_wait_and_unknown_key_report_at_the_cursor();
    void test_the_search_draws_five_dots_onto_the_cursor_line();
    void test_the_dot_count_follows_the_constant();
    void test_no_input_is_taken_while_the_dots_are_running();
    void test_the_lock_opens_again_after_the_dots();
};

const String& TestDungeonInputCursor::CURSOR() {
    static const String value = IngameScreen::MOVEMENT_CURSOR;
    return value;
}

String TestDungeonInputCursor::suite_name() {
    return "dungeon_input_cursor"_s;
}

Ref<SceneTree> TestDungeonInputCursor::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestDungeonInputCursor::_game_state() {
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

// Wie in test_dungeon_equipment_change: `_ready()` ueberspringt
// `_load_and_start()` im Editor, deshalb explizit nachholen. Begegnungs- und
// Fallenwuerfel werden stillgelegt (siehe
// [[feedback_dungeon_suite_flake_in_full_run]]), und der Charakter wird satt
// und ungiftig gesetzt, damit sich keine Rundenkopfzeilen zwischen die
// geprueften Meldungen schieben ([[feedback_the_default_character_starves]]).
Ref<Node> TestDungeonInputCursor::_prepare() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    // CACHE_MODE_IGNORE_DEEP statt load(): sonst misst die Suite die
    // Vorgaengerfassung des Controllers (siehe
    // [[feedback_godot_editor_script_cache_staleness]]).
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
    _created_scene = scene;
    invoke(scene, "_load_and_start"_s);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260824);
    set_prop(scene, "_rng"_s, rng);
    Ref<DungeonMapData> map_data = prop(scene, "_map_data"_s).to<DungeonMapData>();
    map_data->encounter_chance_denominator = NO_RANDOM_EVENT_DENOMINATOR;
    map_data->trap_chance_denominator = NO_RANDOM_EVENT_DENOMINATOR;
    gs->character->food = 99;
    gs->character->poison_level = 0;
    gs->character->vitality = gs->character->vitality_max;
    return scene;
}

void TestDungeonInputCursor::teardown() {
    if (_created_scene != nullptr) {
        _created_scene->queue_free();
        _created_scene = nullptr;
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

void TestDungeonInputCursor::_send_key(Ref<Node> ctrl, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->physical_keycode = keycode;
    event->pressed = true;
    ctrl->_unhandled_input(event);
}

PackedStringArray TestDungeonInputCursor::_screen_lines(Ref<Node> ctrl) {
    Ref<DddBitmapLabel> label =
        cast<DddBitmapLabel>(invoke(prop(ctrl, "_ingame_screen"_s), "get_node"_s, "ContentRoot/MessageArea/MessageLabel"_s));
    return label->text.split("\n"_s);
}

// Sucht eine Zeile, die mit `prefix` beginnt -- waehrend auf eine Eingabe
// gewartet wird, haengt ein unsichtbares Cursor-Folgeglyph an der Zeile.
Int TestDungeonInputCursor::_find_prefix(PackedStringArray lines, String prefix) {
    for (Int i = 0, i_end = lines.size(); i < i_end; ++i) {
        if (lines[i].begins_with(prefix)) {
            return i;
        }
    }
    return -1;
}

// ----- Die Aktionswoerter haengen am Dreieck -----

// Z. 210 `PRINT"VORWÄRTS{13}"`.
void TestDungeonInputCursor::test_a_step_forward_hangs_on_the_input_cursor() {
    Ref<Node> ctrl = _prepare();
    _send_key(ctrl, KEY_UP);
    PackedStringArray lines = _screen_lines(ctrl);
    assert_true(_find_prefix(lines, CURSOR() + DungeonTurnProcessor::MSG_FORWARD) >= 0, "Z. 210 haengt am Cursor: %s"_s % array({lines}));
    assert_true(lines.find(DungeonTurnProcessor::MSG_FORWARD) < 0, "und steht NICHT auf einer eigenen Zeile"_s);
    teardown();
}

// Z. 124 `PRINT"RECHTS DREHEN{13}"`.
void TestDungeonInputCursor::test_a_turn_hangs_on_the_input_cursor() {
    Ref<Node> ctrl = _prepare();
    _send_key(ctrl, KEY_RIGHT);
    PackedStringArray lines = _screen_lines(ctrl);
    assert_true(
        _find_prefix(lines, CURSOR() + DungeonTurnProcessor::MSG_TURN_RIGHT) >= 0, "Z. 124 haengt am Cursor: %s"_s % array({lines}));
    teardown();
}

// Z. 130 `IFU$=" "GOTO200` -- die Leertaste nimmt denselben Weg wie der
// Leerlaufzaehler aus Z. 110 und druckt dieselbe Zeile 200.
void TestDungeonInputCursor::test_the_wait_message_hangs_on_the_input_cursor() {
    Ref<Node> ctrl = _prepare();
    _send_key(ctrl, KEY_SPACE);
    PackedStringArray lines = _screen_lines(ctrl);
    assert_true(_find_prefix(lines, CURSOR() + DungeonTurnProcessor::MSG_WAIT) >= 0, "Z. 200 haengt am Cursor: %s"_s % array({lines}));
    teardown();
}

// Z. 199 `PRINT"WIE BITTE..?{13}"`.
void TestDungeonInputCursor::test_an_unknown_key_hangs_on_the_input_cursor() {
    Ref<Node> ctrl = _prepare();
    _send_key(ctrl, KEY_X);
    PackedStringArray lines = _screen_lines(ctrl);
    assert_true(
        _find_prefix(lines, CURSOR() + DungeonTurnProcessor::MSG_UNKNOWN_COMMAND) >= 0, "Z. 199 haengt am Cursor: %s"_s % array({lines}));
    teardown();
}

// Z. 6000 `PRINT"SUCHEN";` -- ohne Zeilenwechsel.
void TestDungeonInputCursor::test_the_search_word_hangs_on_the_input_cursor() {
    Ref<Node> ctrl = _prepare();
    _send_key(ctrl, KEY_S);
    PackedStringArray lines = _screen_lines(ctrl);
    assert_true(_find_prefix(lines, CURSOR() + DungeonDoorService::MSG_SEARCHING) >= 0, "Z. 6000 haengt am Cursor: %s"_s % array({lines}));
    teardown();
}

// Z. 800 `PRINT"ENTZÜNDE ";` -- ebenfalls ohne `SYS5681`.
void TestDungeonInputCursor::test_the_torch_action_hangs_on_the_input_cursor() {
    Ref<Node> ctrl = _prepare();
    _send_key(ctrl, KEY_E);
    PackedStringArray lines = _screen_lines(ctrl);
    assert_true(_find_prefix(lines, CURSOR() + "ENTZÜNDE "_s) >= 0, "Z. 800 haengt am Cursor: %s"_s % array({lines}));
    teardown();
}

// Z. 4000 `PRINT"ZAUBERSPRUCH{13}":SYS5681:PRINT"{9E}-WELCHER? ..."` --
// beides in einem Aufruf, und trotzdem zwei verschiedene Zeilenarten. Das
// ist zugleich das bewegliche Pruefmass: ein Test nur auf "das Wort haengt
// am Cursor" waere auch dann gruen, wenn die Abfrage mit ihm verschmolze.
void TestDungeonInputCursor::test_the_spell_menu_splits_action_word_and_prompt() {
    Ref<Node> ctrl = _prepare();
    _send_key(ctrl, KEY_Z);
    PackedStringArray lines = _screen_lines(ctrl);
    Int word_index = _find_prefix(lines, CURSOR() + "ZAUBERSPRUCH"_s);
    assert_true(word_index >= 0, "Z. 4000 haengt am Cursor: %s"_s % array({lines}));
    Int prompt_index = _find_prefix(lines, "-WELCHER? "_s);
    assert_true(prompt_index >= 0, "die Abfrage steht auf ihrer eigenen Zeile: %s"_s % array({lines}));
    assert_true(prompt_index > word_index, "und zwar DARUNTER"_s);
    teardown();
}

// Z. 5300 `PRINT"BENUTZE{13}":SYS5681:PRINT"{9E}-WAS? ..."`. Burg Kroloc
// kennt die Taste in der Erkundung nicht (Z. 143/144), die Schatzhoehle
// schon.
void TestDungeonInputCursor::test_the_use_prompt_splits_action_word_and_prompt() {
    Ref<Node> ctrl = _prepare();
    _send_key(ctrl, KEY_B);
    PackedStringArray lines = _screen_lines(ctrl);
    Int word_index = _find_prefix(lines, CURSOR() + "BENUTZE"_s);
    assert_true(word_index >= 0, "Z. 5300 haengt am Cursor: %s"_s % array({lines}));
    Int prompt_index = _find_prefix(lines, "-WAS?"_s);
    assert_true(prompt_index > word_index, "die Abfrage steht darunter: %s"_s % array({lines}));
    teardown();
}

// ----- Die Folgezeilen bleiben eigene Zeilen -----

// Z. 212 beginnt mit `SYS5681`: `RUMMS!` steht UNTER dem Aktionswort, nicht
// dahinter. Direkt ueber die Anzeigekette geprueft, weil die Kachel vor dem
// Spieler von der Karte abhaengt.
void TestDungeonInputCursor::test_the_follow_up_line_starts_a_new_line() {
    Ref<Node> ctrl = _prepare();
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    TypedArray<String> messages = array_of<String>({DungeonTurnProcessor::MSG_FORWARD, DungeonMovementService::MSG_WALL});
    result->messages = messages;
    invoke(ctrl, "_show_turn_messages"_s, result);
    PackedStringArray lines = _screen_lines(ctrl);
    Int word_index = _find_prefix(lines, CURSOR() + DungeonTurnProcessor::MSG_FORWARD);
    assert_true(word_index >= 0, "Z. 210 haengt am Cursor: %s"_s % array({lines}));
    Int wall_index = lines.find(DungeonMovementService::MSG_WALL);
    assert_true(wall_index >= 0, "Z. 212 steht fuer sich: %s"_s % array({lines}));
    assert_true(wall_index > word_index, "und zwar darunter"_s);
    teardown();
}

// Und die Farbe reist mit: `append_new_lines()` faerbt die Folgezeile ueber
// dieselbe Tabelle wie frueher `show_message()` (Abweichung Nr. 179.1).
void TestDungeonInputCursor::test_the_follow_up_line_keeps_its_colour() {
    Ref<Node> ctrl = _prepare();
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    TypedArray<String> messages = array_of<String>({DungeonTurnProcessor::MSG_FORWARD, DungeonMovementService::MSG_WALL});
    result->messages = messages;
    invoke(ctrl, "_show_turn_messages"_s, result);
    Ref<DddBitmapLabel> label =
        cast<DddBitmapLabel>(invoke(prop(ctrl, "_ingame_screen"_s), "get_node"_s, "ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    Int wall_index = lines.find(DungeonMovementService::MSG_WALL);
    assert_true(wall_index >= 0);
    assert_eq(label->line_colors[wall_index], IngameScreen::BLOCKED_MESSAGE_COLOR(), "Z. 212 `{96}`"_s);
    teardown();
}

// Mehrzeilige Konstanten tragen ihre Original-PRINT-Grenzen als
// Zeilenwechsel INNERHALB eines Eintrags (Abweichung Nr. 103). Sie muessen
// dieselbe Zerlegung erfahren wie unter `show_message()`.
void TestDungeonInputCursor::test_embedded_line_breaks_are_still_split() {
    Ref<Node> ctrl = _prepare();
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    TypedArray<String> messages = array_of<String>({DungeonTurnProcessor::MSG_FORWARD, "ERSTE ZEILE\nZWEITE ZEILE"_s});
    result->messages = messages;
    invoke(ctrl, "_show_turn_messages"_s, result);
    PackedStringArray lines = _screen_lines(ctrl);
    assert_true(lines.find("ERSTE ZEILE"_s) >= 0, "%s"_s % array({lines}));
    assert_true(lines.find("ZWEITE ZEILE"_s) >= 0, "%s"_s % array({lines}));
    teardown();
}

// Ein Ergebnis, dessen Aktionswort BEREITS gedruckt ist, darf den Cursor
// nicht ueberschreiben -- es beginnt selbst mit `SYS5681`.
void TestDungeonInputCursor::test_a_result_that_is_not_at_the_cursor_leaves_the_triangle_alone() {
    Ref<Node> ctrl = _prepare();
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    result->first_message_at_cursor = false;
    TypedArray<String> messages = array_of<String>({"NICHT JETZT"_s});
    result->messages = messages;
    invoke(ctrl, "_show_turn_messages"_s, result);
    PackedStringArray lines = _screen_lines(ctrl);
    assert_true(lines.find("NICHT JETZT"_s) >= 0, "%s"_s % array({lines}));
    assert_true(_find_prefix(lines, CURSOR()) >= 0, "das Dreieck der Zeile 5310 bleibt stehen: %s"_s % array({lines}));
    teardown();
}

// ----- Welche Ergebnisse am Cursor haengen (Regelebene) -----

// Der Regelfall: jedes Ergebnis der Erkundungsschleife haengt am Cursor.
void TestDungeonInputCursor::test_every_exploration_action_reports_at_the_cursor() {
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<DungeonTurnResult> result = processor->process_action(nullptr, nullptr, nullptr, DungeonTurnProcessor::Action::WAIT, nullptr);
    assert_true(result->first_message_at_cursor, "Vorgabe ist die Cursorzeile"_s);
}

// Z. 5300 druckt `BENUTZE` schon beim Oeffnen der Abfrage; das Ergebnis
// kommt erst nach dem vierten Buchstaben aus Z. 5340-5360, und alle drei
// Zweige beginnen mit `SYS5681`.
void TestDungeonInputCursor::test_the_use_item_result_starts_a_new_line() {
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<DungeonTurnResult> result = processor->process_use_item(nullptr, nullptr, nullptr, nullptr, "DRAC"_s, nullptr);
    assert_false(result->first_message_at_cursor, "Z. 5340-5360 beginnen mit SYS5681, das Aktionswort steht laengst"_s);
}

// Z. 5627/5628 (`W`/`I` in der Gruft) kehren mit `GOTO5631` zurueck, und
// Z. 5631 beginnt mit `SYS5681` -- der Gegenangriff des Grafen steht unter
// den Zeilen, die das Untermenue selbst gedruckt hat.
void TestDungeonInputCursor::test_the_crypt_counterattack_only_result_starts_a_new_line() {
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<CharacterData> character = make<CharacterData>();
    character->vitality = 100;
    character->vitality_max = 100;
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260824);
    Ref<DungeonTurnResult> result = processor->process_crypt_counterattack_only(character, rng);
    assert_false(result->first_message_at_cursor, "Z. 5631 beginnt mit SYS5681"_s);
}

// Gegenprobe in derselben Schleife: Z. 5621 (`WARTEN...`) und Z. 5630
// (`WIE BITTE...?`) drucken ohne `SYS5681` und haengen am Cursor der
// Z. 5620.
void TestDungeonInputCursor::test_the_crypt_wait_and_unknown_key_report_at_the_cursor() {
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<CharacterData> character = make<CharacterData>();
    character->vitality = 100;
    character->vitality_max = 100;
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260824);
    assert_true(processor->process_crypt_wait(character, rng)->first_message_at_cursor, "Z. 5621"_s);
    rng->set_seed(20260824);
    assert_true(processor->process_crypt_unknown_command(character, rng)->first_message_at_cursor, "Z. 5630"_s);
}

// ----- Die fuenf Suchpunkte (Abweichung Nr. 239) -----

// Z. 6000 `FORI=0TO4:PRINT".";` haengt FUENF Punkte an dasselbe "SUCHEN" --
// an dieselbe Zeile, nicht an eine neue. Mit `search_dot_delay_seconds = 0`
// laeuft die Anzeige synchron durch, der Test verbraucht also keine Zeit.
void TestDungeonInputCursor::test_the_search_draws_five_dots_onto_the_cursor_line() {
    Ref<Node> ctrl = _prepare();
    set_prop(ctrl, "search_dot_delay_seconds"_s, 0.0);
    _send_key(ctrl, KEY_S);
    PackedStringArray lines = _screen_lines(ctrl);
    Int index = _find_prefix(lines, CURSOR() + DungeonDoorService::MSG_SEARCHING);
    assert_true(index >= 0, "Z. 6000 haengt am Cursor: %s"_s % array({lines}));
    assert_true(lines[index].begins_with(CURSOR() + "SUCHEN....."_s), "fuenf Punkte auf derselben Zeile, war '%s'"_s % lines[index]);
    teardown();
}

// Bewegliches Pruefmass: die Punktzahl kommt aus der Konstante, nicht aus
// einer im Test wiederholten Fuenf. Wer SEARCH_DOT_COUNT aendert, sieht es
// hier -- und wer die Punkte wieder fest in den Text schreibt, ebenfalls.
void TestDungeonInputCursor::test_the_dot_count_follows_the_constant() {
    Ref<Node> ctrl = _prepare();
    set_prop(ctrl, "search_dot_delay_seconds"_s, 0.0);
    _send_key(ctrl, KEY_S);
    PackedStringArray lines = _screen_lines(ctrl);
    Int index = _find_prefix(lines, CURSOR() + DungeonDoorService::MSG_SEARCHING);
    assert_true(index >= 0);
    Int dots = lines[index].count("."_s);
    assert_eq(dots, DungeonDoorService::SEARCH_DOT_COUNT);
    teardown();
}

// Z. 6000 laeuft ohne `GETU$` -- waehrend der Punkte nimmt das Original
// keine Taste an. Der Port sperrt dafuer `_is_searching`, wie die Stadt.
// Geprueft mit laufender Wartezeit: die Sperre steht, solange die Punkte
// noch nicht alle gemalt sind.
void TestDungeonInputCursor::test_no_input_is_taken_while_the_dots_are_running() {
    Ref<Node> ctrl = _prepare();
    set_prop(ctrl, "search_dot_delay_seconds"_s, 10.0);
    _send_key(ctrl, KEY_S);
    assert_true(prop(ctrl, "_is_searching"_s).to<bool>(), "waehrend der Punkte ist die Eingabe gesperrt"_s);
    // Ein Schritt nach vorn darf jetzt nicht durchkommen.
    PackedStringArray before = _screen_lines(ctrl);
    _send_key(ctrl, KEY_UP);
    PackedStringArray after = _screen_lines(ctrl);
    assert_eq(
        _find_prefix(after, CURSOR() + DungeonTurnProcessor::MSG_FORWARD),
        _find_prefix(before, CURSOR() + DungeonTurnProcessor::MSG_FORWARD), "die Taste faellt ersatzlos weg: %s"_s % array({after}));
    teardown();
}

// Und danach ist sie wieder offen -- sonst haette ein Suchzug den Dungeon
// dauerhaft blockiert.
void TestDungeonInputCursor::test_the_lock_opens_again_after_the_dots() {
    Ref<Node> ctrl = _prepare();
    set_prop(ctrl, "search_dot_delay_seconds"_s, 0.0);
    _send_key(ctrl, KEY_S);
    assert_false(prop(ctrl, "_is_searching"_s).to<bool>(), "nach den Punkten ist die Sperre offen"_s);
    teardown();
}

static const ClassBinder<TestDungeonInputCursor> binder_TestDungeonInputCursor(
    "TestDungeonInputCursor", "res://tests/test_dungeon_input_cursor.gd", [](ClassInfo& c) {
        c.test("test_a_step_forward_hangs_on_the_input_cursor", &TestDungeonInputCursor::test_a_step_forward_hangs_on_the_input_cursor);
        c.test("test_a_turn_hangs_on_the_input_cursor", &TestDungeonInputCursor::test_a_turn_hangs_on_the_input_cursor);
        c.test("test_the_wait_message_hangs_on_the_input_cursor", &TestDungeonInputCursor::test_the_wait_message_hangs_on_the_input_cursor);
        c.test("test_an_unknown_key_hangs_on_the_input_cursor", &TestDungeonInputCursor::test_an_unknown_key_hangs_on_the_input_cursor);
        c.test("test_the_search_word_hangs_on_the_input_cursor", &TestDungeonInputCursor::test_the_search_word_hangs_on_the_input_cursor);
        c.test("test_the_torch_action_hangs_on_the_input_cursor", &TestDungeonInputCursor::test_the_torch_action_hangs_on_the_input_cursor);
        c.test(
            "test_the_spell_menu_splits_action_word_and_prompt",
            &TestDungeonInputCursor::test_the_spell_menu_splits_action_word_and_prompt);
        c.test(
            "test_the_use_prompt_splits_action_word_and_prompt",
            &TestDungeonInputCursor::test_the_use_prompt_splits_action_word_and_prompt);
        c.test("test_the_follow_up_line_starts_a_new_line", &TestDungeonInputCursor::test_the_follow_up_line_starts_a_new_line);
        c.test("test_the_follow_up_line_keeps_its_colour", &TestDungeonInputCursor::test_the_follow_up_line_keeps_its_colour);
        c.test("test_embedded_line_breaks_are_still_split", &TestDungeonInputCursor::test_embedded_line_breaks_are_still_split);
        c.test(
            "test_a_result_that_is_not_at_the_cursor_leaves_the_triangle_alone",
            &TestDungeonInputCursor::test_a_result_that_is_not_at_the_cursor_leaves_the_triangle_alone);
        c.test(
            "test_every_exploration_action_reports_at_the_cursor",
            &TestDungeonInputCursor::test_every_exploration_action_reports_at_the_cursor);
        c.test("test_the_use_item_result_starts_a_new_line", &TestDungeonInputCursor::test_the_use_item_result_starts_a_new_line);
        c.test(
            "test_the_crypt_counterattack_only_result_starts_a_new_line",
            &TestDungeonInputCursor::test_the_crypt_counterattack_only_result_starts_a_new_line);
        c.test(
            "test_the_crypt_wait_and_unknown_key_report_at_the_cursor",
            &TestDungeonInputCursor::test_the_crypt_wait_and_unknown_key_report_at_the_cursor);
        c.test(
            "test_the_search_draws_five_dots_onto_the_cursor_line",
            &TestDungeonInputCursor::test_the_search_draws_five_dots_onto_the_cursor_line);
        c.test("test_the_dot_count_follows_the_constant", &TestDungeonInputCursor::test_the_dot_count_follows_the_constant);
        c.test(
            "test_no_input_is_taken_while_the_dots_are_running",
            &TestDungeonInputCursor::test_no_input_is_taken_while_the_dots_are_running);
        c.test("test_the_lock_opens_again_after_the_dots", &TestDungeonInputCursor::test_the_lock_opens_again_after_the_dots);
    });

}  // namespace ddd
