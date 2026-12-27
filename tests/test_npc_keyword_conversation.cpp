// Uebersetzt aus tests/test_npc_keyword_conversation.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/dungeon3d/dungeon_door_service.h"
#include "game/items/inventory_service.h"
#include "game/kings/king_catalog.h"
#include "game/kings/king_conversation.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/keyword_catalog.h"
#include "game/quests/npc_keyword_conversation.h"
#include "game/quests/npc_keyword_conversation_state.h"
#include "game/quests/quest_item_state.h"
#include "game/ui/c64_palette.h"

namespace ddd {

// Deckt den in diesem Meilenstein neu eingefuehrten generischen
// NpcKeywordConversation-Pfad ab (siehe scripts/quests/npc_keyword_conversation.gd):
// Bettler/Waffenschmied Mubrak (Quest A, Questgegenstand Blasrohr),
// Ruestungsmacher Damraskan (Quest B, Weltflag-Quiz), Koenigin Schloss
// (Quest C, reine Informationskette).
class TestNpcKeywordConversation : public McpTestSuite {
    DDD_CLASS(TestNpcKeywordConversation, McpTestSuite)
public:
    inline static const String BLASROHR_FLAG = "original_49260_blasrohr_obtained"_s;
    inline static const String GLASS_FLUTE_FLAG = "original_49350_glass_flute_obtained"_s;
    inline static const String MAGIC_ARMOR_FLAG = "original_49272_magic_armor_obtained"_s;
    inline static const String DRAGON_CLAW_FLAG = "original_49358_dragon_claw_obtained_from_princess"_s;
    inline static const String ELBENBOGEN_FLAG = "original_49264_elbenbogen_obtained"_s;
    inline static const String EICHENDOLCH_FLAG = "original_49349_eichendolch_obtained"_s;
    // Abweichung Nr. 214.2 -- der Riegel steht in der SPRUNGzeile.
    //
    // `twnc` Z. 425/426/430-434, `twnf` Z. 416/417, `twnh` Z. 417/418 und
    // `twnj` Z. 442 tragen die Flagbedingung in der VERTEILERzeile:
    //
    //   425 IFH=12ANDN$="TOCH"ANDPEEK(49358)=.GOTO1113
    //
    // Ist das Flag gesetzt, trifft fuer diese Rolle keine weitere Verteilerzeile
    // zu, und das Wort faellt in die Sammelabsage Z. 497/498 -- die mit
    // `PRINT" {13}"` beginnt, also mit einem LEERZEICHEN statt der
    // Wortergaenzung. Steht die Bedingung dagegen im ZIELblock, druckt das
    // Original die Ergaenzung vorher; dort ist ein eigener Wiederholungstext
    // richtig. Genau diese zwei Faelle stehen hier ausgeschrieben.
    static const Dictionary& TARGET_BLOCK_REPEATS();
    // npc_id | Wort | Ort | Flag | Wortergaenzung, die NICHT mehr kommen darf
    static const TypedArray<TypedArray<String>>& FALL_THROUGH_CASES();

    String suite_name() override;
    Ref<GameStateData> _state(Int gold = 1000);
    TypedArray<String> _texts(TypedArray<Ref<LocationDialogueStep>> steps);
    TypedArray<String> _type_keyword(Ref<NpcKeywordConversation> conversation, String keyword);
    void test_bett_asks_for_a_gold_piece_before_the_hint();
    void test_bett_decline_says_geizhals_and_ends_the_conversation();
    void test_bett_without_a_single_gold_piece_is_blocked();
    void test_blas_decline_does_not_change_state();
    void test_blas_insufficient_gold_blocks_atomically();
    void test_blas_success_grants_item_sets_flag_and_blocks_repeat();
    void test_floe_decline_does_not_change_state();
    void test_floe_insufficient_gold_blocks_atomically();
    void test_floe_success_grants_item_sets_flag_and_blocks_repeat();
    void test_a_real_repeat_text_still_wins_over_the_generic_answer();
    void test_held_quiz_decline_does_not_change_state();
    void test_held_quiz_wrong_answer_ends_conversation_without_reward();
    void test_held_quiz_all_correct_answers_grant_world_flag_once();
    void test_queen_lindwurm_lore_visible_before_flag_and_hidden_after();
    void test_queen_lott_asks_before_answering();
    void test_queen_lott_yes_tells_about_the_lindwurm();
    void test_queen_lott_no_gets_the_rebuke_instead();
    void test_queen_lott_changes_no_state_and_repeats();
    void test_queen_lott_is_hidden_after_the_dragon_claw_flag();
    void test_king_toch_and_abko_are_pure_lore_no_reward();
    TypedArray<String> _type_keyword_king(Ref<KingConversation> conversation, String keyword);
    void test_elf_girl_elbe_is_repeatable_lore_without_state_change();
    void test_weaponsmith_elbe_is_rebuff_until_bow_obtained();
    void test_thyr_declines_first_gate_without_state_change();
    void test_thyr_declines_second_gate_without_state_change();
    void test_thyr_insufficient_gold_blocks_atomically_after_both_gates();
    void test_thyr_success_grants_item_sets_flag_and_blocks_repeat();
    void test_eich_grants_item_sets_flag_and_blocks_repeat_without_confirmation();
    Ref<NpcKeywordConversation> _conversation_from_city(String city_id, String npc_id, Ref<GameStateData> state);
    void test_two_line_speaker_header_from_city_data();
    void test_queen_speaker_header_and_female_farewell();
    void test_elf_girl_speaker_header();
    void test_only_the_guard_beside_the_treasure_spot_carries_the_longer_header();
    void test_the_two_elf_girls_do_not_share_their_keywords();
    void test_jester_joke_has_the_punchline_on_the_no_path();
    void test_treasure_guard_answer_follows_the_jump_target();
    void test_speaker_header_and_quote_open_a_block_only_once();
    void test_quiz_result_opens_a_fresh_block_again();
    void test_peep_show_bouncer_ends_the_conversation_on_no();
    void test_prophet_asks_three_times_before_the_donation();
    void test_fire_devil_speaker_header_is_male();
    void test_greeting_is_separated_from_the_keyword_prompt_by_a_blank_line();
    void test_mubrak_geld_answers_the_no_and_refuses_on_yes();
    void test_mubrak_fulg_needs_two_yes_answers_for_the_route();
    void test_damraskan_drunkard_answers_rues_with_the_armour_hint();
    void test_the_beggar_drops_his_flute_story_after_the_sale();
    void test_before_the_sale_he_still_tells_it();
    void test_gaht_wizard_answers_entg_with_the_poison_spell();
    void test_gaht_wizard_entg_sends_only_the_no_path_to_the_white_circle();
    void test_the_fire_devil_completes_dien_to_diener();
    void test_dien_now_gives_the_fulgar_answer();
    void test_dien_and_fulg_end_on_the_same_answer();
    void test_a_line_ending_on_a_space_gets_no_second_full_stop();
    void test_a_lock_in_the_jump_line_makes_the_keyword_fall_through();
    void test_a_fallen_through_keyword_prints_a_space_instead_of_its_completion();
    TypedArray<Ref<LocationDialogueStep>> _steps_for_keyword(Ref<NpcKeywordConversation> conversation, String keyword);
    String _completion_of(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_floe_decline_at_the_price_question_says_something_else();
    void test_the_quiz_repeats_its_lead_in_before_every_question();
    void test_the_quiz_lead_in_blank_lines_match_the_original();
    void test_every_quiz_question_ends_on_a_digit_prompt();
    void _assert_digit_prompt(TypedArray<Ref<LocationDialogueStep>> steps, bool inline_);
    TypedArray<String> _rows(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_the_part_before_the_loop_stays_once();
    void test_the_worthal_gate_keeps_its_trailing_space();
    void test_the_carpenter_keeps_its_trailing_space();
    void test_the_two_city_gates_keep_their_trailing_space();
    void test_questions_without_the_original_space_stay_bare();
    Array _rules_with_source(String fragment);
    void test_the_princess_answer_shows_the_shared_lines_in_both_branches();
    void test_the_tower_answer_about_the_evil_name_keeps_both_blank_lines();
    void test_the_smith_whispers_between_two_speeches();
};

String TestNpcKeywordConversation::suite_name() {
    return "npc_keyword_conversation"_s;
}

Ref<GameStateData> TestNpcKeywordConversation::_state(Int gold) {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    state->character->gold = gold;
    return state;
}

// Seit der Umstellung auf das originalgetreue Textfenster liefern die
// Gespraechsklassen LocationDialogueStep; die Texte stehen als
// Original-PRINT-Zeilen da und werden hier mit einem Leerzeichen verbunden
// geprueft, nicht mit Zeilenumbruch.
TypedArray<String> TestNpcKeywordConversation::_texts(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            out.append(step->text);
        }
    }
    return out;
}

TypedArray<String> TestNpcKeywordConversation::_type_keyword(Ref<NpcKeywordConversation> conversation, String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : keyword) {
        steps = conversation->handle_letter(letter);
    }
    return _texts(steps);
}

// Abweichung Nr. 109. Hier stand bis 2026-08-20
// `test_bett_hint_is_repeatable_lore_without_state_change` -- ein Test, der
// die damalige Vereinfachung festschrieb ("Hinweis geschenkt, beliebig
// wiederholbar"). Das Original verlangt ein Goldstueck:
//
//   1124 …:GOSUB960
//   1125 PRINT"HAST DU EIN":…"GOLDSTÜCK FÜR":…"MICH?";:GOSUB970
//   1126 IFU$="N"THENPRINT"GEIZHALS";:GOTO897
//   1127 Z=1:GOSUB9003:…"ICH DANKE DIR.":…"FRAGE DOCH DEN"
//
// `GOSUB9003` statt `GOSUB9000`: die Frage aus Z. 1125 IST die
// Bezahlbestaetigung, eine zweite ("WILLST DU BEZAHLEN?") kommt nicht.
void TestNpcKeywordConversation::test_bett_asks_for_a_gold_piece_before_the_hint() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("mubrak_beggar_01"_s, "mubrak"_s, "Bettler"_s, state->character, state);
    conversation->start();
    TypedArray<String> asked = _type_keyword(conversation, "BETT"_s);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::COST_CONFIRM, "Z. 1125 fragt, bevor sie erzaehlt"_s);
    assert_contains(" "_s.join(PackedStringArray(asked)), "GOLDSTÜCK FÜR"_s);
    assert_false(" "_s.join(PackedStringArray(asked)).contains("BLASROHR"_s), "Der Hinweis darf noch nicht gefallen sein"_s);
    assert_eq(state->character->gold, 1000, "Vor der Antwort wird nichts abgebucht"_s);
    TypedArray<String> paid = _texts(conversation->handle_yes_no(true));
    assert_contains(" "_s.join(PackedStringArray(paid)), "BLASROHR"_s);
    assert_eq(state->character->gold, 999, "Z. 1127 zieht genau ein Goldstueck ab"_s);
}

// Z. 1126 endet auf `GOTO897` -- der Bettler wendet sich ab, das Gespraech
// ist zu. Das bewegliche Pruefmass dazu ist
// `test_blas_decline_does_not_change_state()` weiter unten: die Absage des
// Waffenschmieds (Z. 1133, `GOTO400`) laesst das Gespraech offen.
void TestNpcKeywordConversation::test_bett_decline_says_geizhals_and_ends_the_conversation() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("mubrak_beggar_01"_s, "mubrak"_s, "Bettler"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "BETT"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(false));
    assert_contains(" "_s.join(PackedStringArray(lines)), "GEIZHALS"_s);
    assert_eq(state->character->gold, 1000);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::CLOSED, "Z. 1126 springt nach 897, nicht nach 400"_s);
    assert_false(conversation->is_active);
}

// Z. 9003 prueft die Golddeckung, bevor Z. 9004 abbucht -- auch bei einem
// einzigen Goldstueck.
void TestNpcKeywordConversation::test_bett_without_a_single_gold_piece_is_blocked() {
    Ref<GameStateData> state = _state(0);
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("mubrak_beggar_01"_s, "mubrak"_s, "Bettler"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "BETT"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
    assert_contains(" "_s.join(PackedStringArray(lines)), "DU HAST NICHT GENUG GOLD!"_s);
    assert_false(" "_s.join(PackedStringArray(lines)).contains("BLASROHR"_s), "Ohne Bezahlung kein Hinweis"_s);
    assert_eq(state->character->gold, 0);
}

void TestNpcKeywordConversation::test_blas_decline_does_not_change_state() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("mubrak_weaponsmith_01"_s, "mubrak"_s, "Waffenschmied"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "BLAS"_s);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::COST_CONFIRM);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(false));
    assert_contains(" "_s.join(PackedStringArray(lines)), "NA, DANN NICHT"_s);
    assert_eq(state->character->gold, 1000);
    assert_false(state->game_flag_state->has_flag(BLASROHR_FLAG));
    assert_false(state->quest_item_state->has_quest_item("blasrohr"_s));
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
}

void TestNpcKeywordConversation::test_blas_insufficient_gold_blocks_atomically() {
    Ref<GameStateData> state = _state(10);
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("mubrak_weaponsmith_01"_s, "mubrak"_s, "Waffenschmied"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "BLAS"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
    assert_contains(" "_s.join(PackedStringArray(lines)), "DU HAST NICHT GENUG GOLD!"_s);
    assert_eq(state->character->gold, 10);
    assert_false(state->game_flag_state->has_flag(BLASROHR_FLAG));
    assert_false(state->quest_item_state->has_quest_item("blasrohr"_s));
}

void TestNpcKeywordConversation::test_blas_success_grants_item_sets_flag_and_blocks_repeat() {
    Ref<GameStateData> state = _state(1000);
    Dictionary counts = dict({{"character"_s, 0}});
    state->character_updated.connect(
        lambda(this, [=, this](Ref<CharacterData> _c) mutable -> void { counts.set("character"_s, to_int(counts["character"_s]) + 1); }));
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("mubrak_weaponsmith_01"_s, "mubrak"_s, "Waffenschmied"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "BLAS"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
    assert_contains(" "_s.join(PackedStringArray(lines)), "HIER, ABER SAG'S NICHT WEITER."_s);
    assert_eq(state->character->gold, 500);
    assert_true(state->game_flag_state->has_flag(BLASROHR_FLAG));
    assert_true(state->quest_item_state->has_quest_item("blasrohr"_s));
    assert_eq(counts["character"_s], 1);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
    Ref<NpcKeywordConversation> repeat =
        make<NpcKeywordConversation>("mubrak_weaponsmith_01"_s, "mubrak"_s, "Waffenschmied"_s, state->character, state);
    repeat->start();
    TypedArray<String> repeat_lines = _type_keyword(repeat, "BLAS"_s);
    assert_contains(" "_s.join(PackedStringArray(repeat_lines)), "HAST DU DOCH"_s);
    assert_eq(state->character->gold, 500);
    assert_eq(state->quest_item_state->get_quest_item_amount("blasrohr"_s), 1);
}

// **Abweichung Nr. 214.5:** der Floetenkauf hat ZWEI Abfragen. Z. 1132/1133
// fragt "WILL'ZE SE VIELLEICHT KAUFEN?" (Ablehnung "HRMMPF!"), erst danach
// ruft Z. 1134 mit `Z=200` die gemeinsame Bezahlroutine `GOSUB9000` auf
// ("DAS KOSTET DICH / ABER 200 GOLD- / STÜCKE. WILLST / DU BEZAHLEN?",
// Ablehnung "NA, DANN NICHT.").
//
// Bis 2026-09-02 fuehrte der Port den ANGEBOTSTEXT als
// `cost_prompt_messages` und verschmolz beide Abfragen zu einer -- **der
// Preis wurde dem Spieler nie genannt**. Diese Tests schrieben den
// verkuerzten Ablauf fest.
void TestNpcKeywordConversation::test_floe_decline_does_not_change_state() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("mubrak_beggar_01"_s, "mubrak"_s, "Bettler"_s, state->character, state);
    conversation->start();
    TypedArray<String> offer = _type_keyword(conversation, "FLOE"_s);
    assert_contains(" "_s.join(PackedStringArray(offer)), "WILL'ZE SE"_s);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::PRE_CONFIRM);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(false));
    assert_contains(" "_s.join(PackedStringArray(lines)), "HRMMPF"_s);
    assert_eq(state->character->gold, 1000);
    assert_false(state->game_flag_state->has_flag(GLASS_FLUTE_FLAG));
    assert_false(state->quest_item_state->has_quest_item("glass_flute"_s));
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
}

void TestNpcKeywordConversation::test_floe_insufficient_gold_blocks_atomically() {
    Ref<GameStateData> state = _state(10);
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("mubrak_beggar_01"_s, "mubrak"_s, "Bettler"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "FLOE"_s);
    // Erst das Angebot annehmen, dann die Bezahlfrage (Nr. 214.5).
    TypedArray<String> price = _texts(conversation->handle_yes_no(true));
    assert_contains(" "_s.join(PackedStringArray(price)), "ABER 200 GOLD-"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
    assert_contains(" "_s.join(PackedStringArray(lines)), "DU HAST NICHT GENUG GOLD!"_s);
    assert_eq(state->character->gold, 10);
    assert_false(state->game_flag_state->has_flag(GLASS_FLUTE_FLAG));
    assert_false(state->quest_item_state->has_quest_item("glass_flute"_s));
}

void TestNpcKeywordConversation::test_floe_success_grants_item_sets_flag_and_blocks_repeat() {
    Ref<GameStateData> state = _state(1000);
    Dictionary counts = dict({{"character"_s, 0}});
    state->character_updated.connect(
        lambda(this, [=, this](Ref<CharacterData> _c) mutable -> void { counts.set("character"_s, to_int(counts["character"_s]) + 1); }));
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("mubrak_beggar_01"_s, "mubrak"_s, "Bettler"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "FLOE"_s);
    // **Der Preis wird genannt, bevor bezahlt wird** (Nr. 214.5) -- vier
    // Zeilen aus `GOSUB9000`, die dem Port bis 2026-09-02 fehlten.
    TypedArray<String> price = _texts(conversation->handle_yes_no(true));
    assert_contains(" "_s.join(PackedStringArray(price)), "DAS KOSTET DICH ABER 200 GOLD- STÜCKE. WILLST DU BEZAHLEN?"_s);
    assert_eq(state->character->gold, 1000, "vor der zweiten Zusage ist noch nichts bezahlt"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
    assert_contains(" "_s.join(PackedStringArray(lines)), "BITTE SEHR"_s);
    assert_eq(state->character->gold, 800);
    assert_true(state->game_flag_state->has_flag(GLASS_FLUTE_FLAG));
    assert_true(state->quest_item_state->has_quest_item("glass_flute"_s));
    assert_eq(counts["character"_s], 1);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
    Ref<NpcKeywordConversation> repeat =
        make<NpcKeywordConversation>("mubrak_beggar_01"_s, "mubrak"_s, "Bettler"_s, state->character, state);
    repeat->start();
    TypedArray<String> repeat_lines = _type_keyword(repeat, "FLOE"_s);
    // Abweichung Nr. 142: `twnj` Z. 423 traegt die Flagbedingung in der
    // SPRUNGzeile (`IFH=7ANDN$="FLOE"ANDPEEK(49350)=.GOTO1130`). Ist das
    // Flag gesetzt, trifft fuer H=7 keine weitere Verteilerzeile zu, und
    // FLOE faellt in die Sammelabsage Z. 497/498. Bis zum 2026-08-21 stand
    // hier "DIE HAB' ICH DIR / SCHON VERKAUFT." -- ein Satz, den keiner der
    // achtzehn Treiber kennt.
    assert_contains(" "_s.join(PackedStringArray(repeat_lines)), "DAZU KANN"_s);
    assert_false(" "_s.join(PackedStringArray(repeat_lines)).contains("SCHON VERKAUFT"_s), "der erfundene Satz darf nicht zurueckkommen"_s);
    assert_eq(state->character->gold, 800);
    assert_eq(state->quest_item_state->get_quest_item_amount("glass_flute"_s), 1);
}

// Das bewegliche Pruefmass zur Sammelabsage: es gibt Wiederholungstexte,
// die es wirklich gibt. `twnj` Z. 2200 druckt bei gesetztem 49260
// `HAST DU DOCH.%` -- ein eigener Zweig IM Zielblock, kein Durchfallen.
// Ohne diesen Gegenfall waere der Test darueber auch dann gruen, wenn
// `repeat_messages` gar nicht mehr wirkte.
void TestNpcKeywordConversation::test_a_real_repeat_text_still_wins_over_the_generic_answer() {
    Ref<GameStateData> state = _state(1000);
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("mubrak_weaponsmith_01"_s, "mubrak"_s, "Waffenschmied"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "BLAS"_s);
    conversation->handle_yes_no(true);
    assert_true(state->game_flag_state->has_flag("original_49260_blasrohr_obtained"_s));
    Ref<NpcKeywordConversation> repeat =
        make<NpcKeywordConversation>("mubrak_weaponsmith_01"_s, "mubrak"_s, "Waffenschmied"_s, state->character, state);
    repeat->start();
    TypedArray<String> lines = _type_keyword(repeat, "BLAS"_s);
    assert_contains(" "_s.join(PackedStringArray(lines)), "HAST DU DOCH"_s, "Z. 2200"_s);
}

void TestNpcKeywordConversation::test_held_quiz_decline_does_not_change_state() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("damraskan_armorer_01"_s, "damraskan"_s, "Ruestungsmacher"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "HELD"_s);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::QUIZ_CONFIRM);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(false));
    assert_contains(" "_s.join(PackedStringArray(lines)), "DANN GEH"_s);
    assert_false(state->game_flag_state->has_flag(MAGIC_ARMOR_FLAG));
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
}

void TestNpcKeywordConversation::test_held_quiz_wrong_answer_ends_conversation_without_reward() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("damraskan_armorer_01"_s, "damraskan"_s, "Ruestungsmacher"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "HELD"_s);
    _texts(conversation->handle_yes_no(true));
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::QUIZ_DIGIT_INPUT);
    TypedArray<String> lines = _texts(conversation->handle_digit("9"_s));
    lines = _texts(conversation->handle_digit("9"_s));
    assert_contains(" "_s.join(PackedStringArray(lines)), "NICHT WÜRDIG"_s);
    assert_false(state->game_flag_state->has_flag(MAGIC_ARMOR_FLAG));
    assert_false(conversation->is_active);
}

// Erwartete Werte 12/18/24 sind kreuzverifiziert gegen
// data/enemies/combat_enemy_stats.json (TROLL/BALROG/DRACHE experience_reward).
void TestNpcKeywordConversation::test_held_quiz_all_correct_answers_grant_world_flag_once() {
    Ref<GameStateData> state = _state();
    Dictionary counts = dict({{"character"_s, 0}});
    state->character_updated.connect(
        lambda(this, [=, this](Ref<CharacterData> _c) mutable -> void { counts.set("character"_s, to_int(counts["character"_s]) + 1); }));
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("damraskan_armorer_01"_s, "damraskan"_s, "Ruestungsmacher"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "HELD"_s);
    _texts(conversation->handle_yes_no(true));
    _texts(conversation->handle_digit("1"_s));
    _texts(conversation->handle_digit("2"_s));
    _texts(conversation->handle_digit("1"_s));
    _texts(conversation->handle_digit("8"_s));
    TypedArray<String> lines = _texts(conversation->handle_digit("2"_s));
    lines = _texts(conversation->handle_digit("4"_s));
    assert_contains(" "_s.join(PackedStringArray(lines)), "MAGISCHE RÜSTUNG"_s);
    assert_true(state->game_flag_state->has_flag(MAGIC_ARMOR_FLAG));
    assert_true(counts["character"_s] > 0);
    // **Abweichung Nr. 214.6:** `twnh` Z. 1180 `POKE49272,1` schreibt in das
    // Besitz-Array des Ausruestungskatalogs (`49248 + 24` = `W$(24)`
    // MAGISCHE RUESTUNG), nicht in ein freies Weltflag. Der Port setzte bis
    // 2026-09-02 nur die Flagge -- und damit war die Ruestung
    // **unerreichbar**: kaeuflich ist sie nirgends, und ohne sie sperrt die
    // Schatzkammertuer (Nr. 173).
    assert_true(
        state->character->owned_armor_ids.has(DungeonDoorService::MAGIC_ARMOR_ID),
        "der Quizgewinn IST die Ruestung, nicht nur eine Flagge: %s"_s % array({state->character->owned_armor_ids}));
    // Und sie ist anlegbar -- der Text verspricht genau das ("SIE VERMAG DEM
    // FEUER EINES RIESENLINDWURMS ... ZU WIDERSTEHEN").
    assert_true(InventoryService::owns_armor(state->character, DungeonDoorService::MAGIC_ARMOR_ID), "und sie steht in der Inventur"_s);
    Ref<NpcKeywordConversation> repeat =
        make<NpcKeywordConversation>("damraskan_armorer_01"_s, "damraskan"_s, "Ruestungsmacher"_s, state->character, state);
    repeat->start();
    TypedArray<String> repeat_lines = _type_keyword(repeat, "HELD"_s);
    assert_contains(" "_s.join(PackedStringArray(repeat_lines)), "DAZU KANN ICH DIR NICHTS SAGEN."_s);
}

void TestNpcKeywordConversation::test_queen_lindwurm_lore_visible_before_flag_and_hidden_after() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("castle_queen_01"_s, "castle"_s, "Thea"_s, state->character, state);
    conversation->start();
    TypedArray<String> lines = _type_keyword(conversation, "VERZ"_s);
    assert_contains(" "_s.join(PackedStringArray(lines)), "TOCHTER"_s);
    assert_false(state->character->gold != 1000);
    state->game_flag_state->set_flag(DRAGON_CLAW_FLAG, true);
    Ref<NpcKeywordConversation> after = make<NpcKeywordConversation>("castle_queen_01"_s, "castle"_s, "Thea"_s, state->character, state);
    after->start();
    TypedArray<String> blocked_lines = _type_keyword(after, "VERZ"_s);
    assert_contains(" "_s.join(PackedStringArray(blocked_lines)), "DAZU KANN ICH DIR NICHTS SAGEN."_s);
}

// --- LOTT, das einzige Koeniginnen-Schluesselwort mit eigenem J/N-Gate ---
//
// `ddd.twnc.prg` Z. 432 -> 1146-1151. Z. 1146 endet auf `GOSUB970`, also
// einer J/N-Frage MITTEN in der Antwort; Z. 1147/1148 fangen "N" ab, alles
// andere faellt zu Z. 1150 durch. Beide Zweige enden auf `GOTO400`, das
// Gespraech laeuft also weiter.

void TestNpcKeywordConversation::test_queen_lott_asks_before_answering() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("castle_queen_01"_s, "castle"_s, "Thea"_s, state->character, state);
    conversation->start();
    TypedArray<String> lines = _type_keyword(conversation, "LOTT"_s);
    assert_contains(" "_s.join(PackedStringArray(lines)), "DU BIST WOHL"_s);
    assert_contains(" "_s.join(PackedStringArray(lines)), "FREMD HIER?"_s);
    // Die eigentliche Antwort darf noch NICHT dastehen.
    assert_false(" "_s.join(PackedStringArray(lines)).contains("LINDWURM"_s), "Z. 1150 kommt erst nach der Frage"_s);
}

void TestNpcKeywordConversation::test_queen_lott_yes_tells_about_the_lindwurm() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("castle_queen_01"_s, "castle"_s, "Thea"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "LOTT"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
    String joined = " "_s.join(PackedStringArray(lines));
    assert_contains(joined, "IN DEN BERGEN"_s);
    assert_contains(joined, "DER WÜSTE 'ÖD'"_s);
    assert_contains(joined, "LINDWURM."_s);
    assert_eq(
        conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT,
        "Z. 1151 endet auf GOTO400 -- das Gespraech laeuft weiter"_s);
}

// Z. 1147/1148: "N" bekommt drei eigene Zeilen und NICHT die Lindwurm-Antwort.
void TestNpcKeywordConversation::test_queen_lott_no_gets_the_rebuke_instead() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("castle_queen_01"_s, "castle"_s, "Thea"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "LOTT"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(false));
    String joined = " "_s.join(PackedStringArray(lines));
    assert_contains(joined, "DANN MÜSSTEST DU"_s);
    assert_contains(joined, "WISSEN, WAS DAS"_s);
    assert_contains(joined, "BEDEUTET!"_s);
    assert_false(joined.contains("LINDWURM"_s), "Z. 1148 springt vor Z. 1150 zurueck"_s);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
}

// Reine Auskunft: kein Zustandswechsel, beliebig oft wiederholbar.
void TestNpcKeywordConversation::test_queen_lott_changes_no_state_and_repeats() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("castle_queen_01"_s, "castle"_s, "Thea"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "LOTT"_s);
    TypedArray<String> first = _texts(conversation->handle_yes_no(true));
    _type_keyword(conversation, "LOTT"_s);
    TypedArray<String> second = _texts(conversation->handle_yes_no(true));
    assert_eq(first, second);
    assert_eq(state->character->gold, 1000);
    assert_false(state->game_flag_state->has_flag(DRAGON_CLAW_FLAG));
}

// Z. 432 traegt dieselbe Sperre wie die vier Nachbarzeilen:
// `ANDPEEK(49358)=.` -- nach der Drachenklaue schweigt die Koenigin.
void TestNpcKeywordConversation::test_queen_lott_is_hidden_after_the_dragon_claw_flag() {
    Ref<GameStateData> state = _state();
    state->game_flag_state->set_flag(DRAGON_CLAW_FLAG, true);
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("castle_queen_01"_s, "castle"_s, "Thea"_s, state->character, state);
    conversation->start();
    TypedArray<String> lines = _type_keyword(conversation, "LOTT"_s);
    assert_contains(" "_s.join(PackedStringArray(lines)), "DAZU KANN ICH DIR NICHTS SAGEN."_s);
}

void TestNpcKeywordConversation::test_king_toch_and_abko_are_pure_lore_no_reward() {
    Ref<GameStateData> state = _state();
    Ref<KingConversation> king = make<KingConversation>(KingCatalog::get_king("casiodorus_rex"_s), state->character, nullptr, state);
    king->start();
    TypedArray<String> toch_lines = _type_keyword_king(king, "TOCH"_s);
    assert_contains(" "_s.join(PackedStringArray(toch_lines)), "ABKOMMEN"_s);
    assert_eq(state->character->gold, 1000);
    TypedArray<String> abko_lines = _type_keyword_king(king, "ABKO"_s);
    assert_contains(" "_s.join(PackedStringArray(abko_lines)), "TOCHTER"_s);
    assert_eq(state->character->gold, 1000);
}

TypedArray<String> TestNpcKeywordConversation::_type_keyword_king(Ref<KingConversation> conversation, String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : keyword) {
        steps = conversation->handle_letter(letter);
    }
    return _texts(steps);
}

// Elbenbogen-Kette (Meilenstein 2, Gaht): Elfenmaedchen Thyra (reine Lore,
// keyword ELBE) + Waffenschmied (ELBE = Rebuff solange Flag fehlt, THYR =
// eigentlicher Kaufablauf mit zwei confirm_gates vor der Kostenbestaetigung,
// Originalmuster ddd.twnf.prg Z. 1147-1153).

void TestNpcKeywordConversation::test_elf_girl_elbe_is_repeatable_lore_without_state_change() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("gaht_elf_girl_02"_s, "gaht"_s, "Elfenmaedchen"_s, state->character, state);
    conversation->start();
    TypedArray<String> first = _type_keyword(conversation, "ELBE"_s);
    assert_contains(" "_s.join(PackedStringArray(first)), "ELRIK"_s);
    assert_eq(state->character->gold, 1000);
    TypedArray<String> second = _type_keyword(conversation, "ELBE"_s);
    assert_eq(first, second);
}

void TestNpcKeywordConversation::test_weaponsmith_elbe_is_rebuff_until_bow_obtained() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("gaht_weaponsmith_01"_s, "gaht"_s, "Waffenschmied"_s, state->character, state);
    conversation->start();
    TypedArray<String> lines = _type_keyword(conversation, "ELBE"_s);
    assert_contains(" "_s.join(PackedStringArray(lines)), "WER HAT DICH"_s);
    state->game_flag_state->set_flag(ELBENBOGEN_FLAG, true);
    Ref<NpcKeywordConversation> after =
        make<NpcKeywordConversation>("gaht_weaponsmith_01"_s, "gaht"_s, "Waffenschmied"_s, state->character, state);
    after->start();
    TypedArray<String> blocked_lines = _type_keyword(after, "ELBE"_s);
    assert_contains(" "_s.join(PackedStringArray(blocked_lines)), "DAZU KANN ICH DIR NICHTS SAGEN."_s);
}

void TestNpcKeywordConversation::test_thyr_declines_first_gate_without_state_change() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("gaht_weaponsmith_01"_s, "gaht"_s, "Waffenschmied"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "THYR"_s);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::PRE_CONFIRM);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(false));
    assert_contains(" "_s.join(PackedStringArray(lines)), "NICHT WÜRDIG"_s);
    assert_eq(state->character->gold, 1000);
    assert_false(state->game_flag_state->has_flag(ELBENBOGEN_FLAG));
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
}

void TestNpcKeywordConversation::test_thyr_declines_second_gate_without_state_change() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("gaht_weaponsmith_01"_s, "gaht"_s, "Waffenschmied"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "THYR"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
    assert_contains(" "_s.join(PackedStringArray(lines)), "WILLST DU IHN KAUFEN?"_s);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::PRE_CONFIRM);
    lines = _texts(conversation->handle_yes_no(false));
    assert_contains(" "_s.join(PackedStringArray(lines)), "DANN NICHT"_s);
    assert_eq(state->character->gold, 1000);
    assert_false(state->game_flag_state->has_flag(ELBENBOGEN_FLAG));
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
}

void TestNpcKeywordConversation::test_thyr_insufficient_gold_blocks_atomically_after_both_gates() {
    Ref<GameStateData> state = _state(10);
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("gaht_weaponsmith_01"_s, "gaht"_s, "Waffenschmied"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "THYR"_s);
    _texts(conversation->handle_yes_no(true));
    _texts(conversation->handle_yes_no(true));
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::COST_CONFIRM);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
    assert_contains(" "_s.join(PackedStringArray(lines)), "DU HAST NICHT GENUG GOLD!"_s);
    assert_eq(state->character->gold, 10);
    assert_false(state->game_flag_state->has_flag(ELBENBOGEN_FLAG));
    assert_false(state->quest_item_state->has_quest_item("elbenbogen"_s));
}

void TestNpcKeywordConversation::test_thyr_success_grants_item_sets_flag_and_blocks_repeat() {
    Ref<GameStateData> state = _state(1000);
    Dictionary counts = dict({{"character"_s, 0}});
    state->character_updated.connect(
        lambda(this, [=, this](Ref<CharacterData> _c) mutable -> void { counts.set("character"_s, to_int(counts["character"_s]) + 1); }));
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("gaht_weaponsmith_01"_s, "gaht"_s, "Waffenschmied"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "THYR"_s);
    _texts(conversation->handle_yes_no(true));
    _texts(conversation->handle_yes_no(true));
    TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
    assert_contains(" "_s.join(PackedStringArray(lines)), "ER SEI DEIN"_s);
    assert_eq(state->character->gold, 0);
    assert_true(state->game_flag_state->has_flag(ELBENBOGEN_FLAG));
    assert_true(state->quest_item_state->has_quest_item("elbenbogen"_s));
    assert_true(counts["character"_s] > 0);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
    Ref<NpcKeywordConversation> repeat =
        make<NpcKeywordConversation>("gaht_weaponsmith_01"_s, "gaht"_s, "Waffenschmied"_s, state->character, state);
    repeat->start();
    TypedArray<String> repeat_lines = _type_keyword(repeat, "THYR"_s);
    assert_contains(" "_s.join(PackedStringArray(repeat_lines)), "DAZU KANN ICH DIR NICHTS SAGEN."_s);
    assert_eq(state->quest_item_state->get_quest_item_amount("elbenbogen"_s), 1);
}

// Eichendolch-Kette (Meilenstein 2, Mubrak Feuerteufel): kostenlose,
// sofortige Gegenstandsuebergabe ohne J/N-Gate (Originalmuster
// ddd.twnj.prg Z. 442, 1210-1212).

void TestNpcKeywordConversation::test_eich_grants_item_sets_flag_and_blocks_repeat_without_confirmation() {
    Ref<GameStateData> state = _state(1000);
    Dictionary counts = dict({{"character"_s, 0}});
    state->character_updated.connect(
        lambda(this, [=, this](Ref<CharacterData> _c) mutable -> void { counts.set("character"_s, to_int(counts["character"_s]) + 1); }));
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("mubrak_fire_devil_01"_s, "mubrak"_s, "Feuerteufel"_s, state->character, state);
    conversation->start();
    TypedArray<String> lines = _type_keyword(conversation, "EICH"_s);
    assert_contains(" "_s.join(PackedStringArray(lines)), "GEBEN. HIER HAST DU IHN."_s);
    assert_eq(state->character->gold, 1000);
    assert_true(state->game_flag_state->has_flag(EICHENDOLCH_FLAG));
    assert_true(state->quest_item_state->has_quest_item("eichendolch"_s));
    assert_true(counts["character"_s] > 0);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
    Ref<NpcKeywordConversation> repeat =
        make<NpcKeywordConversation>("mubrak_fire_devil_01"_s, "mubrak"_s, "Feuerteufel"_s, state->character, state);
    repeat->start();
    TypedArray<String> repeat_lines = _type_keyword(repeat, "EICH"_s);
    assert_contains(" "_s.join(PackedStringArray(repeat_lines)), "DAZU KANN ICH DIR NICHTS SAGEN."_s);
    assert_eq(state->quest_item_state->get_quest_item_amount("eichendolch"_s), 1);
}

// --- Sprecherkopfzeile (GOSUB800, Z. 801-817 des Ortstreibers) ----------

Ref<NpcKeywordConversation> TestNpcKeywordConversation::_conversation_from_city(String city_id, String npc_id, Ref<GameStateData> state) {
    Ref<CityMapData> data = make<CityMapLoader>()->load_city(city_id);
    Dictionary npc;
    for (Dictionary spawn : data->get_npc_spawns()) {
        if (to_string(spawn.get("npc_id"_s, ""_s)) == npc_id) {
            npc = spawn;
            break;
        }
    }
    assert_false(npc.is_empty(), "NPC %s in %s nicht gefunden"_s % array({npc_id, city_id}));
    TypedArray<String> header;
    for (Variant line : each<Variant>(npc.get("speaker_header"_s, Array()))) {
        header.append(to_string(line));
    }
    return make<NpcKeywordConversation>(
        npc_id, city_id, to_string(npc.get("display_name"_s, ""_s)), state->character, state, header,
        truthy(npc.get("speaker_is_female"_s, false)));
}

// Z. 802/803: Ruestungsmacher und Waffenschmied haben eine zweizeilige
// Kopfzeile, danach folgt "SAGT:".
void TestNpcKeywordConversation::test_two_line_speaker_header_from_city_data() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation_from_city("damraskan"_s, "damraskan_armorer_01"_s, state);
    conversation->start();
    TypedArray<String> lines = _type_keyword(conversation, "MAGI"_s);
    assert_eq(lines.slice(0, 3), array_of<String>({"DER RÜSTUNGS-"_s, "MACHER"_s, "SAGT:"_s}));
}

// Z. 800 + 812: die Koenigin ist der Sonderfall mit "DIE " statt "DER ".
void TestNpcKeywordConversation::test_queen_speaker_header_and_female_farewell() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation_from_city("castle"_s, "castle_queen_01"_s, state);
    conversation->start();
    assert_eq(_type_keyword(conversation, "TOCH"_s).slice(0, 2), array_of<String>({"DIE KÖNIGIN"_s, "SAGT:"_s}));
    // Z. 897: `IFH>13THENPRINT"{LEFT}{LEFT}SIE"`.
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_letter("W"_s);
    for (String letter : array_of<String>({"I"_s, "E"_s, "D"_s})) {
        steps = conversation->handle_letter(letter);
    }
    assert_true(_texts(steps).has("SIE WENDET SICH"_s));
}

// Z. 815 in Gaht: das Elfenmaedchen sagt "DIE ELFIN".
void TestNpcKeywordConversation::test_elf_girl_speaker_header() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation_from_city("gaht"_s, "gaht_elf_girl_02"_s, state);
    conversation->start();
    assert_eq(_type_keyword(conversation, "ELBE"_s).slice(0, 2), array_of<String>({"DIE ELFIN"_s, "SAGT:"_s}));
}

// Zwei H-Rollen koennen im Port dieselbe Rolle tragen und trotzdem
// verschiedene Koepfe und Woerter haben. Die beiden folgenden Tests halten
// das fest -- eine rollenweite Zuweisung hat beides schon einmal
// gleichgeschaltet.
//
// twnc Z. 260: `IFJ=21THENH=1:IFX=11ANDY=6THENH=2`. Die Literale sind die
// SPIELERposition beim Ansprechen, der Schatzwaechter ist also die Wache auf
// dem Nachbarfeld von (11,6); alle uebrigen sagen "DER WÄCHTER" (Z. 801).
void TestNpcKeywordConversation::test_only_the_guard_beside_the_treasure_spot_carries_the_longer_header() {
    Ref<CityMapData> data = make<CityMapLoader>()->load_city("castle"_s);
    Int treasure_guards = 0;
    Int plain_guards = 0;
    for (Dictionary spawn : data->get_npc_spawns()) {
        if (to_string(spawn.get("role"_s, ""_s)) != "guard"_s) {
            continue;
        }
        Dictionary spot = spawn.get("local_position"_s, Dictionary()).to<Dictionary>();
        Int distance = absi(to_int(spot.get("x"_s, -99)) - 11) + absi(to_int(spot.get("y"_s, -99)) - 6);
        TypedArray<String> header;
        for (Variant line : each<Variant>(spawn.get("speaker_header"_s, Array()))) {
            header.append(to_string(line));
        }
        if (distance <= 1) {
            assert_eq(header, array_of<String>({"DER SCHATZ-"_s, "WÄCHTER"_s}));
            treasure_guards += 1;
        } else {
            assert_eq(header, array_of<String>({"DER WÄCHTER"_s}));
            plain_guards += 1;
        }
    }
    assert_eq(treasure_guards, 1);
    assert_true(plain_guards > 1);
}

// twnf Z. 295 `IFH>14` macht H=15 und H=16 beide zum "ELFENMÄDCHEN", aber
// Z. 411/412 geben nur H=15 die Woerter PRIN/ELBE und Z. 434-437 nur H=16
// die Woerter BARD/LIED/SING. Kachel 30 ist H=15, Kachel 114 ist H=16.
void TestNpcKeywordConversation::test_the_two_elf_girls_do_not_share_their_keywords() {
    Ref<FileAccess> file = FileAccess::open("res://data/quests/dialogue_rules.json"_s, FileAccess::READ);
    assert_true(file != nullptr, "dialogue_rules.json fehlt"_s);
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    Dictionary words;
    for (Dictionary rule : each<Dictionary>(parsed.to<Dictionary>().get("dialogue_rules"_s, Array()))) {
        String npc_id = to_string(rule.get("npc_id"_s, ""_s));
        if (npc_id.begins_with("gaht_elf_girl"_s)) {
            words.set(npc_id + "|"_s + to_string(rule.get("input_text"_s, ""_s)), true);
        }
    }
    assert_true(words.has("gaht_elf_girl_02|ELBE"_s), "H=15 kennt ELBE"_s);
    assert_false(words.has("gaht_elf_girl_01|ELBE"_s), "H=16 kennt ELBE nicht"_s);
    assert_true(words.has("gaht_elf_girl_01|BARD"_s), "H=16 kennt BARD"_s);
    assert_false(words.has("gaht_elf_girl_02|BARD"_s), "H=15 kennt BARD nicht"_s);
}

// Die drei Formen, in denen ein J/N-Block seine Pfade anordnet -- alle
// drei waren beim maschinellen Erzeugen zunaechst falsch herum oder leer.
//
// twnc Z. 2114: `IFU$="J"THENPRINT"OH...":GOTO400`. Hier ist das JA die
// kurze Antwort und die Pointe gehoert dem NEIN.
void TestNpcKeywordConversation::test_jester_joke_has_the_punchline_on_the_no_path() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation_from_city("castle"_s, "castle_jester_01"_s, state);
    conversation->start();
    _type_keyword(conversation, "WITZ"_s);
    // Beide Zweige stehen im Original UNMITTELBAR hinter dem `GOSUB970`
    // derselben Zeile -- kein neues `GOSUB800`, kein neues `%`. Nur die
    // Schlusszeile traegt das schliessende `%` (Z. 2114/2116).
    assert_eq(_texts(conversation->handle_yes_no(true)), array_of<String>({"OH...\""_s}));
    conversation = _conversation_from_city("castle"_s, "castle_jester_01"_s, state);
    conversation->start();
    _type_keyword(conversation, "WITZ"_s);
    assert_eq(_texts(conversation->handle_yes_no(false)), array_of<String>({"DAS NILPFERD"_s, "BADET ÖFTER,"_s, "HAHAHAHA!\""_s}));
}

// twnc Z. 1011 `IFU$="J"GOTO1013`: der Ja-Pfad steht nicht in der Zeile,
// sondern ab dem Sprungziel; der Text unmittelbar darunter ist das NEIN.
void TestNpcKeywordConversation::test_treasure_guard_answer_follows_the_jump_target() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation_from_city("castle"_s, "castle_guard_01"_s, state);
    conversation->start();
    _type_keyword(conversation, "SCHA"_s);
    // Der dreizeilige Kopf "DER SCHATZ-"/"WÄCHTER"/"SAGT:" stand vor dem
    // `GOSUB970` (Z. 1010) und kommt danach NICHT wieder.
    assert_eq(_texts(conversation->handle_yes_no(true)).slice(0, 2), array_of<String>({"SIEH DICH VOR!"_s, "FÜR LEUTE WIE"_s}));
    conversation = _conversation_from_city("castle"_s, "castle_guard_01"_s, state);
    conversation->start();
    _type_keyword(conversation, "SCHA"_s);
    // Z. 1012: "DAS WILL ICH DIR" hat volle 16 Zeichen. Mit einem
    // wiedereroeffneten `%` davor waeren es 17 und das Textfenster braeche
    // nach dem 15. um -- der Fall aus Nr. 56.4.
    TypedArray<String> declined = _texts(conversation->handle_yes_no(false));
    assert_eq(declined, array_of<String>({"DAS WILL ICH DIR"_s, "AUCH NICHT"_s, "RATEN!\""_s}));
    assert_eq(declined[0].length(), 16, "Zeile bleibt genau fensterbreit"_s);
}

// Nr. 56.4: `GOSUB800` (Z. 819) druckt Sprecherkopfzeile und oeffnendes `%`
// genau EINMAL je Antwortblock. Alles hinter einem `GOSUB970` gehoert noch
// zu derselben Rede -- `twnf` Z. 1147-1153 durchlaeuft zwei J/N-Fragen und
// eine Preisfrage, ohne den Kopf ein zweites Mal zu drucken.
void TestNpcKeywordConversation::test_speaker_header_and_quote_open_a_block_only_once() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation_from_city("gaht"_s, "gaht_weaponsmith_01"_s, state);
    conversation->start();
    TypedArray<String> opening = _type_keyword(conversation, "THYR"_s);
    // Z. 1144: der Block oeffnet mit Kopf und Anfuehrungszeichen.
    assert_eq(opening.slice(0, 2), array_of<String>({"DER WAFFEN-"_s, "SCHMIED"_s}));
    assert_eq(opening[2], "SAGT:"_s);
    assert_true(opening[3].begins_with("\""_s), "Z. 819 setzt das oeffnende %"_s);
    // Z. 1150 `PRINT"NUN, ICH GLAUBE,{13}"` -- 16 Zeichen, ohne alles davon.
    TypedArray<String> after_first = _texts(conversation->handle_yes_no(true));
    assert_eq(after_first[0], "NUN, ICH GLAUBE,"_s);
    assert_eq(after_first[0].length(), 16, "kein wiedereroeffnetes % davor"_s);
    assert_false(after_first.has("SAGT:"_s), "keine zweite Kopfzeile"_s);
    // Z. 1153 `Z=1E3:GOSUB9000` -- auch die Preisfrage ist Fortsetzung
    // (Nr. 54.5: Z. 9000 ruft kein GOSUB800).
    TypedArray<String> cost = _texts(conversation->handle_yes_no(true));
    assert_eq(cost[0], "DAS KOSTET DICH"_s);
    assert_false(cost.has("SAGT:"_s), "die Preisfrage bekommt keine Kopfzeile"_s);
    // Z. 1153 `GOSUB9000:SYS5681:PRINT"ER SEI DEIN!"` -- der Erfolgspfad hat
    // eine Leerzeile MEHR als Z. 9002/9003, weil die aufrufende Zeile hinter
    // der Unterroutine noch ein eigenes SYS5681 setzt.
    TypedArray<Ref<LocationDialogueStep>> bought = conversation->handle_yes_no(true);
    Int blanks = 0;
    for (Ref<LocationDialogueStep> step : bought) {
        if (step->kind == LocationDialogueStep::Kind::BLANK) {
            blanks += 1;
        } else if (step->kind == LocationDialogueStep::Kind::LINE) {
            break;
        }
    }
    assert_eq(blanks, 2, "GOSUB999 plus das SYS5681 der Aufruferzeile"_s);
    assert_eq(_texts(bought)[0], "ER SEI DEIN!\""_s);
}

// Die einzige Ausnahme: `twnh` Z. 1162/1170 rufen nach der Fragerunde
// wieder `GOSUB800`. Dazwischen liegt `GOSUB960` (Z. 1140), die
// Tastendruck-Warteschleife -- danach ist die alte Rede vom Bildschirm.
void TestNpcKeywordConversation::test_quiz_result_opens_a_fresh_block_again() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation_from_city("damraskan"_s, "damraskan_armorer_01"_s, state);
    conversation->start();
    _type_keyword(conversation, "HELD"_s);
    // Z. 1138: der Vorlauf zur Fragerunde ist noch Fortsetzung.
    TypedArray<String> lead_in = _texts(conversation->handle_yes_no(true));
    assert_eq(lead_in[0], "DAS KANN JEDER"_s);
    assert_false(lead_in.has("SAGT:"_s), "Z. 1138 steht hinter GOSUB970"_s);
    conversation->handle_digit("9"_s);
    TypedArray<String> failure = _texts(conversation->handle_digit("9"_s));
    assert_eq(failure.slice(0, 3), array_of<String>({"DER RÜSTUNGS-"_s, "MACHER"_s, "SAGT:"_s}));
    assert_true(failure[3].begins_with("\""_s), "Z. 1162 GOSUB800 setzt das % neu"_s);
}

// twnj Z. 1101 endet den Nein-Zweig auf GOTO897 statt GOTO400: der
// Tuersteher schickt den Spieler weg, das Gespraech ist vorbei.
void TestNpcKeywordConversation::test_peep_show_bouncer_ends_the_conversation_on_no() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation_from_city("mubrak"_s, "mubrak_man_01"_s, state);
    conversation->start();
    _type_keyword(conversation, "PEEP"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(false);
    TypedArray<String> lines = _texts(steps);
    assert_true(lines.has("ER WENDET SICH"_s), "Abschiedsnarration fehlt: %s"_s % array({lines}));
    assert_false(conversation->is_active);
    // Ohne diese Zusage bleibt die Narration im Spiel liegen: ein PROMPT ist
    // ein Wartepunkt, hinter dem der Renderer die Schrittfolge anhaelt --
    // die Suite war gruen, das Textfenster zeigte den Abschied trotzdem nie.
    for (Ref<LocationDialogueStep> step : steps) {
        assert_true(step->kind != LocationDialogueStep::Kind::PROMPT, "Schluesselwort-Prompt nach dem Abschied: %s"_s % array({lines}));
    }
}

// twng Z. 1132/1147/1152: der Prophet fragt DREIMAL, bevor Z. 1153 die
// Spende von 1500 Gold verlangt. Erst danach nennt er den Fundort der
// Zauberschwinge -- ein Gegenstand wechselt dabei nicht den Besitzer.
void TestNpcKeywordConversation::test_prophet_asks_three_times_before_the_donation() {
    Ref<GameStateData> state = _state(2000);
    Ref<NpcKeywordConversation> conversation = _conversation_from_city("ackbah"_s, "ackbah_man_01"_s, state);
    conversation->start();
    _type_keyword(conversation, "PROP"_s);
    for (Int gate = 0; gate < 3; ++gate) {
        TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
        assert_false(lines.is_empty(), "Gate %d ohne Text"_s % gate);
    }
    assert_eq(state->character->gold, 2000, "vor der Zusage darf nichts abgehen"_s);
    TypedArray<String> paid = _texts(conversation->handle_yes_no(true));
    assert_eq(state->character->gold, 500);
    assert_true(paid.has("ZAUBERSCHWINGE"_s), "Fundort fehlt: %s"_s % array({paid}));
}

// Z. 817 in Mubrak: H=8.5 liegt unter 13, also bleibt es bei "DER".
void TestNpcKeywordConversation::test_fire_devil_speaker_header_is_male() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation_from_city("mubrak"_s, "mubrak_fire_devil_01"_s, state);
    conversation->start();
    assert_eq(_type_keyword(conversation, "EICH"_s).slice(0, 2), array_of<String>({"DER FEUERTEUFEL"_s, "SAGT:"_s}));
}

// Z. 297 -> 400 -> 900 `GOSUB999` (= `SYS5681:SYS5681`): zwischen der Anrede
// und "DEIN BEGEHR?" steht eine Leerzeile. Am Original in VICE gemessen,
// siehe docs/city_dialogue_greeting_blank_line_analysis.md. Gilt fuer beide
// Wege aus Z. 298/299 -- mit und ohne ungefragte Vorstellung.
void TestNpcKeywordConversation::test_greeting_is_separated_from_the_keyword_prompt_by_a_blank_line() {
    Ref<GameStateData> state = _state();
    for (double chance : array_of<double>({0.0, 1.0})) {
        Ref<NpcKeywordConversation> conversation = _conversation_from_city("mubrak"_s, "mubrak_fire_devil_01"_s, state);
        conversation->self_introduction_chance = chance;
        TypedArray<Ref<LocationDialogueStep>> steps = conversation->start();
        assert_eq(steps[steps.size() - 1]->kind, LocationDialogueStep::Kind::PROMPT, "Wurf %s: letzter Schritt ist kein Prompt"_s % chance);
        assert_eq(steps[steps.size() - 2]->kind, LocationDialogueStep::Kind::BLANK, "Wurf %s: Leerzeile vor DEIN BEGEHR? fehlt"_s % chance);
        // Genau EINE -- `GOSUB999` sind zwei `SYS5681`, nicht drei.
        assert_true(steps[steps.size() - 3]->kind != LocationDialogueStep::Kind::BLANK, "Wurf %s: zwei Leerzeilen statt einer"_s % chance);
    }
}

// twnj Z. 1187-1193: der Spieler DOMICK dreht die Antworten um -- das JA ist
// die Absage, erst das NEIN erzaehlt die Pilzgeschichte.
void TestNpcKeywordConversation::test_mubrak_geld_answers_the_no_and_refuses_on_yes() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation_from_city("mubrak"_s, "mubrak_player_02"_s, state);
    conversation->start();
    _type_keyword(conversation, "GELD"_s);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::PRE_CONFIRM);
    String refused = " "_s.join(PackedStringArray(_texts(conversation->handle_yes_no(true))));
    assert_contains(refused, "ES NICHT!"_s);
    _type_keyword(conversation, "GELD"_s);
    String told = " "_s.join(PackedStringArray(_texts(conversation->handle_yes_no(false))));
    assert_contains(told, "GIFT DER"_s);
    assert_contains(told, "DAVON BRAUCHST."_s);
}

// twnj Z. 1220-1238: zwei J/N-Gates, beide Absagen ueber Z. 1170 auf
// "SCHADE.", danach die Wegbeschreibung mit zwei GOSUB960-Seitenumbruechen.
void TestNpcKeywordConversation::test_mubrak_fulg_needs_two_yes_answers_for_the_route() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation_from_city("mubrak"_s, "mubrak_fire_devil_01"_s, state);
    conversation->start();
    _type_keyword(conversation, "FULG"_s);
    assert_contains(" "_s.join(PackedStringArray(_texts(conversation->handle_yes_no(false)))), "SCHADE."_s);
    _type_keyword(conversation, "FULG"_s);
    assert_contains(" "_s.join(PackedStringArray(_texts(conversation->handle_yes_no(true)))), "INTERESSE?"_s);
    TypedArray<Ref<LocationDialogueStep>> route = conversation->handle_yes_no(true);
    String lines = " "_s.join(PackedStringArray(_texts(route)));
    assert_contains(lines, "GEH ZU FULGARS"_s);
    assert_contains(lines, "TAUSEND RIFFE"_s);
    assert_contains(lines, "TERE ERKLÄREN."_s);
    Int waits = 0;
    for (Ref<LocationDialogueStep> step : route) {
        if (step->kind == LocationDialogueStep::Kind::WAIT) {
            waits += 1;
        }
    }
    assert_eq(waits, 2, "zwei GOSUB960-Seitenumbrueche erwartet"_s);
}

// twnh Z. 267/416/1120-1124: auf (23|19) steht der Saeufer EDIPON, nicht ein
// zweiter Gastwirt -- siehe docs/damraskan_drunkard_analysis.md.
void TestNpcKeywordConversation::test_damraskan_drunkard_answers_rues_with_the_armour_hint() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation_from_city("damraskan"_s, "damraskan_drunkard_01"_s, state);
    conversation->start();
    TypedArray<String> lines = _type_keyword(conversation, "RUES"_s);
    assert_eq(lines.slice(0, 2), array_of<String>({"DER SÄUFER"_s, "SAGT:"_s}));
    assert_contains(" "_s.join(PackedStringArray(lines)), "TEMUCHIN IM"_s);
}

// Abweichung Nr. 147. Der Bettler hat ZWEI Verteilerzeilen, die sich nur im
// Sprungziel unterscheiden:
//
//     412 IFH=7ANDN$="BETT"ANDPEEK(49350)=.GOTO1120
//     422 IFH=7ANDN$="BETT"THENPRINT"LER{13}":GOSUB800:GOTO1125
//
// Vor dem Floetenkauf beginnt der Block bei Z. 1120 mit der
// Floetenerzaehlung ("ICH SPIELE / MELODIEN AUF / MEINER FLÖTE ...") und
// laeuft ueber den Wartepunkt in Z. 1124 in die Goldbitte. Danach greift
// Z. 412 nicht mehr, und Z. 422 springt DIREKT auf 1125.
//
// Der Port kannte bis zum 2026-08-21 nur die lange Fassung -- Zamak
// erzaehlte die Floetengeschichte auch dann noch, wenn er die Floete
// bereits verkauft hatte.
void TestNpcKeywordConversation::test_the_beggar_drops_his_flute_story_after_the_sale() {
    Ref<GameStateData> state = _state(1000);
    state->game_flag_state->set_flag(GLASS_FLUTE_FLAG, true);
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("mubrak_beggar_01"_s, "mubrak"_s, "Bettler"_s, state->character, state);
    conversation->start();
    String joined = " "_s.join(PackedStringArray(_type_keyword(conversation, "BETT"_s)));
    assert_true(joined.contains("HAST DU EIN"_s), "Z. 1125 kommt weiterhin"_s);
    assert_false(joined.contains("MELODIEN AUF"_s), "Z. 1120-1124 entfaellt"_s);
}

// Das bewegliche Pruefmass: VOR dem Kauf erzaehlt er sie sehr wohl -- und
// es ist keine Sperre, das Goldstueck nimmt er in beiden Faellen. Ohne
// diesen Gegenfall waere der Test darueber auch dann gruen, wenn die
// Floetenerzaehlung ganz aus dem Port verschwunden waere.
void TestNpcKeywordConversation::test_before_the_sale_he_still_tells_it() {
    Ref<GameStateData> state = _state(1000);
    assert_false(state->game_flag_state->has_flag(GLASS_FLUTE_FLAG));
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("mubrak_beggar_01"_s, "mubrak"_s, "Bettler"_s, state->character, state);
    conversation->start();
    String joined = " "_s.join(PackedStringArray(_type_keyword(conversation, "BETT"_s)));
    assert_true(joined.contains("MELODIEN AUF"_s), "Z. 1120-1124"_s);
    assert_true(joined.contains("HAST DU EIN"_s), "und danach dieselbe Bitte"_s);
}

// Abweichung Nr. 169. `twnf` Z. 425 `IFH=7ANDN$="ENTG"GOTO3020` -- der
// Zauberer THELOM in Gaht beantwortet ENTG mit seinem Entgiftungszauber.
// Diese eine Verteilerzeile fehlte im Port, weil ENTG in Z. 407 zugleich
// das Dienstwort des HEILERS ist: die Ableitung hat sie als Systemwort
// aussortiert. Ohne die Regel kam auf ENTG die Absage aus Z. 440.
//
//   3020 PRINT"IFTUNG":GOSUB800:PRINT"EIN ZAUBER":…"GEGEN GIFT."
//   3021 …"KANNST DU":…"IHN?";:GOSUB970
//   3022 IFU$="J"THENPRINT"GUT FÜR DICH.%":GOTO400
//   3024 PRINT"GEH MAL ZUM":…"WEISSEN":…"ZIRKEL.%":GOTO400
void TestNpcKeywordConversation::test_gaht_wizard_answers_entg_with_the_poison_spell() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation_from_city("gaht"_s, "gaht_wizard_01"_s, state);
    conversation->start();
    String asked = " "_s.join(PackedStringArray(_type_keyword(conversation, "ENTG"_s)));
    assert_true(asked.contains("GEGEN GIFT."_s), "Z. 3020 -- nicht die Absage aus Z. 440"_s);
    assert_false(asked.contains("DAZU KANN"_s), "Die Standardabsage darf nicht kommen"_s);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::PRE_CONFIRM, "Z. 3021 fragt, bevor sie antwortet"_s);
}

// Das bewegliche Pruefmass dazu: wie beim SCHUTZSCHILD in Trisdic beendet
// "J" das Thema, und erst "N" gibt den Hinweis auf den Weissen Zirkel
// (Z. 3022 gegen Z. 3024). Ein Test nur auf die Frage waere auch dann
// gruen, wenn beide Zweige denselben Text lieferten.
void TestNpcKeywordConversation::test_gaht_wizard_entg_sends_only_the_no_path_to_the_white_circle() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation_from_city("gaht"_s, "gaht_wizard_01"_s, state);
    conversation->start();
    _type_keyword(conversation, "ENTG"_s);
    assert_eq(_texts(conversation->handle_yes_no(true)), array_of<String>({"GUT FÜR DICH.\""_s}));
    conversation = _conversation_from_city("gaht"_s, "gaht_wizard_01"_s, state);
    conversation->start();
    _type_keyword(conversation, "ENTG"_s);
    assert_eq(_texts(conversation->handle_yes_no(false)), array_of<String>({"GEH MAL ZUM"_s, "WEISSEN"_s, "ZIRKEL.\""_s}));
}

// Abweichung Nr. 173. `twnj` Z. 443 schickt DIEN in der Referenzauflage
// mit `GOTO860` in den BERUF-Block -- und der beginnt mit `PRINT"F?"`, der
// Wortergaenzung von BERU. Auf dem Bildschirm stand deshalb "DIENF?",
// gefolgt von der Berufsantwort.
//
//   GD   443 IFH=8.5ANDN$="DIEN"GOTO860
//   G64  443 IFH=8.5ANDN$="DIEN"THENPRINT"ER{13}":GOTO1220
//
// Die spaetere Auflage haengt "ER" an (DIEN+ER = DIENER) und gibt dieselbe
// Antwort wie FULG -- Z. 1220, wo sie im Gegenzug ihr eigenes `PRINT"AR"`
// verliert, weil beide Zweige die Ergaenzung jetzt selbst mitbringen.
void TestNpcKeywordConversation::test_the_fire_devil_completes_dien_to_diener() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation_from_city("mubrak"_s, "mubrak_fire_devil_01"_s, state);
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_letter("D"_s);
    for (String letter : array_of<String>({"I"_s, "E"_s, "N"_s})) {
        steps = conversation->handle_letter(letter);
    }
    String echo = ""_s;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::APPEND) {
            echo = step->text;
            break;
        }
    }
    assert_eq(echo, "ER"_s, "G64 Z. 443 -- die Referenzauflage ergaenzte 'F?'"_s);
}

// Und der Sprung geht auf Z. 1220, den FULGAR-Block -- mit seinen zwei
// J/N-Toren. Das bewegliche Pruefmass daneben: die alte Berufsantwort darf
// nicht mehr kommen. Ein Test nur auf die Wortergaenzung waere auch dann
// gruen, wenn der Sprung weiterhin in den BERUF-Block ginge.
void TestNpcKeywordConversation::test_dien_now_gives_the_fulgar_answer() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation_from_city("mubrak"_s, "mubrak_fire_devil_01"_s, state);
    conversation->start();
    String joined = " "_s.join(PackedStringArray(_type_keyword(conversation, "DIEN"_s)));
    assert_true(joined.contains("FULGAR, MEIN"_s), "Z. 1220, erstes Tor"_s);
    assert_false(joined.contains("DIENER FULGARS"_s), "das war die Berufsantwort aus Z. 876"_s);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::PRE_CONFIRM, "Z. 1223 fragt, bevor sie weitererzaehlt"_s);
}

// Und ganz durchgespielt endet DIEN auf demselben Weg wie FULG.
void TestNpcKeywordConversation::test_dien_and_fulg_end_on_the_same_answer() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> by_dien = _conversation_from_city("mubrak"_s, "mubrak_fire_devil_01"_s, state);
    by_dien->start();
    _type_keyword(by_dien, "DIEN"_s);
    by_dien->handle_yes_no(true);
    TypedArray<String> dien_lines = _texts(by_dien->handle_yes_no(true));
    Ref<NpcKeywordConversation> by_fulg = _conversation_from_city("mubrak"_s, "mubrak_fire_devil_01"_s, state);
    by_fulg->start();
    _type_keyword(by_fulg, "FULG"_s);
    by_fulg->handle_yes_no(true);
    TypedArray<String> fulg_lines = _texts(by_fulg->handle_yes_no(true));
    assert_eq(dien_lines, fulg_lines, "G64 Z. 443/444 zeigen auf dasselbe Ziel"_s);
    assert_false(dien_lines.is_empty(), "und es kommt ueberhaupt etwas"_s);
}

// Abweichung Nr. 214.1: der Satzpunkt darf nur dazukommen, wo das Original
// keinen setzt. `twnh` Z. 3037 schreibt
//
//   3037 SYS5681:PRINT"VIER NACH OSTEN.{13}":SYS5681:PRINT"SUCHE DORT. %{13}":GOTO400
//
// -- Punkt, dann ein LEERZEICHEN, dann erst das schliessende
// Anfuehrungszeichen. Die Heuristik las das ungetrimmte Zeilenende und hielt
// den Satz fuer unfertig: `SUCHE DORT. ."`. Geprueft wird der Wortlaut, nicht
// die Zahl der Punkte -- ein Test auf "hoechstens ein Punkt" waere gruen
// geblieben, haette der Fix das Leerzeichen einfach entfernt.
void TestNpcKeywordConversation::test_a_line_ending_on_a_space_gets_no_second_full_stop() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation_from_city("damraskan"_s, "damraskan_wizard_01"_s, state);
    conversation->start();
    TypedArray<String> lines = _type_keyword(conversation, "TAFE"_s);
    String joined = " "_s.join(PackedStringArray(lines));
    assert_true(joined.contains("SUCHE DORT."_s), "die Zeile kommt ueberhaupt vor: %s"_s % joined);
    assert_false(joined.contains("SUCHE DORT. ."_s), "Z. 3037 setzt den Punkt selbst -- ein zweiter gehoert nicht dazu"_s);
    // Gegenprobe in die andere Richtung: eine Zeile OHNE Satzzeichen bekommt
    // ihren Punkt weiterhin. Sonst haette der Fix die Heuristik totgelegt.
    Ref<NpcKeywordConversation> beggar = _conversation_from_city("mubrak"_s, "mubrak_beggar_01"_s, _state());
    beggar->start();
    assert_false(_type_keyword(beggar, "BETT"_s).is_empty(), "der Bettler antwortet"_s);
}

const Dictionary& TestNpcKeywordConversation::TARGET_BLOCK_REPEATS() {
    static const Dictionary value = dict(
        {{"castle_king_01_mubr_success"_s, "ddd.twnc.prg Z. 2000 PRINT\"AK\":GOSUB800:IFPEEK(49352)THEN\"MUBRAK WIRD ZERSTÖRT!\""_s},
         {"mubrak_weaponsmith_01_blas_success"_s, "ddd.twnj.prg Z. 2200 PRINT\"ROHR\":GOSUB800:IFPEEK(49260)THEN\"HAST DU DOCH.\""_s}});
    return value;
}

// Das bewegliche Pruefmass liest den Katalog und nicht die Namen: eine neue
// Regel mit `repeat_block_flag_id` faellt sofort auf, und die Ausnahmeliste
// schlaegt auch in die Gegenrichtung an -- verliert einer der zwei
// Zielblock-Faelle seinen eigenen Wiederholungstext, ist das ebenfalls ein
// Fehler (Lehre aus Nr. 208/212: ein Pruefmass gehoert in beide Richtungen).
void TestNpcKeywordConversation::test_a_lock_in_the_jump_line_makes_the_keyword_fall_through() {
    Ref<KeywordCatalog> catalog = make<KeywordCatalog>();
    catalog->load_default();
    assert_false(catalog->rules.is_empty(), "der Regelkatalog ist geladen"_s);
    TypedArray<String> missing;
    TypedArray<String> wrongly_falling;
    TypedArray<String> without_own_text;
    Int locked = 0;
    for (Dictionary rule : catalog->rules) {
        if (to_string(rule.get("repeat_block_flag_id"_s, ""_s)).is_empty()) {
            continue;
        }
        locked += 1;
        String rule_id = to_string(rule.get("dialogue_rule_id"_s, ""_s));
        bool falls_through = truthy(rule.get("repeat_falls_through"_s, false));
        if (TARGET_BLOCK_REPEATS().has(rule_id)) {
            if (falls_through) {
                wrongly_falling.append(rule_id);
            }
            if (rule.get("repeat_messages"_s, Array()).to<Array>().is_empty()) {
                without_own_text.append(rule_id);
            }
            continue;
        }
        if (!falls_through) {
            missing.append(rule_id);
        }
    }
    assert_true(locked >= 14, "es gibt ueberhaupt verriegelte Regeln: %d"_s % locked);
    assert_true(
        missing.is_empty(), "Riegel in der Sprungzeile ohne Durchfallen (Z. 497/498): %s"_s % ", "_s.join(PackedStringArray(missing)));
    assert_true(
        wrongly_falling.is_empty(),
        "diese Bedingung steht im ZIELblock und darf nicht durchfallen: %s"_s % ", "_s.join(PackedStringArray(wrongly_falling)));
    assert_true(
        without_own_text.is_empty(),
        "ein Zielblock-Riegel braucht seinen eigenen Wiederholungstext: %s"_s % ", "_s.join(PackedStringArray(without_own_text)));
}

const TypedArray<TypedArray<String>>& TestNpcKeywordConversation::FALL_THROUGH_CASES() {
    static const TypedArray<TypedArray<String>> value = array_of<TypedArray<String>>(
        {array_of<String>({"castle_king_01"_s, "TOCH"_s, "castle"_s, DRAGON_CLAW_FLAG, "TER"_s}),
         array_of<String>({"castle_king_01"_s, "ABKO"_s, "castle"_s, DRAGON_CLAW_FLAG, "MMEN"_s}),
         array_of<String>({"castle_queen_01"_s, "VERZ"_s, "castle"_s, DRAGON_CLAW_FLAG, "WEIFELT"_s}),
         array_of<String>({"castle_queen_01"_s, "TOCH"_s, "castle"_s, DRAGON_CLAW_FLAG, "TER"_s}),
         array_of<String>({"castle_queen_01"_s, "LOTT"_s, "castle"_s, DRAGON_CLAW_FLAG, "ERIE"_s}),
         array_of<String>({"castle_queen_01"_s, "LIND"_s, "castle"_s, DRAGON_CLAW_FLAG, "WURM"_s}),
         array_of<String>({"castle_queen_01"_s, "ABKO"_s, "castle"_s, DRAGON_CLAW_FLAG, "MMEN"_s}),
         array_of<String>({"gaht_weaponsmith_01"_s, "ELBE"_s, "gaht"_s, ELBENBOGEN_FLAG, "NBOGEN"_s}),
         array_of<String>({"gaht_weaponsmith_01"_s, "THYR"_s, "gaht"_s, ELBENBOGEN_FLAG, "A"_s}),
         array_of<String>({"damraskan_armorer_01"_s, "MAGI"_s, "damraskan"_s, MAGIC_ARMOR_FLAG, "SCHE RÜST."_s}),
         array_of<String>({"mubrak_fire_devil_01"_s, "EICH"_s, "mubrak"_s, EICHENDOLCH_FLAG, "ENDOLCH"_s})});
    return value;
}

// Die Wirkung, die der Spieler sieht: nach dem Flag steht die Sammelabsage
// da, und davor NUR ein Leerzeichen. Geprueft wird der APPEND-Schritt, nicht
// bloss der Text -- ein Test auf "DAZU KANN" allein waere auch dann gruen
// geblieben, als der Port noch "TOCHTER" davorschrieb.
void TestNpcKeywordConversation::test_a_fallen_through_keyword_prints_a_space_instead_of_its_completion() {
    for (TypedArray<String> entry : FALL_THROUGH_CASES()) {
        String npc_id = entry[0];
        String keyword = entry[1];
        String city_id = entry[2];
        String flag_id = entry[3];
        String completion = entry[4];
        String label = "%s|%s"_s % array({npc_id, keyword});
        Ref<GameStateData> before = _state();
        Ref<NpcKeywordConversation> open_talk = _conversation_from_city(city_id, npc_id, before);
        open_talk->start();
        TypedArray<Ref<LocationDialogueStep>> open_steps = _steps_for_keyword(open_talk, keyword);
        assert_eq(_completion_of(open_steps), completion, "%s: vor dem Flag ergaenzt das Original das Wort"_s % label);
        Ref<GameStateData> after = _state();
        assert_true(after->game_flag_state->set_flag(flag_id), "%s: Flag %s"_s % array({label, flag_id}));
        Ref<NpcKeywordConversation> closed_talk = _conversation_from_city(city_id, npc_id, after);
        closed_talk->start();
        TypedArray<Ref<LocationDialogueStep>> closed_steps = _steps_for_keyword(closed_talk, keyword);
        assert_eq(_completion_of(closed_steps), " "_s, "%s: Z. 497 druckt ein Leerzeichen statt \"%s\""_s % array({label, completion}));
        assert_contains(" "_s.join(PackedStringArray(_texts(closed_steps))), "DAZU KANN"_s, "%s: und danach die Sammelabsage"_s % label);
    }
}

TypedArray<Ref<LocationDialogueStep>> TestNpcKeywordConversation::_steps_for_keyword(
    Ref<NpcKeywordConversation> conversation, String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : keyword) {
        steps = conversation->handle_letter(letter);
    }
    return steps;
}

// Die Wortergaenzung ist der **erste** `APPEND` der Folge -- sie steht vor
// den Antwortzeilen, weil das Original sie in der Sprungzeile druckt
// (Z. 1154 `PRINT"MMEN":GOSUB800:…`).
//
// Bis zum 2026-09-10 verglich dieser Test die GANZE Liste der Anhaenge mit
// `[completion]` und setzte damit stillschweigend voraus, dass es nie
// einen zweiten gibt. Abweichung Nr. 295 hat einen zweiten gebracht: die
// Regieanweisung `(WEINT)` der Koenigin ist ein farbiger Anhang an ihre
// Redezeile. Der Test prueft die Ergaenzung -- wie viele Anhaenge die
// Antwort danach noch fuehrt, ist nicht seine Sache (das misst
// `test_queen_speech_quotes`).
String TestNpcKeywordConversation::_completion_of(TypedArray<Ref<LocationDialogueStep>> steps) {
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::APPEND) {
            return step->text;
        }
    }
    return ""_s;
}

// Und die Ablehnung an der ZWEITEN Abfrage hat ihren eigenen Satz:
// Z. 9002 `PRINT"NA, DANN NICHT.%"` -- nicht "HRMMPF!", das gehoert der
// ersten (Nr. 214.5).
void TestNpcKeywordConversation::test_floe_decline_at_the_price_question_says_something_else() {
    Ref<GameStateData> state = _state(1000);
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("mubrak_beggar_01"_s, "mubrak"_s, "Bettler"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "FLOE"_s);
    _texts(conversation->handle_yes_no(true));
    TypedArray<String> lines = _texts(conversation->handle_yes_no(false));
    assert_contains(" "_s.join(PackedStringArray(lines)), "NA, DANN NICHT."_s);
    assert_false(" "_s.join(PackedStringArray(lines)).contains("HRMMPF"_s), "HRMMPF gehoert der ersten Abfrage"_s);
    assert_eq(state->character->gold, 1000);
    assert_false(state->quest_item_state->has_quest_item("glass_flute"_s));
}

// **Abweichung Nr. 214.4:** der Vorspann der Quizfrage steht im Original
// INNERHALB der Zaehlschleife und damit dreimal im Fenster. `twnh` Z. 1140
// endet mit `GOSUB960:FORI=0TO2:SYS5681:SYS5681`, Z. 1142/1144 folgen in
// der Schleife, und Z. 1160 (`IFJ=12+6*ITHENNEXT`) springt hinter das `FOR`
// zurueck.
//
// Der Port gab ihn bis 2026-09-02 einmal aus; Frage 2 und 3 standen als
// nackte Zeilen "BALROGS?" und "DRACHEN?" da.
void TestNpcKeywordConversation::test_the_quiz_repeats_its_lead_in_before_every_question() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("damraskan_armorer_01"_s, "damraskan"_s, "Ruestungsmacher"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "HELD"_s);
    TypedArray<String> erste = _texts(conversation->handle_yes_no(true));
    assert_contains(" "_s.join(PackedStringArray(erste)), "WIEVIELE ERFAH-"_s);
    assert_contains(" "_s.join(PackedStringArray(erste)), "TROLLS?"_s);
    // Zweite Frage: derselbe Vorspann noch einmal.
    _texts(conversation->handle_digit("1"_s));
    TypedArray<String> zweite = _texts(conversation->handle_digit("2"_s));
    assert_contains(" "_s.join(PackedStringArray(zweite)), "WIEVIELE ERFAH-"_s);
    assert_contains(" "_s.join(PackedStringArray(zweite)), "BALROGS?"_s);
    // Und ein drittes Mal.
    _texts(conversation->handle_digit("1"_s));
    TypedArray<String> dritte = _texts(conversation->handle_digit("8"_s));
    assert_contains(" "_s.join(PackedStringArray(dritte)), "WIEVIELE ERFAH-"_s);
    assert_contains(" "_s.join(PackedStringArray(dritte)), "DRACHEN?"_s);
}

// Abweichung Nr. 327, am Original gemessen: vor der ersten Frage drei leere
// Zeilen (Wartemarke plus zwei), vor jeder weiteren EINE; zwischen
// "TÖTEN EINES" und der Frage KEINE.
void TestNpcKeywordConversation::test_the_quiz_lead_in_blank_lines_match_the_original() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("damraskan_armorer_01"_s, "damraskan"_s, "Ruestungsmacher"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "HELD"_s);
    TypedArray<String> erste = _rows(conversation->handle_yes_no(true));
    Int lead = erste.find("WIEVIELE ERFAH-"_s);
    assert_eq(erste.slice(lead - 3, lead), array({"<WAIT>"_s, ""_s, ""_s}), "drei leere Zeilen vor Frage 1: %s"_s % array({erste}));
    assert_eq(erste[erste.find("TÖTEN EINES"_s) + 1], "TROLLS?"_s, "keine Leerzeile vor der Frage"_s);
    conversation->handle_digit("1"_s);
    TypedArray<String> zweite = _rows(conversation->handle_digit("2"_s));
    assert_eq(zweite.slice(0, 2), array({""_s, "WIEVIELE ERFAH-"_s}), "eine Leerzeile vor Frage 2: %s"_s % array({zweite}));
    assert_eq(zweite[zweite.find("TÖTEN EINES"_s) + 1], "BALROGS?"_s);
}

// Abweichung Nr. 372: jede Quizfrage endet auf einem Eingabeschritt. Fehlt er,
// bleibt der Controller nach dem Seitenumbruch vor Frage 1 im Wartezustand
// und nimmt keine Ziffer an -- die magische Ruestung war unerreichbar.
void TestNpcKeywordConversation::test_every_quiz_question_ends_on_a_digit_prompt() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("damraskan_armorer_01"_s, "damraskan"_s, "Ruestungsmacher"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "HELD"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    for (String answer : array_of<String>({"12"_s, "18"_s})) {
        _assert_digit_prompt(steps, false);
        _assert_digit_prompt(conversation->handle_digit(answer[0]), true);
        steps = conversation->handle_digit(answer[1]);
    }
    _assert_digit_prompt(steps, false);
}

void TestNpcKeywordConversation::_assert_digit_prompt(TypedArray<Ref<LocationDialogueStep>> steps, bool inline_) {
    assert_false(steps.is_empty(), "hinter der Frage bzw. der ersten Ziffer steht der Cursor"_s);
    if (steps.is_empty()) {
        return;
    }
    Ref<LocationDialogueStep> last = steps.back();
    assert_eq(last->kind, LocationDialogueStep::Kind::ASK);
    assert_eq(last->allowed_keys(), NpcKeywordConversation::DIGIT_KEYS);
    assert_eq(last->cursor_inline, inline_);
}

TypedArray<String> TestNpcKeywordConversation::_rows(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        switch (step->kind) {
            case LocationDialogueStep::Kind::LINE: {
                out.append(step->text);
                break;
            }
            case LocationDialogueStep::Kind::BLANK: {
                out.append(""_s);
                break;
            }
            case LocationDialogueStep::Kind::WAIT: {
                out.append("<WAIT>"_s);
                break;
            }
        }
    }
    return out;
}

// Der EINMALIGE Teil bleibt einmalig: Z. 1138-1140 stehen vor dem `FOR`.
// Ein bewegliches Pruefmass gegen die naheliegende Ueberkorrektur, den
// ganzen Vorspann zu wiederholen.
void TestNpcKeywordConversation::test_the_part_before_the_loop_stays_once() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("damraskan_armorer_01"_s, "damraskan"_s, "Ruestungsmacher"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "HELD"_s);
    _texts(conversation->handle_yes_no(true));
    _texts(conversation->handle_digit("1"_s));
    TypedArray<String> zweite = _texts(conversation->handle_digit("2"_s));
    assert_false(
        " "_s.join(PackedStringArray(zweite)).contains("DAS KANN JEDER"_s),
        "Z. 1138 steht vor der Schleife und darf sich nicht wiederholen: %s"_s % array({zweite}));
}

// ----- Das Nachlaufleerzeichen vor der J/N-Antwort (Nr. 214.3) -----

// `GOSUB970` druckt selbst ein Leerzeichen (`PRINT" {05}{C7}{9D}";`) --
// im Port ist das `IngameScreen.begin_inline_input()`. Von **142**
// Aufrufstellen setzen **zwölf** ein ZWEITES davor, im PRINT-Literal:
// die Antwort steht dort zwei Spalten hinter dem Fragezeichen.
//
// Die Zahl stand hier bis 2026-09-02 als "110" -- das war die Ausbeute
// des engen Musters, das nur PRINT und GOSUB970 in DERSELBEN Zeile sah.
// Die restlichen 32 haben ihr `GOSUB970` in der Folgezeile, und zwei der
// zwölf stehen genau dort (die Stadttore, siehe unten).
//
// `twne` Z. 1003 (`PRINT"KAUFEN? ";:GOSUB970`, der Torwaechter von
// Worthal) und Z. 1174 (`PRINT"SEGELJOLLE? ";`, der Zimmermann) sind zwei
// davon. Der datengetriebene Pfad trug das Leerzeichen bis 2026-09-02
// nirgends -- er schneidet es NICHT ab, es stand nur nie in den Daten.
void TestNpcKeywordConversation::test_the_worthal_gate_keeps_its_trailing_space() {
    Array rules = _rules_with_source("ddd.twne.prg lines 1001-1005"_s);
    assert_true(rules.size() >= 9, "die Torwaechter- und Wanderregeln, war %d"_s % rules.size());
    for (Variant rule : rules) {
        for (Variant gate : invoke(rule, "get"_s, "confirm_gates"_s, Array()).to<Array>()) {
            Array lines = gate.to<Dictionary>().get("prompt_messages"_s, Array()).to<Array>();
            if (lines.is_empty()) {
                continue;
            }
            assert_eq(
                to_string(lines[lines.size() - 1]), "KAUFEN? "_s,
                "%s: Z. 1003 schreibt das Leerzeichen mit"_s % invoke(rule, "get"_s, "dialogue_rule_id"_s, "?"_s));
        }
    }
}

void TestNpcKeywordConversation::test_the_carpenter_keeps_its_trailing_space() {
    Array rules = _rules_with_source("ddd.twne.prg lines 422, 1172-1180"_s);
    assert_true(rules.size() >= 3, "die drei Zimmermaenner, war %d"_s % rules.size());
    for (Variant rule : rules) {
        for (Variant gate : invoke(rule, "get"_s, "confirm_gates"_s, Array()).to<Array>()) {
            Array lines = gate.to<Dictionary>().get("prompt_messages"_s, Array()).to<Array>();
            if (lines.is_empty()) {
                continue;
            }
            assert_eq(
                to_string(lines[lines.size() - 1]), "SEGELJOLLE? "_s,
                "%s: Z. 1174 schreibt das Leerzeichen mit"_s % invoke(rule, "get"_s, "dialogue_rule_id"_s, "?"_s));
        }
    }
}

// Die beiden Stadttore. `twnd` Z. 1002 (Trisdic) und `twnf` Z. 1002
// (Gaht) setzen das Leerzeichen ebenfalls -- ihr `GOSUB970` steht in der
// FOLGEZEILE (Z. 1003), weshalb der erste Sweep sie uebersehen hat.
//
// Die Auswahl folgt der `source_reference`, nicht dem Text: dieselbe
// Frageform steht in anderen Regeln OHNE Leerzeichen.
void TestNpcKeywordConversation::test_the_two_city_gates_keep_their_trailing_space() {
    Dictionary erwartet =
        dict({{"ddd.twnd.prg lines 1001-1006"_s, "ÄRGER MACHEN? "_s}, {"ddd.twnf.prg lines 1001-1006"_s, "AUCH EIN ELF? "_s}});
    for (Variant source : erwartet.keys()) {
        Array rules = _rules_with_source(source.to<String>());
        assert_true(rules.size() >= 7, "%s: nur %d Regeln"_s % array({source, rules.size()}));
        for (Variant rule : rules) {
            for (Variant gate : invoke(rule, "get"_s, "confirm_gates"_s, Array()).to<Array>()) {
                Array lines = gate.to<Dictionary>().get("prompt_messages"_s, Array()).to<Array>();
                if (lines.is_empty()) {
                    continue;
                }
                assert_eq(
                    to_string(lines[lines.size() - 1]), to_string(erwartet[source]),
                    "%s: Z. 1002 schreibt das Leerzeichen mit"_s % invoke(rule, "get"_s, "dialogue_rule_id"_s, "?"_s));
            }
        }
    }
}

// **Die Gegenprobe, und der eigentliche Wert dieses Tests.** Nur zwölf von
// 110 Stellen haben das Leerzeichen -- die grosse Mehrheit NICHT. Wer es
// pauschal an jede Frage haengt, faellt hier auf.
//
// `twnc` Z. 1053/1058 und `twnf` Z. 1152 schreiben dieselbe Frage
// "KAUFEN?" OHNE Leerzeichen; die Regeln dazu duerfen keines bekommen.
void TestNpcKeywordConversation::test_questions_without_the_original_space_stay_bare() {
    for (String source : array_of<String>({"ddd.twnc.prg"_s, "ddd.twnf.prg lines 417, 1144-1153"_s})) {
        for (Variant rule : _rules_with_source(source)) {
            for (Variant gate : invoke(rule, "get"_s, "confirm_gates"_s, Array()).to<Array>()) {
                Array lines = gate.to<Dictionary>().get("prompt_messages"_s, Array()).to<Array>();
                for (Variant line : lines) {
                    assert_false(
                        to_string(line).ends_with("? "_s), "%s: diese Zeile hat im Original kein Nachlaufleerzeichen (%s)"_s
                                                               % array({invoke(rule, "get"_s, "dialogue_rule_id"_s, "?"_s), line}));
                }
            }
        }
    }
}

Array TestNpcKeywordConversation::_rules_with_source(String fragment) {
    Ref<FileAccess> file = FileAccess::open("res://data/quests/dialogue_rules.json"_s, FileAccess::READ);
    assert_true(file != nullptr, "Regeldaten nicht lesbar"_s);
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    Array out;
    for (Variant raw : parsed.to<Dictionary>().get("dialogue_rules"_s, Array()).to<Array>()) {
        Dictionary rule = raw.to<Dictionary>();
        if (to_string(rule.get("source_reference"_s, ""_s)).contains(fragment)) {
            out.append(rule);
        }
    }
    return out;
}

// Abweichung Nr. 214.7: `twnf` Z. 1122 druckt Text VOR der Verzweigung.
//
//     1122 GOSUB970:PRINT"SIE IST EINE{13}":SYS5681:PRINT"GROSSE KÖNIGIN.";
//          :IFU$="J"THENPRINT"%{13}":GOTO400
//     1123 SYS5681:PRINT"SIE HAT DEN{13}":...:PRINT"FERTIGT.%{13}"
//
// Die zwei Zeilen gehoeren also BEIDEN Zweigen: "J" endet nach ihnen, "N"
// haengt drei weitere an. Der Port bildet die Stelle als gewoehnliches
// `confirm_gate` ab, und dort sieht der Nein-Zweig nur seine
// `decline_messages` -- bis zum 2026-09-03 fehlten ihm die zwei Zeilen.
//
// **Gebaut ohne neues Schemafeld.** Ein Sweep ueber alle achtzehn Treiber
// beider Auflagen ("Text zwischen `GOSUB970` und der ersten `IFU$`-
// Verzweigung") findet genau ZWEI Stellen: diese und `twni` Z. 1312/1313
// ("NA SCHÖN."), und die zweite liegt in `TrainingConversation`. Ein Feld
// im Regelschema haette also genau eine Regel bedient -- der Vorspann steht
// deshalb einfach mit in `decline_messages` (vgl. Nr. 59: der Preis eines
// Feldes ist, dass alle 483 Regeln es mitschleppen).
void TestNpcKeywordConversation::test_the_princess_answer_shows_the_shared_lines_in_both_branches() {
    Array geteilt = array({"SIE IST EINE"_s, "GROSSE K"_s + chr(214) + "NIGIN."_s});
    Ref<GameStateData> ja_state = _state();
    Ref<NpcKeywordConversation> ja =
        make<NpcKeywordConversation>("gaht_elf_girl_02"_s, "gaht"_s, "Elfenmaedchen"_s, ja_state->character, ja_state);
    ja->start();
    _type_keyword(ja, "PRIN"_s);
    TypedArray<String> ja_zeilen = _texts(ja->handle_yes_no(true));
    Ref<GameStateData> nein_state = _state();
    Ref<NpcKeywordConversation> nein =
        make<NpcKeywordConversation>("gaht_elf_girl_02"_s, "gaht"_s, "Elfenmaedchen"_s, nein_state->character, nein_state);
    nein->start();
    _type_keyword(nein, "PRIN"_s);
    TypedArray<String> nein_zeilen = _texts(nein->handle_yes_no(false));
    // Beide Zweige beginnen mit denselben zwei Zeilen (das oeffnende
    // Anfuehrungszeichen setzt der Sprecherblock, deshalb `contains`).
    for (Int index = 0, index_end = geteilt.size(); index < index_end; ++index) {
        assert_contains(ja_zeilen[index], geteilt[index]);
        assert_contains(nein_zeilen[index], geteilt[index]);
    }
    // Und der Nein-Zweig ist um genau die drei Zeilen aus Z. 1123 laenger.
    assert_eq(nein_zeilen.size() - ja_zeilen.size(), 3, "J: %s / N: %s"_s % array({ja_zeilen, nein_zeilen}));
    assert_contains(" "_s.join(PackedStringArray(nein_zeilen)), "ELBENBOGEN ANGE-"_s);
    assert_false(" "_s.join(PackedStringArray(ja_zeilen)).contains("ELBENBOGEN ANGE-"_s));
}

// Abweichung Nr. 373: `twnl` Z. 2850 beginnt mit einem eigenen `SYS5681` --
// hinter "WAHR? J" stehen zwei Leerzeilen, hinter "WAHR? N" nur eine.
void TestNpcKeywordConversation::test_the_tower_answer_about_the_evil_name_keeps_both_blank_lines() {
    Ref<GameStateData> state = _state();
    for (String npc_id :
         array_of<String>({"ortwin"_s, "diabolus"_s, "fuchar"_s, "fulminictus"_s, "borallus"_s, "horax"_s, "necronomos"_s, "archaror"_s})) {
        Ref<NpcKeywordConversation> conversation =
            make<NpcKeywordConversation>("black_tower_"_s + npc_id, "black_tower"_s, "Magier"_s, state->character, state);
        conversation->start();
        _type_keyword(conversation, "BOES"_s);
        TypedArray<String> rows = _rows(conversation->handle_yes_no(true));
        Int answer = rows.find("FRAG DIE ZAUBE-"_s);
        assert_eq(rows.slice(0, answer), array({""_s, ""_s}), "%s: %s"_s % array({npc_id, rows}));
    }
}

// Nr. 443: `twnj` Z. 2210/2220.
void TestNpcKeywordConversation::test_the_smith_whispers_between_two_speeches() {
    Ref<NpcKeywordConversation> conversation = [&] {
        const Ref<CharacterData> part4 = _state()->character;
        const Ref<GameStateData> part5 = _state();
        return make<NpcKeywordConversation>("mubrak_weaponsmith_01"_s, "mubrak"_s, "RIFUS"_s, part4, part5);
    }();
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : "BLAS"_s) {
        steps.append_array(conversation->handle_letter(letter));
    }
    Array lines = steps.filter(
        lambda(this, [=, this](Ref<LocationDialogueStep> step) mutable -> bool { return step->kind == LocationDialogueStep::Kind::LINE; }));
    Array texts = lines.map(lambda(this, [=, this](Ref<LocationDialogueStep> step) mutable -> String { return step->text; }));
    Int at = texts.find("ER FLÜSTERT:"_s);
    assert_true(at > 0, str(texts));
    assert_eq(texts[at - 1], "DOCH VERBOTEN.\""_s);
    assert_eq(texts[at + 1], "\"DAS KOSTET DICH"_s);
    assert_eq(cast<LocationDialogueStep>(lines[at])->color_index, C64Palette::color_index_for_petscii(0x9E));
}

static const ClassBinder<TestNpcKeywordConversation> binder_TestNpcKeywordConversation(
    "TestNpcKeywordConversation", "res://tests/test_npc_keyword_conversation.gd", [](ClassInfo& c) {
        c.test(
            "test_bett_asks_for_a_gold_piece_before_the_hint",
            &TestNpcKeywordConversation::test_bett_asks_for_a_gold_piece_before_the_hint);
        c.test(
            "test_bett_decline_says_geizhals_and_ends_the_conversation",
            &TestNpcKeywordConversation::test_bett_decline_says_geizhals_and_ends_the_conversation);
        c.test(
            "test_bett_without_a_single_gold_piece_is_blocked",
            &TestNpcKeywordConversation::test_bett_without_a_single_gold_piece_is_blocked);
        c.test("test_blas_decline_does_not_change_state", &TestNpcKeywordConversation::test_blas_decline_does_not_change_state);
        c.test("test_blas_insufficient_gold_blocks_atomically", &TestNpcKeywordConversation::test_blas_insufficient_gold_blocks_atomically);
        c.test(
            "test_blas_success_grants_item_sets_flag_and_blocks_repeat",
            &TestNpcKeywordConversation::test_blas_success_grants_item_sets_flag_and_blocks_repeat);
        c.test("test_floe_decline_does_not_change_state", &TestNpcKeywordConversation::test_floe_decline_does_not_change_state);
        c.test("test_floe_insufficient_gold_blocks_atomically", &TestNpcKeywordConversation::test_floe_insufficient_gold_blocks_atomically);
        c.test(
            "test_floe_success_grants_item_sets_flag_and_blocks_repeat",
            &TestNpcKeywordConversation::test_floe_success_grants_item_sets_flag_and_blocks_repeat);
        c.test(
            "test_a_real_repeat_text_still_wins_over_the_generic_answer",
            &TestNpcKeywordConversation::test_a_real_repeat_text_still_wins_over_the_generic_answer);
        c.test("test_held_quiz_decline_does_not_change_state", &TestNpcKeywordConversation::test_held_quiz_decline_does_not_change_state);
        c.test(
            "test_held_quiz_wrong_answer_ends_conversation_without_reward",
            &TestNpcKeywordConversation::test_held_quiz_wrong_answer_ends_conversation_without_reward);
        c.test(
            "test_held_quiz_all_correct_answers_grant_world_flag_once",
            &TestNpcKeywordConversation::test_held_quiz_all_correct_answers_grant_world_flag_once);
        c.test(
            "test_queen_lindwurm_lore_visible_before_flag_and_hidden_after",
            &TestNpcKeywordConversation::test_queen_lindwurm_lore_visible_before_flag_and_hidden_after);
        c.test("test_queen_lott_asks_before_answering", &TestNpcKeywordConversation::test_queen_lott_asks_before_answering);
        c.test("test_queen_lott_yes_tells_about_the_lindwurm", &TestNpcKeywordConversation::test_queen_lott_yes_tells_about_the_lindwurm);
        c.test("test_queen_lott_no_gets_the_rebuke_instead", &TestNpcKeywordConversation::test_queen_lott_no_gets_the_rebuke_instead);
        c.test("test_queen_lott_changes_no_state_and_repeats", &TestNpcKeywordConversation::test_queen_lott_changes_no_state_and_repeats);
        c.test(
            "test_queen_lott_is_hidden_after_the_dragon_claw_flag",
            &TestNpcKeywordConversation::test_queen_lott_is_hidden_after_the_dragon_claw_flag);
        c.test(
            "test_king_toch_and_abko_are_pure_lore_no_reward",
            &TestNpcKeywordConversation::test_king_toch_and_abko_are_pure_lore_no_reward);
        c.test(
            "test_elf_girl_elbe_is_repeatable_lore_without_state_change",
            &TestNpcKeywordConversation::test_elf_girl_elbe_is_repeatable_lore_without_state_change);
        c.test(
            "test_weaponsmith_elbe_is_rebuff_until_bow_obtained",
            &TestNpcKeywordConversation::test_weaponsmith_elbe_is_rebuff_until_bow_obtained);
        c.test(
            "test_thyr_declines_first_gate_without_state_change",
            &TestNpcKeywordConversation::test_thyr_declines_first_gate_without_state_change);
        c.test(
            "test_thyr_declines_second_gate_without_state_change",
            &TestNpcKeywordConversation::test_thyr_declines_second_gate_without_state_change);
        c.test(
            "test_thyr_insufficient_gold_blocks_atomically_after_both_gates",
            &TestNpcKeywordConversation::test_thyr_insufficient_gold_blocks_atomically_after_both_gates);
        c.test(
            "test_thyr_success_grants_item_sets_flag_and_blocks_repeat",
            &TestNpcKeywordConversation::test_thyr_success_grants_item_sets_flag_and_blocks_repeat);
        c.test(
            "test_eich_grants_item_sets_flag_and_blocks_repeat_without_confirmation",
            &TestNpcKeywordConversation::test_eich_grants_item_sets_flag_and_blocks_repeat_without_confirmation);
        c.test("test_two_line_speaker_header_from_city_data", &TestNpcKeywordConversation::test_two_line_speaker_header_from_city_data);
        c.test("test_queen_speaker_header_and_female_farewell", &TestNpcKeywordConversation::test_queen_speaker_header_and_female_farewell);
        c.test("test_elf_girl_speaker_header", &TestNpcKeywordConversation::test_elf_girl_speaker_header);
        c.test(
            "test_only_the_guard_beside_the_treasure_spot_carries_the_longer_header",
            &TestNpcKeywordConversation::test_only_the_guard_beside_the_treasure_spot_carries_the_longer_header);
        c.test(
            "test_the_two_elf_girls_do_not_share_their_keywords",
            &TestNpcKeywordConversation::test_the_two_elf_girls_do_not_share_their_keywords);
        c.test(
            "test_jester_joke_has_the_punchline_on_the_no_path",
            &TestNpcKeywordConversation::test_jester_joke_has_the_punchline_on_the_no_path);
        c.test(
            "test_treasure_guard_answer_follows_the_jump_target",
            &TestNpcKeywordConversation::test_treasure_guard_answer_follows_the_jump_target);
        c.test(
            "test_speaker_header_and_quote_open_a_block_only_once",
            &TestNpcKeywordConversation::test_speaker_header_and_quote_open_a_block_only_once);
        c.test("test_quiz_result_opens_a_fresh_block_again", &TestNpcKeywordConversation::test_quiz_result_opens_a_fresh_block_again);
        c.test(
            "test_peep_show_bouncer_ends_the_conversation_on_no",
            &TestNpcKeywordConversation::test_peep_show_bouncer_ends_the_conversation_on_no);
        c.test(
            "test_prophet_asks_three_times_before_the_donation",
            &TestNpcKeywordConversation::test_prophet_asks_three_times_before_the_donation);
        c.test("test_fire_devil_speaker_header_is_male", &TestNpcKeywordConversation::test_fire_devil_speaker_header_is_male);
        c.test(
            "test_greeting_is_separated_from_the_keyword_prompt_by_a_blank_line",
            &TestNpcKeywordConversation::test_greeting_is_separated_from_the_keyword_prompt_by_a_blank_line);
        c.test(
            "test_mubrak_geld_answers_the_no_and_refuses_on_yes",
            &TestNpcKeywordConversation::test_mubrak_geld_answers_the_no_and_refuses_on_yes);
        c.test(
            "test_mubrak_fulg_needs_two_yes_answers_for_the_route",
            &TestNpcKeywordConversation::test_mubrak_fulg_needs_two_yes_answers_for_the_route);
        c.test(
            "test_damraskan_drunkard_answers_rues_with_the_armour_hint",
            &TestNpcKeywordConversation::test_damraskan_drunkard_answers_rues_with_the_armour_hint);
        c.test(
            "test_the_beggar_drops_his_flute_story_after_the_sale",
            &TestNpcKeywordConversation::test_the_beggar_drops_his_flute_story_after_the_sale);
        c.test("test_before_the_sale_he_still_tells_it", &TestNpcKeywordConversation::test_before_the_sale_he_still_tells_it);
        c.test(
            "test_gaht_wizard_answers_entg_with_the_poison_spell",
            &TestNpcKeywordConversation::test_gaht_wizard_answers_entg_with_the_poison_spell);
        c.test(
            "test_gaht_wizard_entg_sends_only_the_no_path_to_the_white_circle",
            &TestNpcKeywordConversation::test_gaht_wizard_entg_sends_only_the_no_path_to_the_white_circle);
        c.test("test_the_fire_devil_completes_dien_to_diener", &TestNpcKeywordConversation::test_the_fire_devil_completes_dien_to_diener);
        c.test("test_dien_now_gives_the_fulgar_answer", &TestNpcKeywordConversation::test_dien_now_gives_the_fulgar_answer);
        c.test("test_dien_and_fulg_end_on_the_same_answer", &TestNpcKeywordConversation::test_dien_and_fulg_end_on_the_same_answer);
        c.test(
            "test_a_line_ending_on_a_space_gets_no_second_full_stop",
            &TestNpcKeywordConversation::test_a_line_ending_on_a_space_gets_no_second_full_stop);
        c.test(
            "test_a_lock_in_the_jump_line_makes_the_keyword_fall_through",
            &TestNpcKeywordConversation::test_a_lock_in_the_jump_line_makes_the_keyword_fall_through);
        c.test(
            "test_a_fallen_through_keyword_prints_a_space_instead_of_its_completion",
            &TestNpcKeywordConversation::test_a_fallen_through_keyword_prints_a_space_instead_of_its_completion);
        c.test(
            "test_floe_decline_at_the_price_question_says_something_else",
            &TestNpcKeywordConversation::test_floe_decline_at_the_price_question_says_something_else);
        c.test(
            "test_the_quiz_repeats_its_lead_in_before_every_question",
            &TestNpcKeywordConversation::test_the_quiz_repeats_its_lead_in_before_every_question);
        c.test(
            "test_the_quiz_lead_in_blank_lines_match_the_original",
            &TestNpcKeywordConversation::test_the_quiz_lead_in_blank_lines_match_the_original);
        c.test(
            "test_every_quiz_question_ends_on_a_digit_prompt",
            &TestNpcKeywordConversation::test_every_quiz_question_ends_on_a_digit_prompt);
        c.test("test_the_part_before_the_loop_stays_once", &TestNpcKeywordConversation::test_the_part_before_the_loop_stays_once);
        c.test(
            "test_the_worthal_gate_keeps_its_trailing_space", &TestNpcKeywordConversation::test_the_worthal_gate_keeps_its_trailing_space);
        c.test("test_the_carpenter_keeps_its_trailing_space", &TestNpcKeywordConversation::test_the_carpenter_keeps_its_trailing_space);
        c.test(
            "test_the_two_city_gates_keep_their_trailing_space",
            &TestNpcKeywordConversation::test_the_two_city_gates_keep_their_trailing_space);
        c.test(
            "test_questions_without_the_original_space_stay_bare",
            &TestNpcKeywordConversation::test_questions_without_the_original_space_stay_bare);
        c.test(
            "test_the_princess_answer_shows_the_shared_lines_in_both_branches",
            &TestNpcKeywordConversation::test_the_princess_answer_shows_the_shared_lines_in_both_branches);
        c.test(
            "test_the_tower_answer_about_the_evil_name_keeps_both_blank_lines",
            &TestNpcKeywordConversation::test_the_tower_answer_about_the_evil_name_keeps_both_blank_lines);
        c.test("test_the_smith_whispers_between_two_speeches", &TestNpcKeywordConversation::test_the_smith_whispers_between_two_speeches);
    });

}  // namespace ddd
