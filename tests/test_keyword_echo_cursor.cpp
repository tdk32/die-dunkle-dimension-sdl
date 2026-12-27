// Uebersetzt aus tests/test_keyword_echo_cursor.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_renderer.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/quests/keyword_interaction_result.h"
#include "game/quests/npc_keyword_conversation.h"
#include "game/quests/npc_keyword_conversation_state.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Abweichung Nr. 214.8.2: die Sprungzeile eines Schluesselworts druckt in
// der G64 an EINER Stelle gar nichts -- und laesst damit den Eingabecursor
// stehen.
//
//     Referenz  412 IFN$="RAST"GOTO1120
//              1120 PRINT"ULLAH{13}":GOSUB800:...      -> RASTULLAH
//     G64       412 IFN$="OPEC"GOTO1120
//              1120 PRINT"{11}{13}":GOSUB800:...       -> nichts
//
// `OPEC` ist schon das ganze Wort, es gibt nichts zu ergaenzen. Jede andere
// Zeile dieser Art druckt dann ein Leerzeichen (Z. 400/440/449/497) und
// loescht damit den Cursorblock aus Z. 930 (`PRINT U$"{C7}{9D}"`). Z. 1120
// der G64 druckt statt dessen CRSR RUNTER -- und das schreibt an der
// Cursorstelle nichts.
//
// **In VICE gemessen** (2026-09-02, Original-PRINT-Folge aus Z. 900/930 im
// laufenden Treiber nachgebaut, Bildschirmspeicher ab `$0400` gelesen):
//
//     {11}   Cursor 23/29 -> 24/29   Zeile 23: `@OPEC` + Schirmcode $47
//     " "    Cursor 23/29 -> 23/30   Zeile 23: `@OPEC` + Leerzeichen
//
// `DEIN BEGEHR?` steht in beiden Laeufen unveraendert an derselben Stelle:
// **kein Bildlauf, keine Extrazeile**. Der zweite Teil des urspruenglichen
// Verdachts ist damit widerlegt, der erste belegt. Und der Block ueberlebt
// die zwei `SYS5681` aus `GOSUB800` -- er wandert mit dem Fenster nach oben.
//
// **Warum diese Suite auf der Renderer-Ebene prueft** (wie
// `test_inline_input_cursor.gd`, Nr. 244): auf der Schrittebene ist der
// Unterschied zwischen "Cursor bleibt stehen" und "Cursor wird an die
// unterste Zeile gemalt" unsichtbar. Er zeigt sich erst, wenn danach
// weitergescrollt wird -- deshalb liest jeder Test hier das FERTIGE Bild
// nach dem ganzen Redeblock.
class TestKeywordEchoCursor : public McpTestSuite {
    DDD_CLASS(TestKeywordEchoCursor, McpTestSuite)
public:
    static const String& CURSOR();

    String suite_name() override;
    Ref<IngameScreen> _screen();
    PackedStringArray _lines(Ref<IngameScreen> screen);
    Ref<NpcKeywordConversation> _talk();
    Ref<IngameScreen> _type_keyword(String word);
    bool _has_line(Ref<IngameScreen> screen, String text);
    void test_the_opec_keyword_leaves_the_input_cursor_standing();
    void test_an_unknown_keyword_erases_the_cursor_with_a_space();
    void test_the_two_jump_lines_differ_in_exactly_the_last_character();
    String _zeile_des_eingabeworts(Ref<IngameScreen> screen, String word);
    void test_the_standing_cursor_survives_the_speech_block();
    void test_only_the_ackbah_opec_rules_keep_the_cursor();
    void test_every_opec_rule_keeps_the_cursor();
    void test_the_service_passes_the_flag_through();
    Array _dialogue_rules();
};

String TestKeywordEchoCursor::suite_name() {
    return "keyword_echo_cursor"_s;
}

const String& TestKeywordEchoCursor::CURSOR() {
    static const String value = IngameScreen::CURSOR_FOLLOWUP_GLYPH;
    return value;
}

Ref<IngameScreen> TestKeywordEchoCursor::_screen() {
    Ref<PackedScene> packed = cast<PackedScene>(load("res://scenes/ui/ingame_screen.tscn"_s));
    assert_true(packed != nullptr, "ingame_screen.tscn konnte nicht geladen werden"_s);
    Ref<IngameScreen> scene = cast<IngameScreen>(packed->instantiate());
    assert_true(scene != nullptr, "ingame_screen.tscn hat kein IngameScreen-Skript"_s);
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(scene);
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

// Alle sichtbaren Zeilen des Textfensters, unveraendert -- anders als in
// `test_inline_input_cursor.gd` wird das Cursorzeichen hier NICHT
// abgeschnitten, es ist ja der Gegenstand der Pruefung.
PackedStringArray TestKeywordEchoCursor::_lines(Ref<IngameScreen> screen) {
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    assert_true(label != nullptr, "MessageLabel fehlt"_s);
    // Wachposten: im headless-Ersatzlaeufer zeichnet der IngameScreen nicht,
    // und eine leere Liste enthaelt jede gesuchte Zeile nicht -- ein
    // Negativtest waere dort gruen, ohne etwas geprueft zu haben.
    assert_true(
        !label->text.strip_edges().is_empty(),
        "MessageLabel ist leer -- der IngameScreen zeichnet hier nicht "_s + "(headless-Ersatzlaeufer). Diese Suite braucht den Editor."_s);
    return label->text.split("\n"_s);
}

Ref<NpcKeywordConversation> TestKeywordEchoCursor::_talk() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    Ref<NpcKeywordConversation> conversation = make<NpcKeywordConversation>(
        "ackbah_man_01"_s, "ackbah"_s, "MANN"_s, state->character, state, array_of<String>({"DER MANN"_s}), false,
        array_of<String>({"DU SPRICHST"_s, "DEN MANN AN."_s}));
    // Z. 298: ohne festen Wurf waere jeder Lauf ein Muenzwurf.
    conversation->self_introduction_chance = 0.0;
    return conversation;
}

// Tippt `word` genau so, wie es der CityController tut: jeder Buchstabe
// geht in den Puffer, die Eingabezeile wird mitgezeichnet
// (`_redraw_keyword_input()`), und erst der vierte loest die Sprungzeile
// aus.
Ref<IngameScreen> TestKeywordEchoCursor::_type_keyword(String word) {
    Ref<NpcKeywordConversation> conversation = _talk();
    Ref<IngameScreen> screen = _screen();
    Ref<LocationDialogueRenderer> renderer = make<LocationDialogueRenderer>();
    renderer->render(screen, conversation->start());
    screen->set_input_line(IngameScreen::MOVEMENT_CURSOR + word);
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (Int index = 0, index_end = word.length(); index < index_end; ++index) {
        steps = conversation->handle_letter(word.substr(index, 1));
    }
    renderer->render(screen, steps);
    return screen;
}

bool TestKeywordEchoCursor::_has_line(Ref<IngameScreen> screen, String text) {
    for (String line : _lines(screen)) {
        if (line == text) {
            return true;
        }
    }
    return false;
}

// ----- Die beiden Formen der Sprungzeile -----

// Z. 1120 der G64: der Eingabecursor bleibt als Zeichen stehen.
void TestKeywordEchoCursor::test_the_opec_keyword_leaves_the_input_cursor_standing() {
    Ref<IngameScreen> screen = _type_keyword("OPEC"_s);
    [&] {
        const bool part1 = _has_line(screen, IngameScreen::MOVEMENT_CURSOR + "OPEC"_s + CURSOR());
        const String part2 = "erwartet '%sOPEC%s', gesehen: %s"_s % array({IngameScreen::MOVEMENT_CURSOR, CURSOR(), _lines(screen)});
        return assert_true(part1, part2);
    }();
}

// Z. 440 (`PRINT" {13}"`): ein unbekanntes Wort bekommt ein Leerzeichen,
// und das loescht den Cursorblock.
void TestKeywordEchoCursor::test_an_unknown_keyword_erases_the_cursor_with_a_space() {
    Ref<IngameScreen> screen = _type_keyword("XYZQ"_s);
    [&] {
        const bool part1 = _has_line(screen, IngameScreen::MOVEMENT_CURSOR + "XYZQ "_s);
        const String part2 = "erwartet '%sXYZQ ', gesehen: %s"_s % array({IngameScreen::MOVEMENT_CURSOR, _lines(screen)});
        return assert_true(part1, part2);
    }();
    assert_false(
        _has_line(screen, IngameScreen::MOVEMENT_CURSOR + "XYZQ"_s + CURSOR()),
        "Z. 440 druckt ein Leerzeichen -- der Cursor darf hier NICHT stehen bleiben"_s);
}

// Bewegliches Pruefmass. Beide Woerter sind vier Zeichen lang und laufen
// durch denselben Weg; der Unterschied ist genau das letzte Zeichen. Ohne
// diesen Vergleich koennte jede der beiden Zusicherungen auch mit einer
// Umsetzung gruen sein, die immer dasselbe anhaengt.
void TestKeywordEchoCursor::test_the_two_jump_lines_differ_in_exactly_the_last_character() {
    String mit_cursor = _zeile_des_eingabeworts(_type_keyword("OPEC"_s), "OPEC"_s);
    String mit_leerzeichen = _zeile_des_eingabeworts(_type_keyword("XYZQ"_s), "XYZQ"_s);
    assert_eq(mit_cursor.length(), mit_leerzeichen.length());
    assert_eq(mit_cursor.substr(mit_cursor.length() - 1), CURSOR());
    assert_eq(mit_leerzeichen.substr(mit_leerzeichen.length() - 1), " "_s);
}

String TestKeywordEchoCursor::_zeile_des_eingabeworts(Ref<IngameScreen> screen, String word) {
    String prefix = IngameScreen::MOVEMENT_CURSOR + word;
    for (String line : _lines(screen)) {
        if (line.begins_with(prefix)) {
            return line;
        }
    }
    assert_true(false, "Zeile '%s...' nicht gefunden in %s"_s % array({prefix, _lines(screen)}));
    return ""_s;
}

// **Der eigentliche Befund.** Im Original wandert der stehengebliebene
// Block mit dem Fenster nach oben -- er ist ein Zeichen auf dem Schirm,
// keine Zutat der Wartezeile. Die Rede aus Z. 1120/1121 schiebt sechs
// Zeilen nach (Sprecherkopf plus vier), die Eingabezeile ist danach also
// nicht mehr die unterste. Genau das trennt die richtige Umsetzung von
// der naheliegenden falschen (`_awaiting_input_on_current_line` stehen
// lassen): die zeichnet den Cursor nur an die LETZTE Zeile.
void TestKeywordEchoCursor::test_the_standing_cursor_survives_the_speech_block() {
    Ref<IngameScreen> screen = _type_keyword("OPEC"_s);
    PackedStringArray lines = _lines(screen);
    Int index = -1;
    for (Int i = 0, i_end = lines.size(); i < i_end; ++i) {
        if (lines[i].begins_with(IngameScreen::MOVEMENT_CURSOR + "OPEC"_s)) {
            index = i;
            break;
        }
    }
    assert_true(index >= 0, "Eingabezeile nicht gefunden: %s"_s % array({lines}));
    assert_true(index < lines.size() - 1, "die Eingabezeile ist noch die unterste -- der Redeblock hat nicht gescrollt"_s);
    assert_true(lines[index].ends_with(CURSOR()));
    // Und die unterste Zeile traegt ihn NICHT: nach `GOTO400` wartet das
    // Original auf ein neues Schluesselwort, aber der Block oben bleibt.
    // Z. 1121 ist die letzte Zeile der Rede; sie traegt zusaetzlich das
    // schliessende Anfuehrungszeichen aus dem `%` des Originals.
    String schluss = "DER W"_s + chr(220) + "STE."_s + LocationDialogueStep::QUOTE_GLYPH;
    assert_true(_has_line(screen, schluss), "die Rede aus Z. 1121 fehlt: %s"_s % array({lines}));
}

// ----- Die Grundgesamtheit in den Daten -----

// `echo_keeps_cursor` ist eine Ausnahme und muss eine bleiben: Z. 1120 der
// G64 ist die EINZIGE Stelle aller achtzehn Treiber ohne Ergaenzung und
// ohne Leerzeichen. Wer das Feld irgendwo sonst setzt, faellt hier auf.
void TestKeywordEchoCursor::test_only_the_ackbah_opec_rules_keep_the_cursor() {
    Array rules = _dialogue_rules();
    TypedArray<String> mit_cursor;
    for (Variant rule : rules) {
        if (truthy(invoke(rule, "get"_s, "echo_keeps_cursor"_s, false))) {
            mit_cursor.append(to_string(invoke(rule, "get"_s, "dialogue_rule_id"_s, ""_s)));
            assert_eq(to_string(invoke(rule, "get"_s, "input_text"_s, ""_s)), "OPEC"_s);
            assert_eq(to_string(invoke(rule, "get"_s, "location_id"_s, ""_s)), "ackbah"_s);
            // Ergaenzung und stehender Cursor schliessen einander aus --
            // das Original druckt entweder ein Wort oder nichts.
            assert_eq(to_string(invoke(rule, "get"_s, "echo"_s, ""_s)), ""_s);
        }
    }
    assert_eq(mit_cursor.size(), 21, "erwartet 21 OPEC-Regeln, gesehen: %s"_s % array({mit_cursor}));
}

// Gegenrichtung: keine OPEC-Regel darf das Feld verlieren.
void TestKeywordEchoCursor::test_every_opec_rule_keeps_the_cursor() {
    for (Variant rule : _dialogue_rules()) {
        if (to_string(invoke(rule, "get"_s, "input_text"_s, ""_s)) != "OPEC"_s) {
            continue;
        }
        assert_true(
            truthy(invoke(rule, "get"_s, "echo_keeps_cursor"_s, false)),
            "%s hat echo_keeps_cursor verloren"_s % invoke(rule, "get"_s, "dialogue_rule_id"_s, ""_s));
    }
}

// Der Dienst muss das Feld auch durchreichen -- ein Schluessel in einer
// Datendatei ist keine Regel im Spiel (Nr. 176).
void TestKeywordEchoCursor::test_the_service_passes_the_flag_through() {
    Ref<NpcKeywordConversation> conversation = _talk();
    conversation->start();
    for (String letter : array_of<String>({"O"_s, "P"_s, "E"_s, "C"_s})) {
        conversation->handle_letter(letter);
    }
    Ref<KeywordInteractionResult> result = conversation->state->last_result;
    assert_true(result != nullptr, "kein Ergebnis"_s);
    assert_true(result->echo_keeps_cursor, "der Dienst hat echo_keeps_cursor verschluckt"_s);
    assert_eq(result->echo, ""_s);
}

Array TestKeywordEchoCursor::_dialogue_rules() {
    Ref<FileAccess> file = FileAccess::open("res://data/quests/dialogue_rules.json"_s, FileAccess::READ);
    assert_true(file != nullptr, "dialogue_rules.json nicht lesbar"_s);
    Variant parsed = JSON::parse_string(file->get_as_text());
    assert_true(is<Dictionary>(parsed), "dialogue_rules.json ist kein Objekt"_s);
    return parsed.to<Dictionary>().get("dialogue_rules"_s, Array()).to<Array>();
}

static const ClassBinder<TestKeywordEchoCursor> binder_TestKeywordEchoCursor(
    "TestKeywordEchoCursor", "res://tests/test_keyword_echo_cursor.gd", [](ClassInfo& c) {
        c.test(
            "test_the_opec_keyword_leaves_the_input_cursor_standing",
            &TestKeywordEchoCursor::test_the_opec_keyword_leaves_the_input_cursor_standing);
        c.test(
            "test_an_unknown_keyword_erases_the_cursor_with_a_space",
            &TestKeywordEchoCursor::test_an_unknown_keyword_erases_the_cursor_with_a_space);
        c.test(
            "test_the_two_jump_lines_differ_in_exactly_the_last_character",
            &TestKeywordEchoCursor::test_the_two_jump_lines_differ_in_exactly_the_last_character);
        c.test(
            "test_the_standing_cursor_survives_the_speech_block",
            &TestKeywordEchoCursor::test_the_standing_cursor_survives_the_speech_block);
        c.test("test_only_the_ackbah_opec_rules_keep_the_cursor", &TestKeywordEchoCursor::test_only_the_ackbah_opec_rules_keep_the_cursor);
        c.test("test_every_opec_rule_keeps_the_cursor", &TestKeywordEchoCursor::test_every_opec_rule_keeps_the_cursor);
        c.test("test_the_service_passes_the_flag_through", &TestKeywordEchoCursor::test_the_service_passes_the_flag_through);
    });

}  // namespace ddd
