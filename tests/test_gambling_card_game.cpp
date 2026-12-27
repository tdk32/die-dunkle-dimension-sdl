// Uebersetzt aus tests/test_gambling_card_game.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/cities/city_controller.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/gambling/gambling_card.h"
#include "game/gambling/gambling_card_catalog.h"
#include "game/gambling/gambling_card_game_service.h"
#include "game/gambling/gambling_conversation.h"
#include "game/gambling/gambling_conversation_state.h"
#include "game/quests/npc_keyword_conversation.h"
#include "game/ui/c64_palette.h"
#include "game/ui/gambling_table_view.h"

namespace ddd {

// Das Kartenspiel "TEUFEL" beim Croupier CALHAN in Mubrak
// (ddd.twnj.prg Z. 4010-5090). Analyse: docs/gambling_card_game_analysis.md.
//
// Drei Ebenen: die Regeln (GamblingCardGameService), der Ablauf samt
// Originaltexten (GamblingConversation) und die Kartengrafik
// (GamblingCardCatalog/GamblingTableView).
class TestGamblingCardGame : public McpTestSuite {
    DDD_CLASS(TestGamblingCardGame, McpTestSuite)
public:
    class ScriptedService : public GamblingCardGameService {
        DDD_CLASS(TestGamblingCardGame::ScriptedService, GamblingCardGameService)
    public:
        TypedArray<Int> values;
        Int drawn = 0;

        Ref<GamblingCard> draw_card() override;
    };

    String suite_name() override;
    Ref<CharacterData> _character(Int gold = 500);
    Ref<GamblingConversation> _conversation(TypedArray<Int> values, Int gold = 500);
    TypedArray<Ref<GamblingCard>> _cards(TypedArray<Int> values);
    Int _kinds(TypedArray<Ref<LocationDialogueStep>> steps, Int kind);
    TypedArray<String> _texts(TypedArray<Ref<LocationDialogueStep>> steps);
    TypedArray<Ref<LocationDialogueStep>> _to_bet_input(Ref<GamblingConversation> conversation);
    void test_card_values_stay_between_one_and_seven();
    void test_every_card_value_can_appear();
    void test_player_status_follows_the_original_order();
    void test_dealer_draws_until_he_is_ahead();
    void test_a_tie_goes_to_the_dealer();
    void test_bet_limits();
    void test_writing_at_a_column_keeps_the_rest_of_the_line();
    void test_writing_pads_and_truncates_to_the_window_width();
    void test_numbers_print_the_basic_way();
    void test_start_announces_the_game_and_asks_about_the_rules();
    void test_knowing_the_rules_skips_the_explanation();
    void test_the_explanation_has_seven_page_breaks();
    void test_repeating_the_rules_drops_the_heading();
    void test_declining_the_game_ends_with_the_croupiers_farewell();
    void test_the_conversation_still_opens_with_a_speaker_header();
    void test_a_bet_needs_exactly_two_digits();
    void test_a_bet_below_five_is_refused();
    void test_a_bet_above_the_purse_is_refused();
    void test_the_bet_is_gone_before_the_first_card();
    void test_a_round_clears_the_window_and_shuffles();
    void test_the_first_card_waits_for_the_shuffle();
    void test_each_card_lies_face_down_before_it_is_revealed();
    void test_the_face_down_pause_is_the_measured_one();
    void test_thirteen_from_two_cards_wins_at_once();
    void test_the_win_is_booked_only_after_the_key_and_the_message();
    void test_the_city_books_the_win_at_the_payout_step();
    void test_going_over_thirteen_loses_the_bet();
    void test_the_bust_message_waits_first();
    void test_a_tie_after_the_dealers_turn_loses();
    void test_the_dealer_draws_until_he_passes_the_player();
    void test_after_a_round_the_next_bet_comes_without_the_offer();
    void test_declining_a_second_round_says_goodbye();
    void test_the_card_manifest_matches_the_original_geometry();
    void test_every_card_part_has_a_texture();
    void test_the_pip_has_the_eight_colours_of_line_5040();
    void test_frame_and_back_are_grey_and_light_blue();
    void test_the_table_replaces_a_card_instead_of_stacking_it();
    void test_the_table_scrolls_with_the_message_window();
    void test_the_two_fans_sit_where_the_original_draws_them();
    void test_written_lines_carry_no_trailing_blanks();
    void test_page_breaks_return_to_the_gambling_conversation();
    void test_all_seven_croupier_tiles_offer_the_game();
    void test_the_game_hangs_on_the_keyword_spie();
    void test_the_croupier_also_answers_crou();
    void test_no_other_city_has_a_croupier();
    void test_the_result_wait_marks_the_corner_instead_of_opening_a_line();
    void test_the_rules_still_use_the_indented_page_break();
    Int _role_of(TypedArray<Ref<LocationDialogueStep>> steps, String text);
    void test_the_lost_amount_keeps_the_alert_colour_of_line_4400();
    void test_the_won_amount_stays_green_because_line_4500_sets_it();
    Int _leading_blanks(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_the_play_offer_carries_two_blank_lines_after_a_yes_no();
    void test_the_minimum_bet_path_carries_no_blank_line();
    void test_the_bet_prompt_pushes_before_it_writes_the_input_line();
    void test_the_two_bet_lines_are_two_different_lines();
    void test_the_farewell_ends_with_a_blank_line();
    void test_an_unaffordable_bet_leaves_one_blank_line();
    void test_a_card_covers_the_one_below_it();
    void test_the_join_replaces_the_corner_of_the_new_card();
    void test_only_the_dealer_turn_scrolls_before_the_result();
    TypedArray<Ref<LocationDialogueStep>> _play_ten(TypedArray<Int> values, Int extra_cards);
    Int _blanks_before_the_wait(TypedArray<Ref<LocationDialogueStep>> steps);
};

String TestGamblingCardGame::suite_name() {
    return "gambling_card_game"_s;
}

// Ein Dienst mit vorgegebenen Kartenwerten -- sonst laesst sich keine
// bestimmte Spielsituation herstellen.

Ref<CharacterData> TestGamblingCardGame::_character(Int gold) {
    Ref<CharacterData> character = make<CharacterData>();
    character->gold = gold;
    return character;
}

Ref<GamblingConversation> TestGamblingCardGame::_conversation(TypedArray<Int> values, Int gold) {
    Ref<GamblingConversation> conversation = make<GamblingConversation>();
    Ref<TestGamblingCardGame::ScriptedService> scripted = make<TestGamblingCardGame::ScriptedService>();
    scripted->values = values;
    conversation->service = scripted;
    conversation->character_override = _character(gold);
    return conversation;
}

TypedArray<Ref<GamblingCard>> TestGamblingCardGame::_cards(TypedArray<Int> values) {
    TypedArray<Ref<GamblingCard>> cards;
    for (Int value : values) {
        cards.append(GamblingCard::make(value, 0));
    }
    return cards;
}

Int TestGamblingCardGame::_kinds(TypedArray<Ref<LocationDialogueStep>> steps, Int kind) {
    Int count = 0;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == kind) {
            count += 1;
        }
    }
    return count;
}

TypedArray<String> TestGamblingCardGame::_texts(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> texts;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            texts.append(step->text);
        }
    }
    return texts;
}

// Bringt das Gespraech bis zur ersten Einsatzfrage (Regeln bekannt, spielen
// ja) und liefert die Schritte des letzten Aufrufs.
TypedArray<Ref<LocationDialogueStep>> TestGamblingCardGame::_to_bet_input(Ref<GamblingConversation> conversation) {
    conversation->start();
    conversation->handle_yes_no(true);         // Z. 4011: Regeln bekannt
    return conversation->handle_yes_no(true);  // Z. 4110: spielen
}

// --- Regeln (Z. 4170-4330) ---

void TestGamblingCardGame::test_card_values_stay_between_one_and_seven() {
    // Z. 5030 `L=INT(7*RND(TI)+1)`.
    Ref<GamblingCardGameService> service = make<GamblingCardGameService>();
    service->rng->set_seed(12345);
    for (Int _index = 0; _index < 200; ++_index) {
        Ref<GamblingCard> card = service->draw_card();
        assert_true(card->value >= 1 && card->value <= 7, "Kartenwert %d ausserhalb 1..7"_s % card->value);
        assert_true(
            card->pip_color >= 0 && card->pip_color < GamblingCardGameService::PIP_COLOR_INDICES().size(),
            "Symbolfarbe %d ausserhalb der acht aus Z. 5040"_s % card->pip_color);
    }
}

void TestGamblingCardGame::test_every_card_value_can_appear() {
    // Kein Deck: Z. 5030 wuerfelt jede Karte unabhaengig neu.
    Ref<GamblingCardGameService> service = make<GamblingCardGameService>();
    service->rng->set_seed(4711);
    Dictionary seen;
    for (Int _index = 0; _index < 500; ++_index) {
        seen.set(service->draw_card()->value, true);
    }
    for (Int value = 1; value < 8; ++value) {
        assert_true(seen.has(value), "Wert %d kam in 500 Wuerfen nie"_s % value);
    }
}

void TestGamblingCardGame::test_player_status_follows_the_original_order() {
    // Z. 4170 vor 4180 vor 4190.
    assert_eq(
        GamblingCardGameService::player_status(_cards(array_of<Int>({7, 7}))), GamblingCardGameService::PlayerStatus::BUST,
        "14 aus zwei Karten ist ueberkauft"_s);
    assert_eq(
        GamblingCardGameService::player_status(_cards(array_of<Int>({6, 7}))), GamblingCardGameService::PlayerStatus::TEUFEL,
        "13 aus zwei Karten ist ein TEUFEL"_s);
    assert_eq(
        GamblingCardGameService::player_status(_cards(array_of<Int>({6, 5, 2}))), GamblingCardGameService::PlayerStatus::STAND,
        "13 aus drei Karten ist kein TEUFEL"_s);
    assert_eq(
        GamblingCardGameService::player_status(_cards(array_of<Int>({1, 1, 1, 1, 1, 1}))), GamblingCardGameService::PlayerStatus::STAND,
        "sechs Karten sind das Limit (Z. 4190)"_s);
    assert_eq(GamblingCardGameService::player_status(_cards(array_of<Int>({3, 4}))), GamblingCardGameService::PlayerStatus::CHOICE);
}

void TestGamblingCardGame::test_dealer_draws_until_he_is_ahead() {
    // Z. 4320 `IFP<NANDK<6`.
    assert_true(GamblingCardGameService::dealer_draws_again(_cards(array_of<Int>({5, 4})), 12));
    assert_false(
        GamblingCardGameService::dealer_draws_again(_cards(array_of<Int>({6, 6})), 12),
        "Gleichstand reicht dem Croupier -- er zieht nicht nach"_s);
    assert_false(GamblingCardGameService::dealer_draws_again(_cards(array_of<Int>({7, 6})), 12));
    assert_false(
        GamblingCardGameService::dealer_draws_again(_cards(array_of<Int>({1, 1, 1, 1, 1, 1})), 12),
        "auch der Croupier hoert bei sechs Karten auf"_s);
    assert_false(GamblingCardGameService::dealer_draws_again(_cards(array_of<Int>({7, 7})), 12), "ueberkauft wird nicht weitergezogen"_s);
}

void TestGamblingCardGame::test_a_tie_goes_to_the_dealer() {
    // Z. 4330 verlangt ECHT kleineren Croupierstand -- Z. 4031: "BEI EINEM
    // GLEICHSTAND GEWINNE ICH".
    assert_eq(GamblingCardGameService::dealer_outcome(_cards(array_of<Int>({6, 6})), 12), GamblingCardGameService::Outcome::LOST);
    assert_eq(GamblingCardGameService::dealer_outcome(_cards(array_of<Int>({5, 6})), 12), GamblingCardGameService::Outcome::WON);
    assert_eq(
        GamblingCardGameService::dealer_outcome(_cards(array_of<Int>({7, 7})), 12), GamblingCardGameService::Outcome::WON,
        "Z. 4310: ueberkaufter Croupier verliert"_s);
}

void TestGamblingCardGame::test_bet_limits() {
    // Z. 4128/4129.
    assert_true(GamblingCardGameService::bet_is_too_small(4));
    assert_false(GamblingCardGameService::bet_is_too_small(5));
    assert_true(GamblingCardGameService::bet_is_unaffordable(60, 59));
    assert_false(GamblingCardGameService::bet_is_unaffordable(60, 60));
}

// --- Die festen Zeilen des Spielbereichs (Z. 4130/4150/5070) ---

void TestGamblingCardGame::test_writing_at_a_column_keeps_the_rest_of_the_line() {
    // Der Witz aus Z. 4130/4150: "ICH MISCHE..." wird durch "GEBE...  " ab
    // Spalte 4 zu "ICH GEBE...  ".
    String line = GamblingConversationState::write_at(""_s, 0, "ICH MISCHE..."_s);
    line = GamblingConversationState::write_at(line, 4, "GEBE...  "_s);
    assert_eq(line.substr(0, 13), "ICH GEBE...  "_s);
}

void TestGamblingCardGame::test_writing_pads_and_truncates_to_the_window_width() {
    String line = GamblingConversationState::write_at(""_s, 4, "AB"_s);
    assert_eq(line.length(), GamblingConversationState::LINE_WIDTH);
    assert_eq(line.substr(0, 6), "    AB"_s);
    String long_line = GamblingConversationState::write_at(""_s, 14, "ABCDE"_s);
    assert_eq(long_line.length(), GamblingConversationState::LINE_WIDTH);
    assert_eq(long_line.substr(14), "AB"_s, "was rechts hinausragt, faellt weg"_s);
}

void TestGamblingCardGame::test_numbers_print_the_basic_way() {
    // Z. 5070 `PRINT"{9E}"P;` -- Vorzeichenleerzeichen davor, eines dahinter.
    assert_eq(GamblingConversationState::basic_number(13), " 13 "_s);
    assert_eq(GamblingConversationState::basic_number(5), " 5 "_s);
}

// --- Gespraechsablauf ---

void TestGamblingCardGame::test_start_announces_the_game_and_asks_about_the_rules() {
    // Z. 4010-4011.
    Ref<GamblingConversation> conversation = _conversation(TypedArray<Int>());
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->start();
    TypedArray<String> texts = _texts(steps);
    assert_true(texts.has("DER CROUPIER"_s), "Z. 814: die Kopfzeile dieser Rolle"_s);
    assert_true(texts.has("SAGT:"_s));
    assert_true(texts.has("\"WIR SPIELEN DAS"_s));
    assert_true(texts.has("SPIEL 'TEUFEL'."_s));
    assert_true(texts.has("REGELN?"_s));
    assert_eq(steps[0]->kind, LocationDialogueStep::Kind::APPEND);
    assert_eq(steps[0]->text, "L"_s, "Z. 4010: das Echo hinter dem getippten SPIE"_s);
    assert_eq(steps[steps.size() - 1]->kind, LocationDialogueStep::Kind::ASK);
}

void TestGamblingCardGame::test_knowing_the_rules_skips_the_explanation() {
    // Z. 4011 `IFU$="J"GOTO4100`.
    Ref<GamblingConversation> conversation = _conversation(TypedArray<Int>());
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    assert_eq(conversation->state->mode, GamblingConversationState::Mode::PLAY_OFFER);
    assert_true(_texts(steps).has("WILLST DU EIN"_s));
    assert_false(_texts(steps).has("DIE REGELN SIND"_s));
}

void TestGamblingCardGame::test_the_explanation_has_seven_page_breaks() {
    // Z. 4012-4033: sieben `GOSUB960`, zwei davon mitten in einer Zeile.
    Ref<GamblingConversation> conversation = _conversation(TypedArray<Int>());
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(false);
    assert_eq(_kinds(steps, LocationDialogueStep::Kind::WAIT), 7);
    TypedArray<String> texts = _texts(steps);
    assert_true(texts.has("DIE REGELN SIND"_s));
    assert_true(texts.has("SIEBEN PUNKTEN"_s), "Z. 4015"_s);
    assert_true(texts.has("GEWINNT SOFORT."_s), "Z. 4025"_s);
    assert_true(texts.has("VERSTANDEN?"_s), "Z. 4033"_s);
    assert_eq(conversation->state->mode, GamblingConversationState::Mode::RULES_UNDERSTOOD);
}

void TestGamblingCardGame::test_repeating_the_rules_drops_the_heading() {
    // Z. 4033 springt auf 4013, nicht auf 4012.
    Ref<GamblingConversation> conversation = _conversation(TypedArray<Int>());
    conversation->start();
    conversation->handle_yes_no(false);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(false);
    TypedArray<String> texts = _texts(steps);
    assert_false(texts.has("DIE REGELN SIND"_s), "der Kopf aus Z. 4012 faellt weg"_s);
    assert_true(texts.has("WIR SPIELEN MIT"_s), "wiederholt wird ab Seite 1"_s);
    assert_eq(_kinds(steps, LocationDialogueStep::Kind::WAIT), 6);
}

// Abweichung Nr. 145: `IFU$="N"GOTO888` springt an Z. 880 **vorbei**, und
// Z. 880 traegt das `GOSUB800` -- also die Kopfzeile "DER CROUPIER"/"SAGT:"
// samt oeffnendem Anfuehrungszeichen. Der Abschied haengt sich an die Rede
// an, die Z. 4010 geoeffnet hat; erst Z. 897 schliesst sie mit `.%`.
void TestGamblingCardGame::test_declining_the_game_ends_with_the_croupiers_farewell() {
    // Z. 4110 `IFU$="N"GOTO888` -> Z. 896-898.
    Ref<GamblingConversation> conversation = _conversation(TypedArray<Int>());
    conversation->start();
    conversation->handle_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(false);
    TypedArray<String> texts = _texts(steps);
    assert_true(texts.has("PECH IM SPIEL,"_s), "Z. 896"_s);
    assert_false(texts.has("\"PECH IM SPIEL,"_s), "Z. 880 wird uebersprungen"_s);
    assert_false(texts.has("SAGT:"_s), "kein zweiter Sprecherkopf mitten im Gespraech"_s);
    assert_true(texts.has("GLÜCK IN DER"_s));
    assert_true(texts.has("ER WENDET SICH"_s), "Z. 897/898"_s);
    assert_eq(steps[steps.size() - 1]->kind, LocationDialogueStep::Kind::END);
    assert_false(conversation->is_active());
}

// Das bewegliche Pruefmass: die Kopfzeile gibt es sehr wohl -- am Anfang
// des Gespraechs, wo `GOSUB800` steht (Z. 4010). Ohne diesen Gegenfall
// waere der Test darueber auch dann gruen, wenn der Croupier ueberhaupt
// keinen Sprecherkopf mehr haette.
void TestGamblingCardGame::test_the_conversation_still_opens_with_a_speaker_header() {
    Ref<GamblingConversation> conversation = _conversation(TypedArray<Int>());
    TypedArray<String> texts = _texts(conversation->start());
    assert_true(texts.has("DER CROUPIER"_s), "Z. 4010 GOSUB800"_s);
    assert_true(texts.has("SAGT:"_s));
}

void TestGamblingCardGame::test_a_bet_needs_exactly_two_digits() {
    // Z. 4122-4128.
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({3, 4}));
    _to_bet_input(conversation);
    assert_eq(conversation->state->mode, GamblingConversationState::Mode::BET_INPUT);
    conversation->handle_digit("2"_s);
    assert_eq(conversation->state->mode, GamblingConversationState::Mode::BET_INPUT, "eine Ziffer reicht nicht"_s);
    assert_eq(conversation->state->bet, 0);
    conversation->handle_digit("0"_s);
    assert_eq(conversation->state->bet, 20);
    // Z. 4128 druckt die zweite Ziffer -- am Ende muss der getippte Einsatz
    // dastehen, nicht wieder der blaue Platzhalter "00".
    String line = ""_s;
    for (Dictionary command : conversation->state->table_commands) {
        if (to_string(command.get("kind"_s, ""_s)) == "line"_s
            && to_string(command.get("text"_s, ""_s)).begins_with(GamblingConversation::MSG_BET_INPUT)) {
            line = to_string(command.get("text"_s, ""_s));
        }
    }
    assert_eq(line, GamblingConversation::MSG_BET_INPUT + "20"_s);
}

void TestGamblingCardGame::test_a_bet_below_five_is_refused() {
    // Z. 4128 -> 1012/1013 -> 4100.
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({3, 4}));
    _to_bet_input(conversation);
    conversation->handle_digit("0"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_digit("4"_s);
    TypedArray<String> texts = _texts(steps);
    assert_true(texts.has("DER MINDESTEIN-"_s));
    assert_true(texts.has("SATZ SIND FÜNF"_s));
    assert_true(texts.has("WILLST DU EIN"_s), "Z. 1013 springt zurueck auf 4100"_s);
    assert_eq(conversation->state->mode, GamblingConversationState::Mode::PLAY_OFFER);
    assert_eq(conversation->character_override->gold, 500, "kein Gold angefasst"_s);
}

void TestGamblingCardGame::test_a_bet_above_the_purse_is_refused() {
    // Z. 4129.
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({3, 4}), 30);
    _to_bet_input(conversation);
    conversation->handle_digit("9"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_digit("9"_s);
    assert_true(_texts(steps).has("HAST DU NICHT!"_s));
    assert_eq(conversation->state->mode, GamblingConversationState::Mode::PLAY_OFFER);
    assert_eq(conversation->character_override->gold, 30);
}

void TestGamblingCardGame::test_the_bet_is_gone_before_the_first_card() {
    // Z. 4130 `GOSUB9004` steht VOR dem Mischen und Geben.
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({3, 4}), 100);
    _to_bet_input(conversation);
    conversation->handle_digit("2"_s);
    conversation->handle_digit("0"_s);
    assert_eq(conversation->character_override->gold, 80);
    assert_eq(conversation->state->player_cards.size(), 2, "Z. 4160 gibt zwei Karten"_s);
    assert_eq(conversation->state->mode, GamblingConversationState::Mode::HIT_OFFER);
}

void TestGamblingCardGame::test_a_round_clears_the_window_and_shuffles() {
    // Z. 4130 `FORI=0TO9:SYS5681:NEXT`, danach Z. 4140.
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({3, 4}), 100);
    _to_bet_input(conversation);
    conversation->handle_digit("1"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_digit("0"_s);
    assert_eq(_kinds(steps, LocationDialogueStep::Kind::BLANK), 10);
    TypedArray<String> effects;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::EFFECT) {
            effects.append(step->text);
        }
    }
    assert_true(effects.has(GamblingConversation::EFFECT_SHUFFLE));
    assert_true(effects.has(GamblingConversation::EFFECT_CARD_DEALT));
    assert_true(effects.has(GamblingConversation::EFFECT_CARD_REVEALED));
}

// Z. 4140 mischt in einer Schleife, erst danach gibt Z. 4150 die erste Karte.
// Ohne Warten schnitte deren Klang das Mischen sofort ab (Nr. 393).
void TestGamblingCardGame::test_the_first_card_waits_for_the_shuffle() {
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({3, 4}), 100);
    _to_bet_input(conversation);
    conversation->handle_digit("1"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_digit("0"_s);
    for (Int index = 0, index_end = steps.size(); index < index_end; ++index) {
        if (steps[index]->text == GamblingConversation::EFFECT_SHUFFLE) {
            assert_eq(steps[index + 1]->kind, LocationDialogueStep::Kind::DELAY);
            assert_eq(steps[index + 1]->text, LocationDialogueStep::UNTIL_LOOP_ENDS);
            return;
        }
    }
    assert_true(false, "kein Mischklang in der Schrittfolge"_s);
}

void TestGamblingCardGame::test_each_card_lies_face_down_before_it_is_revealed() {
    // Z. 5000-5020 zeichnen die Rueckseite, Z. 5040-5050 decken auf; dazwischen
    // liegt die gemessene Pause aus Z. 5020.
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({3, 4}), 100);
    _to_bet_input(conversation);
    conversation->handle_digit("1"_s);
    conversation->handle_digit("0"_s);
    TypedArray<bool> faces;
    for (Dictionary command : conversation->state->table_commands) {
        if (to_string(command.get("kind"_s, ""_s)) == "card"_s) {
            faces.append(truthy(command.get("face_up"_s, false)));
        }
    }
    assert_eq(faces.size(), 4, "zwei Karten, je Rueckseite und Vorderseite"_s);
    assert_eq(faces, array_of<bool>({false, true, false, true}));
}

void TestGamblingCardGame::test_the_face_down_pause_is_the_measured_one() {
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({3, 4}), 100);
    _to_bet_input(conversation);
    conversation->handle_digit("1"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_digit("0"_s);
    TypedArray<double> delays;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::DELAY && step->text != LocationDialogueStep::UNTIL_LOOP_ENDS) {
            delays.append(step->delay_seconds());
        }
    }
    assert_eq(delays.size(), 2, "je Karte eine Pause"_s);
    for (double seconds : delays) {
        assert_true(
            is_equal_approx(seconds, GamblingConversation::FACE_DOWN_SECONDS),
            "Z. 5020 wurde am Original mit %.3f s gemessen"_s % GamblingConversation::FACE_DOWN_SECONDS);
    }
}

void TestGamblingCardGame::test_thirteen_from_two_cards_wins_at_once() {
    // Z. 4180: der Croupier bekommt dabei keine einzige Karte.
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({6, 7}), 100);
    _to_bet_input(conversation);
    conversation->handle_digit("2"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_digit("0"_s);
    assert_eq(conversation->state->dealer_cards.size(), 0);
    assert_eq(conversation->state->outcome, GamblingCardGameService::Outcome::WON);
    assert_true(_texts(steps).has("GEWONNEN!"_s));
    // Beide Zeilen aus Z. 4510 -- die zweite traegt keinen Platzhalter und
    // darf deshalb gar nicht erst durch `%` laufen.
    assert_true(_texts(steps).has("DU ERHÄLST 40"_s));
    assert_true(_texts(steps).has("GOLDSTÜCKE."_s));
    assert_true(conversation->state->player_line.contains("TEUFEL!"_s), "Z. 5070"_s);
    // Z. 4500/4520: der verdoppelte Einsatz kommt zurueck, netto +20.
    assert_eq(conversation->state->last_payout, 40);
    conversation->pay_out();
    assert_eq(conversation->character_override->gold, 120);
}

void TestGamblingCardGame::test_the_win_is_booked_only_after_the_key_and_the_message() {
    // Abweichung Nr. 541: Z. 4505 wartet auf eine Taste, Z. 4510 meldet den
    // Betrag, erst Z. 4520 bucht (`Z=-E:GOSUB9004`).
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({6, 7}), 100);
    _to_bet_input(conversation);
    conversation->handle_digit("2"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_digit("0"_s);
    assert_eq(conversation->character_override->gold, 80, "waehrend des Gebens fehlt nur der Einsatz"_s);
    Int wait_at = -1;
    Int message_at = -1;
    Int payout_at = -1;
    for (Int index = 0, index_end = steps.size(); index < index_end; ++index) {
        if (steps[index]->kind == LocationDialogueStep::Kind::WAIT) {
            wait_at = index;
        } else if (steps[index]->text == "GOLDSTÜCKE."_s) {
            message_at = index;
        } else if (steps[index]->text == GamblingConversation::EFFECT_PAYOUT) {
            payout_at = index;
        }
    }
    assert_true(0 <= wait_at && wait_at < message_at, "erst die Taste, dann der Betrag"_s);
    assert_true(message_at < payout_at, "dann erst das Gold"_s);
}

void TestGamblingCardGame::test_the_city_books_the_win_at_the_payout_step() {
    Ref<CityController> controller = make<CityController>();
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({6, 7}), 80);
    conversation->state->last_payout = 40;
    controller->set("_gambling_conversation"_s, conversation);
    controller->call("_play_dialogue_effect"_s, GamblingConversation::EFFECT_PAYOUT);
    assert_eq(conversation->character_override->gold, 120);
    controller->free();
}

void TestGamblingCardGame::test_going_over_thirteen_loses_the_bet() {
    // Z. 4170 -> 4400, und Z. 5080 schreibt "PFUI, TEUFEL!".
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({7, 7}), 100);
    _to_bet_input(conversation);
    conversation->handle_digit("2"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_digit("0"_s);
    assert_eq(conversation->state->outcome, GamblingCardGameService::Outcome::LOST);
    assert_true(_texts(steps).has("VERLOREN!"_s));
    assert_true(_texts(steps).has("DEINE 20 GOLD-"_s), "Z. 4410"_s);
    assert_true(conversation->state->player_line.contains("PFUI, TEUFEL!"_s));
    assert_true(_texts(steps).has("STÜCKE SIND WEG!"_s), "die zweite Zeile aus Z. 4410"_s);
    assert_eq(conversation->character_override->gold, 80, "nur EINE Buchung, die aus Z. 4130"_s);
}

void TestGamblingCardGame::test_the_bust_message_waits_first() {
    // Z. 5080 `FORI=.TO800:NEXT` steht VOR dem Text.
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({7, 7}), 100);
    _to_bet_input(conversation);
    conversation->handle_digit("2"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_digit("0"_s);
    bool saw_bust_pause = false;
    for (Int index = 0, index_end = steps.size(); index < index_end; ++index) {
        if (steps[index]->kind != LocationDialogueStep::Kind::DELAY) {
            continue;
        }
        if (is_equal_approx(steps[index]->delay_seconds(), GamblingConversation::BUST_PAUSE_SECONDS)) {
            saw_bust_pause = true;
        }
    }
    assert_true(saw_bust_pause, "die gemessene Pause aus Z. 5080 fehlt"_s);
}

void TestGamblingCardGame::test_a_tie_after_the_dealers_turn_loses() {
    // Spieler 12 (5+7), haelt; Croupier 12 (6+6) -- Z. 4330 laesst ihn gewinnen.
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({5, 7, 6, 6}), 100);
    _to_bet_input(conversation);
    conversation->handle_digit("1"_s);
    conversation->handle_digit("0"_s);
    assert_eq(conversation->state->mode, GamblingConversationState::Mode::HIT_OFFER);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(false);  // Z. 4220 "N"
    assert_eq(conversation->state->dealer_cards.size(), 2);
    assert_eq(conversation->state->player_target, 12);
    assert_eq(conversation->state->outcome, GamblingCardGameService::Outcome::LOST);
    assert_true(_texts(steps).has("VERLOREN!"_s));
}

void TestGamblingCardGame::test_the_dealer_draws_until_he_passes_the_player() {
    // Spieler 12, Croupier 2+3, muss zweimal nachziehen (7 -> 12 reicht nicht,
    // es braucht ECHT mehr).
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({5, 7, 2, 3, 4, 5}), 100);
    _to_bet_input(conversation);
    conversation->handle_digit("1"_s);
    conversation->handle_digit("0"_s);
    conversation->handle_yes_no(false);
    assert_eq(conversation->state->dealer_cards.size(), 4);
    assert_eq(conversation->state->dealer_score(), 14, "2+3+4+5"_s);
    assert_eq(
        conversation->state->outcome, GamblingCardGameService::Outcome::WON, "14 ist ueber 13 -- Z. 4310 laesst den Spieler gewinnen"_s);
}

void TestGamblingCardGame::test_after_a_round_the_next_bet_comes_without_the_offer() {
    // Z. 4430 springt auf 4120, NICHT auf 4100.
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({6, 7, 6, 7}), 100);
    _to_bet_input(conversation);
    conversation->handle_digit("1"_s);
    conversation->handle_digit("0"_s);
    assert_eq(conversation->state->mode, GamblingConversationState::Mode::AGAIN_OFFER);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    assert_eq(conversation->state->mode, GamblingConversationState::Mode::BET_INPUT);
    TypedArray<String> texts = _texts(steps);
    assert_true(texts.has("WIEVIEL WILLST"_s));
    assert_false(texts.has("WILLST DU EIN"_s), "die Spielfrage aus Z. 4100 entfaellt"_s);
}

void TestGamblingCardGame::test_declining_a_second_round_says_goodbye() {
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({6, 7}), 100);
    _to_bet_input(conversation);
    conversation->handle_digit("1"_s);
    conversation->handle_digit("0"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(false);
    // Z. 4420 springt wie Z. 4110 auf 888, nicht auf 880 (Nr. 145).
    assert_true(_texts(steps).has("PECH IM SPIEL,"_s));
    assert_false(_texts(steps).has("SAGT:"_s), "kein zweiter Sprecherkopf"_s);
    assert_false(conversation->is_active());
}

// --- Kartengrafik ---

void TestGamblingCardGame::test_the_card_manifest_matches_the_original_geometry() {
    Dictionary manifest = GamblingCardCatalog::manifest();
    assert_false(manifest.is_empty(), "data/cities/gambling_cards.json fehlt"_s);
    assert_eq(to_int(manifest.get("card_columns"_s, 0)), 5, "Z. 5000-5020: fuenf Zeichen breit"_s);
    assert_eq(to_int(manifest.get("card_rows"_s, 0)), 6);
    assert_eq(to_int(manifest.get("glyph_size"_s, 0)), 8);
}

void TestGamblingCardGame::test_every_card_part_has_a_texture() {
    for (String name : array_of<String>({"frame"_s, "back_fill"_s, "digits"_s, "pip"_s, "joins"_s})) {
        assert_true(GamblingCardCatalog::texture(name) != nullptr, "Teil %s fehlt"_s % name);
    }
    assert_eq(GamblingCardCatalog::texture("frame"_s)->get_width(), 40);
    assert_eq(GamblingCardCatalog::texture("frame"_s)->get_height(), 48);
    assert_eq(GamblingCardCatalog::texture("digits"_s)->get_height(), 56, "sieben Kartenwerte a acht Pixel"_s);
}

void TestGamblingCardGame::test_the_pip_has_the_eight_colours_of_line_5040() {
    // JSON liefert Zahlen als Float -- erst ganzzahlig machen, dann vergleichen.
    TypedArray<Int> indices;
    for (Variant entry : each<Variant>(GamblingCardCatalog::part("pip"_s).get("color_indices"_s, Array()))) {
        indices.append(to_int(entry));
    }
    assert_eq(indices, array_of<Int>({3, 4, 5, 7, 8, 10, 13, 14}));
    [&] {
        const Color part1 = GamblingCardCatalog::pip_color(0);
        const Color part2 = C64Palette::color(3);
        return assert_eq(part1, part2);
    }();
    [&] {
        const Color part1 = GamblingCardCatalog::pip_color(7);
        const Color part2 = C64Palette::color(14);
        return assert_eq(part1, part2);
    }();
}

void TestGamblingCardGame::test_frame_and_back_are_grey_and_light_blue() {
    // Z. 5000 `{9B}` und Z. 5010 `{9A}`.
    [&] {
        const Color part1 = GamblingCardCatalog::color("frame"_s);
        const Color part2 = C64Palette::color(15);
        return assert_eq(part1, part2);
    }();
    [&] {
        const Color part1 = GamblingCardCatalog::color("back_fill"_s);
        const Color part2 = C64Palette::color(14);
        return assert_eq(part1, part2);
    }();
    [&] {
        const Color part1 = GamblingCardCatalog::color("digits"_s);
        const Color part2 = C64Palette::color(1);
        return assert_eq(part1, part2);
    }();
}

// --- Der Spieltisch ---

void TestGamblingCardGame::test_the_table_replaces_a_card_instead_of_stacking_it() {
    Ref<GamblingTableView> table = make<GamblingTableView>();
    table->place_card(GamblingTableView::SIDE_PLAYER, 0, 5, 2, false);
    table->place_card(GamblingTableView::SIDE_PLAYER, 0, 5, 2, true);
    TypedArray<Dictionary> cards = table->drawn_cards();
    assert_eq(cards.size(), 1, "Aufdecken legt keine zweite Karte"_s);
    assert_true(truthy(cards[0].get("face_up"_s, false)));
    table->free();
}

void TestGamblingCardGame::test_the_table_scrolls_with_the_message_window() {
    // Im Original sind die Karten Fensterinhalt -- jedes SYS5681 schiebt sie
    // mit hoch (Z. 4400/4410/4420).
    Ref<GamblingTableView> table = make<GamblingTableView>();
    table->_on_message_log_scrolled();
    assert_eq(table->scrolled_rows(), 0, "ein leerer Tisch scrollt nicht"_s);
    table->place_card(GamblingTableView::SIDE_PLAYER, 0, 5, 2, true);
    table->_on_message_log_scrolled();
    table->_on_message_log_scrolled();
    assert_eq(table->scrolled_rows(), 2);
    table->reset_table();
    assert_eq(table->scrolled_rows(), 0, "Z. 4130 raeumt den Tisch"_s);
    assert_eq(table->drawn_cards().size(), 0);
    table->free();
}

void TestGamblingCardGame::test_the_two_fans_sit_where_the_original_draws_them() {
    // Z. 5000 `LEFT$(D$,15+Z+Z)SPC(25-Z+K+K)`, umgerechnet auf das
    // Meldungsfenster (Bildschirmspalte 24, Zeile 12).
    assert_eq(GamblingTableView::PLAYER_CARD_ROW, 2);
    assert_eq(GamblingTableView::DEALER_CARD_ROW, 4);
    assert_eq(GamblingTableView::PLAYER_FIRST_COLUMN, 1);
    assert_eq(GamblingTableView::DEALER_FIRST_COLUMN, 0);
    assert_eq(GamblingTableView::COLUMN_STEP, 2);
    // Sechs Karten a fuenf Spalten im Abstand zwei enden genau am Rand.
    Int last_column = GamblingTableView::PLAYER_FIRST_COLUMN + GamblingTableView::COLUMN_STEP * 5;
    assert_eq(last_column + 5, GamblingConversationState::LINE_WIDTH);
}

void TestGamblingCardGame::test_written_lines_carry_no_trailing_blanks() {
    // Regression: der Zustand fuehrt 16 Zeichen breite Puffer, der Bildschirm
    // darf sie nicht bekommen. "NOCH EINE?" plus Auffuellung plus Cursor der
    // J/N-Abfrage ergab 18 Zeichen -- das Meldungsfenster brach um und schob
    // eine Zeile nach, wodurch die "ICH:"-Zeile des Croupiers auf einer
    // anderen Zeile landete als das "NOCH EINE?", das sie ersetzen sollte.
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({3, 4}), 100);
    _to_bet_input(conversation);
    conversation->handle_digit("1"_s);
    conversation->handle_digit("0"_s);
    Int seen = 0;
    for (Dictionary command : conversation->state->table_commands) {
        if (to_string(command.get("kind"_s, ""_s)) != "line"_s) {
            continue;
        }
        seen += 1;
        String text = to_string(command.get("text"_s, ""_s));
        assert_false(text.ends_with(" "_s), "Zeile mit Leerzeichen am Ende: |%s|"_s % text);
        assert_true(text.length() <= GamblingConversationState::LINE_WIDTH, "Zeile laenger als das Fenster: |%s|"_s % text);
    }
    assert_true(seen > 0, "keine Zeilenanweisung erzeugt"_s);
    // Der Zustand behaelt die volle Breite -- sonst stimmt die naechste
    // Teilschreibung nicht mehr.
    assert_eq(conversation->state->status_line.length(), GamblingConversationState::LINE_WIDTH);
}

void TestGamblingCardGame::test_page_breaks_return_to_the_gambling_conversation() {
    // Regression: `_handle_page_key_input()` hatte einen Sammelzweig, der
    // JEDEN nicht aufgefuehrten Modus als Heilergespraech weiterlaufen liess
    // -- der naechste Tastendruck stuerzte dann an `_healing_conversation ==
    // null` ab. Das Kartenspiel hat sieben Seitenumbrueche (Z. 4012-4033) und
    // zwei Tastendruck-Halte (Z. 4405/4505), traf ihn also sofort.
    // Die Datei hat CRLF-Zeilenenden -- sonst trifft kein Muster.
    String source = FileAccess::get_file_as_string("res://scripts/cities/city_controller.gd"_s).replace("\r\n"_s, "\n"_s);
    assert_true(
        source.contains("InputMode.GAMBLING_CONVERSATION:\n\t\t\t_render_gambling_steps(empty)"_s),
        "_handle_page_key_input() kennt den Kartenspielmodus nicht"_s);
    assert_false(source.contains("\t\t_:\n\t\t\t_render_healing_steps(empty)"_s), "der Sammelzweig zeigt wieder auf das Heilergespraech"_s);
}

// --- Stadtdaten ---

void TestGamblingCardGame::test_all_seven_croupier_tiles_offer_the_game() {
    // Z. 267 `IFJ=46THENH=8` bindet an die Kachel, nicht an eine Position.
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    Ref<CityMapData> data = loader->load_city("mubrak"_s);
    assert_true(data != nullptr, "Mubrak liess sich nicht laden"_s);
    Int count = 0;
    for (Dictionary spawn : data->get_npc_spawns()) {
        if (to_string(spawn.get("role"_s, ""_s)) != "croupier"_s) {
            continue;
        }
        count += 1;
        assert_eq(to_int(spawn.get("raw_tile"_s, 0)), 46);
        assert_eq(to_string(spawn.get("croupier_id"_s, ""_s)), "calhan"_s);
        assert_true(truthy(spawn.get("interaction_supported"_s, false)));
    }
    assert_eq(count, 7, "Mubrak hat sieben Kachel-46-Felder"_s);
}

void TestGamblingCardGame::test_the_game_hangs_on_the_keyword_spie() {
    // Z. 440 `IFH=8ANDN$="SPIE"GOTO4010` -- der Croupier ist sonst ein
    // gewoehnlicher Gespraechspartner; erreichbar ist das Spiel nur ueber
    // die Schluesselwortabfrage.
    assert_eq(GamblingConversation::KEYWORD, "SPIE"_s);
    assert_eq(GamblingConversation::KEYWORD_ECHO, "L"_s, "Z. 4010 macht daraus SPIEL"_s);
}

void TestGamblingCardGame::test_the_croupier_also_answers_crou() {
    // Z. 419 -> 4000: reiner Aussagetext, ueber eine Dialogregel.
    Ref<NpcKeywordConversation> conversation = make<NpcKeywordConversation>(
        "mubrak_croupier_01"_s, "mubrak"_s, "Croupier"_s, make<CharacterData>(), nullptr, array_of<String>({"DER CROUPIER"_s}), false);
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : array_of<String>({"C"_s, "R"_s, "O"_s, "U"_s})) {
        steps = conversation->handle_letter(letter);
    }
    TypedArray<String> texts = _texts(steps);
    assert_true(texts.has("\"ICH LEITE HIER"_s), "Z. 4000"_s);
    assert_true(texts.has("DAS SPIEL.\""_s));
}

void TestGamblingCardGame::test_no_other_city_has_a_croupier() {
    // Z. 440 steht nur in ddd.twnj.prg.
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    for (String city_id : array_of<String>({"trisdic"_s, "worthal"_s, "gaht"_s, "ackbah"_s, "damraskan"_s, "muspel"_s})) {
        Ref<CityMapData> data = loader->load_city(city_id);
        if (data == nullptr) {
            continue;
        }
        for (Dictionary spawn : data->get_npc_spawns()) {
            assert_true(to_string(spawn.get("croupier_id"_s, ""_s)).is_empty(), "%s hat einen Croupier bekommen"_s % city_id);
        }
    }
}

// --- Die Wartemarke des Croupiers (twnj Z. 4405/4505) -------------------
//
//     4405 POKE56295,1:POKE2023,71:POKE198,0:WAIT198,1:POKE198,0:POKE2023,32
//
// Das ist KEIN `GOSUB960`. Der Seitenumbruch beginnt mit `SYS5681` eine
// neue, um 15 Zeichen eingerueckte Zeile; Z. 4405 pokt nur Zelle 2023 --
// Zeile 24, Spalte 39, also das letzte Zeichen der untersten
// Meldungszeile -- und loescht sie danach mit einem Leerzeichen. Bis zum
// 2026-08-22 liefen beide Formen im Port ueber denselben Schritt, und der
// schob an dieser Stelle eine Zeile ein, die es im Original nicht gibt.
void TestGamblingCardGame::test_the_result_wait_marks_the_corner_instead_of_opening_a_line() {
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({6, 7}), 100);
    _to_bet_input(conversation);
    conversation->handle_digit("2"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_digit("0"_s);
    TypedArray<Ref<LocationDialogueStep>> wait_steps;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::WAIT) {
            wait_steps.append(step);
        }
    }
    assert_eq(wait_steps.size(), 1, "Z. 4505 hat genau einen Wartepunkt"_s);
    assert_true(wait_steps[0]->wait_in_corner, "Z. 4505 setzt die Marke in die Ecke, statt eine Zeile anzufangen"_s);
}

// Das bewegliche Pruefmass: die Regelerklaerung benutzt echte `GOSUB960`
// und muss weiterhin die eingerueckte Zeile bekommen. Ohne diesen
// Gegenfall waere der Test darueber auch dann gruen, wenn ALLE Wartepunkte
// auf die Ecke umgestellt worden waeren.
void TestGamblingCardGame::test_the_rules_still_use_the_indented_page_break() {
    Ref<GamblingConversation> conversation = _conversation(TypedArray<Int>());
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(false);
    Int corner = 0;
    Int indented = 0;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind != LocationDialogueStep::Kind::WAIT) {
            continue;
        }
        if (step->wait_in_corner) {
            corner += 1;
        } else {
            indented += 1;
        }
    }
    assert_eq(indented, 7, "Z. 4012-4033: sieben GOSUB960"_s);
    assert_eq(corner, 0, "kein einziger davon ist ein Eckenwartepunkt"_s);
}

// --- Nr. 197: die Farbe der Betragsmeldung -----------------------------------

// Hilfsmass: Rolle der Zeile mit diesem Text, oder -1.
Int TestGamblingCardGame::_role_of(TypedArray<Ref<LocationDialogueStep>> steps, String text) {
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE && step->text == text) {
            return step->role;
        }
    }
    return -1;
}

// `twnj` Z. 4400 setzt `{96}` (hellrot). Z. 4405 und Z. 4410 setzen KEINE
// Farbe, erst Z. 4420 schaltet auf `{99}` -- also sind auch "DEINE n GOLD-"
// und "STÜCKE SIND WEG!" hellrot. Der Port gab sie in Hellgruen aus.
void TestGamblingCardGame::test_the_lost_amount_keeps_the_alert_colour_of_line_4400() {
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({7, 7}), 100);
    _to_bet_input(conversation);
    conversation->handle_digit("2"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_digit("0"_s);
    assert_eq(conversation->state->outcome, GamblingCardGameService::Outcome::LOST);
    assert_eq(_role_of(steps, "VERLOREN!"_s), LocationDialogueStep::Role::ALERT, "Z. 4400 setzt {96}"_s);
    assert_eq(
        _role_of(steps, "DEINE 20 GOLD-"_s), LocationDialogueStep::Role::ALERT, "Z. 4410 setzt keine neue Farbe -- das {96} gilt fort"_s);
    assert_eq(_role_of(steps, "STÜCKE SIND WEG!"_s), LocationDialogueStep::Role::ALERT, "dieselbe Zeile 4410"_s);
    // Und Z. 4420 schaltet zurueck.
    assert_eq(_role_of(steps, GamblingConversation::MSG_PLAY_AGAIN), LocationDialogueStep::Role::SPEECH, "Z. 4420 setzt {99}"_s);
}

// Gegenprobe auf demselben Prueffeld: der Gewinnpfad setzt in Z. 4500 sein
// eigenes `{99}`, dort ist Hellgruen richtig. Ohne diesen Test waere auch
// ein Port gruen, der einfach ALLES auf ALERT stellt.
void TestGamblingCardGame::test_the_won_amount_stays_green_because_line_4500_sets_it() {
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({6, 7}), 100);
    _to_bet_input(conversation);
    conversation->handle_digit("2"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_digit("0"_s);
    assert_eq(conversation->state->outcome, GamblingCardGameService::Outcome::WON);
    assert_eq(_role_of(steps, "GEWONNEN!"_s), LocationDialogueStep::Role::SPEECH, "Z. 4500 setzt {99}"_s);
    assert_eq(_role_of(steps, "DU ERHÄLST 40"_s), LocationDialogueStep::Role::SPEECH, "Z. 4510 erbt das {99} aus Z. 4500"_s);
    assert_eq(_role_of(steps, "GOLDSTÜCKE."_s), LocationDialogueStep::Role::SPEECH);
}

// --- Nr. 205: die drei Layoutstellen ----------------------------------------

// Zaehlt die Leerzeilen, die eine Schrittfolge einleiten. Ein fuehrendes
// `APPEND` (das Echo der gedrueckten Taste) wird uebersprungen.
Int TestGamblingCardGame::_leading_blanks(TypedArray<Ref<LocationDialogueStep>> steps) {
    Int index = 0;
    if (index < steps.size() && steps[index]->kind == LocationDialogueStep::Kind::APPEND) {
        index += 1;
    }
    Int count = 0;
    while (index < steps.size() && steps[index]->kind == LocationDialogueStep::Kind::BLANK) {
        count += 1;
        index += 1;
    }
    return count;
}

// Z. 4100 hat ein EIGENES `SYS5681`. Kommt der Weg ueber eine beantwortete
// J/N-Frage (Z. 4011 "REGELN?" oder Z. 4033 "VERSTANDEN?"), steht davor
// schon die Leerzeile aus `GOSUB999` -- zusammen zwei.
void TestGamblingCardGame::test_the_play_offer_carries_two_blank_lines_after_a_yes_no() {
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({1, 1}), 100);
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);  // Z. 4011 "J" -> Z. 4100
    assert_eq(_leading_blanks(steps), 2, "GOSUB999 plus das eigene SYS5681 der Z. 4100"_s);
    assert_true(_texts(steps).has("WILLST DU EIN"_s));
}

// Gegenprobe auf dem anderen Weg: Z. 1013 (`GOTO4100`) folgt auf die
// Mindesteinsatz-Meldung, NICHT auf ein `GOSUB970` -- das `SYS5681` der
// Z. 4100 ist dann nur der Zeilenwechsel, KEINE Leerzeile (Nr. 476,
// gemessen). Ohne diesen Test waere auch ein Port gruen, der ueberall zwei
// setzt.
void TestGamblingCardGame::test_the_minimum_bet_path_carries_no_blank_line() {
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({1, 1}), 100);
    _to_bet_input(conversation);
    conversation->handle_digit("0"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_digit("3"_s);  // Einsatz 3 < 5
    assert_true(_texts(steps).has("DER MINDESTEIN-"_s), "Z. 1012"_s);
    // Nach den drei Meldungszeilen der Z. 1012/1013 folgt das Angebot.
    Int offer_index = _texts(steps).find("WILLST DU EIN"_s);
    assert_true(offer_index >= 0, "Z. 1013 springt auf 4100"_s);
    Int blanks = 0;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE && step->text == "GOLDSTÜCKE."_s) {
            blanks = 0;
            continue;
        }
        if (step->kind == LocationDialogueStep::Kind::BLANK) {
            blanks += 1;
        } else if (step->kind == LocationDialogueStep::Kind::LINE && step->text == "WILLST DU EIN"_s) {
            break;
        }
    }
    assert_eq(blanks, 0, "ueber Z. 1013 folgt das Angebot unmittelbar"_s);
}

// Z. 4120 `PRINT"WIEVIEL WILLST{13}":SYS5681:PRINT"DU SETZEN? ..."` -- das
// `SYS5681` dazwischen setzt die Eingabe in die NAECHSTE Zeile. Ohne es
// schreibt die Eingabezeile (sie liegt fest auf STATUS_LINE_INDEX) ueber
// "WIEVIEL WILLST", und die erste Zeile ist nie zu sehen.
void TestGamblingCardGame::test_the_bet_prompt_pushes_before_it_writes_the_input_line() {
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({1, 1}), 100);
    // Z. 4011 "J" fuehrt erst zum ANGEBOT (Z. 4100); Z. 4110 "J" dann zur
    // Einsatzfrage (Z. 4120).
    TypedArray<Ref<LocationDialogueStep>> steps = _to_bet_input(conversation);
    Int prompt_index = -1;
    for (Int index = 0, index_end = steps.size(); index < index_end; ++index) {
        Ref<LocationDialogueStep> step = steps[index];
        if (step->kind == LocationDialogueStep::Kind::LINE && step->text == "WIEVIEL WILLST"_s) {
            prompt_index = index;
            break;
        }
    }
    assert_true(prompt_index >= 0, "Z. 4120 druckt die erste Zeile"_s);
    // Unmittelbar danach der Zeilenvorschub, dann erst die Eingabezeile.
    assert_eq(steps[prompt_index + 1]->kind, LocationDialogueStep::Kind::BLANK, "das SYS5681 zwischen den beiden PRINTs"_s);
    // Die Eingabezeile ist ein TISCHBEFEHL, kein Textschritt -- sie schreibt
    // direkt in die Statuszeile. Geprueft wird deshalb deren Zustand.
    assert_true(conversation->state->status_line.contains("DU SETZEN?"_s), "und danach die Eingabezeile, eine Zeile tiefer"_s);
    assert_false(
        conversation->state->status_line.contains("WIEVIEL WILLST"_s), "die Statuszeile traegt NUR die zweite der beiden Zeilen"_s);
}

// Und die Eingabezeile darf die Zeile darueber nicht mitnehmen: sie schreibt
// in die Statuszeile, "WIEVIEL WILLST" steht als eigene Logzeile davor.
void TestGamblingCardGame::test_the_two_bet_lines_are_two_different_lines() {
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({1, 1}), 100);
    TypedArray<Ref<LocationDialogueStep>> steps = _to_bet_input(conversation);
    TypedArray<String> texts = _texts(steps);
    assert_true(texts.has("WIEVIEL WILLST"_s));
    for (String text : texts) {
        assert_false(
            text.contains("WIEVIEL WILLST"_s) && text.contains("DU SETZEN?"_s), "die beiden gehoeren in ZWEI Zeilen, nicht in eine"_s);
    }
}

// Z. 898 `PRINT"AB.{13}":SYS5681:GOTO100` -- hinter "AB." steht noch eine
// Leerzeile. Im Zollgespraech war sie gebaut, im Kartenspiel fehlte sie.
void TestGamblingCardGame::test_the_farewell_ends_with_a_blank_line() {
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({1, 1}), 100);
    conversation->start();
    conversation->handle_yes_no(true);                                                 // Z. 4011 "J" -> Angebot
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(false);  // Z. 4110 "N" -> Abschied
    assert_true(_texts(steps).has("AB."_s), "Z. 898"_s);
    TypedArray<Int> last_kinds;
    for (Ref<LocationDialogueStep> step : steps) {
        last_kinds.append(step->kind);
    }
    Int end_index = last_kinds.rfind(LocationDialogueStep::Kind::END);
    assert_true(end_index > 0, "der Abschied endet mit END"_s);
    assert_eq(steps[end_index - 1]->kind, LocationDialogueStep::Kind::BLANK, "vor dem Ende steht das SYS5681 der Z. 898"_s);
}

// Nr. 385: Z. 4129 `PRINT"HAST DU NICHT!{13}":SYS5681:GOTO4100`.
void TestGamblingCardGame::test_an_unaffordable_bet_leaves_one_blank_line() {
    Ref<GamblingConversation> conversation = _conversation(array_of<Int>({3, 4}), 30);
    _to_bet_input(conversation);
    conversation->handle_digit("9"_s);
    TypedArray<String> lines;
    for (Ref<LocationDialogueStep> step : conversation->handle_digit("9"_s)) {
        if (one_of(step->kind, {LocationDialogueStep::Kind::LINE, LocationDialogueStep::Kind::BLANK})) {
            lines.append(step->text);
        }
    }
    assert_eq(lines, array_of<String>({"HAST DU NICHT!"_s, ""_s, "WILLST DU EIN"_s, "SPIELCHEN"_s, "WAGEN?"_s}));
}

// Nr. 385: jede weitere Karte ueberdeckt die vorige, statt durchzuscheinen.
void TestGamblingCardGame::test_a_card_covers_the_one_below_it() {
    assert_eq(GamblingTableView::opaque_area(Vector2(16.0, 0.0)), Rect2(16.0, 0.0, 40.0, 48.0));
}

// Z. 5000/5010: der Cursor geht auf die eben gedruckte Ecke zurueck. Das
// Verbindungszeichen ersetzt sie und laesst die Karte darunter unberuehrt.
void TestGamblingCardGame::test_the_join_replaces_the_corner_of_the_new_card() {
    assert_true(GamblingTableView::join_areas(Vector2::ZERO, 0, 8).is_empty());
    TypedArray<Rect2> joins = GamblingTableView::join_areas(Vector2(16.0, 0.0), 1, 8);
    assert_eq(joins.size(), 2);
    assert_eq(joins[0], Rect2(16.0, 0.0, 8.0, 8.0));
    assert_eq(joins[1], Rect2(16.0, 40.0, 8.0, 8.0));
}

// Nr. 385: nach dem Zug des Croupiers steht vor "DU HAST" ein `SYS5681`
// (Z. 4310/4330) -- "ICH: 13, SATAN!" bleibt lesbar. Ueberkauft sich der
// Spieler (Z. 4170), ueberschreibt das Ergebnis die Statuszeile direkt.
void TestGamblingCardGame::test_only_the_dealer_turn_scrolls_before_the_result() {
    assert_eq(_blanks_before_the_wait(_play_ten(array_of<Int>({5, 5, 3, 6, 6, 1}), 1)), 1);
    assert_eq(_blanks_before_the_wait(_play_ten(array_of<Int>({7, 5, 3}), 1)), 0);
}

TypedArray<Ref<LocationDialogueStep>> TestGamblingCardGame::_play_ten(TypedArray<Int> values, Int extra_cards) {
    Ref<GamblingConversation> conversation = _conversation(values, 100);
    _to_bet_input(conversation);
    conversation->handle_digit("1"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_digit("0"_s);
    for (Int _index = 0, index_end = extra_cards; _index < index_end; ++_index) {
        steps = conversation->handle_yes_no(true);
    }
    return steps;
}

Int TestGamblingCardGame::_blanks_before_the_wait(TypedArray<Ref<LocationDialogueStep>> steps) {
    Int blanks = 0;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::WAIT) {
            break;
        }
        if (step->kind == LocationDialogueStep::Kind::BLANK) {
            blanks += 1;
        }
    }
    return blanks;
}

static const ClassBinder<TestGamblingCardGame> binder_TestGamblingCardGame(
    "TestGamblingCardGame", "res://tests/test_gambling_card_game.gd", [](ClassInfo& c) {
        c.test("test_card_values_stay_between_one_and_seven", &TestGamblingCardGame::test_card_values_stay_between_one_and_seven);
        c.test("test_every_card_value_can_appear", &TestGamblingCardGame::test_every_card_value_can_appear);
        c.test("test_player_status_follows_the_original_order", &TestGamblingCardGame::test_player_status_follows_the_original_order);
        c.test("test_dealer_draws_until_he_is_ahead", &TestGamblingCardGame::test_dealer_draws_until_he_is_ahead);
        c.test("test_a_tie_goes_to_the_dealer", &TestGamblingCardGame::test_a_tie_goes_to_the_dealer);
        c.test("test_bet_limits", &TestGamblingCardGame::test_bet_limits);
        c.test(
            "test_writing_at_a_column_keeps_the_rest_of_the_line",
            &TestGamblingCardGame::test_writing_at_a_column_keeps_the_rest_of_the_line);
        c.test(
            "test_writing_pads_and_truncates_to_the_window_width",
            &TestGamblingCardGame::test_writing_pads_and_truncates_to_the_window_width);
        c.test("test_numbers_print_the_basic_way", &TestGamblingCardGame::test_numbers_print_the_basic_way);
        c.test(
            "test_start_announces_the_game_and_asks_about_the_rules",
            &TestGamblingCardGame::test_start_announces_the_game_and_asks_about_the_rules);
        c.test("test_knowing_the_rules_skips_the_explanation", &TestGamblingCardGame::test_knowing_the_rules_skips_the_explanation);
        c.test("test_the_explanation_has_seven_page_breaks", &TestGamblingCardGame::test_the_explanation_has_seven_page_breaks);
        c.test("test_repeating_the_rules_drops_the_heading", &TestGamblingCardGame::test_repeating_the_rules_drops_the_heading);
        c.test(
            "test_declining_the_game_ends_with_the_croupiers_farewell",
            &TestGamblingCardGame::test_declining_the_game_ends_with_the_croupiers_farewell);
        c.test(
            "test_the_conversation_still_opens_with_a_speaker_header",
            &TestGamblingCardGame::test_the_conversation_still_opens_with_a_speaker_header);
        c.test("test_a_bet_needs_exactly_two_digits", &TestGamblingCardGame::test_a_bet_needs_exactly_two_digits);
        c.test("test_a_bet_below_five_is_refused", &TestGamblingCardGame::test_a_bet_below_five_is_refused);
        c.test("test_a_bet_above_the_purse_is_refused", &TestGamblingCardGame::test_a_bet_above_the_purse_is_refused);
        c.test("test_the_bet_is_gone_before_the_first_card", &TestGamblingCardGame::test_the_bet_is_gone_before_the_first_card);
        c.test("test_a_round_clears_the_window_and_shuffles", &TestGamblingCardGame::test_a_round_clears_the_window_and_shuffles);
        c.test("test_the_first_card_waits_for_the_shuffle", &TestGamblingCardGame::test_the_first_card_waits_for_the_shuffle);
        c.test(
            "test_each_card_lies_face_down_before_it_is_revealed",
            &TestGamblingCardGame::test_each_card_lies_face_down_before_it_is_revealed);
        c.test("test_the_face_down_pause_is_the_measured_one", &TestGamblingCardGame::test_the_face_down_pause_is_the_measured_one);
        c.test("test_thirteen_from_two_cards_wins_at_once", &TestGamblingCardGame::test_thirteen_from_two_cards_wins_at_once);
        c.test(
            "test_the_win_is_booked_only_after_the_key_and_the_message",
            &TestGamblingCardGame::test_the_win_is_booked_only_after_the_key_and_the_message);
        c.test("test_the_city_books_the_win_at_the_payout_step", &TestGamblingCardGame::test_the_city_books_the_win_at_the_payout_step);
        c.test("test_going_over_thirteen_loses_the_bet", &TestGamblingCardGame::test_going_over_thirteen_loses_the_bet);
        c.test("test_the_bust_message_waits_first", &TestGamblingCardGame::test_the_bust_message_waits_first);
        c.test("test_a_tie_after_the_dealers_turn_loses", &TestGamblingCardGame::test_a_tie_after_the_dealers_turn_loses);
        c.test("test_the_dealer_draws_until_he_passes_the_player", &TestGamblingCardGame::test_the_dealer_draws_until_he_passes_the_player);
        c.test(
            "test_after_a_round_the_next_bet_comes_without_the_offer",
            &TestGamblingCardGame::test_after_a_round_the_next_bet_comes_without_the_offer);
        c.test("test_declining_a_second_round_says_goodbye", &TestGamblingCardGame::test_declining_a_second_round_says_goodbye);
        c.test(
            "test_the_card_manifest_matches_the_original_geometry",
            &TestGamblingCardGame::test_the_card_manifest_matches_the_original_geometry);
        c.test("test_every_card_part_has_a_texture", &TestGamblingCardGame::test_every_card_part_has_a_texture);
        c.test("test_the_pip_has_the_eight_colours_of_line_5040", &TestGamblingCardGame::test_the_pip_has_the_eight_colours_of_line_5040);
        c.test("test_frame_and_back_are_grey_and_light_blue", &TestGamblingCardGame::test_frame_and_back_are_grey_and_light_blue);
        c.test(
            "test_the_table_replaces_a_card_instead_of_stacking_it",
            &TestGamblingCardGame::test_the_table_replaces_a_card_instead_of_stacking_it);
        c.test("test_the_table_scrolls_with_the_message_window", &TestGamblingCardGame::test_the_table_scrolls_with_the_message_window);
        c.test(
            "test_the_two_fans_sit_where_the_original_draws_them",
            &TestGamblingCardGame::test_the_two_fans_sit_where_the_original_draws_them);
        c.test("test_written_lines_carry_no_trailing_blanks", &TestGamblingCardGame::test_written_lines_carry_no_trailing_blanks);
        c.test(
            "test_page_breaks_return_to_the_gambling_conversation",
            &TestGamblingCardGame::test_page_breaks_return_to_the_gambling_conversation);
        c.test("test_all_seven_croupier_tiles_offer_the_game", &TestGamblingCardGame::test_all_seven_croupier_tiles_offer_the_game);
        c.test("test_the_game_hangs_on_the_keyword_spie", &TestGamblingCardGame::test_the_game_hangs_on_the_keyword_spie);
        c.test("test_the_croupier_also_answers_crou", &TestGamblingCardGame::test_the_croupier_also_answers_crou);
        c.test("test_no_other_city_has_a_croupier", &TestGamblingCardGame::test_no_other_city_has_a_croupier);
        c.test(
            "test_the_result_wait_marks_the_corner_instead_of_opening_a_line",
            &TestGamblingCardGame::test_the_result_wait_marks_the_corner_instead_of_opening_a_line);
        c.test("test_the_rules_still_use_the_indented_page_break", &TestGamblingCardGame::test_the_rules_still_use_the_indented_page_break);
        c.test(
            "test_the_lost_amount_keeps_the_alert_colour_of_line_4400",
            &TestGamblingCardGame::test_the_lost_amount_keeps_the_alert_colour_of_line_4400);
        c.test(
            "test_the_won_amount_stays_green_because_line_4500_sets_it",
            &TestGamblingCardGame::test_the_won_amount_stays_green_because_line_4500_sets_it);
        c.test(
            "test_the_play_offer_carries_two_blank_lines_after_a_yes_no",
            &TestGamblingCardGame::test_the_play_offer_carries_two_blank_lines_after_a_yes_no);
        c.test("test_the_minimum_bet_path_carries_no_blank_line", &TestGamblingCardGame::test_the_minimum_bet_path_carries_no_blank_line);
        c.test(
            "test_the_bet_prompt_pushes_before_it_writes_the_input_line",
            &TestGamblingCardGame::test_the_bet_prompt_pushes_before_it_writes_the_input_line);
        c.test("test_the_two_bet_lines_are_two_different_lines", &TestGamblingCardGame::test_the_two_bet_lines_are_two_different_lines);
        c.test("test_the_farewell_ends_with_a_blank_line", &TestGamblingCardGame::test_the_farewell_ends_with_a_blank_line);
        c.test("test_an_unaffordable_bet_leaves_one_blank_line", &TestGamblingCardGame::test_an_unaffordable_bet_leaves_one_blank_line);
        c.test("test_a_card_covers_the_one_below_it", &TestGamblingCardGame::test_a_card_covers_the_one_below_it);
        c.test(
            "test_the_join_replaces_the_corner_of_the_new_card", &TestGamblingCardGame::test_the_join_replaces_the_corner_of_the_new_card);
        c.test(
            "test_only_the_dealer_turn_scrolls_before_the_result",
            &TestGamblingCardGame::test_only_the_dealer_turn_scrolls_before_the_result);
    });

Ref<GamblingCard> TestGamblingCardGame::ScriptedService::draw_card() {
    Int value = drawn < values.size() ? values[drawn] : 1;
    drawn += 1;
    return GamblingCard::make(value, 0);
}

static const ClassBinder<TestGamblingCardGame::ScriptedService> binder_TestGamblingCardGame_ScriptedService(
    "TestGamblingCardGame::ScriptedService", "", [](ClassInfo& c) { c.field("values", &TestGamblingCardGame::ScriptedService::values); });

}  // namespace ddd
