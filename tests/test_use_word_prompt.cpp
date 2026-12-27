// Uebersetzt aus tests/test_use_word_prompt.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_renderer.h"
#include "game/dungeon3d/dungeon_3d_controller.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/locations/skull_keep_controller.h"
#include "game/locations/skull_keep_crystal_conversation.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Abweichung Nr. 183 -- die vier Buchstaben des BENUTZE-Wortes.
//
// Das Original schreibt jeden getippten Buchstaben mit. Beide Umsetzungen
// des Befehls tun dasselbe, aber NICHT gleich:
//
//   twnm/twnp (Ego-3D-Dungeons)
//   5300 PRINT"BENUTZE{13}":SYS5681:PRINT"{9E}-WAS? {05}";:N$="":J=0
//   5310 PRINT"{C7}{9D}";
//   5320 GETU$:IFU$<"A"ORU$>"Z"GOTO5320
//   5330 PRINTU$;:N$=N$+U$:J=J+1:IFJ<4GOTO5310
//
//   twnq (Schaedelfeste)
//   2000 PRINT"BENUTZE {9E}- WAS?{13}{05}":SYS5681:K=0:A$=""
//   2010 PRINT"{C7}{9D}";
//   2020 GETU$:IFU$<"A"ORU$>"Ü"GOTO2020
//   2030 PRINTU$;:A$=A$+U$:K=K+1:IFK<4GOTO2010
//   2040 IFA$="KRIS"THENPRINT"TALLSPLITTER{13}":GOTO2100
//
// Der Unterschied steckt im Semikolon: Z. 5300 laesst die Aufforderung
// stehen, die Buchstaben wachsen also HINTER ihr (`-WAS? D`, `-WAS? DR`,
// ...). Z. 2000 endet ohne Semikolon und mit `SYS5681`, die Buchstaben
// stehen dort eine Zeile TIEFER ab Spalte 0 -- weshalb Z. 2040 aus dem
// getippten `KRIS` ein `KRISTALLSPLITTER` machen kann, das genau die
// 16 Zeichen des Textfensters fuellt.
//
// Diese Suite prueft BEIDE Orte, weil Nr. 183 ausdruecklich ein Fall von
// [[feedback_two_implementations_of_one_original_rule_drift_apart]] ist:
// wer nur einen nachzieht, baut die Drift ein, die der Eintrag beschreibt.
class TestUseWordPrompt : public McpTestSuite {
    DDD_CLASS(TestUseWordPrompt, McpTestSuite)
public:
    static constexpr Int NO_RANDOM_EVENT_DENOMINATOR = Int(1) << 30;
    static const String& CURSOR();
    inline static const String DUNGEON_SCENE_PATH = "res://scenes/dungeon3d/schatzhoehle.tscn"_s;
    inline static const String KEEP_SCENE_PATH = "res://scenes/locations/skull_keep.tscn"_s;

    Ref<GameStateData> _created_game_state;
    TypedArray<Ref<Node>> _created_nodes;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    void teardown() override;
    Ref<Node> _track(Ref<Node> node);
    Ref<Node> _dungeon();
    Ref<SkullKeepController> _keep();
    Ref<IngameScreen> _screen();
    void _send_physical_key(Ref<Node> ctrl, Int keycode);
    void _send_typed_key(Ref<Node> ctrl, String letter);
    Ref<DddBitmapLabel> _label(Ref<IngameScreen> screen);
    PackedStringArray _lines(Ref<IngameScreen> screen);
    String _plain(String line);
    Int _index_of(Ref<IngameScreen> screen, String text);
    void test_the_dungeon_prompt_keeps_the_trailing_space();
    void test_the_dungeon_prompt_is_yellow_and_the_answer_white();
    void test_every_typed_letter_shows_up_at_once_in_the_dungeon();
    void test_the_dungeon_line_stays_the_input_line_while_typing();
    void test_the_keep_action_word_hangs_on_the_cursor();
    void test_the_two_originals_word_their_prompt_differently();
    void test_every_typed_letter_shows_up_at_once_in_the_keep();
    void test_the_keep_completes_the_typed_word_in_the_same_line();
    void test_the_keep_completes_the_short_word_too();
};

const String& TestUseWordPrompt::CURSOR() {
    static const String value = IngameScreen::MOVEMENT_CURSOR;
    return value;
}

String TestUseWordPrompt::suite_name() {
    return "use_word_prompt"_s;
}

Ref<SceneTree> TestUseWordPrompt::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestUseWordPrompt::_game_state() {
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

void TestUseWordPrompt::teardown() {
    for (Ref<Node> node : _created_nodes) {
        if (is_instance_valid(node)) {
            node->queue_free();
        }
    }
    _created_nodes.clear();
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<Node> TestUseWordPrompt::_track(Ref<Node> node) {
    _created_nodes.append(node);
    return node;
}

// Wie in test_dungeon_input_cursor: `_ready()` ueberspringt `_load_and_start()`
// im Editor, die Zufallsereignisse werden stillgelegt und der Charakter satt
// gesetzt, damit sich keine Rundenkopfzeilen dazwischenschieben.
Ref<Node> TestUseWordPrompt::_dungeon() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    Ref<PackedScene> packed = cast<PackedScene>(ResourceLoader::load(DUNGEON_SCENE_PATH, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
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
    _track(scene);
    invoke(scene, "_load_and_start"_s);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260825);
    set_prop(scene, "_rng"_s, rng);
    Ref<DungeonMapData> map_data = prop(scene, "_map_data"_s).to<DungeonMapData>();
    map_data->encounter_chance_denominator = NO_RANDOM_EVENT_DENOMINATOR;
    map_data->trap_chance_denominator = NO_RANDOM_EVENT_DENOMINATOR;
    gs->character->food = 99;
    gs->character->poison_level = 0;
    gs->character->vitality = gs->character->vitality_max;
    return scene;
}

Ref<SkullKeepController> TestUseWordPrompt::_keep() {
    Ref<PackedScene> packed = cast<PackedScene>(ResourceLoader::load(KEEP_SCENE_PATH, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "skull_keep.tscn konnte nicht geladen werden"_s);
    Ref<SkullKeepController> scene = cast<SkullKeepController>(packed->instantiate());
    assert_true(scene != nullptr, "skull_keep.tscn hat kein SkullKeepController-Skript"_s);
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
    _track(scene);
    return scene;
}

Ref<IngameScreen> TestUseWordPrompt::_screen() {
    Ref<PackedScene> packed = cast<PackedScene>(load("res://scenes/ui/ingame_screen.tscn"_s));
    assert_true(packed != nullptr, "ingame_screen.tscn konnte nicht geladen werden"_s);
    Ref<IngameScreen> scene = cast<IngameScreen>(packed->instantiate());
    assert_true(scene != nullptr, "ingame_screen.tscn hat kein IngameScreen-Skript"_s);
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
    _track(scene);
    return scene;
}

void TestUseWordPrompt::_send_physical_key(Ref<Node> ctrl, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->physical_keycode = keycode;
    event->pressed = true;
    ctrl->_unhandled_input(event);
}

// Die Schaedelfeste liest `unicode` (Z. 2020 laesst auch Umlaute zu), der
// Dungeon `physical_keycode` -- siehe [[reference_port_live_input_needs_physical_keycode]].
void TestUseWordPrompt::_send_typed_key(Ref<Node> ctrl, String letter) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->physical_keycode = letter.unicode_at(0);
    event->unicode = letter.unicode_at(0);
    event->pressed = true;
    ctrl->_unhandled_input(event);
}

Ref<DddBitmapLabel> TestUseWordPrompt::_label(Ref<IngameScreen> screen) {
    return cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
}

PackedStringArray TestUseWordPrompt::_lines(Ref<IngameScreen> screen) {
    return _label(screen)->text.split("\n"_s);
}

// Die Zeile, auf der gerade eine Eingabe erwartet wird, traegt ein
// unsichtbares Cursor-Folgezeichen (IngameScreen.CURSOR_FOLLOWUP_GLYPH,
// U+E000). Genau diese Zeilen prueft diese Suite -- ohne Abstreifen
// schlaegt jeder exakte Vergleich fehl, obwohl der Text stimmt.
String TestUseWordPrompt::_plain(String line) {
    return line.replace(IngameScreen::CURSOR_FOLLOWUP_GLYPH, ""_s);
}

Int TestUseWordPrompt::_index_of(Ref<IngameScreen> screen, String text) {
    PackedStringArray lines = _lines(screen);
    for (Int i = 0, i_end = lines.size(); i < i_end; ++i) {
        if (_plain(lines[i]) == text) {
            return i;
        }
    }
    return -1;
}

// ----- Ego-3D-Dungeons (twnm/twnp Z. 5300-5330) -----

// Das Leerzeichen ist im Original der Platz, auf dem der erste Buchstabe
// steht. Der Port hatte `"BENUTZE\n-WAS?"` -- ohne es.
void TestUseWordPrompt::test_the_dungeon_prompt_keeps_the_trailing_space() {
    Ref<Node> ctrl = _dungeon();
    _send_physical_key(ctrl, KEY_B);
    Ref<IngameScreen> screen = prop(ctrl, "_ingame_screen"_s).to<IngameScreen>();
    [&] {
        const bool part1 = _index_of(screen, "-WAS? "_s) >= 0;
        const String part2 = "Z. 5300 druckt `-WAS? ` mit Leerzeichen: %s"_s % array({_lines(screen)});
        return assert_true(part1, part2);
    }();
    [&] {
        const bool part1 = _index_of(screen, "-WAS?"_s) < 0;
        const String part2 = "und NICHT ohne: %s"_s % array({_lines(screen)});
        return assert_true(part1, part2);
    }();
    teardown();
}

// `{9E}` vor der Aufforderung, `{05}` dahinter: die Aufforderung ist gelb,
// die getippten Buchstaben sind weiss. Genau die Aufteilung, die der Port
// fuer `-RICHTUNG? ` schon kennt.
void TestUseWordPrompt::test_the_dungeon_prompt_is_yellow_and_the_answer_white() {
    Ref<Node> ctrl = _dungeon();
    _send_physical_key(ctrl, KEY_B);
    Ref<IngameScreen> screen = prop(ctrl, "_ingame_screen"_s).to<IngameScreen>();
    Int index = _index_of(screen, "-WAS? "_s);
    assert_true(index >= 0, "Aufforderungszeile nicht gefunden: %s"_s % array({_lines(screen)}));
    Ref<DddBitmapLabel> label = _label(screen);
    assert_eq(label->line_colors[index], IngameScreen::PROMPT_COLOR(), "`{9E}` gelb"_s);
    assert_eq(label->line_color_splits[index], "-WAS? "_s.length(), "der Farbwechsel sitzt hinter dem Leerzeichen"_s);
    assert_eq(label->line_colors_secondary[index], IngameScreen::DEFAULT_MESSAGE_COLOR, "`{05}` weiss"_s);
    teardown();
}

// Das bewegliche Pruefmass: die Zeile muss sich mit JEDEM Tastendruck
// aendern. Ein Test, der nur den Endzustand prueft, waere auch dann gruen,
// wenn der Port -- wie bis zum 2026-08-25 -- vier Tastendruecke lang
// nichts zeigt und erst danach alles auf einmal.
void TestUseWordPrompt::test_every_typed_letter_shows_up_at_once_in_the_dungeon() {
    Ref<Node> ctrl = _dungeon();
    _send_physical_key(ctrl, KEY_B);
    Ref<IngameScreen> screen = prop(ctrl, "_ingame_screen"_s).to<IngameScreen>();
    Array expected = array({"-WAS? D"_s, "-WAS? DR"_s, "-WAS? DRA"_s});
    Array keys = array({KEY_D, KEY_R, KEY_A});
    for (Int i = 0, i_end = keys.size(); i < i_end; ++i) {
        _send_physical_key(ctrl, keys[i].to<Int>());
        [&] {
            const bool part1 = _index_of(screen, expected[i].to<String>()) >= 0;
            const String part2 =
                "Z. 5330 `PRINTU$;` nach Buchstabe %d: erwartet `%s`, Schirm %s"_s % array({i + 1, expected[i], _lines(screen)});
            return assert_true(part1, part2);
        }();
    }
    teardown();
}

// Z. 5310 wird nach jedem Buchstaben erneut durchlaufen -- die Zeile bleibt
// also eingabebereit, statt den Cursor beim ersten Buchstaben zu verlieren.
void TestUseWordPrompt::test_the_dungeon_line_stays_the_input_line_while_typing() {
    Ref<Node> ctrl = _dungeon();
    _send_physical_key(ctrl, KEY_B);
    Ref<IngameScreen> screen = prop(ctrl, "_ingame_screen"_s).to<IngameScreen>();
    _send_physical_key(ctrl, KEY_D);
    assert_true(screen->_awaiting_input_on_current_line, "Z. 5310 setzt den Cursor neu"_s);
    PackedStringArray lines = _lines(screen);
    assert_eq(_plain(lines[lines.size() - 1]), "-WAS? D"_s, "und zwar an derselben, untersten Zeile: %s"_s % array({lines}));
    teardown();
}

// ----- Schaedelfeste (twnq Z. 2000-2050) -----

// Z. 2000 haengt `BENUTZE ` OHNE eigenes `SYS5681` an die Cursorzeile der
// Bewegungsschleife (Z. 105) und schaltet erst danach auf Gelb.
void TestUseWordPrompt::test_the_keep_action_word_hangs_on_the_cursor() {
    Ref<SkullKeepController> ctrl = _keep();
    ctrl->begin_crystal_conversation();
    Ref<IngameScreen> screen = ctrl->_ingame_screen;
    String expected = CURSOR() + SkullKeepCrystalConversation::USE_HEADER + SkullKeepCrystalConversation::USE_PROMPT;
    Int index = _index_of(screen, expected);
    assert_true(index >= 0, "Z. 2000 haengt am Dreieck: %s"_s % array({_lines(screen)}));
    Ref<DddBitmapLabel> label = _label(screen);
    assert_eq(
        label->line_color_splits[index], (CURSOR() + SkullKeepCrystalConversation::USE_HEADER).length(),
        "`{9E}` steht erst vor `- WAS?`"_s);
    assert_eq(label->line_colors_secondary[index], IngameScreen::PROMPT_COLOR(), "und faerbt sie gelb"_s);
    assert_eq(label->line_colors[index], IngameScreen::DEFAULT_MESSAGE_COLOR, "`BENUTZE ` bleibt weiss"_s);
    teardown();
}

// Und das Leerzeichen der Schaedelfeste steht an einer ANDEREN Stelle als
// im Dungeon: `BENUTZE ` traegt es, `- WAS?` hat dafuer eines hinter dem
// Strich. Das ist kein Tippfehler im Original, sondern der Grund, warum
// beide Fassungen einzeln geprueft werden.
void TestUseWordPrompt::test_the_two_originals_word_their_prompt_differently() {
    assert_eq(SkullKeepCrystalConversation::USE_HEADER, "BENUTZE "_s);
    assert_eq(SkullKeepCrystalConversation::USE_PROMPT, "- WAS?"_s);
    assert_eq(Dungeon3DController::MSG_USE_HEADER, "BENUTZE"_s);
    assert_eq(Dungeon3DController::MSG_USE_PROMPT, "-WAS? "_s);
}

// Das bewegliche Pruefmass der Schaedelfeste. Die Buchstaben stehen eine
// Zeile TIEFER als die Aufforderung, ab Spalte 0 -- Z. 2000 endet ohne
// Semikolon.
void TestUseWordPrompt::test_every_typed_letter_shows_up_at_once_in_the_keep() {
    Ref<SkullKeepController> ctrl = _keep();
    ctrl->begin_crystal_conversation();
    Ref<IngameScreen> screen = ctrl->_ingame_screen;
    String prompt = CURSOR() + SkullKeepCrystalConversation::USE_HEADER + SkullKeepCrystalConversation::USE_PROMPT;
    Int prompt_index = _index_of(screen, prompt);
    assert_true(prompt_index >= 0, "Aufforderung nicht gefunden: %s"_s % array({_lines(screen)}));
    Array expected = array({"K"_s, "KR"_s, "KRI"_s});
    for (Int i = 0, i_end = expected.size(); i < i_end; ++i) {
        _send_typed_key(ctrl, invoke(expected[i], "substr"_s, invoke(expected[i], "length"_s) - 1, 1).to<String>());
        Int index = _index_of(screen, expected[i].to<String>());
        assert_true(
            index >= 0, "Z. 2030 `PRINTU$;` nach Buchstabe %d: erwartet `%s`, Schirm %s"_s % array({i + 1, expected[i], _lines(screen)}));
        assert_eq(index, prompt_index + 1, "und zwar in der Zeile UNTER der Aufforderung"_s);
    }
    teardown();
}

// Z. 2040 `IFA$="KRIS"THENPRINT"TALLSPLITTER{13}"` -- die Wortergaenzung
// haengt sich an die vier getippten Buchstaben, `KRISTALLSPLITTER` fuellt
// das 16 Zeichen breite Textfenster genau aus. Ohne das mitgeschriebene
// `KRIS` gibt es diese Zeile nicht, der Test ist also zugleich die Probe
// darauf, dass das Echo wirklich in der Zeile steht und nicht daneben.
void TestUseWordPrompt::test_the_keep_completes_the_typed_word_in_the_same_line() {
    Ref<IngameScreen> screen = _screen();
    Ref<SkullKeepCrystalConversation> conversation = make<SkullKeepCrystalConversation>(Vector2i(18, 4), false);
    Ref<LocationDialogueRenderer> renderer = make<LocationDialogueRenderer>();
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->start();
    renderer->render(screen, steps);
    String typed = ""_s;
    for (String letter : "KRIS"_s) {
        typed += letter;
        TypedArray<Ref<LocationDialogueStep>> next = conversation->handle_letter(letter);
        screen->set_input_line(typed);
        if (!next.is_empty()) {
            steps.append_array(next);
            renderer->render(screen, steps);
        }
    }
    [&] {
        const bool part1 = _index_of(screen, "KRISTALLSPLITTER"_s) >= 0;
        const String part2 = "Z. 2040 ergaenzt in derselben Zeile: %s"_s % array({_lines(screen)});
        return assert_true(part1, part2);
    }();
    assert_eq("KRISTALLSPLITTER"_s.length(), IngameScreen::MESSAGE_LOG_LINE_WIDTH, "und fuellt das Textfenster genau aus"_s);
    teardown();
}

// Der zweite Ausgang derselben Zeile: Z. 2050 macht aus `SPLI` ein
// `SPLITTER`.
void TestUseWordPrompt::test_the_keep_completes_the_short_word_too() {
    Ref<IngameScreen> screen = _screen();
    Ref<SkullKeepCrystalConversation> conversation = make<SkullKeepCrystalConversation>(Vector2i(18, 4), false);
    Ref<LocationDialogueRenderer> renderer = make<LocationDialogueRenderer>();
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->start();
    renderer->render(screen, steps);
    String typed = ""_s;
    for (String letter : "SPLI"_s) {
        typed += letter;
        TypedArray<Ref<LocationDialogueStep>> next = conversation->handle_letter(letter);
        screen->set_input_line(typed);
        if (!next.is_empty()) {
            steps.append_array(next);
            renderer->render(screen, steps);
        }
    }
    [&] {
        const bool part1 = _index_of(screen, "SPLITTER"_s) >= 0;
        const String part2 = "Z. 2050 ergaenzt `TTER`: %s"_s % array({_lines(screen)});
        return assert_true(part1, part2);
    }();
    teardown();
}

static const ClassBinder<TestUseWordPrompt> binder_TestUseWordPrompt(
    "TestUseWordPrompt", "res://tests/test_use_word_prompt.gd", [](ClassInfo& c) {
        c.test("test_the_dungeon_prompt_keeps_the_trailing_space", &TestUseWordPrompt::test_the_dungeon_prompt_keeps_the_trailing_space);
        c.test(
            "test_the_dungeon_prompt_is_yellow_and_the_answer_white",
            &TestUseWordPrompt::test_the_dungeon_prompt_is_yellow_and_the_answer_white);
        c.test(
            "test_every_typed_letter_shows_up_at_once_in_the_dungeon",
            &TestUseWordPrompt::test_every_typed_letter_shows_up_at_once_in_the_dungeon);
        c.test(
            "test_the_dungeon_line_stays_the_input_line_while_typing",
            &TestUseWordPrompt::test_the_dungeon_line_stays_the_input_line_while_typing);
        c.test("test_the_keep_action_word_hangs_on_the_cursor", &TestUseWordPrompt::test_the_keep_action_word_hangs_on_the_cursor);
        c.test(
            "test_the_two_originals_word_their_prompt_differently",
            &TestUseWordPrompt::test_the_two_originals_word_their_prompt_differently);
        c.test(
            "test_every_typed_letter_shows_up_at_once_in_the_keep",
            &TestUseWordPrompt::test_every_typed_letter_shows_up_at_once_in_the_keep);
        c.test(
            "test_the_keep_completes_the_typed_word_in_the_same_line",
            &TestUseWordPrompt::test_the_keep_completes_the_typed_word_in_the_same_line);
        c.test("test_the_keep_completes_the_short_word_too", &TestUseWordPrompt::test_the_keep_completes_the_short_word_too);
    });

}  // namespace ddd
