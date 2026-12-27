// Uebersetzt aus tests/test_message_window_line_width.gd
#include "tests/suite.h"

#include "game/dialogue/location_dialogue_step.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Prueft die Zeilenbreite OHNE Dreieck-Praefix (Stufe 11, siehe
// docs/twelve_line_message_window_original_analysis.md /
// IngameScreen.MESSAGE_LOG_LINE_WIDTH). show_message() ersetzt die
// unterste Zeile komplett und nutzt daher die volle Breite.
class TestMessageWindowLineWidth : public McpTestSuite {
    DDD_CLASS(TestMessageWindowLineWidth, McpTestSuite)
public:
    // Abweichung Nr. 133. Ein Meldungstext des Originals darf im Port **genau
    // einmal** stehen, und zwar an seinen PRINT-Grenzen zerlegt. Steht er ein
    // zweites Mal am Stueck -- als Diagnosezeile, als Vergleichsschluessel, als
    // `add_error()`-Grund --, driften die beiden Fassungen auseinander, und die
    // ungelesene gewinnt nie: bis zum 2026-08-21 hatte die zweite Fassung der
    // Ruestungsabsage den Trennstrich verloren, den `twna` Z. 253 setzt, und die
    // zweite Fassung der Koenigsabsage die ASCII-Umschrift "DAS BOESE" behalten
    // (Nr. 131). Siehe docs/befundmuster_2026-08-21.md 1.2.
    static const TypedArray<String>& RUN_TOGETHER_MESSAGES();
    // Die Zitatdekoration macht eine Zeile breiter, als sie im Quelltext
    // aussieht: `NpcKeywordConversation._line_steps()` haengt der ERSTEN Zeile
    // eines OEFFNENDEN Antwortblocks ein `"` vor (Original `twnf` Z. 819
    // `SYS5681:PRINT"{99}%";:RETURN` -- mit Semikolon und ohne `{13}`, die Zeile
    // bleibt also offen und der erste Text haengt direkt an). Eine Zeile mit 16
    // Zeichen wird dadurch 17 breit, und das Fenster bricht nach.
    //
    // **Welche Zeile das ist, entscheidet der Aufbau der Regel**, nicht ihr
    // `messages`-Feld. Hat sie ein `confirm_gates` oder ein
    // `cost_prompt_messages`, laeuft der Block schon, wenn `messages`
    // erscheint -- dann bekommt die Frage das Anfuehrungszeichen, nicht die
    // Antwort. Genau daran haette sich am 2026-08-21 fast ein erfundener Befund
    // entzuendet: eine pauschale Pruefung ueber `messages[0]` meldet fuenf
    // Verstoesse, und alle fuenf sind Fortsetzungszeilen nach einer J/N-Frage
    // (`twnc` Z. 1023/1060/1139, `twnd` Z. 1125, `twnj` Z. 2230) -- im Original
    // steht dort ebenfalls kein `%`.
    static constexpr Int QUOTE_GLYPH_WIDTH = 1;
    static constexpr Int MESSAGE_WIDTH = IngameScreen::MESSAGE_LOG_LINE_WIDTH;

    String suite_name() override;
    Ref<IngameScreen> _load_screen();
    String _last_line(Ref<IngameScreen> screen);
    void test_max_length_without_triangle_matches_documented_constant();
    void test_exact_max_length_fits_on_a_single_line();
    void test_max_length_plus_one_wraps_to_a_new_line();
    void test_long_single_word_hard_wraps_without_hyphenation();
    void test_short_words_do_not_wrap_prematurely();
    PackedStringArray _script_files();
    TypedArray<String> _code_hits(String needle);
    void test_no_message_text_stands_run_together_a_second_time();
    void test_the_pre_broken_form_is_found_exactly_once();
    String _first_shown_line(Dictionary rule);
    void test_an_opening_answer_line_still_fits_with_its_quotation_mark();
    void test_the_quotation_mark_really_costs_a_character();
};

String TestMessageWindowLineWidth::suite_name() {
    return "message_window_line_width"_s;
}

Ref<IngameScreen> TestMessageWindowLineWidth::_load_screen() {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/ui/ingame_screen.tscn"_s));
    assert_true(packed_scene != nullptr, "ingame_screen.tscn konnte nicht geladen werden"_s);
    Ref<IngameScreen> scene = cast<IngameScreen>(packed_scene->instantiate());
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

String TestMessageWindowLineWidth::_last_line(Ref<IngameScreen> screen) {
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    return lines[lines.size() - 1];
}

void TestMessageWindowLineWidth::test_max_length_without_triangle_matches_documented_constant() {
    assert_eq(IngameScreen::MESSAGE_LOG_LINE_WIDTH, 16);
}

void TestMessageWindowLineWidth::test_exact_max_length_fits_on_a_single_line() {
    Ref<IngameScreen> screen = _load_screen();
    String text = "A"_s.repeat(IngameScreen::MESSAGE_LOG_LINE_WIDTH);
    screen->show_message(text);
    assert_eq(_last_line(screen), text, "genau MESSAGE_LOG_LINE_WIDTH Zeichen duerfen nicht umbrechen"_s);
    screen->queue_free();
}

void TestMessageWindowLineWidth::test_max_length_plus_one_wraps_to_a_new_line() {
    Ref<IngameScreen> screen = _load_screen();
    String text = "A"_s.repeat(IngameScreen::MESSAGE_LOG_LINE_WIDTH + 1);
    screen->show_message(text);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    assert_eq(lines[lines.size() - 2].length(), IngameScreen::MESSAGE_LOG_LINE_WIDTH);
    assert_eq(lines[lines.size() - 1], "A"_s);
    screen->queue_free();
}

void TestMessageWindowLineWidth::test_long_single_word_hard_wraps_without_hyphenation() {
    Ref<IngameScreen> screen = _load_screen();
    // Original kennt keine Silbentrennung (Stufe 17: "Keine
    // Silbentrennung") -- ein zu langes Wort wird stattdessen hart an der
    // Zeichengrenze umgebrochen.
    String word = "UNGEHEUERLICHERWEISE"_s;  // 20 Zeichen, laenger als 15
    screen->show_message(word);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    assert_eq(lines[lines.size() - 2], word.substr(0, IngameScreen::MESSAGE_LOG_LINE_WIDTH));
    assert_eq(lines[lines.size() - 1], word.substr(IngameScreen::MESSAGE_LOG_LINE_WIDTH));
    screen->queue_free();
}

void TestMessageWindowLineWidth::test_short_words_do_not_wrap_prematurely() {
    Ref<IngameScreen> screen = _load_screen();
    screen->show_message("HALLO WELT"_s);
    assert_eq(_last_line(screen), "HALLO WELT"_s);
    screen->queue_free();
}

const TypedArray<String>& TestMessageWindowLineWidth::RUN_TOGETHER_MESSAGES() {
    static const TypedArray<String> value = array_of<String>(
        {"DU BIST NICHT GESCHICKT GENUG"_s, "SO SCHWERE RÜSTUNG ZU TRAGEN"_s, "DU HAST NICHT GENUG GOLD"_s,
         "GEH NUN UND VERNICHTE DAS BÖSE"_s, "VERSUCHE, NOCH ERFAHRENER UND BESSER"_s});
    return value;
}

PackedStringArray TestMessageWindowLineWidth::_script_files() {
    PackedStringArray found;
    PackedStringArray pending = PackedStringArray::of({"res://scripts"_s});
    while (!pending.is_empty()) {
        String dir_path = pending[pending.size() - 1];
        pending.remove_at(pending.size() - 1);
        Ref<DirAccess> dir = DirAccess::open(dir_path);
        if (dir == nullptr) {
            continue;
        }
        for (String name : dir->get_directories()) {
            pending.append("%s/%s"_s % array({dir_path, name}));
        }
        for (String name : dir->get_files()) {
            if (name.ends_with(".gd"_s)) {
                found.append("%s/%s"_s % array({dir_path, name}));
            }
        }
    }
    return found;
}

// Zaehlt Vorkommen ausserhalb von Kommentarzeilen -- die Belegkommentare
// dieses Projekts zitieren die kaputten Fassungen absichtlich, und ein
// Pruefwerkzeug, das an der eigenen Dokumentation scheitert, wird
// abgeschaltet statt benutzt (Lehre aus Nr. 132).
TypedArray<String> TestMessageWindowLineWidth::_code_hits(String needle) {
    TypedArray<String> hits;
    for (String path : _script_files()) {
        String source = FileAccess::get_file_as_string(path);
        if (source.is_empty()) {
            continue;
        }
        Int line_number = 0;
        for (String line : source.split("\n"_s)) {
            line_number += 1;
            if (line.strip_edges().begins_with("#"_s)) {
                continue;
            }
            if (line.contains(needle)) {
                hits.append("%s:%d"_s % array({path, line_number}));
            }
        }
    }
    return hits;
}

void TestMessageWindowLineWidth::test_no_message_text_stands_run_together_a_second_time() {
    for (String needle : RUN_TOGETHER_MESSAGES()) {
        TypedArray<String> hits = _code_hits(needle);
        assert_true(hits.is_empty(), "'%s' steht am Stueck in %s -- gehoert an die PRINT-Grenzen"_s % array({needle, hits}));
    }
}

// Das bewegliche Pruefmass: die Suche selbst muss etwas finden koennen.
// Gesucht wird die RICHTIGE, vorgebrochene Fassung -- sie steht genau
// einmal, in EquipmentChangeLines, und traegt den Trennstrich aus
// `twna` Z. 253.
void TestMessageWindowLineWidth::test_the_pre_broken_form_is_found_exactly_once() {
    TypedArray<String> hits = _code_hits("\"SO SCHWERE RÜS-\""_s);
    assert_eq(hits.size(), 1, "genau eine Quelle erwartet, gefunden: %s"_s % array({hits}));
    assert_true(
        hits[0].begins_with("res://scripts/items/equipment_change_lines.gd"_s),
        "die Quelle ist EquipmentChangeLines, gefunden: %s"_s % hits[0]);
}

// Die Zeile, die der Spieler als ERSTE dieser Regel sieht.
String TestMessageWindowLineWidth::_first_shown_line(Dictionary rule) {
    Variant gates = rule.get("confirm_gates"_s);
    if (is<Array>(gates) && !gates.to<Array>().is_empty()) {
        Variant prompt = invoke(gates.to<Array>()[0], "get"_s, "prompt_messages"_s);
        if (is<Array>(prompt) && !prompt.to<Array>().is_empty()) {
            return to_string(prompt.to<Array>()[0]);
        }
    }
    Variant cost = rule.get("cost_prompt_messages"_s);
    if (is<Array>(cost) && !cost.to<Array>().is_empty()) {
        return to_string(cost.to<Array>()[0]);
    }
    Variant messages = rule.get("messages"_s);
    if (is<Array>(messages) && !messages.to<Array>().is_empty()) {
        return to_string(messages.to<Array>()[0]);
    }
    return ""_s;
}

void TestMessageWindowLineWidth::test_an_opening_answer_line_still_fits_with_its_quotation_mark() {
    String text = FileAccess::get_file_as_string("res://data/quests/dialogue_rules.json"_s);
    Variant parsed = JSON::parse_string(text);
    assert_true(is<Dictionary>(parsed), "dialogue_rules.json nicht lesbar"_s);
    Variant rules = parsed.to<Dictionary>().get("dialogue_rules"_s);
    assert_true(is<Array>(rules), "kein dialogue_rules-Feld"_s);
    Int checked = 0;
    for (Variant rule : rules.to<Array>()) {
        String first = _first_shown_line(rule.to<Dictionary>());
        if (first.is_empty()) {
            continue;
        }
        checked += 1;
        assert_true(
            first.length() + QUOTE_GLYPH_WIDTH <= MESSAGE_WIDTH,
            "%s: '%s' waere mit oeffnendem Anfuehrungszeichen %d Zeichen breit"_s
                % array({invoke(rule, "get"_s, "dialogue_rule_id"_s, "?"_s), first, first.length() + QUOTE_GLYPH_WIDTH}));
    }
    assert_gt(checked, 400, "nur %d Regeln geprueft -- misst der Test noch etwas?"_s % checked);
}

// Das bewegliche Pruefmass: die Dekoration kostet wirklich ein Zeichen, und
// das Fenster bricht bei 17 nach. Ohne diesen Nachweis waere der Test oben
// eine Aussage ueber nichts.
void TestMessageWindowLineWidth::test_the_quotation_mark_really_costs_a_character() {
    assert_eq(LocationDialogueStep::QUOTE_GLYPH.length(), QUOTE_GLYPH_WIDTH);
    Ref<IngameScreen> screen = _load_screen();
    String sixteen = "A"_s.repeat(MESSAGE_WIDTH);
    screen->show_message(LocationDialogueStep::QUOTE_GLYPH + sixteen);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    assert_eq(lines[lines.size() - 1], "A"_s, "16 Zeichen plus Anfuehrungszeichen muessen umbrechen"_s);
    screen->queue_free();
}

static const ClassBinder<TestMessageWindowLineWidth> binder_TestMessageWindowLineWidth(
    "TestMessageWindowLineWidth", "res://tests/test_message_window_line_width.gd", [](ClassInfo& c) {
        c.test(
            "test_max_length_without_triangle_matches_documented_constant",
            &TestMessageWindowLineWidth::test_max_length_without_triangle_matches_documented_constant);
        c.test("test_exact_max_length_fits_on_a_single_line", &TestMessageWindowLineWidth::test_exact_max_length_fits_on_a_single_line);
        c.test("test_max_length_plus_one_wraps_to_a_new_line", &TestMessageWindowLineWidth::test_max_length_plus_one_wraps_to_a_new_line);
        c.test(
            "test_long_single_word_hard_wraps_without_hyphenation",
            &TestMessageWindowLineWidth::test_long_single_word_hard_wraps_without_hyphenation);
        c.test("test_short_words_do_not_wrap_prematurely", &TestMessageWindowLineWidth::test_short_words_do_not_wrap_prematurely);
        c.test(
            "test_no_message_text_stands_run_together_a_second_time",
            &TestMessageWindowLineWidth::test_no_message_text_stands_run_together_a_second_time);
        c.test(
            "test_the_pre_broken_form_is_found_exactly_once", &TestMessageWindowLineWidth::test_the_pre_broken_form_is_found_exactly_once);
        c.test(
            "test_an_opening_answer_line_still_fits_with_its_quotation_mark",
            &TestMessageWindowLineWidth::test_an_opening_answer_line_still_fits_with_its_quotation_mark);
        c.test(
            "test_the_quotation_mark_really_costs_a_character",
            &TestMessageWindowLineWidth::test_the_quotation_mark_really_costs_a_character);
    });

}  // namespace ddd
