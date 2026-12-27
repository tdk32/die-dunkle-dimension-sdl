// Uebersetzt aus tests/test_blue_digit_placeholder.gd
#include "tests/suite.h"

#include "game/combat/combat_field_controller.h"
#include "game/gambling/gambling_conversation.h"
#include "game/magic/non_combat_spell_conversation.h"
#include "game/ui/c64_palette.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Die **blaue Ziffernschablone** des Originals (Abweichung Nr. 253, aus
// dem Sperrlisteneintrag Nr. 54.5).
//
// Fuenf Originalstellen in fuenf Treibern, zwei Bauformen:
//
//   twna Z. 315   PRINT"{1F}000{9D}{9D}{9D}"            drei Stellen, mit DEL
//   twnm Z. 4204  dasselbe                              drei Stellen, mit DEL
//   twnp Z. 4204  dasselbe                              drei Stellen, mit DEL
//   twni Z. 1133  PRINT"WIEVIELE? {1F}00{9D}{9D}{05}"   zwei Stellen
//   twnj Z. 4120  PRINT"DU SETZEN? {1F}00{9D}{9D}{05}"  zwei Stellen
//
// Gemeinsam ist allen fuenf: die Schablone steht in BLAU (`{1F}`, Farbindex
// 6), der Cursor springt mit `{9D}` davor zurueck, und die getippten
// Ziffern laufen in WEISS (`{05}`) darueber. Waehrend der Eingabe hat die
// Zeile deshalb **drei** Farbabschnitte -- einen mehr, als das Textfenster
// bis zum 2026-09-04 konnte.
//
// Die Suite prueft die Faehigkeit (DddBitmapLabel/IngameScreen) und die
// vier Portsysteme, die sie benutzen.
class TestBlueDigitPlaceholder : public McpTestSuite {
    DDD_CLASS(TestBlueDigitPlaceholder, McpTestSuite)
public:
    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<IngameScreen> _screen();
    void test_the_label_can_paint_three_colours_in_one_line();
    void test_the_placeholder_colour_is_palette_index_six();
    void test_the_screen_marks_prompt_digits_and_placeholder();
    void test_a_full_field_has_no_blue_left();
    void test_the_split_travels_with_the_line_when_the_log_scrolls();
    void test_clearing_the_log_drops_every_split();
    void test_the_placeholder_replaces_the_input_cursor();
    void test_a_typed_digit_overwrites_a_zero_instead_of_appending();
    void test_only_the_torch_rule_carries_a_placeholder();
    void test_both_heal_amount_prompts_agree_on_three_digits();
    void test_the_bet_placeholder_is_two_digits();
};

String TestBlueDigitPlaceholder::suite_name() {
    return "blue_digit_placeholder"_s;
}

Ref<SceneTree> TestBlueDigitPlaceholder::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<IngameScreen> TestBlueDigitPlaceholder::_screen() {
    Ref<PackedScene> packed = cast<PackedScene>(load("res://scenes/ui/ingame_screen.tscn"_s));
    Ref<IngameScreen> screen = cast<IngameScreen>(packed->instantiate());
    _scene_tree()->root->add_child(screen);
    // NOTIFICATION_READY von Hand: `add_child()` stellt sie nicht selbst zu.
    // Godot tut das im naechsten Frame, und der headless-Ersatzlaeufer
    // arbeitet alle Suiten in `_initialize()` ab, ohne einen einzigen
    // Frame -- jedes `@onready`-Feld der Szene bliebe null (2026-09-07
    // gemessen). Im EDITOR stellt `add_child()` READY dagegen SOFORT zu --
    // dort liefe `_ready()` sonst ein zweites Mal (am 2026-09-07 gemessen:
    // `is_node_ready()` ist direkt hinter `add_child()` schon wahr). Daher
    // die Abfrage davor.
    if (!screen->is_node_ready()) {
        screen->propagate_notification(Node::NOTIFICATION_READY);
    }
    return screen;
}

// --- Die Faehigkeit ---

// Ein DddBitmapLabel konnte bis dahin genau EINEN Farbwechsel je Zeile.
// Der zweite ist die ganze Abweichung -- ohne ihn ist die Schablone nicht
// von den getippten Ziffern zu unterscheiden.
void TestBlueDigitPlaceholder::test_the_label_can_paint_three_colours_in_one_line() {
    Ref<DddBitmapLabel> label = make<DddBitmapLabel>();
    label->set_text("-WIEVIEL? 400"_s);
    label->set_line_colors(array_of<Color>({IngameScreen::PROMPT_COLOR()}));
    label->set_line_color_splits(array_of<Int>({10}));
    label->set_line_colors_secondary(array_of<Color>({IngameScreen::DEFAULT_MESSAGE_COLOR}));
    label->set_line_color_splits_second(array_of<Int>({11}));
    label->set_line_colors_tertiary(array_of<Color>({IngameScreen::DIGIT_PLACEHOLDER_COLOR()}));
    assert_eq(label->line_color_splits_second.size(), 1);
    assert_eq(label->line_colors_tertiary[0], IngameScreen::DIGIT_PLACEHOLDER_COLOR());
    // Der zweite Umschaltpunkt muss RECHTS vom ersten liegen, sonst waere
    // der weisse Abschnitt leer.
    assert_true(label->line_color_splits_second[0] > label->line_color_splits[0]);
    label->free();
}

// Die Schablonenfarbe ist Farbindex 6 (Blau) -- `{1F}` ist PETSCII 31. Das
// Pruefmass haengt an der Palettentabelle, nicht an einer Literalkopie.
void TestBlueDigitPlaceholder::test_the_placeholder_colour_is_palette_index_six() {
    assert_eq(IngameScreen::DIGIT_PLACEHOLDER_COLOR(), C64Palette::color(6));
    assert_true(IngameScreen::DIGIT_PLACEHOLDER_COLOR() != IngameScreen::DEFAULT_MESSAGE_COLOR);
    assert_true(IngameScreen::DIGIT_PLACEHOLDER_COLOR() != IngameScreen::PROMPT_COLOR());
}

// --- Das Textfenster ---

// Die drei Abschnitte einer laufenden Mengenabfrage, direkt am Fenster.
void TestBlueDigitPlaceholder::test_the_screen_marks_prompt_digits_and_placeholder() {
    Ref<IngameScreen> screen = _screen();
    screen->show_input_prompt("-WIEVIEL? "_s, IngameScreen::PROMPT_COLOR());
    screen->update_input_prompt("-WIEVIEL? "_s, "400"_s, IngameScreen::PROMPT_COLOR(), 2);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    Int last = label->line_colors.size() - 1;
    assert_eq(label->line_colors[last], IngameScreen::PROMPT_COLOR(), "Aufforderung gelb"_s);
    assert_eq(label->line_color_splits[last], 10, "Ziffernfeld beginnt hinter der Aufforderung"_s);
    assert_eq(label->line_colors_secondary[last], IngameScreen::DEFAULT_MESSAGE_COLOR, "Ziffer weiss"_s);
    assert_eq(label->line_color_splits_second[last], 11, "Schablone ab der zweiten Stelle"_s);
    assert_eq(label->line_colors_tertiary[last], IngameScreen::DIGIT_PLACEHOLDER_COLOR(), "Rest blau"_s);
    screen->queue_free();
}

// Sind alle Stellen getippt, ist nichts mehr blau -- sonst faerbte der
// Port eine Ziffer ein, die im Original weiss steht.
void TestBlueDigitPlaceholder::test_a_full_field_has_no_blue_left() {
    Ref<IngameScreen> screen = _screen();
    screen->show_input_prompt("-WIEVIEL? "_s, IngameScreen::PROMPT_COLOR());
    screen->update_input_prompt("-WIEVIEL? "_s, "407"_s, IngameScreen::PROMPT_COLOR(), 0);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    Int last = label->line_colors.size() - 1;
    assert_eq(label->line_color_splits_second[last], -1, "kein zweiter Wechsel mehr"_s);
    screen->queue_free();
}

// Die Warnung der 70. Uebergabe: „jede vergessene Pflegestelle gibt
// Farbreste oder Indexfehler." Die Zeile muss beim Hochscrollen ihre
// Aufteilung MITNEHMEN, und die nachruckende Zeile darf keine erben.
void TestBlueDigitPlaceholder::test_the_split_travels_with_the_line_when_the_log_scrolls() {
    Ref<IngameScreen> screen = _screen();
    screen->show_input_prompt("-WIEVIEL? "_s, IngameScreen::PROMPT_COLOR());
    screen->update_input_prompt("-WIEVIEL? "_s, "400"_s, IngameScreen::PROMPT_COLOR(), 2);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    Int before = label->line_color_splits_second[label->line_colors.size() - 1];
    screen->append_message_line("DANACH"_s);
    Int last = label->line_colors.size() - 1;
    assert_eq(label->line_color_splits_second[last], -1, "die neue Zeile erbt nichts"_s);
    assert_eq(label->line_color_splits_second[last - 1], before, "die Mengenzeile behaelt ihre Aufteilung eine Position hoeher"_s);
    screen->queue_free();
}

// clear_message() muss beide neuen Felder mit zuruecksetzen -- sonst
// faerbte die naechste Partie eine unbeteiligte Zeile blau.
void TestBlueDigitPlaceholder::test_clearing_the_log_drops_every_split() {
    Ref<IngameScreen> screen = _screen();
    screen->show_input_prompt("-WIEVIEL? "_s, IngameScreen::PROMPT_COLOR());
    screen->update_input_prompt("-WIEVIEL? "_s, "4"_s, IngameScreen::PROMPT_COLOR(), 2);
    screen->clear_message();
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    for (Int value : label->line_color_splits_second) {
        assert_eq(value, -1, "nach clear_message() darf kein zweiter Wechsel stehen"_s);
    }
    screen->queue_free();
}

// --- Die Schablone als Ersatz des Eingabecursors (twni Z. 1133) ---

// Z. 1133 druckt KEIN `{C7}`: die Schablone tritt an die Stelle des
// Cursors. Das Leerzeichen hinter dem Fragezeichen kommt deshalb von ihr.
void TestBlueDigitPlaceholder::test_the_placeholder_replaces_the_input_cursor() {
    Ref<IngameScreen> screen = _screen();
    screen->append_message_line("WIEVIELE?"_s);
    screen->begin_digit_placeholder("00"_s);
    TypedArray<String> lines = screen->_message_lines;
    assert_eq(lines[lines.size() - 1], "WIEVIELE? 00"_s, "Leerzeichen plus Schablone"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    Int last = label->line_colors.size() - 1;
    assert_eq(label->line_color_splits_second[last], 10, "beide Nullen blau"_s);
    screen->queue_free();
}

// Z. 1135/1137 `PRINTU$;`: die Ziffer UEBERSCHREIBT eine Null, sie haengt
// sich nicht dahinter. Die Zeilenlaenge bleibt deshalb gleich.
void TestBlueDigitPlaceholder::test_a_typed_digit_overwrites_a_zero_instead_of_appending() {
    Ref<IngameScreen> screen = _screen();
    screen->append_message_line("WIEVIELE?"_s);
    screen->begin_digit_placeholder("00"_s);
    Int length_before = screen->_message_lines[screen->_message_lines.size() - 1].length();
    screen->update_digit_placeholder("7"_s, 2);
    String line = screen->_message_lines[screen->_message_lines.size() - 1];
    assert_eq(line, "WIEVIELE? 70"_s, "die 7 ersetzt die erste Null"_s);
    assert_eq(line.length(), length_before, "die Zeile wird nicht laenger"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    Int last = label->line_colors.size() - 1;
    assert_eq(label->line_color_splits[last], 10, "Ziffernfeld ab Spalte 10"_s);
    assert_eq(label->line_color_splits_second[last], 11, "nur noch die zweite Stelle ist blau"_s);
    screen->queue_free();
}

// --- Die vier Portsysteme ---

// Die Regel des Fackelkaufs (`twni` Z. 1133) traegt die Schablone in den
// Daten, die Hundert-Muenzen-Frage (Z. 3058) NICHT -- dort druckt das
// Original `{C7}{9D}`, also den gewoehnlichen Cursor.
void TestBlueDigitPlaceholder::test_only_the_torch_rule_carries_a_placeholder() {
    Ref<FileAccess> file = FileAccess::open("res://data/quests/dialogue_rules.json"_s, FileAccess::READ);
    assert_true(file != nullptr);
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    assert_true(is<Dictionary>(parsed));
    Int found = 0;
    Int with_placeholder = 0;
    Array stack = array({parsed});
    while (!stack.is_empty()) {
        Variant node = stack.pop_back();
        if (is<Dictionary>(node)) {
            Dictionary dict = node.to<Dictionary>();
            if (dict.has("quantity_prompt"_s)) {
                found += 1;
                Dictionary prompt = dict["quantity_prompt"_s].to<Dictionary>();
                if (!to_string(prompt.get("placeholder"_s, ""_s)).is_empty()) {
                    with_placeholder += 1;
                    assert_eq(
                        to_string(prompt["placeholder"_s]).length(), to_int(prompt.get("digits"_s, 0)),
                        "Schablone und Stellenzahl muessen zusammenpassen"_s);
                }
            }
            for (Variant value : dict.values()) {
                stack.append(value);
            }
        } else if (is<Array>(node)) {
            for (Variant value : each<Variant>(node)) {
                stack.append(value);
            }
        }
    }
    assert_eq(found, 2, "zwei Mengenabfragen in den Regeln"_s);
    assert_eq(with_placeholder, 1, "nur der Fackelkauf hat die blaue Schablone"_s);
}

// Kampf (`twna` Z. 315) und Zaubermenue (`twnm`/`twnp` Z. 4204) benutzen
// dieselbe dreistellige Abfrage -- die Konstanten muessen deshalb
// uebereinstimmen.
void TestBlueDigitPlaceholder::test_both_heal_amount_prompts_agree_on_three_digits() {
    assert_eq(CombatFieldController::HEAL_AMOUNT_DIGITS, 3);
    assert_eq(NonCombatSpellConversation::HEAL_AMOUNT_DIGITS, 3);
    assert_eq(
        CombatFieldController::HEAL_AMOUNT_PROMPT, NonCombatSpellConversation::HEAL_AMOUNT_LABEL,
        "dieselbe Aufforderung, dieselbe Feldposition"_s);
}

// Das Kartenspiel (`twnj` Z. 4120) haelt seine zwei Stellen als
// Platzhaltertext -- Laenge und Schablone duerfen nicht auseinanderlaufen.
void TestBlueDigitPlaceholder::test_the_bet_placeholder_is_two_digits() {
    assert_eq(GamblingConversation::BET_PLACEHOLDER, "00"_s);
    assert_eq(GamblingConversation::BET_PLACEHOLDER.length(), 2);
}

static const ClassBinder<TestBlueDigitPlaceholder> binder_TestBlueDigitPlaceholder(
    "TestBlueDigitPlaceholder", "res://tests/test_blue_digit_placeholder.gd", [](ClassInfo& c) {
        c.test(
            "test_the_label_can_paint_three_colours_in_one_line",
            &TestBlueDigitPlaceholder::test_the_label_can_paint_three_colours_in_one_line);
        c.test(
            "test_the_placeholder_colour_is_palette_index_six",
            &TestBlueDigitPlaceholder::test_the_placeholder_colour_is_palette_index_six);
        c.test(
            "test_the_screen_marks_prompt_digits_and_placeholder",
            &TestBlueDigitPlaceholder::test_the_screen_marks_prompt_digits_and_placeholder);
        c.test("test_a_full_field_has_no_blue_left", &TestBlueDigitPlaceholder::test_a_full_field_has_no_blue_left);
        c.test(
            "test_the_split_travels_with_the_line_when_the_log_scrolls",
            &TestBlueDigitPlaceholder::test_the_split_travels_with_the_line_when_the_log_scrolls);
        c.test("test_clearing_the_log_drops_every_split", &TestBlueDigitPlaceholder::test_clearing_the_log_drops_every_split);
        c.test("test_the_placeholder_replaces_the_input_cursor", &TestBlueDigitPlaceholder::test_the_placeholder_replaces_the_input_cursor);
        c.test(
            "test_a_typed_digit_overwrites_a_zero_instead_of_appending",
            &TestBlueDigitPlaceholder::test_a_typed_digit_overwrites_a_zero_instead_of_appending);
        c.test("test_only_the_torch_rule_carries_a_placeholder", &TestBlueDigitPlaceholder::test_only_the_torch_rule_carries_a_placeholder);
        c.test(
            "test_both_heal_amount_prompts_agree_on_three_digits",
            &TestBlueDigitPlaceholder::test_both_heal_amount_prompts_agree_on_three_digits);
        c.test("test_the_bet_placeholder_is_two_digits", &TestBlueDigitPlaceholder::test_the_bet_placeholder_is_two_digits);
    });

}  // namespace ddd
