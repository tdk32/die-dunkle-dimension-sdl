// Uebersetzt aus tests/test_king_conversation.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/dialogue/status_panel_hold.h"
#include "game/kings/king_catalog.h"
#include "game/kings/king_conversation.h"
#include "game/kings/king_conversation_state.h"
#include "game/quests/game_flag_state.h"
#include "game/ui/ddd_bitmap_font.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

class TestKingConversation : public McpTestSuite {
    DDD_CLASS(TestKingConversation, McpTestSuite)
public:
    String suite_name() override;
    TypedArray<String> _texts(TypedArray<Ref<LocationDialogueStep>> steps);
    Ref<CharacterData> _character(Int level, Int experience);
    void test_start_without_experience_keeps_keyword_input();
    void test_start_at_threshold_applies_level_up_without_confirmation();
    void test_keyword_koen_is_lore_not_level_trigger();
    void test_rank_and_army_are_two_lines();
    void test_female_character_is_greeted_as_kriegerin();
    void test_welcome_has_a_page_break();
    Ref<KingConversation> _coordinate_conversation();
    void test_every_coordinate_letter_appears_on_screen();
    void test_the_mask_line_is_replaced_and_its_letters_are_highlighted();
    void test_the_mubrak_reward_waits_after_the_troop_sentence();
    void test_the_abko_lore_waits_three_times();
    void test_letters_after_p_are_discarded();
    void test_p_is_still_accepted();
    void test_the_coordinate_input_has_no_backspace();
    void test_the_keyword_input_still_has_one();
    void test_two_blank_lines_follow_the_level_up_only();
    Int _blanks_before_the_prompt(Ref<CharacterData> character);
    void test_the_coordinate_mask_uses_only_characters_of_the_game_font();
    void test_the_lore_words_stay_short_once_the_claw_is_won();
};

String TestKingConversation::suite_name() {
    return "king_conversation"_s;
}

// Seit der Umstellung auf das originalgetreue Textfenster liefert die
// Gespraechsklasse LocationDialogueStep statt Fliesstext.
TypedArray<String> TestKingConversation::_texts(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            out.append(step->text);
        }
    }
    return out;
}

Ref<CharacterData> TestKingConversation::_character(Int level, Int experience) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = level;
    character->experience = experience;
    character->vitality = 50;
    character->vitality_max = 99;
    return character;
}

void TestKingConversation::test_start_without_experience_keeps_keyword_input() {
    Ref<KingConversation> conversation = [&] {
        const Ref<KingData> part1 = KingCatalog::get_king("casiodorus_rex"_s);
        const Ref<CharacterData> part2 = _character(1, 99);
        return make<KingConversation>(part1, part2);
    }();
    TypedArray<String> lines = _texts(conversation->start());
    assert_true(conversation->is_active);
    assert_eq(conversation->state->mode, KingConversationState::Mode::KEYWORD_INPUT);
    assert_true("\\n"_s.join(PackedStringArray(lines)).contains("VERSUCHE"_s));
}

void TestKingConversation::test_start_at_threshold_applies_level_up_without_confirmation() {
    Ref<CharacterData> character = _character(1, 100);
    Ref<KingConversation> conversation = make<KingConversation>(KingCatalog::get_king("casiodorus_rex"_s), character);
    TypedArray<String> lines = _texts(conversation->start());
    assert_eq(character->level, 2);
    assert_eq(character->vitality_max, 144);
    assert_eq(character->vitality, 50);
    assert_eq(character->pending_combat_training_points, 1);
    assert_eq(character->pending_attribute_training_points, 2);
    assert_true("\\n"_s.join(PackedStringArray(lines)).contains("AUF STUFE 2 AN"_s));
}

void TestKingConversation::test_keyword_koen_is_lore_not_level_trigger() {
    Ref<CharacterData> character = _character(1, 99);
    Ref<KingConversation> conversation = make<KingConversation>(KingCatalog::get_king("casiodorus_rex"_s), character);
    conversation->start();
    for (String letter : "KOEN"_s) {
        conversation->handle_letter(letter);
    }
    assert_eq(character->level, 1);
    assert_eq(conversation->state->mode, KingConversationState::Mode::KEYWORD_INPUT);
}

// Z. 1210 druckt den Rang und "MEINER ARMEE." auf zwei Zeilen.
void TestKingConversation::test_rank_and_army_are_two_lines() {
    Ref<KingConversation> conversation = [&] {
        const Ref<KingData> part1 = KingCatalog::get_king("casiodorus_rex"_s);
        const Ref<CharacterData> part2 = _character(1, 100);
        return make<KingConversation>(part1, part2);
    }();
    TypedArray<String> lines = _texts(conversation->start());
    assert_true(lines.has("DEN RANG EINES"_s));
    assert_true(lines.has("MEINER ARMEE.\""_s));
}

// Z. 1201: `IFPEEK(49166)THENPRINT"E KRIEGERIN."`.
void TestKingConversation::test_female_character_is_greeted_as_kriegerin() {
    Ref<CharacterData> character = _character(1, 0);
    character->gender = CharacterData::Gender::FEMALE;
    Ref<KingConversation> conversation = make<KingConversation>(KingCatalog::get_king("casiodorus_rex"_s), character);
    assert_true(_texts(conversation->start()).has("MEINE KRIEGERIN."_s));
}

// Z. 1204: GOSUB960 vor der Aufstiegspruefung.
void TestKingConversation::test_welcome_has_a_page_break() {
    Ref<KingConversation> conversation = [&] {
        const Ref<KingData> part1 = KingCatalog::get_king("casiodorus_rex"_s);
        const Ref<CharacterData> part2 = _character(1, 0);
        return make<KingConversation>(part1, part2);
    }();
    Array kinds;
    for (Ref<LocationDialogueStep> step : conversation->start()) {
        kinds.append(step->kind);
    }
    assert_true(kinds.has(LocationDialogueStep::Kind::WAIT));
}

// Abweichung Nr. 150. Die Koordinateneingabe des Mubrak-Verrats:
//
//     2900 PRINT"{C7}{9D}";
//     2910 GETU$:IFU$<"A"ORU$>"P"GOTO2910
//     2920 PRINTU$"{1D}";:N$=N$+U$:RETURN
//
// Z. 2920 druckt den Buchstaben in die Maske `( & '/ & ')`. Der Port
// sammelte still im Puffer -- der Spieler tippte vier Buchstaben blind.
Ref<KingConversation> TestKingConversation::_coordinate_conversation() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    Ref<KingConversation> conversation =
        make<KingConversation>(KingCatalog::get_king("casiodorus_rex"_s), state->character, nullptr, state);
    conversation->start();
    for (String letter : "MUBR"_s) {
        conversation->handle_letter(letter);
    }
    conversation->handle_yes_no(true);
    assert_eq(conversation->state->mode, KingConversationState::Mode::MUBRAK_COORDINATES, "Z. 2012: die Maske steht"_s);
    return conversation;
}

void TestKingConversation::test_every_coordinate_letter_appears_on_screen() {
    Ref<KingConversation> conversation = _coordinate_conversation();
    TypedArray<String> shown;
    TypedArray<Int> cursors;
    for (String letter : "BIEJ"_s) {
        for (Ref<LocationDialogueStep> step : conversation->handle_letter(letter)) {
            if (step->kind == LocationDialogueStep::Kind::MASK) {
                shown.append(step->text);
                cursors.append(step->cursor_column);
            }
        }
    }
    // Abweichung Nr. 362: die Buchstaben stehen IN der Maske.
    assert_eq(shown, array_of<String>({"(B° '/ ° ')"_s, "(B°I'/ ° ')"_s, "(B°I'/E° ')"_s, "(B°I'/E°J')"_s}));
    assert_eq(cursors, array_of<Int>({3, 6, 8, -1}));
}

void TestKingConversation::test_the_mask_line_is_replaced_and_its_letters_are_highlighted() {
    Ref<IngameScreen> screen = make<IngameScreen>();
    screen->_message_label = make<DddBitmapLabel>();
    track(screen);
    screen->add_child(screen->_message_label);
    screen->show_input_mask("( & '/ & ')"_s, TypedArray<Int>(), 1, IngameScreen::PROMPT_COLOR(), true);
    screen->show_input_mask("(B& '/ & ')"_s, array_of<Int>({1}), 3, IngameScreen::PROMPT_COLOR(), false);
    PackedStringArray lines = screen->_message_label->text.split("\n"_s);
    assert_eq(lines[lines.size() - 1], "(B&%s'/ & ')"_s % IngameScreen::CURSOR_FOLLOWUP_GLYPH);
    assert_eq(lines[lines.size() - 2], ""_s);
    assert_eq(Array(screen->_message_label->line_highlight_columns[lines.size() - 1]), array({1, 3}));
    screen->push_blank_line();
    assert_eq(
        Array(screen->_message_label->line_highlight_columns[lines.size() - 2]), array({1, 3}),
        "die Farbe wandert mit der Zeile nach oben"_s);
}

// Abweichung Nr. 328: `twnc` Z. 2024 `PRINT"TET.{13}":GOSUB960` -- hinter
// "TET." wartet der Koenig auf eine Taste, dann folgt "ZUM DANK GE-".
void TestKingConversation::test_the_mubrak_reward_waits_after_the_troop_sentence() {
    Ref<KingConversation> conversation = _coordinate_conversation();
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : "BIEJ"_s) {
        steps = conversation->handle_letter(letter);
    }
    TypedArray<String> rows;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            rows.append(step->text);
        } else if (step->kind == LocationDialogueStep::Kind::WAIT) {
            rows.append("<WAIT>"_s);
        }
    }
    Int tet = rows.find("TET."_s);
    assert_true(tet >= 0, "Erfolgstext fehlt: %s"_s % array({rows}));
    assert_eq(rows.slice(tet, tet + 3), array({"TET."_s, "<WAIT>"_s, "ZUM DANK GE-"_s}));
    assert_eq(rows.count("<WAIT>"_s), 1, "genau ein GOSUB960"_s);
}

// Abweichung Nr. 328: ABKO wartet dreimal -- hinter "SCHENFLEISCH.",
// "DARBRINGEN." und "GETROFFEN." (`twnc` Z. 1118/1123/1126 `GOSUB960`).
void TestKingConversation::test_the_abko_lore_waits_three_times() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    Ref<KingConversation> conversation =
        make<KingConversation>(KingCatalog::get_king("casiodorus_rex"_s), state->character, nullptr, state);
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : "ABKO"_s) {
        steps = conversation->handle_letter(letter);
    }
    TypedArray<String> before_wait;
    String last_line = ""_s;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            last_line = step->text;
        } else if (step->kind == LocationDialogueStep::Kind::WAIT) {
            before_wait.append(last_line);
        }
    }
    assert_eq(before_wait, array_of<String>({"SCHENFLEISCH."_s, "DARBRINGEN."_s, "GETROFFEN."_s}));
}

// Z. 2910 `IFU$<"A"ORU$>"P"GOTO2910` -- alles ausserhalb A-P wird
// verworfen, ohne den Zaehler zu bewegen.
void TestKingConversation::test_letters_after_p_are_discarded() {
    Ref<KingConversation> conversation = _coordinate_conversation();
    conversation->handle_letter("Z"_s);
    assert_eq(conversation->state->coordinate_buffer, ""_s, "Z liegt hinter P"_s);
    conversation->handle_letter("Q"_s);
    assert_eq(conversation->state->coordinate_buffer, ""_s, "Q auch"_s);
    conversation->handle_letter("B"_s);
    assert_eq(conversation->state->coordinate_buffer, "B"_s, "B ist gueltig"_s);
}

// Das bewegliche Pruefmass: `P` selbst ist die letzte GUELTIGE Spalte --
// ein Test, der nur "Z wird verworfen" prueft, waere auch dann gruen, wenn
// der Port bei `A` aufhoerte.
void TestKingConversation::test_p_is_still_accepted() {
    Ref<KingConversation> conversation = _coordinate_conversation();
    conversation->handle_letter("P"_s);
    assert_eq(conversation->state->coordinate_buffer, "P"_s, "P ist die letzte gueltige Spalte"_s);
}

// Z. 2910 kennt keinen `CHR$(20)`-Zweig -- anders als die
// Schluesselworteingabe in Z. 912.
void TestKingConversation::test_the_coordinate_input_has_no_backspace() {
    Ref<KingConversation> conversation = _coordinate_conversation();
    conversation->handle_letter("B"_s);
    conversation->handle_letter("I"_s);
    conversation->handle_backspace();
    assert_eq(conversation->state->coordinate_buffer, "BI"_s, "keine Ruecktaste in Z. 2910"_s);
}

// Und der Gegenfall dazu: die SCHLUESSELWORTeingabe hat sehr wohl eine
// Ruecktaste (Z. 912). Ohne ihn waere der Test darueber auch dann gruen,
// wenn handle_backspace() ueberhaupt nichts mehr taete.
void TestKingConversation::test_the_keyword_input_still_has_one() {
    Ref<KingConversation> conversation = [&] {
        const Ref<KingData> part1 = KingCatalog::get_king("casiodorus_rex"_s);
        const Ref<CharacterData> part2 = _character(1, 99);
        return make<KingConversation>(part1, part2);
    }();
    conversation->start();
    conversation->handle_letter("M"_s);
    conversation->handle_letter("U"_s);
    conversation->handle_backspace();
    assert_eq(conversation->input_buffer, "M"_s, "Z. 912"_s);
}

// Z. 1036 druckt ein `SYS5681` mehr als jede andere Antwort: nach dem
// Aufstieg stehen zwei Leerzeilen vor "DEIN BEGEHR?" (Abweichung Nr. 404).
void TestKingConversation::test_two_blank_lines_follow_the_level_up_only() {
    assert_eq(_blanks_before_the_prompt(_character(1, 100)), 2);
    assert_eq(_blanks_before_the_prompt(_character(1, 99)), 1);
}

Int TestKingConversation::_blanks_before_the_prompt(Ref<CharacterData> character) {
    TypedArray<Ref<LocationDialogueStep>> steps = make<KingConversation>(KingCatalog::get_king("casiodorus_rex"_s), character)->start();
    assert_eq(steps[-1]->kind, LocationDialogueStep::Kind::PROMPT);
    steps = steps.filter(
        lambda(this, [=, this](Ref<LocationDialogueStep> step) mutable -> bool { return step->text != StatusPanelHold::SHOW_VALUES; }));
    Int count = 0;
    while (steps[steps.size() - 2 - count]->kind == LocationDialogueStep::Kind::BLANK) {
        count += 1;
    }
    return count;
}

// Nr. 472: jedes Zeichen der Maske braucht eine Glyphe -- `&` hat keine.
void TestKingConversation::test_the_coordinate_mask_uses_only_characters_of_the_game_font() {
    Ref<DddBitmapFont> font = make<DddBitmapFont>();
    assert_true(font->load_from_files(), font->last_error);
    for (String character : KingConversation::MUBRAK_COORDINATE_MASK) {
        assert_true(font->has_codepoint(character.unicode_at(0)), "keine Glyphe fuer %s"_s % character);
    }
    assert_eq(KingConversation::MUBRAK_COORDINATE_MASK.count("°"_s), 2);
}

// Abweichung Nr. 477, `twnc` Z. 425/426 `ANDPEEK(49358)=.`: hat der Spieler
// die Drachenklaue, bleibt das Stichwort unergaenzt stehen.
void TestKingConversation::test_the_lore_words_stay_short_once_the_claw_is_won() {
    for (String word : array_of<String>({"TOCH"_s, "ABKO"_s})) {
        Ref<GameStateData> state = make<GameStateData>();
        state->begin_new_game();
        state->game_flag_state->set_flag("original_49358_dragon_claw_obtained_from_princess"_s, true);
        Ref<KingConversation> conversation =
            make<KingConversation>(KingCatalog::get_king("casiodorus_rex"_s), state->character, nullptr, state);
        conversation->start();
        TypedArray<Ref<LocationDialogueStep>> steps;
        for (String letter : word) {
            steps = conversation->handle_letter(letter);
        }
        assert_eq(steps[0]->kind, LocationDialogueStep::Kind::APPEND);
        assert_eq(steps[0]->text, " "_s, word);
        assert_contains("\n"_s.join(PackedStringArray(_texts(steps))), "DAZU KANN"_s);
    }
}

static const ClassBinder<TestKingConversation> binder_TestKingConversation(
    "TestKingConversation", "res://tests/test_king_conversation.gd", [](ClassInfo& c) {
        c.test(
            "test_start_without_experience_keeps_keyword_input", &TestKingConversation::test_start_without_experience_keeps_keyword_input);
        c.test(
            "test_start_at_threshold_applies_level_up_without_confirmation",
            &TestKingConversation::test_start_at_threshold_applies_level_up_without_confirmation);
        c.test("test_keyword_koen_is_lore_not_level_trigger", &TestKingConversation::test_keyword_koen_is_lore_not_level_trigger);
        c.test("test_rank_and_army_are_two_lines", &TestKingConversation::test_rank_and_army_are_two_lines);
        c.test("test_female_character_is_greeted_as_kriegerin", &TestKingConversation::test_female_character_is_greeted_as_kriegerin);
        c.test("test_welcome_has_a_page_break", &TestKingConversation::test_welcome_has_a_page_break);
        c.test("test_every_coordinate_letter_appears_on_screen", &TestKingConversation::test_every_coordinate_letter_appears_on_screen);
        c.test(
            "test_the_mask_line_is_replaced_and_its_letters_are_highlighted",
            &TestKingConversation::test_the_mask_line_is_replaced_and_its_letters_are_highlighted);
        c.test(
            "test_the_mubrak_reward_waits_after_the_troop_sentence",
            &TestKingConversation::test_the_mubrak_reward_waits_after_the_troop_sentence);
        c.test("test_the_abko_lore_waits_three_times", &TestKingConversation::test_the_abko_lore_waits_three_times);
        c.test("test_letters_after_p_are_discarded", &TestKingConversation::test_letters_after_p_are_discarded);
        c.test("test_p_is_still_accepted", &TestKingConversation::test_p_is_still_accepted);
        c.test("test_the_coordinate_input_has_no_backspace", &TestKingConversation::test_the_coordinate_input_has_no_backspace);
        c.test("test_the_keyword_input_still_has_one", &TestKingConversation::test_the_keyword_input_still_has_one);
        c.test("test_two_blank_lines_follow_the_level_up_only", &TestKingConversation::test_two_blank_lines_follow_the_level_up_only);
        c.test(
            "test_the_coordinate_mask_uses_only_characters_of_the_game_font",
            &TestKingConversation::test_the_coordinate_mask_uses_only_characters_of_the_game_font);
        c.test(
            "test_the_lore_words_stay_short_once_the_claw_is_won",
            &TestKingConversation::test_the_lore_words_stay_short_once_the_claw_is_won);
    });

}  // namespace ddd
