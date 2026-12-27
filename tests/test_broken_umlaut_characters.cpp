// Uebersetzt aus tests/test_broken_umlaut_characters.gd
#include "tests/suite.h"

#include "game/magic/non_combat_spell_conversation.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Kaputte Zeichen in Anzeigetexten (Abweichung Nr. 132).
//
// In `non_combat_spell_conversation.gd` stand bis zum 2026-08-21 ein
// echtes Fragezeichen (0x3F) mitten in zwei Woertern -- "AUSGEL?ST" und
// "M?CHTEST". Kein Anzeigefehler, sondern ein Byte im Quelltext, und zwar
// an einer Stelle, die der Spieler sieht: der Bannbrecher-Ansage in
// Tempel, Turm und Schaedelfeste (`twnk`/`twnl`/`twnq` Z. 3000-3004).
//
// Diese Suite sucht die ganze Klasse: ein `?` mitten in einem Wort ist in
// einem deutschen Grossbuchstabentext immer ein verungluecktes Ä, Ö oder Ü.
// Am Satzende ist es dagegen ein normales Fragezeichen -- "DAS?",
// "DEIN BEGEHR?", "KENNST DU DIE REGELN?".
class TestBrokenUmlautCharacters : public McpTestSuite {
    DDD_CLASS(TestBrokenUmlautCharacters, McpTestSuite)
public:
    // Ein `?` gilt als verunglueckt, wenn links UND rechts ein Buchstabe steht.
    inline static const String SUSPECT = "?"_s;

    String suite_name() override;
    void _scan_directory(String path, TypedArray<String> found);
    bool _is_letter(String c);
    void test_no_display_text_carries_a_broken_umlaut();
    void test_a_question_mark_at_the_end_of_a_sentence_is_fine();
    void test_the_bannbrecher_prompt_matches_the_original_lines();
};

String TestBrokenUmlautCharacters::suite_name() {
    return "broken_umlaut_characters"_s;
}

void TestBrokenUmlautCharacters::_scan_directory(String path, TypedArray<String> found) {
    Ref<DirAccess> dir = DirAccess::open(path);
    if (dir == nullptr) {
        return;
    }
    dir->list_dir_begin();
    String entry = dir->get_next();
    while (entry != ""_s) {
        String full = "%s/%s"_s % array({path, entry});
        if (dir->current_is_dir()) {
            _scan_directory(full, found);
        } else if (entry.ends_with(".gd"_s)) {
            Int line_number = 0;
            for (String raw : FileAccess::get_file_as_string(full).split("\n"_s)) {
                line_number += 1;
                String line = raw;
                if (!line.contains(SUSPECT)) {
                    continue;
                }
                // Nur Zeilen mit Stringliteral. Kommentare scheiden aus --
                // dieser Test hat selbst einen, der die kaputte Fassung
                // zitiert, und der darf ihn nicht rot machen.
                if (!line.contains("\""_s)) {
                    continue;
                }
                if (line.strip_edges().begins_with("#"_s)) {
                    continue;
                }
                for (Int index = 1, index_end = line.length() - 1; index < index_end; ++index) {
                    if (line[index] != SUSPECT) {
                        continue;
                    }
                    String before = line[index - 1];
                    String after = line[index + 1];
                    if (_is_letter(before) && _is_letter(after)) {
                        found.append("%s:%d  %s"_s % array({full.trim_prefix("res://"_s), line_number, line.strip_edges()}));
                        break;
                    }
                }
            }
        }
        entry = dir->get_next();
    }
    dir->list_dir_end();
}

bool TestBrokenUmlautCharacters::_is_letter(String c) {
    return c.to_upper() != c.to_lower();
}

// Die Regel: kein Anzeigetext traegt ein `?` mitten im Wort.
void TestBrokenUmlautCharacters::test_no_display_text_carries_a_broken_umlaut() {
    TypedArray<String> found;
    _scan_directory("res://scripts"_s, found);
    assert_eq(Array(found), Array(), "verunglueckte Umlaute (0x3F statt Ä/Ö/Ü)"_s);
}

// Bewegliches Pruefmass zum Test darueber: der Scanner muss ein `?` am
// Satzende IN RUHE lassen. Waere er strenger, meldete er jede Frage im
// Spiel -- und man wuerde ihn abschalten.
void TestBrokenUmlautCharacters::test_a_question_mark_at_the_end_of_a_sentence_is_fine() {
    assert_true(_is_letter("A"_s));
    assert_true(_is_letter("Ö"_s));
    assert_false(_is_letter(" "_s));
    assert_false(_is_letter("?"_s));
    // Die Bannbrecher-Ansage endet selbst auf ein echtes Fragezeichen.
    TypedArray<String> lines = NonCombatSpellConversation::BANNBRECHER_PROMPT_LINES();
    assert_contains(lines, "DAS?"_s);
    assert_contains(lines, "AUSGELÖST WERDEN"_s);
    assert_contains(lines, "MÖCHTEST DU"_s);
}

// Und die Zeilen selbst: Z. 3000-3004 an den PRINT-Grenzen -- **samt der zwei
// Leerzeilen**, die aus den doppelten `SYS5681` kommen (Abweichung Nr. 284,
// 2026-09-08). Vorher stand hier die Liste ohne sie.
void TestBrokenUmlautCharacters::test_the_bannbrecher_prompt_matches_the_original_lines() {
    assert_eq(
        NonCombatSpellConversation::BANNBRECHER_PROMPT_LINES(),
        array_of<String>(
            {"ZAUBERSPRUCH"_s, ""_s, "DER EINZIGE"_s, "ZAUBER, DER HIER"_s, "AUSGELÖST WERDEN"_s, "KANN, IST DER"_s, "BANNBRECHER."_s, ""_s,
             "MÖCHTEST DU"_s, "DAS?"_s}));
    // Die drei Abschnitte muessen den flachen Block ergeben -- sonst faerbt
    // `render_bannbrecher_prompt()` andere Zeilen, als hier stehen.
    TypedArray<String> composed = array_of<String>({NonCombatSpellConversation::BANNBRECHER_HEAD_LINE, ""_s});
    composed.append_array(NonCombatSpellConversation::BANNBRECHER_BODY_LINES());
    composed.append(""_s);
    composed.append_array(NonCombatSpellConversation::BANNBRECHER_QUESTION_LINES());
    assert_eq(composed, NonCombatSpellConversation::BANNBRECHER_PROMPT_LINES(), "Kopf + Rumpf + Frage muessen den flachen Block ergeben"_s);
    for (String line : NonCombatSpellConversation::BANNBRECHER_PROMPT_LINES()) {
        assert_true(line.length() <= IngameScreen::MESSAGE_LOG_LINE_WIDTH, "\"%s\" ist %d Zeichen"_s % array({line, line.length()}));
    }
}

static const ClassBinder<TestBrokenUmlautCharacters> binder_TestBrokenUmlautCharacters(
    "TestBrokenUmlautCharacters", "res://tests/test_broken_umlaut_characters.gd", [](ClassInfo& c) {
        c.test("test_no_display_text_carries_a_broken_umlaut", &TestBrokenUmlautCharacters::test_no_display_text_carries_a_broken_umlaut);
        c.test(
            "test_a_question_mark_at_the_end_of_a_sentence_is_fine",
            &TestBrokenUmlautCharacters::test_a_question_mark_at_the_end_of_a_sentence_is_fine);
        c.test(
            "test_the_bannbrecher_prompt_matches_the_original_lines",
            &TestBrokenUmlautCharacters::test_the_bannbrecher_prompt_matches_the_original_lines);
    });

}  // namespace ddd
