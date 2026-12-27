// Uebersetzt aus tests/test_dungeon_message_line_breaks.gd
#include "tests/suite.h"

#include "game/dragon_lair/sheila_rescue_sequence.h"
#include "game/dungeon3d/dungeon_turn_processor.h"
#include "game/dungeon3d/kroloc_crypt_combat_service.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Abweichung Nr. 103: die Meldungstexte des Schatzlagers (`twnm` Z. 5610
// bis 5626) und der Gruft des Grafen Kroloc (`twnp` Z. 5360-5385/5610-5645)
// standen im Port als LANGE Zeichenketten und wurden vom Meldungsfenster
// zeichenbasiert nachgebrochen -- mitten im Wort:
//
//   Original: DU BETRITTS / EINEN GRÖSSEREN / RAUM - DAS / SCHATZLAGER DES / RIESENLINDWURMS.
//   Port:     DU BETRITTST EIN / EN GRÖSSEREN RAU / M - DAS SCHATZLA / GER DES RIESENLI / NDWURMS.
//
// Geprueft wird die REGEL, nicht die einzelne Zeichenkette: **keine**
// `MSG_*`-Textkonstante dieser beiden Klassen darf ein Segment haben, das
// laenger als IngameScreen.MESSAGE_LOG_LINE_WIDTH ist. Damit deckt die
// Suite auch jede kuenftig hinzukommende Konstante ab, ohne dass sie
// nachgetragen werden muss.
//
// Das bewegliche Pruefmass ist
// `test_the_window_really_breaks_mid_word()`: es weist nach, dass der
// Umbruch des Fensters tatsaechlich zeichenbasiert ist. Ohne diesen
// Gegenfall waere die Regel oben wertlos -- bei einem wortbasierten
// Umbruch waere Vorbrechen ueberfluessig.
class TestDungeonMessageLineBreaks : public McpTestSuite {
    DDD_CLASS(TestDungeonMessageLineBreaks, McpTestSuite)
public:
    static constexpr Int MAX_WIDTH = IngameScreen::MESSAGE_LOG_LINE_WIDTH;

    String suite_name() override;
    Dictionary _message_segments(Ref<Script> script);
    PackedStringArray _flatten(Array value);
    PackedStringArray _split_lines(String value);
    void _assert_all_segments_fit(Ref<Script> script, String label);
    void test_treasure_room_texts_are_prebroken_at_the_original_print_boundaries();
    void test_crypt_texts_are_prebroken_at_the_original_print_boundaries();
    void test_dragon_lair_texts_are_prebroken_at_the_original_print_boundaries();
    void test_dragon_lair_combat_texts_are_prebroken_at_the_original_print_boundaries();
    void test_dungeon_light_texts_are_prebroken_at_the_original_print_boundaries();
    void test_sheila_rescue_lines_fit_the_window();
    void test_the_window_really_breaks_mid_word();
    void test_both_entry_sentences_carry_the_corrected_spelling();
    void test_the_crypt_action_words_carry_no_invented_ellipsis();
};

String TestDungeonMessageLineBreaks::suite_name() {
    return "dungeon_message_line_breaks"_s;
}

// Alle `MSG_*`-Konstanten eines Skripts, flach: Strings direkt, Arrays
// Eintrag fuer Eintrag (MSG_LEAVE_ROOM_LINES/MSG_LEAVE_LINES stehen bereits
// als Array).
Dictionary TestDungeonMessageLineBreaks::_message_segments(Ref<Script> script) {
    Dictionary out;
    for (Variant key : script->get_script_constant_map().keys()) {
        if (!to_string(key).begins_with("MSG_"_s)) {
            continue;
        }
        Variant value = script->get_script_constant_map()[key];
        if (is<String>(value)) {
            out.set(key, _split_lines(to_string(value)));
        } else if (is<Array>(value)) {
            out.set(key, _flatten(value.to<Array>()));
        }
    }
    return out;
}

// Loest auch VERSCHACHTELTE Konstanten auf. Seit dem 2026-08-23 steht
// die Ankunftsdemo des Drachenhorts als `MSG_INTRO_BLOCKS`, also als
// Liste von Abschnitten -- zwischen ihnen liegen die Wartepunkte aus
// `twnn` Z. 5319/5323/5327/5330. Ohne diese Aufloesung brach der Test
// mit "Invalid call String constructor", und ein abgeschalteter Test
// haette die Breitenpruefung stillgelegt.
PackedStringArray TestDungeonMessageLineBreaks::_flatten(Array value) {
    PackedStringArray parts;
    for (Variant entry : value) {
        if (is<Array>(entry)) {
            parts.append_array(_flatten(entry.to<Array>()));
            continue;
        }
        parts.append_array(_split_lines(to_string(entry)));
    }
    return parts;
}

PackedStringArray TestDungeonMessageLineBreaks::_split_lines(String value) {
    return value.split("\n"_s);
}

void TestDungeonMessageLineBreaks::_assert_all_segments_fit(Ref<Script> script, String label) {
    Dictionary segments = _message_segments(script);
    assert_true(segments.size() > 0, "%s hat gar keine MSG_-Konstanten -- Suite misst nichts"_s % label);
    for (Variant key : segments.keys()) {
        PackedStringArray parts = segments[key].to<PackedStringArray>();
        for (String part : parts) {
            assert_true(
                part.length() <= MAX_WIDTH,
                "%s.%s hat ein Segment mit %d Zeichen (max %d): \"%s\" -- nicht an den Original-PRINT-Grenzen vorgebrochen"_s
                    % array({label, key, part.length(), MAX_WIDTH, part}));
        }
    }
}

void TestDungeonMessageLineBreaks::test_treasure_room_texts_are_prebroken_at_the_original_print_boundaries() {
    _assert_all_segments_fit(class_script<DungeonTurnProcessor>(), "DungeonTurnProcessor"_s);
}

void TestDungeonMessageLineBreaks::test_crypt_texts_are_prebroken_at_the_original_print_boundaries() {
    _assert_all_segments_fit(class_script<KrolocCryptCombatService>(), "KrolocCryptCombatService"_s);
}

// Der Drachenhort, am 2026-08-21 nachgezogen: `twnn` Z. 5200-5350 und
// 1820/3050/4000. Die laengste Meldung hatte 133 Zeichen und zerfiel im
// Fenster in neun Bruchstuecke, das erste davon "HIER GIBT ES FÜR".
void TestDungeonMessageLineBreaks::test_dragon_lair_texts_are_prebroken_at_the_original_print_boundaries() {
    _assert_all_segments_fit(cast<Script>(load("res://scripts/dragon_lair/dragon_lair_controller.gd"_s)), "DragonLairController"_s);
}

// Abweichung Nr. 135, am 2026-08-21 nachgezogen. Zwei Meldungen, die im
// Fenster zerfielen -- und beide trugen dabei einen Wortlaut, den das
// Original nicht hat:
//
// | Port (vorher) | Original |
// |---|---|
// | `DER DRACHE PARIERT!` (19) | `twnn` Z. 326 `DRACHE PARIERT` (14) |
// | `LICHT IST VERBRAUCHT!` (21) | `twnm`/`twnp` Z. 220 `DAS LICHT IST` / `VERBRAUCHT!` |
//
// Beide Klassen liefen bisher an dieser Suite vorbei, weil sie nicht in der
// Liste standen. Die Regel selbst gab es laengst.
void TestDungeonMessageLineBreaks::test_dragon_lair_combat_texts_are_prebroken_at_the_original_print_boundaries() {
    _assert_all_segments_fit(cast<Script>(load("res://scripts/dragon_lair/dragon_lair_combat_service.gd"_s)), "DragonLairCombatService"_s);
}

void TestDungeonMessageLineBreaks::test_dungeon_light_texts_are_prebroken_at_the_original_print_boundaries() {
    _assert_all_segments_fit(cast<Script>(load("res://scripts/dungeon3d/dungeon_light_service.gd"_s)), "DungeonLightService"_s);
}

// Die Rettungsdemo traegt ihre Zeilen nicht in Konstanten, sondern in den
// Schritten selbst -- deshalb hier ueber die Sequenz statt ueber die
// Konstantentabelle.
void TestDungeonMessageLineBreaks::test_sheila_rescue_lines_fit_the_window() {
    Ref<SheilaRescueSequence> sequence = make<SheilaRescueSequence>();
    sequence->start();
    Int checked = 0;
    while (!sequence->is_finished()) {
        for (String line : sequence->current_lines()) {
            checked += 1;
            assert_true(
                line.length() <= MAX_WIDTH,
                "SheilaRescueSequence: \"%s\" hat %d Zeichen (max %d)"_s % array({line, line.length(), MAX_WIDTH}));
        }
        sequence->advance();
    }
    assert_gt(checked, 100, "die Sequenz traegt %d Zeilen -- misst der Test noch etwas?"_s % checked);
}

// Bewegliches Pruefmass: das Meldungsfenster bricht ZEICHENbasiert um. Ohne
// diesen Nachweis wuerde die Regel oben eine Selbstverstaendlichkeit
// behaupten.
void TestDungeonMessageLineBreaks::test_the_window_really_breaks_mid_word() {
    Ref<IngameScreen> screen = make<IngameScreen>();
    TypedArray<String> chunks = screen->_wrap_to_width("DU BETRITTST EINEN GRÖSSEREN RAUM"_s);
    screen->free();
    assert_true(chunks.size() > 1, "Der Testtext muss laenger als eine Zeile sein"_s);
    assert_eq(chunks[0], "DU BETRITTST EIN"_s, "Der Umbruch ist nicht (mehr) zeichenbasiert -- Nr. 103 neu bewerten"_s);
}

// Bis zum 2026-08-23 hielt dieser Test das Gegenteil fest: das Schatzlager
// trage den Tippfehler des Originals (`ddd.twnm.prg` Z. 5610
// `DU BETRITTS`), die Gruft nicht (`ddd.twnp.prg` Z. 5610 `DU BETRITTST`).
// Beobachtet war das richtig -- aber der Unterschied zwischen zwei
// Schwestertreibern IST der Beleg, dass einer von beiden sich vertippt hat,
// und die G64 behebt genau diesen einen (Abweichung Nr. 173).
//
// Der Satz steht trotzdem an zwei Stellen und nicht als gemeinsame
// Konstante: ab der dritten Zeile gehen die beiden Raeume auseinander.
void TestDungeonMessageLineBreaks::test_both_entry_sentences_carry_the_corrected_spelling() {
    PackedStringArray cave = DungeonTurnProcessor::MSG_TREASURE_ROOM_ENTER.split("\n"_s);
    PackedStringArray crypt = KrolocCryptCombatService::MSG_ENTER_1.split("\n"_s);
    assert_eq(cave[0], "DU BETRITTST"_s, "G64 twnm Z. 5610 -- die Referenzauflage laesst das zweite T weg"_s);
    assert_eq(crypt[0], "DU BETRITTST"_s, "twnp Z. 5610 -- in BEIDEN Auflagen richtig"_s);
    // Das bewegliche Pruefmass: die Saetze bleiben trotzdem verschieden.
    assert_true(cave[2] != crypt[2], "die dritte Zeile unterscheidet die beiden Raeume"_s);
}

// Die beiden Aktionswoerter der Gruft stehen im Original OHNE
// Auslassungspunkte (Z. 5640/5644). Gegenprobe im selben Test: die drei
// Punkte hinter "MAGIE" (Z. 5645) sind echt und muessen bleiben.
void TestDungeonMessageLineBreaks::test_the_crypt_action_words_carry_no_invented_ellipsis() {
    assert_eq(KrolocCryptCombatService::MSG_ATTACK_INTRO, "ATTACKIERE\nGRAF KROLOC"_s);
    assert_eq(KrolocCryptCombatService::MSG_SPELL_INTRO, "ZAUBERSPRUCH"_s);
    assert_true(
        KrolocCryptCombatService::MSG_SPELL_ABSORBED.ends_with("MAGIE..."_s),
        "Z. 5645 druckt MAGIE... -- diese drei Punkte gehoeren dem Original"_s);
}

static const ClassBinder<TestDungeonMessageLineBreaks> binder_TestDungeonMessageLineBreaks(
    "TestDungeonMessageLineBreaks", "res://tests/test_dungeon_message_line_breaks.gd", [](ClassInfo& c) {
        c.test(
            "test_treasure_room_texts_are_prebroken_at_the_original_print_boundaries",
            &TestDungeonMessageLineBreaks::test_treasure_room_texts_are_prebroken_at_the_original_print_boundaries);
        c.test(
            "test_crypt_texts_are_prebroken_at_the_original_print_boundaries",
            &TestDungeonMessageLineBreaks::test_crypt_texts_are_prebroken_at_the_original_print_boundaries);
        c.test(
            "test_dragon_lair_texts_are_prebroken_at_the_original_print_boundaries",
            &TestDungeonMessageLineBreaks::test_dragon_lair_texts_are_prebroken_at_the_original_print_boundaries);
        c.test(
            "test_dragon_lair_combat_texts_are_prebroken_at_the_original_print_boundaries",
            &TestDungeonMessageLineBreaks::test_dragon_lair_combat_texts_are_prebroken_at_the_original_print_boundaries);
        c.test(
            "test_dungeon_light_texts_are_prebroken_at_the_original_print_boundaries",
            &TestDungeonMessageLineBreaks::test_dungeon_light_texts_are_prebroken_at_the_original_print_boundaries);
        c.test("test_sheila_rescue_lines_fit_the_window", &TestDungeonMessageLineBreaks::test_sheila_rescue_lines_fit_the_window);
        c.test("test_the_window_really_breaks_mid_word", &TestDungeonMessageLineBreaks::test_the_window_really_breaks_mid_word);
        c.test(
            "test_both_entry_sentences_carry_the_corrected_spelling",
            &TestDungeonMessageLineBreaks::test_both_entry_sentences_carry_the_corrected_spelling);
        c.test(
            "test_the_crypt_action_words_carry_no_invented_ellipsis",
            &TestDungeonMessageLineBreaks::test_the_crypt_action_words_carry_no_invented_ellipsis);
    });

}  // namespace ddd
