// Uebersetzt aus tests/test_gaht_bard_song.gd
#include "tests/suite.h"

#include "game/ui/ingame_screen.h"

namespace ddd {

// Abweichung Nr. 108: das Lied des Gauklers in Gaht (`twnf` Z. 436/437 →
// 2210-2248) fehlte im Port vollständig. Es ist der einzige Ort im Spiel,
// der die Glasflöte, ihre Wirkung auf den Kristall und ihren Verbleib
// ("GESTOHLEN ... ALS ICH EINMAL IN MUBRAK WAR") nennt.
//
//   436 IFH=16ANDN$="LIED"THENPRINT"ER{13}":GOTO2210
//   437 IFH=16ANDN$="SING"THENPRINT"E{13}":GOTO2210
//
// Geprüft wird die REGEL, nicht der Wortlaut allein:
// - beide Schlüsselwörter führen auf denselben Block, aber mit
//   VERSCHIEDENER Wortergänzung (Z. 436 "ER", Z. 437 "E"),
// - das Lied liegt zwischen zwei J/N-Fragen (Z. 2210 und Z. 2244), und
//   erst das zweite "J" gibt den Mubrak-Hinweis frei,
// - jede Strophe ist durch eine Leerzeile getrennt (`SYS5681:SYS5681`).
//
// Bewegliches Prüfmaß: `test_the_hint_hangs_behind_the_second_question()`
// verlangt, dass die Mubrak-Zeilen NICHT in den Frageblöcken stehen. Eine
// Umsetzung, die das Lied samt Schluss in einem Rutsch ausgibt, wird dort
// rot -- und wäre nicht originalgetreu, weil ein "N" auf die zweite Frage
// den Hinweis im Original verschluckt.
class TestGahtBardSong : public McpTestSuite {
    DDD_CLASS(TestGahtBardSong, McpTestSuite)
public:
    inline static const String RULES_PATH = "res://data/quests/dialogue_rules.json"_s;
    inline static const String BARD = "gaht_elf_girl_01"_s;
    inline static const String MUBRAK_LINE = "IN MUBRAK WAR."_s;

    String suite_name() override;
    Array _rules();
    Dictionary _rule(String keyword);
    void test_both_keywords_lead_to_the_same_song();
    void test_the_two_keywords_carry_different_echoes();
    void test_the_song_sits_between_two_questions();
    void test_the_hint_hangs_behind_the_second_question();
    void test_the_verses_are_separated_by_blank_lines();
    void test_the_song_has_the_four_original_page_breaks();
    void test_no_line_is_wider_than_the_message_window();
};

String TestGahtBardSong::suite_name() {
    return "gaht_bard_song"_s;
}

Array TestGahtBardSong::_rules() {
    Ref<FileAccess> file = FileAccess::open(RULES_PATH, FileAccess::READ);
    assert_true(file != nullptr, "dialogue_rules.json fehlt"_s);
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    return parsed.to<Dictionary>().get("dialogue_rules"_s, Array()).to<Array>();
}

Dictionary TestGahtBardSong::_rule(String keyword) {
    for (Variant rule : _rules()) {
        if (to_string(invoke(rule, "get"_s, "location_id"_s, ""_s)) != "gaht"_s) {
            continue;
        }
        if (to_string(invoke(rule, "get"_s, "npc_id"_s, ""_s)) != BARD) {
            continue;
        }
        if (to_string(invoke(rule, "get"_s, "normalized_text"_s, ""_s)) == keyword) {
            return rule.to<Dictionary>();
        }
    }
    return Dictionary();
}

void TestGahtBardSong::test_both_keywords_lead_to_the_same_song() {
    Dictionary lied = _rule("LIED"_s);
    Dictionary sing = _rule("SING"_s);
    assert_false(lied.is_empty(), "LIED fehlt beim Gaukler"_s);
    assert_false(sing.is_empty(), "SING fehlt beim Gaukler"_s);
    assert_eq(lied.get("confirm_gates"_s), sing.get("confirm_gates"_s), "Z. 436/437 springen beide auf Z. 2210"_s);
    assert_eq(lied.get("messages"_s), sing.get("messages"_s));
}

// Die Wortergänzung ist der einzige Unterschied der beiden Zeilen -- und
// sie ist verschieden. Ein gemeinsamer Wert wäre für eines der beiden
// Wörter falsch.
void TestGahtBardSong::test_the_two_keywords_carry_different_echoes() {
    assert_eq(to_string(_rule("LIED"_s).get("echo"_s, ""_s)), "ER"_s, "twnf Z. 436 druckt ER (LIEDER)"_s);
    assert_eq(to_string(_rule("SING"_s).get("echo"_s, ""_s)), "E"_s, "twnf Z. 437 druckt E (SINGE)"_s);
}

// Zwei J/N-Fragen, das Lied dazwischen: Z. 2210 fragt, Z. 2214-2243 singt,
// Z. 2244 fragt erneut.
void TestGahtBardSong::test_the_song_sits_between_two_questions() {
    Array gates = _rule("LIED"_s).get("confirm_gates"_s, Array()).to<Array>();
    assert_eq(gates.size(), 2, "Z. 2210 und Z. 2244 sind zwei getrennte GOSUB970"_s);
    Dictionary first = gates[0].to<Dictionary>();
    Dictionary second = gates[1].to<Dictionary>();
    assert_eq(first.get("prompt_messages"_s), array({"SOLL ICH DIR"_s, "MAL ETWAS"_s, "VORSINGEN?"_s}));
    Array song = second.get("prompt_messages"_s, Array()).to<Array>();
    assert_eq(to_string(song[0]), "ICH HATTE MAL"_s, "Z. 2214"_s);
    assert_eq(to_string(song[song.size() - 1]), "GEFALLEN?"_s, "Z. 2244 schliesst mit der zweiten Frage"_s);
    // Z. 2212 bzw. Z. 2245 -> 2212: beide Absagen enden auf demselben Satz.
    assert_eq(first.get("decline_messages"_s), array({"WIE DU MEINST."_s}));
    assert_eq(second.get("decline_messages"_s), array({"WIE DU MEINST."_s}));
}

// Bewegliches Prüfmaß: der Mubrak-Hinweis hängt HINTER der zweiten Frage.
// Steht er in einem der Frageblöcke, bekäme ihn auch, wer "N" antwortet.
void TestGahtBardSong::test_the_hint_hangs_behind_the_second_question() {
    Dictionary rule = _rule("LIED"_s);
    Array messages = rule.get("messages"_s, Array()).to<Array>();
    assert_true(messages.has(MUBRAK_LINE), "Z. 2248 fehlt im Erfolgszweig"_s);
    for (Variant gate : each<Variant>(rule.get("confirm_gates"_s, Array()))) {
        Array prompt = gate.to<Dictionary>().get("prompt_messages"_s, Array()).to<Array>();
        assert_false(prompt.has(MUBRAK_LINE), "Der Hinweis darf nicht schon in der Frage stehen"_s);
    }
}

// `SYS5681:SYS5681` vor einer Strophe ist eine Leerzeile. Ohne sie stünde
// das Lied als Textblock statt als Gedicht.
void TestGahtBardSong::test_the_verses_are_separated_by_blank_lines() {
    Array song = _rule("LIED"_s).get("confirm_gates"_s, Array())[1].to<Dictionary>().get("prompt_messages"_s, Array()).to<Array>();
    Int blanks = 0;
    for (Variant line : song) {
        if (to_string(line).is_empty()) {
            blanks += 1;
        }
    }
    assert_eq(blanks, 12, "twnf Z. 2216/2218/2220/2224/2226/2228/2232/2234/2236/2240/2242/2243 -- zwoelf doppelte SYS5681"_s);
}

// Die vier `GOSUB960` (Z. 2222/2230/2238/2244) sind Wartepunkte -- das Lied
// füllt das zwölfzeilige Fenster mehrfach.
void TestGahtBardSong::test_the_song_has_the_four_original_page_breaks() {
    Dictionary second = _rule("LIED"_s).get("confirm_gates"_s, Array())[1].to<Dictionary>();
    Array breaks = second.get("prompt_messages_page_break_after"_s, Array()).to<Array>();
    assert_eq(breaks.size(), 4, "Z. 2222/2230/2238/2244 sind vier GOSUB960"_s);
    Array song = second.get("prompt_messages"_s, Array()).to<Array>();
    assert_eq(to_string(song[to_int(breaks[0])]), "BERKRAFT BESASS"_s, "erster Wartepunkt hinter Z. 2220"_s);
    assert_eq(to_string(song[to_int(breaks[1])]), "LIED DURCH'S ALL"_s, "zweiter hinter Z. 2228"_s);
    assert_eq(to_string(song[to_int(breaks[2])]), "HOFFNUNGSFROH"_s, "dritter hinter Z. 2236"_s);
    assert_eq(to_string(song[to_int(breaks[3])]), "DICH ZU BRINGEN"_s, "vierter hinter Z. 2243"_s);
}

// Keine Zeile darf breiter sein als das Meldungsfenster (siehe Nr. 103) --
// bei einem gereimten Text fällt ein Nachbruch besonders auf.
void TestGahtBardSong::test_no_line_is_wider_than_the_message_window() {
    Dictionary rule = _rule("LIED"_s);
    Array all_lines;
    for (Variant gate : each<Variant>(rule.get("confirm_gates"_s, Array()))) {
        all_lines.append_array(gate.to<Dictionary>().get("prompt_messages"_s, Array()).to<Array>());
        all_lines.append_array(gate.to<Dictionary>().get("decline_messages"_s, Array()).to<Array>());
    }
    all_lines.append_array(rule.get("messages"_s, Array()).to<Array>());
    for (Variant line : all_lines) {
        assert_true(
            to_string(line).length() <= IngameScreen::MESSAGE_LOG_LINE_WIDTH,
            "\"%s\" ist %d Zeichen breit"_s % array({line, to_string(line).length()}));
    }
}

static const ClassBinder<TestGahtBardSong> binder_TestGahtBardSong(
    "TestGahtBardSong", "res://tests/test_gaht_bard_song.gd", [](ClassInfo& c) {
        c.test("test_both_keywords_lead_to_the_same_song", &TestGahtBardSong::test_both_keywords_lead_to_the_same_song);
        c.test("test_the_two_keywords_carry_different_echoes", &TestGahtBardSong::test_the_two_keywords_carry_different_echoes);
        c.test("test_the_song_sits_between_two_questions", &TestGahtBardSong::test_the_song_sits_between_two_questions);
        c.test("test_the_hint_hangs_behind_the_second_question", &TestGahtBardSong::test_the_hint_hangs_behind_the_second_question);
        c.test("test_the_verses_are_separated_by_blank_lines", &TestGahtBardSong::test_the_verses_are_separated_by_blank_lines);
        c.test("test_the_song_has_the_four_original_page_breaks", &TestGahtBardSong::test_the_song_has_the_four_original_page_breaks);
        c.test("test_no_line_is_wider_than_the_message_window", &TestGahtBardSong::test_no_line_is_wider_than_the_message_window);
    });

}  // namespace ddd
