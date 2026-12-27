// Uebersetzt aus tests/test_castle_bard_evil_name_hint.gd
#include "tests/suite.h"

#include "game/ui/ingame_screen.h"

namespace ddd {

// Abweichung Nr. 107: der Barde im Schloss beantwortet HELF/HILF im
// Original mit dem längsten Questhinweis des ganzen Treibers -- im Port
// antwortete er "DAZU KANN ICH DIR NICHTS SAGEN."
//
//   twnc 439 IFH=10AND(N$="HELF"ORN$="HILF")GOTO1250
//       1250 PRINT"E{13}":GOSUB800:PRINT"DER NAME DES{13}":…
//       1255 GOSUB960:PRINT"DIE ZAUBERER{13}":…
//       1257 SYS5681:PRINT"FRAGE SIE NACH{13}":SYS5681:PRINT"DEM BÖSEN.%{13}":GOTO400
//
// Geprüft wird die REGEL ("der Barde -- und nur er -- kennt beide
// Schreibungen"), nicht der Wortlaut allein. Das bewegliche Prüfmaß ist
// `test_no_other_castle_npc_answers_helf()`: `IFH=10AND…` bindet die
// Antwort an die Rolle, ein pauschal für das Schloss eingetragenes
// Schlüsselwort wird dort rot.
class TestCastleBardEvilNameHint : public McpTestSuite {
    DDD_CLASS(TestCastleBardEvilNameHint, McpTestSuite)
public:
    inline static const String RULES_PATH = "res://data/quests/dialogue_rules.json"_s;
    inline static const String BARD = "castle_bard_01"_s;
    // Z. 1250-1257, eine Zeile je `PRINT`.
    static const TypedArray<String>& EXPECTED_MESSAGES();
    // Z. 1255 beginnt mit `GOSUB960` -- der Wartepunkt steht hinter "WILLST."
    // (Index 8), nicht irgendwo sonst.
    static constexpr Int EXPECTED_PAGE_BREAK = 8;

    String suite_name() override;
    Array _rules();
    Dictionary _castle_rule(String npc_id, String keyword);
    void test_the_bard_answers_both_helf_and_hilf();
    void test_the_hint_matches_lines_1250_to_1257();
    void test_no_other_castle_npc_answers_helf();
    void test_no_line_is_wider_than_the_message_window();
};

const TypedArray<String>& TestCastleBardEvilNameHint::EXPECTED_MESSAGES() {
    static const TypedArray<String> value = array_of<String>(
        {"DER NAME DES"_s, "BÖSEN, DEN NIE-"_s, "MAND AUSSPRECHEN"_s, "DARF, OHNE ZU"_s, "VERBRENNEN, IST"_s, "WICHTIG, WENN"_s,
         "DU DAS BÖSE"_s, "VERNICHTEN"_s, "WILLST."_s, "DIE ZAUBERER"_s, "DER BEIDEN"_s, "ZIRKEL WISSEN"_s, "ETWAS DARÜBER."_s,
         "FRAGE SIE NACH"_s, "DEM BÖSEN."_s});
    return value;
}

String TestCastleBardEvilNameHint::suite_name() {
    return "castle_bard_evil_name_hint"_s;
}

Array TestCastleBardEvilNameHint::_rules() {
    Ref<FileAccess> file = FileAccess::open(RULES_PATH, FileAccess::READ);
    assert_true(file != nullptr, "dialogue_rules.json fehlt"_s);
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    return parsed.to<Dictionary>().get("dialogue_rules"_s, Array()).to<Array>();
}

Dictionary TestCastleBardEvilNameHint::_castle_rule(String npc_id, String keyword) {
    for (Variant rule : _rules()) {
        if (to_string(invoke(rule, "get"_s, "location_id"_s, ""_s)) != "castle"_s) {
            continue;
        }
        if (to_string(invoke(rule, "get"_s, "npc_id"_s, ""_s)) != npc_id) {
            continue;
        }
        if (to_string(invoke(rule, "get"_s, "normalized_text"_s, ""_s)) == keyword) {
            return rule.to<Dictionary>();
        }
    }
    return Dictionary();
}

// Die Regel, Teil 1: beide Schreibungen führen auf denselben Block. Im
// Original steht dafür ein einziges `OR` in Z. 439.
void TestCastleBardEvilNameHint::test_the_bard_answers_both_helf_and_hilf() {
    Dictionary helf = _castle_rule(BARD, "HELF"_s);
    Dictionary hilf = _castle_rule(BARD, "HILF"_s);
    assert_false(helf.is_empty(), "Der Barde hat keine HELF-Regel"_s);
    assert_false(hilf.is_empty(), "Der Barde hat keine HILF-Regel"_s);
    assert_eq(helf.get("messages"_s), hilf.get("messages"_s), "twnc Z. 439 führt beide auf Z. 1250"_s);
    assert_eq(helf.get("echo"_s), hilf.get("echo"_s), "Beide bekommen die Ergänzung aus Z. 1250"_s);
}

// Die Regel, Teil 2: Wortlaut und Wartepunkt stehen an den Original-Zeilen.
void TestCastleBardEvilNameHint::test_the_hint_matches_lines_1250_to_1257() {
    Dictionary rule = _castle_rule(BARD, "HELF"_s);
    assert_false(rule.is_empty(), "Der Barde hat keine HELF-Regel"_s);
    Array messages = rule.get("messages"_s, Array()).to<Array>();
    assert_eq(messages.size(), EXPECTED_MESSAGES().size());
    for (Int i = 0, i_end = EXPECTED_MESSAGES().size(); i < i_end; ++i) {
        assert_eq(to_string(messages[i]), EXPECTED_MESSAGES()[i], "Zeile %d weicht ab"_s % i);
    }
    Array breaks = rule.get("messages_page_break_after"_s, Array()).to<Array>();
    assert_eq(breaks.size(), 1, "Z. 1255 ist der einzige GOSUB960 des Blocks"_s);
    assert_eq(to_int(breaks[0]), EXPECTED_PAGE_BREAK, "Der Wartepunkt steht hinter WILLST."_s);
    // Z. 1250 `PRINT"E{13}"` -- der Barde vervollständigt HELF/HILF zu
    // HELFE/HILFE, nicht zu HELFEN.
    assert_eq(to_string(rule.get("echo"_s, ""_s)), "E"_s);
}

// Bewegliches Prüfmaß: `IFH=10AND…` bindet die Antwort an die Rolle. Kein
// anderer Schloss-NPC darf sie tragen.
void TestCastleBardEvilNameHint::test_no_other_castle_npc_answers_helf() {
    TypedArray<String> owners;
    for (Variant rule : _rules()) {
        if (to_string(invoke(rule, "get"_s, "location_id"_s, ""_s)) != "castle"_s) {
            continue;
        }
        if (one_of(to_string(invoke(rule, "get"_s, "normalized_text"_s, ""_s)), {"HELF"_s, "HILF"_s})) {
            owners.append(to_string(invoke(rule, "get"_s, "npc_id"_s, ""_s)));
        }
    }
    assert_eq(owners.size(), 2, "Erwartet genau zwei Regeln (HELF und HILF), gefunden: %s"_s % array({owners}));
    for (String owner : owners) {
        assert_eq(owner, BARD, "twnc Z. 439 bindet HELF/HILF an H=10 (den Barden)"_s);
    }
}

// Keine Zeile darf breiter als das Meldungsfenster sein -- das Original
// bricht in Z. 1250-1257 selbst um, und der Umbruch des Fensters ist
// zeichenbasiert (siehe Nr. 103).
void TestCastleBardEvilNameHint::test_no_line_is_wider_than_the_message_window() {
    Dictionary rule = _castle_rule(BARD, "HELF"_s);
    for (Variant line : each<Variant>(rule.get("messages"_s, Array()))) {
        assert_true(
            to_string(line).length() <= IngameScreen::MESSAGE_LOG_LINE_WIDTH,
            "\"%s\" ist %d Zeichen breit"_s % array({line, to_string(line).length()}));
    }
}

static const ClassBinder<TestCastleBardEvilNameHint> binder_TestCastleBardEvilNameHint(
    "TestCastleBardEvilNameHint", "res://tests/test_castle_bard_evil_name_hint.gd", [](ClassInfo& c) {
        c.test("test_the_bard_answers_both_helf_and_hilf", &TestCastleBardEvilNameHint::test_the_bard_answers_both_helf_and_hilf);
        c.test("test_the_hint_matches_lines_1250_to_1257", &TestCastleBardEvilNameHint::test_the_hint_matches_lines_1250_to_1257);
        c.test("test_no_other_castle_npc_answers_helf", &TestCastleBardEvilNameHint::test_no_other_castle_npc_answers_helf);
        c.test("test_no_line_is_wider_than_the_message_window", &TestCastleBardEvilNameHint::test_no_line_is_wider_than_the_message_window);
    });

}  // namespace ddd
