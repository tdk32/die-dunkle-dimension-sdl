// Uebersetzt aus tests/test_dialogue_rule_echoes.gd
#include "tests/suite.h"

#include "game/ui/ingame_screen.h"

namespace ddd {

// Die Wortergänzungen der Schlüsselwort-Antworten.
//
// Das Original tippt nur vier Buchstaben, die Sprungzeile beginnt aber mit
// dem Rest des Wortes: `TAFE` + `L`, `BLAS` + `ROHR`, `MUBR` + `AK`. Das ist
// nicht bloß Kosmetik — bei den Gaht-Hinweisen wird ein Wort erst durch die
// Ergänzung lesbar, und ohne sie steht im Textfenster ein Wortfragment.
//
// Die Ergänzung steht **nirgends in einer Tabelle**: sie muss je Regel aus
// dem führenden `PRINT` der Sprungzeile abgelesen werden. Deshalb prüft
// diese Suite jede einzelne gegen ihre Belegzeile.
class TestDialogueRuleEchoes : public McpTestSuite {
    DDD_CLASS(TestDialogueRuleEchoes, McpTestSuite)
public:
    // npc_id + Schlüsselwort -> [Ergänzung, Belegzeile]
    static const Dictionary& EXPECTED();

    String suite_name() override;
    Array _rules();
    void test_no_rule_is_left_without_an_echo();
    void test_every_repaired_echo_matches_its_source_line();
    void test_echo_completes_the_typed_word();
    void test_echoes_fit_the_message_window();
};

String TestDialogueRuleEchoes::suite_name() {
    return "dialogue_rule_echoes"_s;
}

const Dictionary& TestDialogueRuleEchoes::EXPECTED() {
    static const Dictionary value = dict(
        {{"castle_king_01|TOCH"_s, array_of<String>({"TER"_s, "ddd.twnc.prg Z. 1113"_s})},
         {"castle_king_01|ABKO"_s, array_of<String>({"MMEN"_s, "ddd.twnc.prg Z. 1115"_s})},
         {"castle_king_01|MUBR"_s, array_of<String>({"AK"_s, "ddd.twnc.prg Z. 2000"_s})},
         {"castle_queen_01|VERZ"_s, array_of<String>({"WEIFELT"_s, "ddd.twnc.prg Z. 1142"_s})},
         {"castle_queen_01|TOCH"_s, array_of<String>({"TER"_s, "ddd.twnc.prg Z. 1144"_s})},
         {"castle_queen_01|LIND"_s, array_of<String>({"WURM"_s, "ddd.twnc.prg Z. 1152"_s})},
         {"castle_queen_01|ABKO"_s, array_of<String>({"MMEN"_s, "ddd.twnc.prg Z. 1154"_s})},
         {"damraskan_armorer_01|MAGI"_s,
          array_of<String>(
              {"SCHE RÜST."_s, "ddd.twnh.prg Z. 1130"_s})},  // Z. 1135 druckt nur ein Leerzeichen -- die einzige Regel ohne echte
                                                             // Ergänzung, bewusst ausgeschrieben statt weggelassen.

         {"damraskan_armorer_01|HELD"_s, array_of<String>({" "_s, "ddd.twnh.prg Z. 1135"_s})},
         {"gaht_elf_girl_02|ELBE"_s, array_of<String>({"NBOGEN"_s, "ddd.twnf.prg Z. 1130"_s})},
         {"gaht_weaponsmith_01|ELBE"_s, array_of<String>({"NBOGEN"_s, "ddd.twnf.prg Z. 1140"_s})},
         {"gaht_weaponsmith_01|THYR"_s,
          array_of<String>({"A"_s, "ddd.twnf.prg Z. 1144"_s})},  // Z. 1120 druckt "TUNG" -- RUES gehoert hier dem Saeufer EDIPON (Z. 416),
                                                                 // nicht dem Ruestungsmacher (Z. 404).

         {"damraskan_drunkard_01|RUES"_s, array_of<String>({"TUNG"_s, "ddd.twnh.prg Z. 1120"_s})},
         {"mubrak_beggar_01|BETT"_s, array_of<String>({"LER"_s, "ddd.twnj.prg Z. 422/1120"_s})},
         {"mubrak_beggar_01|FLOE"_s, array_of<String>({"TE"_s, "ddd.twnj.prg Z. 1130"_s})},
         {"mubrak_fire_devil_01|EICH"_s, array_of<String>({"ENDOLCH"_s, "ddd.twnj.prg Z. 1210"_s})},
         {"mubrak_fire_devil_01|FULG"_s,
          array_of<String>({"AR"_s, "ddd.twnj.prg Z. 1220"_s})},  // Z. 1187 druckt nur ein Leerzeichen, wie Z. 1135 bei HELD.

         {"mubrak_player_02|GELD"_s, array_of<String>({" "_s, "ddd.twnj.prg Z. 1187"_s})},
         {"mubrak_player_03|SPIE"_s, array_of<String>({"LER"_s, "ddd.twnj.prg Z. 1160"_s})},
         {"mubrak_player_03|PLEI"_s, array_of<String>({"TE"_s, "ddd.twnj.prg Z. 1162"_s})},
         {"mubrak_weaponsmith_01|BLAS"_s, array_of<String>({"ROHR"_s, "ddd.twnj.prg Z. 2200"_s})}});
    return value;
}

Array TestDialogueRuleEchoes::_rules() {
    Ref<FileAccess> file = FileAccess::open("res://data/quests/dialogue_rules.json"_s, FileAccess::READ);
    assert_true(file != nullptr, "dialogue_rules.json fehlt"_s);
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    return parsed.to<Dictionary>().get("dialogue_rules"_s, Array()).to<Array>();
}

void TestDialogueRuleEchoes::test_no_rule_is_left_without_an_echo() {
    // Der eigentliche Befund: 18 der 41 Regeln zeigten das getippte
    // Vierbuchstabenwort unvollständig an.
    TypedArray<String> without;
    for (Variant rule : _rules()) {
        Dictionary entry = rule.to<Dictionary>();
        // Die eine belegte Ausnahme: `twng` Z. 1120 der G64 lautet
        // `PRINT"{11}{13}"` und druckt an der Cursorstelle NICHTS -- das
        // Schluesselwort `OPEC` ist schon das ganze Wort, es gibt nichts zu
        // ergaenzen. Diese Regeln tragen deshalb `echo_keeps_cursor` statt
        // einer Ergaenzung; geprueft werden sie in der Suite
        // `keyword_echo_cursor` (Abweichung Nr. 214.8.2), die auch
        // sicherstellt, dass es bei den 21 Ackbah-Regeln bleibt.
        if (truthy(entry.get("echo_keeps_cursor"_s, false))) {
            continue;
        }
        if (to_string(entry.get("echo"_s, ""_s)).is_empty()) {
            without.append("%s|%s"_s % array({entry.get("npc_id"_s, ""_s), entry.get("input_text"_s, ""_s)}));
        }
    }
    assert_eq(without, TypedArray<String>(), "Regeln ohne Wortergänzung: %s"_s % array({without}));
}

void TestDialogueRuleEchoes::test_every_repaired_echo_matches_its_source_line() {
    TypedArray<String> seen;
    for (Variant rule : _rules()) {
        Dictionary entry = rule.to<Dictionary>();
        String key = "%s|%s"_s % array({entry.get("npc_id"_s, ""_s), entry.get("input_text"_s, ""_s)});
        if (!EXPECTED().has(key)) {
            continue;
        }
        seen.append(key);
        Array want = EXPECTED()[key].to<TypedArray<String>>();
        assert_eq(to_string(entry.get("echo"_s, ""_s)), to_string(want[0]), "Ergänzung %s (%s)"_s % array({key, want[1]}));
    }
    assert_eq(seen.size(), EXPECTED().size(), "nicht alle erwarteten Regeln gefunden: %s"_s % array({seen}));
}

void TestDialogueRuleEchoes::test_echo_completes_the_typed_word() {
    // Zusammengesetzt muss ein sinnvolles Wort entstehen -- die Probe darauf,
    // dass keine Ergänzung an der falschen Regel hängt.
    Dictionary expected_words = dict(
        {{"castle_king_01|MUBR"_s, "MUBRAK"_s},
         {"castle_queen_01|LIND"_s, "LINDWURM"_s},
         {"castle_queen_01|VERZ"_s, "VERZWEIFELT"_s},
         {"gaht_weaponsmith_01|ELBE"_s, "ELBENBOGEN"_s},
         {"gaht_weaponsmith_01|THYR"_s, "THYRA"_s},
         {"mubrak_weaponsmith_01|BLAS"_s, "BLASROHR"_s},
         {"mubrak_fire_devil_01|EICH"_s, "EICHENDOLCH"_s},
         {"mubrak_beggar_01|BETT"_s, "BETTLER"_s},
         {"mubrak_beggar_01|FLOE"_s, "FLOETE"_s},
         {"mubrak_player_03|SPIE"_s, "SPIELER"_s},
         {"mubrak_fire_devil_01|FULG"_s, "FULGAR"_s},
         {"damraskan_drunkard_01|RUES"_s, "RUESTUNG"_s}});
    for (Variant rule : _rules()) {
        Dictionary entry = rule.to<Dictionary>();
        String key = "%s|%s"_s % array({entry.get("npc_id"_s, ""_s), entry.get("input_text"_s, ""_s)});
        if (!expected_words.has(key)) {
            continue;
        }
        String word = to_string(entry.get("input_text"_s, ""_s)) + to_string(entry.get("echo"_s, ""_s));
        assert_eq(word, to_string(expected_words[key]), "zusammengesetztes Wort bei %s"_s % key);
    }
}

void TestDialogueRuleEchoes::test_echoes_fit_the_message_window() {
    // Wort und Ergänzung stehen im Original in derselben Zeile wie der
    // Cursor; das Textfenster ist 16 Zeichen breit und bricht rein
    // zeichenbasiert um.
    for (Variant rule : _rules()) {
        Dictionary entry = rule.to<Dictionary>();
        Int length = to_string(entry.get("input_text"_s, ""_s)).length() + to_string(entry.get("echo"_s, ""_s)).length();
        assert_true(
            length <= IngameScreen::MESSAGE_LOG_LINE_WIDTH,
            "%s|%s ist mit %d Zeichen zu lang"_s % array({entry.get("npc_id"_s, ""_s), entry.get("input_text"_s, ""_s), length}));
    }
}

static const ClassBinder<TestDialogueRuleEchoes> binder_TestDialogueRuleEchoes(
    "TestDialogueRuleEchoes", "res://tests/test_dialogue_rule_echoes.gd", [](ClassInfo& c) {
        c.test("test_no_rule_is_left_without_an_echo", &TestDialogueRuleEchoes::test_no_rule_is_left_without_an_echo);
        c.test(
            "test_every_repaired_echo_matches_its_source_line", &TestDialogueRuleEchoes::test_every_repaired_echo_matches_its_source_line);
        c.test("test_echo_completes_the_typed_word", &TestDialogueRuleEchoes::test_echo_completes_the_typed_word);
        c.test("test_echoes_fit_the_message_window", &TestDialogueRuleEchoes::test_echoes_fit_the_message_window);
    });

}  // namespace ddd
