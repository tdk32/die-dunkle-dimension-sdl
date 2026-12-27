// Uebersetzt aus tests/test_world_save_prompt.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/map/world_map_view.h"
#include "game/map/world_player.h"
#include "game/savegame/save_game_repository.h"
#include "game/savegame/save_load_controller.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"
#include "game/world/turn_counter_state.h"

namespace ddd {

// Prueft den Speicherdialog der Weltkarte (`ddd.twna.prg` Z. 460-465, siehe
// docs/save_load_ui_integration.md). Reine Verdrahtungs- und Ablauftests --
// das Schreiben selbst pruefen die save_game_*-Suiten.
class TestWorldSavePrompt : public McpTestSuite {
    DDD_CLASS(TestWorldSavePrompt, McpTestSuite)
public:
    // Eigenes Verzeichnis, damit die Ziffertests nicht in `user://savegames`
    // schreiben -- siehe den Kommentar in `_load_world_scene()`.
    inline static const String TEST_SAVE_DIR = "user://savegames_world_prompt_test"_s;

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup_created_state();
    Ref<WorldMapView> _load_world_scene();
    void _press_key(Ref<WorldMapView> scene, Int keycode);
    String _message_text(Ref<WorldMapView> scene);
    PackedStringArray _message_lines(Ref<WorldMapView> scene);
    void test_q_shows_the_prompt_with_the_turn_count();
    void test_q_alone_does_not_write_anything_yet();
    void test_any_other_key_leaves_the_prompt_open();
    void test_a_digit_writes_the_save_and_reports_the_slot();
    void test_the_prompt_asks_for_a_number_from_zero_to_nine();
    void test_slot_zero_and_nine_are_both_valid();
    void test_saving_draws_a_turn();
    void test_blocked_context_shows_no_prompt();
    void test_save_blocked_message_is_pre_broken_at_the_window_width();
    void test_the_unbroken_variant_is_cut_apart_by_the_window();
    PackedStringArray _raw_message_lines(Ref<WorldMapView> scene);
    void test_the_headline_hangs_on_the_cursor_line();
    void test_one_blank_line_before_the_slot_question();
    void test_the_digit_replaces_the_waiting_cursor();
};

String TestWorldSavePrompt::suite_name() {
    return "world_save_prompt"_s;
}

Ref<SceneTree> TestWorldSavePrompt::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestWorldSavePrompt::_game_state() {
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

Ref<GameStateData> TestWorldSavePrompt::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    state->begin_new_game();
    // Der Rundenkopf am Ende des Dialogs (Z. 465 `GOTO4`) wuerfelt Gift und
    // Hunger. Beide Zweige verlassen ihre Pruefung VOR dem Wurf, wenn
    // poison_level 0 und food > 0 ist -- so haengt keine Meldung im Fenster,
    // die mit dem Speichern nichts zu tun hat (siehe
    // [[feedback_the_default_character_starves]]).
    state->character->poison_level = 0;
    state->character->food = 99;
    state->player_map_position = Vector2i(65, 89);
    return state;
}

void TestWorldSavePrompt::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

// CACHE_MODE_IGNORE_DEEP: der Editor haelt das Skript einer einmal
// instanzierten Szene sonst ueber die ganze Sitzung fest, und die Suite
// misst die Vorgaengerfassung. Am 2026-08-19 aufgefallen -- die Umstellung
// der Speicherabfrage von RETURN auf eine Ziffer lief hier gruen durch,
// obwohl die Tests noch RETURN drueckten.
Ref<WorldMapView> TestWorldSavePrompt::_load_world_scene() {
    Ref<PackedScene> packed_scene =
        cast<PackedScene>(ResourceLoader::load("res://scenes/map/world_map.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    Ref<WorldMapView> scene = cast<WorldMapView>(packed_scene->instantiate());
    assert_true(scene != nullptr, "world_map.tscn hat kein WorldMapView-Skript"_s);
    // **Die Suite schrieb bis 2026-09-12 in die ECHTEN Speicherfaecher.**
    // `WorldMapView` erzeugt seinen `SaveLoadController` als Feldwert, und
    // dessen Repository zeigt auf `user://savegames` -- die vier Tests, die
    // eine Ziffer druecken, ueberschrieben damit bei JEDEM Testlauf die
    // Faecher 0, 3, 7 und 9 des Auftraggebers (am 2026-09-12 an den
    // Zeitstempeln der Dateien aufgefallen). Der Ersatz steht hier, weil
    // alle Tests der Suite ihre Szene durch diesen Helfer holen.
    scene->_save_load_controller->repository = make<SaveGameRepository>(TEST_SAVE_DIR);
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

void TestWorldSavePrompt::_press_key(Ref<WorldMapView> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

// Zeilenumbrueche raus -- nur fuer Fragen, bei denen die Aufteilung egal ist.
// **Vorsicht** (Abweichung Nr. 133): genau diese Vereinfachung hat die
// kaputte Aufteilung von `SPEICHERN HIER NICHT MOEGLICH.` jahrelang
// verdeckt. Der Text war ein einziges 30-Zeichen-Stueck, das
// `IngameScreen._wrap_to_width()` zeichenweise zu `SPEICHERN HIER N` /
// `ICHT MOEGLICH.` zerschnitt -- und dieser Helfer klebte die beiden Haelften
// wieder zusammen, bevor der Test hinsah. Wer die AUFTEILUNG pruefen will,
// nimmt `_message_lines()`.
String TestWorldSavePrompt::_message_text(Ref<WorldMapView> scene) {
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    return label->text.replace("\n"_s, ""_s);
}

// Die Bildschirmzeilen des Meldungsfensters, ohne leere Zeilen -- das
// Gegenstueck zu _message_text() fuer Fragen nach der Aufteilung.
PackedStringArray TestWorldSavePrompt::_message_lines(Ref<WorldMapView> scene) {
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines;
    for (String line : label->text.split("\n"_s)) {
        if (!line.strip_edges().is_empty()) {
            lines.append(line);
        }
    }
    return lines;
}

// Z. 460: Kopfzeile, Zugzahl, eine Leerzeile (Nr. 307b), Aufforderung. Die
// Aufforderung ist seit dem 2026-08-19 die Platzabfrage der G64 statt des
// RETURN-Wartepunkts unserer Auflage.
void TestWorldSavePrompt::test_q_shows_the_prompt_with_the_turn_count() {
    Ref<GameStateData> state = _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    // Nr. 79.4: das Laden zaehlt selbst einen Zug (twna Z. 3 faellt auf Z. 4
    // durch). Der Zaehler gehoert deshalb hinter den Aufbau -- geprueft wird
    // hier die ANZEIGE des Standes, nicht der Eintrittszug.
    state->turn_counter_state->set_turns(128);
    _press_key(scene, KEY_Q);
    String text = _message_text(scene);
    assert_contains(text, "ABSPEICHERN"_s);
    assert_contains(text, "BISHER 128"_s);
    assert_contains(text, "ZÜGE GESPIELT."_s);
    assert_contains(text, WorldMapView::SAVE_PROMPT_SLOT_QUESTION);
    assert_contains(text, WorldMapView::SAVE_PROMPT_SLOT_RANGE);
    scene->queue_free();
    _cleanup_created_state();
}

// Z. 461 wartet, BEVOR geschrieben wird -- die Taste allein speichert nicht.
void TestWorldSavePrompt::test_q_alone_does_not_write_anything_yet() {
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_Q);
    assert_eq(scene->_save_load_controller->last_save_time, ""_s, "vor dem RETURN darf nichts geschrieben sein"_s);
    assert_true(scene->_awaiting_save_confirmation);
    scene->queue_free();
    _cleanup_created_state();
}

// Z. 461 `IFU$<>CHR$(13)GOTO461`: jede andere Taste laesst den Dialog stehen.
// Insbesondere zieht sie keinen Zug und bewegt den Spieler nicht.
void TestWorldSavePrompt::test_any_other_key_leaves_the_prompt_open() {
    Ref<GameStateData> state = _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_Q);
    Vector2i position_before = scene->get_player()->map_position;
    Int turns_before = state->turn_counter_state->turns;
    _press_key(scene, KEY_X);
    _press_key(scene, KEY_UP);
    _press_key(scene, KEY_SPACE);
    assert_true(scene->_awaiting_save_confirmation, "nur eine Ziffer beendet die Abfrage"_s);
    assert_eq(scene->get_player()->map_position, position_before);
    assert_eq(state->turn_counter_state->turns, turns_before, "kein Zug waehrend der Abfrage"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// G64 Z. 613-615: eine Ziffer waehlt den Platz, schreibt und meldet
//
//   614 SYS5681:SYS5681:PRINT"   SPEICHERE":SYS5681:PRINT"  SPIEL NR. "U$
//
// **KORRIGIERT 2026-08-26 (Nr. 194).** Hier stand
// `assert_contains(text, "OK, SPEICHERE...")` -- der Text UNSERER
// Auflage (Z. 462). Der Test hat den Fehler mitgemacht und damit
// bestaetigt, waehrend sein eigener Kommentar "G64 Z. 613-615" sagte.
// Jetzt werden beide Zeilen WORTGENAU geprueft, mit ihrer Einrueckung.
void TestWorldSavePrompt::test_a_digit_writes_the_save_and_reports_the_slot() {
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_Q);
    _press_key(scene, KEY_7);
    assert_false(scene->_awaiting_save_confirmation);
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    Int save_index = lines.find(WorldMapView::SAVE_IN_PROGRESS_MESSAGE);
    assert_true(save_index >= 0, "Z. 614 druckt \"   SPEICHERE\" mit drei fuehrenden Leerzeichen: %s"_s % array({lines}));
    assert_eq(lines[save_index + 1], "  SPIEL NR. 7"_s, "und darunter die Nummer, zwei Leerzeichen eingerueckt"_s);
    // `SYS5681:SYS5681` vor Z. 614 -- eine Leerzeile.
    assert_eq(lines[save_index - 1], ""_s, "vor der Meldung steht eine Leerzeile"_s);
    // Der Text unserer Auflage darf NICHT mehr erscheinen.
    assert_true(_message_text(scene).find("OK, SPEICHERE"_s) < 0, "Z. 462 ist die Zeile der Referenzauflage, nicht der G64"_s);
    assert_eq(scene->_save_load_controller->current_slot_id, 7);
    assert_true(scene->_save_load_controller->last_save_time != ""_s, "nach der Ziffer muss geschrieben sein"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Die Abfrage nennt den Bereich -- G64 Z. 612.
void TestWorldSavePrompt::test_the_prompt_asks_for_a_number_from_zero_to_nine() {
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_Q);
    String text = _message_text(scene);
    assert_contains(text, WorldMapView::SAVE_PROMPT_SLOT_QUESTION);
    assert_contains(text, WorldMapView::SAVE_PROMPT_SLOT_RANGE);
    scene->queue_free();
    _cleanup_created_state();
}

// Beide Randziffern muessen gehen -- 0 ist ein gueltiger Platz, kein
// "nicht gesetzt".
void TestWorldSavePrompt::test_slot_zero_and_nine_are_both_valid() {
    for (Int digit : array_of<Int>({0, 9})) {
        _reset_state();
        Ref<WorldMapView> scene = _load_world_scene();
        _press_key(scene, KEY_Q);
        _press_key(scene, KEY_0 + digit);
        assert_false(scene->_awaiting_save_confirmation, "Ziffer %d muss zaehlen"_s % digit);
        assert_eq(scene->_save_load_controller->current_slot_id, digit);
        scene->queue_free();
        _cleanup_created_state();
    }
}

// Z. 465 `PRINT" ":GOTO4` -- das Sprungziel IST der Zug (Nr. 68/69).
void TestWorldSavePrompt::test_saving_draws_a_turn() {
    Ref<GameStateData> state = _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    Int turns_before = state->turn_counter_state->turns;
    _press_key(scene, KEY_Q);
    _press_key(scene, KEY_3);
    assert_eq(state->turn_counter_state->turns, turns_before + 1, "GOTO4 laeuft durch den Rundenkopf"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Die Sperren aus docs/save_load_ui_integration.md gelten unveraendert --
// dort erscheint gar kein Dialog.
void TestWorldSavePrompt::test_blocked_context_shows_no_prompt() {
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    scene->_player_is_dead = true;
    _press_key(scene, KEY_Q);
    assert_false(scene->_awaiting_save_confirmation);
    assert_contains(_message_text(scene), "SPEICHERN HIERNICHT MÖGLICH."_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Abweichung Nr. 133. Die Sperrmeldung ist eine Porterfindung -- das
// Original kennt sie nicht (Grep ueber alle achtzehn Treiber: `MÖGLICH`
// nur in `twnc` Z. 2016 und `twnj` Z. 4021, beide in Stadtgespraechen).
// Gerade deshalb muss sie sich an die Regel des Fensters halten, die fuer
// jede Meldung gilt: **der Port bricht selbst vor, das Fenster bricht nur
// noch als Notnagel** -- zeichenweise und ohne Ruecksicht auf Wortgrenzen
// (siehe `IngameScreen._wrap_to_width()`).
//
// Geprueft wird die REGEL, nicht der Wortlaut: die Meldung erscheint genau
// in den Zeilen, die sie selbst vorgibt -- der Notumbruch des Fensters
// greift gar nicht erst ein.
void TestWorldSavePrompt::test_save_blocked_message_is_pre_broken_at_the_window_width() {
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    scene->_player_is_dead = true;
    _press_key(scene, KEY_Q);
    PackedStringArray declared = WorldMapView::SAVE_BLOCKED_MESSAGE.split("\n"_s);
    PackedStringArray lines = _message_lines(scene);
    Int start = lines.find(declared[0]);
    assert_true(start >= 0, "erste vorgegebene Zeile steht unveraendert im Fenster"_s);
    for (Int index = 0, index_end = declared.size(); index < index_end; ++index) {
        assert_eq(lines[start + index], declared[index], "Zeile %d unveraendert uebernommen"_s % index);
        assert_true(
            declared[index].length() <= IngameScreen::MESSAGE_LOG_LINE_WIDTH,
            "Zeile ueber Fensterbreite: '%s' (%d Zeichen)"_s % array({declared[index], declared[index].length()}));
    }
    assert_false(WorldMapView::SAVE_BLOCKED_MESSAGE.contains("MOEGLICH"_s), "kein ASCII-Ersatz fuer Ö (Nr. 106/131)"_s);
    // Die zweite Porterfindung desselben Dialogs -- sie laesst sich nicht so
    // bequem ausloesen (sie braucht ein fehlgeschlagenes Schreiben), gilt
    // aber derselben Regel.
    for (String line : WorldMapView::SAVE_FAILED_MESSAGE.split("\n"_s)) {
        assert_true(
            line.length() <= IngameScreen::MESSAGE_LOG_LINE_WIDTH,
            "Fehlermeldung ueber Fensterbreite: '%s' (%d Zeichen)"_s % array({line, line.length()}));
    }
    scene->queue_free();
    _cleanup_created_state();
}

// Das bewegliche Pruefmass zum Test darueber. Ohne diesen Gegenfall waere
// die Pruefung oben auch dann gruen, wenn `_wrap_to_width()` gar nichts
// taete: derselbe Satz OHNE eigenen Umbruch muss vom Fenster zerschnitten
// werden, und zwar mitten im Wort.
void TestWorldSavePrompt::test_the_unbroken_variant_is_cut_apart_by_the_window() {
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    String unbroken = WorldMapView::SAVE_BLOCKED_MESSAGE.replace("\n"_s, " "_s);
    screen->show_message(unbroken);
    PackedStringArray lines = _message_lines(scene);
    Int start = lines.find("SPEICHERN HIER N"_s);
    assert_true(start >= 0, "zeichenweise abgeschnitten, nicht am Wort"_s);
    assert_eq(lines[start + 1], "ICHT MÖGLICH."_s, "der Rest des zerschnittenen Wortes"_s);
    assert_eq(lines.find(unbroken), -1, "der Satz steht nirgends am Stueck"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Die Bildschirmzeilen des Meldungsfensters MIT den leeren -- fuer Fragen
// nach Leerzeilen und nach dem Cursor (Nr. 307, 92. Sitzung).
PackedStringArray TestWorldSavePrompt::_raw_message_lines(Ref<WorldMapView> scene) {
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    return label->text.split("\n"_s);
}

// Nr. 307a, am Original (G64) gemessen: vor Z. 460 steht kein `SYS5681`,
// die Kopfzeile haengt an der Cursorzeile -- `▶ABSPEICHERN`, wie
// `▶WARTEN...` darueber.
void TestWorldSavePrompt::test_the_headline_hangs_on_the_cursor_line() {
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_Q);
    PackedStringArray lines = _raw_message_lines(scene);
    assert_true(
        lines.has(IngameScreen::MOVEMENT_CURSOR + WorldMapView::SAVE_PROMPT_HEADLINE),
        "Kopfzeile an der Cursorzeile erwartet, war: %s"_s % array({lines}));
    scene->queue_free();
    _cleanup_created_state();
}

// Nr. 307b, am Original gemessen: G64 Z. 610
// `PRINT"ZÜGE GESPIELT.":SYS5681:SYS5681:PRINT…` -- EINE Leerzeile, dann
// die Aufforderung (die drei Diskettenzeilen entfallen im Port).
void TestWorldSavePrompt::test_one_blank_line_before_the_slot_question() {
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_Q);
    PackedStringArray lines = _raw_message_lines(scene);
    Int at = lines.find(WorldMapView::SAVE_PROMPT_TURNS_SUFFIX);
    assert_true(at >= 0, "ZÜGE GESPIELT. fehlt, war: %s"_s % array({lines}));
    assert_eq(
        lines.slice(at, at + 3),
        PackedStringArray::of({WorldMapView::SAVE_PROMPT_TURNS_SUFFIX, ""_s, WorldMapView::SAVE_PROMPT_SLOT_QUESTION}),
        "eine Leerzeile, war: %s"_s % array({lines}));
    scene->queue_free();
    _cleanup_created_state();
}

// Nr. 307c, am Original gemessen: `VON 0 BIS 9` / leer / `   SPEICHERE` /
// `  SPIEL NR. 7`. Das Original hat unter der Abfrage keinen Cursor; der
// des Ports muss deshalb in der Leerzeile aufgehen, statt verwaist
// darueber stehen zu bleiben.
void TestWorldSavePrompt::test_the_digit_replaces_the_waiting_cursor() {
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_Q);
    _press_key(scene, KEY_7);
    PackedStringArray lines = _raw_message_lines(scene);
    Int at = lines.find(WorldMapView::SAVE_PROMPT_SLOT_RANGE);
    assert_true(at >= 0, "VON 0 BIS 9 fehlt, war: %s"_s % array({lines}));
    assert_eq(
        lines.slice(at, at + 4),
        PackedStringArray::of(
            {WorldMapView::SAVE_PROMPT_SLOT_RANGE, ""_s, WorldMapView::SAVE_IN_PROGRESS_MESSAGE,
             WorldMapView::SAVE_SLOT_MESSAGE_PREFIX + "7"_s}),
        "kein verwaister Cursor, war: %s"_s % array({lines}));
    scene->queue_free();
    _cleanup_created_state();
}

static const ClassBinder<TestWorldSavePrompt> binder_TestWorldSavePrompt(
    "TestWorldSavePrompt", "res://tests/test_world_save_prompt.gd", [](ClassInfo& c) {
        c.test("test_q_shows_the_prompt_with_the_turn_count", &TestWorldSavePrompt::test_q_shows_the_prompt_with_the_turn_count);
        c.test("test_q_alone_does_not_write_anything_yet", &TestWorldSavePrompt::test_q_alone_does_not_write_anything_yet);
        c.test("test_any_other_key_leaves_the_prompt_open", &TestWorldSavePrompt::test_any_other_key_leaves_the_prompt_open);
        c.test(
            "test_a_digit_writes_the_save_and_reports_the_slot", &TestWorldSavePrompt::test_a_digit_writes_the_save_and_reports_the_slot);
        c.test(
            "test_the_prompt_asks_for_a_number_from_zero_to_nine",
            &TestWorldSavePrompt::test_the_prompt_asks_for_a_number_from_zero_to_nine);
        c.test("test_slot_zero_and_nine_are_both_valid", &TestWorldSavePrompt::test_slot_zero_and_nine_are_both_valid);
        c.test("test_saving_draws_a_turn", &TestWorldSavePrompt::test_saving_draws_a_turn);
        c.test("test_blocked_context_shows_no_prompt", &TestWorldSavePrompt::test_blocked_context_shows_no_prompt);
        c.test(
            "test_save_blocked_message_is_pre_broken_at_the_window_width",
            &TestWorldSavePrompt::test_save_blocked_message_is_pre_broken_at_the_window_width);
        c.test(
            "test_the_unbroken_variant_is_cut_apart_by_the_window",
            &TestWorldSavePrompt::test_the_unbroken_variant_is_cut_apart_by_the_window);
        c.test("test_the_headline_hangs_on_the_cursor_line", &TestWorldSavePrompt::test_the_headline_hangs_on_the_cursor_line);
        c.test("test_one_blank_line_before_the_slot_question", &TestWorldSavePrompt::test_one_blank_line_before_the_slot_question);
        c.test("test_the_digit_replaces_the_waiting_cursor", &TestWorldSavePrompt::test_the_digit_replaces_the_waiting_cursor);
    });

}  // namespace ddd
