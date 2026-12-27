// Uebersetzt aus tests/test_innkeeper_conversation.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/innkeepers/innkeeper_catalog.h"
#include "game/innkeepers/innkeeper_conversation.h"
#include "game/innkeepers/innkeeper_conversation_state.h"

namespace ddd {

// Prueft InnkeeperConversation (siehe docs/innkeeper_system_analysis.md).
// Seit der Umstellung auf das originalgetreue Textfenster liefert die
// Gespraechsklasse LocationDialogueStep statt Fliesstext -- die Texte
// stehen als Original-PRINT-Zeilen da und werden hier deshalb mit einem
// Leerzeichen verbunden geprueft, nicht mit Zeilenumbruch.
//
// Schwerpunkt: die beiden getrennten J/N-Gates (Mengenfrage Z. 1043,
// Preisfrage Z. 9001) und die Kaufschleife (Z. 1045 GOTO1043).
class TestInnkeeperConversation : public McpTestSuite {
    DDD_CLASS(TestInnkeeperConversation, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character();
    Ref<InnkeeperConversation> _conversation(String innkeeper_id, Ref<CharacterData> character);
    TypedArray<String> _type(Ref<InnkeeperConversation> conversation, String keyword);
    TypedArray<String> _texts(TypedArray<Ref<LocationDialogueStep>> steps);
    Array _kinds(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_start_returns_approach_line_and_keeps_active();
    void test_castle_greeting_is_two_lines();
    void test_start_without_innkeeper_returns_no_answer_and_closes();
    void test_esse_asks_the_quantity_question_first();
    void test_yes_on_quantity_question_shows_price_and_second_gate();
    void test_no_on_quantity_question_leaves_the_loop_without_change();
    void test_no_on_price_question_has_its_own_text();
    void test_not_enough_gold_leaves_the_loop_atomically();
    void test_successful_purchase_asks_again_and_returns_to_the_first_gate();
    void test_repeated_yes_buys_again_without_retyping_the_keyword();
    void test_no_on_the_repeat_question_ends_the_loop();
    void test_ackbah_uses_noch_mehr_and_its_own_decline_text();
    void test_food_is_capped_at_250();
    void test_name_keyword_answers_with_the_original_name();
    void test_ackbah_name_answer_is_a_single_line();
    void test_worthal_profession_answer_spans_four_lines();
    void test_speaker_header_uses_the_original_role_name();
    void test_unknown_keyword_is_answered_and_returns_to_the_prompt();
    void test_farewell_closes_the_conversation();
    void test_empty_enter_sends_wied();
    void test_wirt_keyword_is_dialog_only();
    void test_selver_dialog_has_two_page_breaks();
    void test_worthal_cook_and_host_do_not_share_keywords();
    void test_insult_is_answered_with_altes_ferkel();
    void test_self_introduction_appears_about_half_the_time();
    Int _blanks_before_repeat(String innkeeper_id);
    void test_three_blank_lines_before_the_repeat_question_in_the_cities();
    void test_two_blank_lines_before_the_repeat_question_in_the_castle();
    void test_an_innkeeper_without_food_does_not_complete_the_word();
};

String TestInnkeeperConversation::suite_name() {
    return "innkeeper_conversation"_s;
}

Ref<CharacterData> TestInnkeeperConversation::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->charisma = 12;
    character->gold = 100;
    character->food = 10;
    return character;
}

Ref<InnkeeperConversation> TestInnkeeperConversation::_conversation(String innkeeper_id, Ref<CharacterData> character) {
    return make<InnkeeperConversation>(InnkeeperCatalog::get_innkeeper(innkeeper_id), character);
}

TypedArray<String> TestInnkeeperConversation::_type(Ref<InnkeeperConversation> conversation, String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : keyword) {
        steps = conversation->handle_letter(letter);
    }
    return _texts(steps);
}

TypedArray<String> TestInnkeeperConversation::_texts(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            out.append(step->text);
        }
    }
    return out;
}

Array TestInnkeeperConversation::_kinds(TypedArray<Ref<LocationDialogueStep>> steps) {
    Array out;
    for (Ref<LocationDialogueStep> step : steps) {
        out.append(step->kind);
    }
    return out;
}

// --- Dialogstart ---

void TestInnkeeperConversation::test_start_returns_approach_line_and_keeps_active() {
    Ref<InnkeeperConversation> conversation = _conversation("trisdic_quorus"_s, _character());
    TypedArray<String> lines = _texts(conversation->start());
    assert_true(conversation->is_active);
    assert_eq(conversation->state->mode, InnkeeperConversationState::Mode::KEYWORD_INPUT);
    assert_eq(lines.slice(0, 3), array_of<String>({"DU SPRICHST"_s, "DEN GASTWIRT"_s, "AN."_s}));
}

// Z. 284 des Schlosses endet mit `;` statt `{HOME}` -- "EINEN KOCH AN."
// steht dort auf einer Zeile.
void TestInnkeeperConversation::test_castle_greeting_is_two_lines() {
    Ref<InnkeeperConversation> conversation = _conversation("castle_corollus"_s, _character());
    assert_eq(_texts(conversation->start()).slice(0, 2), array_of<String>({"DU SPRICHST"_s, "EINEN KOCH AN."_s}));
}

void TestInnkeeperConversation::test_start_without_innkeeper_returns_no_answer_and_closes() {
    Ref<InnkeeperConversation> conversation = make<InnkeeperConversation>(nullptr, _character());
    TypedArray<String> lines = _texts(conversation->start());
    assert_false(conversation->is_active);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("KEINE ANTWORT"_s));
}

// --- Die zwei Gates ---

void TestInnkeeperConversation::test_esse_asks_the_quantity_question_first() {
    Ref<InnkeeperConversation> conversation = _conversation("trisdic_quorus"_s, _character());
    conversation->start();
    TypedArray<String> lines = _type(conversation, "ESSE"_s);
    assert_eq(conversation->state->mode, InnkeeperConversationState::Mode::OFFER_CONFIRM);
    // Z. 1040-1042: erst das Angebot, noch KEIN Preis.
    assert_true(" "_s.join(PackedStringArray(lines)).contains("EIN PAKET MIT 20"_s));
    assert_false(" "_s.join(PackedStringArray(lines)).contains("GOLD"_s));
}

void TestInnkeeperConversation::test_yes_on_quantity_question_shows_price_and_second_gate() {
    Ref<InnkeeperConversation> conversation = _conversation("trisdic_quorus"_s, _character());
    conversation->start();
    _type(conversation, "ESSE"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    assert_eq(conversation->state->mode, InnkeeperConversationState::Mode::PAYMENT_CONFIRM);
    assert_true(" "_s.join(PackedStringArray(_texts(steps))).contains("ABER 10 GOLD-"_s));
    assert_true(_kinds(steps).has(LocationDialogueStep::Kind::ASK));
}

void TestInnkeeperConversation::test_no_on_quantity_question_leaves_the_loop_without_change() {
    Ref<CharacterData> character = _character();
    Ref<InnkeeperConversation> conversation = _conversation("trisdic_quorus"_s, character);
    conversation->start();
    _type(conversation, "ESSE"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(false);
    assert_eq(conversation->state->mode, InnkeeperConversationState::Mode::KEYWORD_INPUT);
    assert_true(" "_s.join(PackedStringArray(_texts(steps))).contains("DANN LASS ES"_s));
    assert_true(_kinds(steps).has(LocationDialogueStep::Kind::PROMPT));
    assert_eq(character->gold, 100);
    assert_eq(character->food, 10);
}

// Z. 9002: das zweite Gate hat einen eigenen Absagetext und springt
// ebenfalls per GOTO400 aus der Schleife.
void TestInnkeeperConversation::test_no_on_price_question_has_its_own_text() {
    Ref<CharacterData> character = _character();
    Ref<InnkeeperConversation> conversation = _conversation("trisdic_quorus"_s, character);
    conversation->start();
    _type(conversation, "ESSE"_s);
    conversation->handle_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(false);
    assert_eq(conversation->state->mode, InnkeeperConversationState::Mode::KEYWORD_INPUT);
    assert_true(" "_s.join(PackedStringArray(_texts(steps))).contains("NA, DANN NICHT"_s));
    assert_eq(character->gold, 100);
    assert_eq(character->food, 10);
}

void TestInnkeeperConversation::test_not_enough_gold_leaves_the_loop_atomically() {
    Ref<CharacterData> character = _character();
    character->gold = 9;
    Ref<InnkeeperConversation> conversation = _conversation("trisdic_quorus"_s, character);
    conversation->start();
    _type(conversation, "ESSE"_s);
    conversation->handle_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    assert_eq(conversation->state->mode, InnkeeperConversationState::Mode::KEYWORD_INPUT);
    assert_true(" "_s.join(PackedStringArray(_texts(steps))).contains("GENUG GOLD!"_s));
    assert_eq(character->gold, 9);
    assert_eq(character->food, 10);
}

// --- Die Kaufschleife (Z. 1045 GOTO1043) ---

void TestInnkeeperConversation::test_successful_purchase_asks_again_and_returns_to_the_first_gate() {
    Ref<CharacterData> character = _character();
    Ref<InnkeeperConversation> conversation = _conversation("trisdic_quorus"_s, character);
    conversation->start();
    _type(conversation, "ESSE"_s);
    conversation->handle_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    assert_eq(character->gold, 90);
    assert_eq(character->food, 30);
    assert_true(" "_s.join(PackedStringArray(_texts(steps))).contains("NOCH EINS?"_s));
    assert_eq(conversation->state->mode, InnkeeperConversationState::Mode::OFFER_CONFIRM);
    assert_true(_kinds(steps).has(LocationDialogueStep::Kind::ASK));
}

void TestInnkeeperConversation::test_repeated_yes_buys_again_without_retyping_the_keyword() {
    Ref<CharacterData> character = _character();
    Ref<InnkeeperConversation> conversation = _conversation("trisdic_quorus"_s, character);
    conversation->start();
    _type(conversation, "ESSE"_s);
    conversation->handle_yes_no(true);
    conversation->handle_yes_no(true);
    // "NOCH EINS?" -> J -> erneut die Preisfrage -> J -> zweiter Kauf.
    conversation->handle_yes_no(true);
    assert_eq(conversation->state->mode, InnkeeperConversationState::Mode::PAYMENT_CONFIRM);
    conversation->handle_yes_no(true);
    assert_eq(character->gold, 80);
    assert_eq(character->food, 50);
}

void TestInnkeeperConversation::test_no_on_the_repeat_question_ends_the_loop() {
    Ref<CharacterData> character = _character();
    Ref<InnkeeperConversation> conversation = _conversation("trisdic_quorus"_s, character);
    conversation->start();
    _type(conversation, "ESSE"_s);
    conversation->handle_yes_no(true);
    conversation->handle_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(false);
    assert_eq(conversation->state->mode, InnkeeperConversationState::Mode::KEYWORD_INPUT);
    assert_true(" "_s.join(PackedStringArray(_texts(steps))).contains("DANN LASS ES"_s));
    assert_eq(character->gold, 90);
    assert_eq(character->food, 30);
}

void TestInnkeeperConversation::test_ackbah_uses_noch_mehr_and_its_own_decline_text() {
    Ref<CharacterData> character = _character();
    Ref<InnkeeperConversation> conversation = _conversation("ackbah_ali"_s, character);
    conversation->start();
    _type(conversation, "ESSE"_s);
    TypedArray<String> declined = _texts(conversation->handle_yes_no(false));
    assert_true(" "_s.join(PackedStringArray(declined)).contains("ICH BELEIDIGT"_s));
    _type(conversation, "ESSE"_s);
    conversation->handle_yes_no(true);
    TypedArray<String> bought = _texts(conversation->handle_yes_no(true));
    assert_true(" "_s.join(PackedStringArray(bought)).contains("NOCH MEHR?"_s));
    // Original-Bug: der Text verspricht 20 Rationen, Z. 1044 addiert 10.
    assert_eq(character->food, 20);
}

void TestInnkeeperConversation::test_food_is_capped_at_250() {
    Ref<CharacterData> character = _character();
    character->food = 245;
    character->gold = 500;
    Ref<InnkeeperConversation> conversation = _conversation("trisdic_quorus"_s, character);
    conversation->start();
    _type(conversation, "ESSE"_s);
    conversation->handle_yes_no(true);
    conversation->handle_yes_no(true);
    assert_eq(character->food, 250);
}

// --- Schluesselwoerter des gemeinsamen Rahmens ---

void TestInnkeeperConversation::test_name_keyword_answers_with_the_original_name() {
    Ref<InnkeeperConversation> conversation = _conversation("worthal_kulinarus"_s, _character());
    conversation->start();
    assert_true(" "_s.join(PackedStringArray(_type(conversation, "NAME"_s))).contains("KULINARUS"_s));
}

// Z. 824 in Ackbah hat kein SYS5681 -- "ICH BIN ALI" passt auf eine Zeile.
void TestInnkeeperConversation::test_ackbah_name_answer_is_a_single_line() {
    Ref<InnkeeperConversation> conversation = _conversation("ackbah_ali"_s, _character());
    conversation->start();
    TypedArray<String> lines = _type(conversation, "NAME"_s);
    assert_true(lines.has("\"ICH BIN ALI.\""_s));
}

// Z. 864 + 870: Worthal ist der einzige Ort mit einer vierzeiligen
// Berufsantwort.
void TestInnkeeperConversation::test_worthal_profession_answer_spans_four_lines() {
    Ref<InnkeeperConversation> conversation = _conversation("worthal_kulinarus"_s, _character());
    conversation->start();
    String joined = " "_s.join(PackedStringArray(_type(conversation, "BERU"_s)));
    assert_true(joined.contains("RATE MAL - MAN"_s));
    assert_true(joined.contains("ESSEN MACHE"_s));
}

void TestInnkeeperConversation::test_speaker_header_uses_the_original_role_name() {
    Ref<InnkeeperConversation> cook = _conversation("damraskan_talenc"_s, _character());
    cook->start();
    assert_true(_type(cook, "BERU"_s).has("DER KOCH"_s));
    Ref<InnkeeperConversation> host = _conversation("gaht_elrond"_s, _character());
    host->start();
    assert_true(_type(host, "BERU"_s).has("DER WIRT"_s));
}

void TestInnkeeperConversation::test_unknown_keyword_is_answered_and_returns_to_the_prompt() {
    Ref<InnkeeperConversation> conversation = _conversation("trisdic_quorus"_s, _character());
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_letter("X"_s);
    for (String letter : array_of<String>({"Y"_s, "Z"_s, "Q"_s})) {
        steps = conversation->handle_letter(letter);
    }
    assert_true(" "_s.join(PackedStringArray(_texts(steps))).contains("DAZU KANN"_s));
    assert_true(_kinds(steps).has(LocationDialogueStep::Kind::PROMPT));
}

void TestInnkeeperConversation::test_farewell_closes_the_conversation() {
    Ref<InnkeeperConversation> conversation = _conversation("trisdic_quorus"_s, _character());
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_letter("W"_s);
    for (String letter : array_of<String>({"I"_s, "E"_s, "D"_s})) {
        steps = conversation->handle_letter(letter);
    }
    assert_false(conversation->is_active);
    assert_true(" "_s.join(PackedStringArray(_texts(steps))).contains("TRINK 'N BIER"_s));
    assert_true(" "_s.join(PackedStringArray(_texts(steps))).contains("ER WENDET SICH"_s));
    assert_true(_kinds(steps).has(LocationDialogueStep::Kind::END));
}

void TestInnkeeperConversation::test_empty_enter_sends_wied() {
    Ref<InnkeeperConversation> conversation = _conversation("muspel_osmond"_s, _character());
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_enter();
    assert_false(conversation->is_active);
    assert_true(" "_s.join(PackedStringArray(_texts(steps))).contains("GUTEN HUNGER"_s));
}

// --- Die H=7-Gastwirte (reiner Dialog) ---

void TestInnkeeperConversation::test_wirt_keyword_is_dialog_only() {
    Ref<CharacterData> character = _character();
    Ref<InnkeeperConversation> conversation = _conversation("worthal_dolph"_s, character);
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_letter("W"_s);
    for (String letter : array_of<String>({"I"_s, "R"_s, "T"_s})) {
        steps = conversation->handle_letter(letter);
    }
    assert_eq(conversation->state->mode, InnkeeperConversationState::Mode::KEYWORD_INPUT);
    assert_true(" "_s.join(PackedStringArray(_texts(steps))).contains("AN EINEN TISCH,"_s));
    assert_eq(character->gold, 100);
    assert_eq(character->food, 10);
}

// Z. 1201/1208: Selvers Rede hat zwei GOSUB960-Seitenumbrueche.
void TestInnkeeperConversation::test_selver_dialog_has_two_page_breaks() {
    Ref<InnkeeperConversation> conversation = _conversation("damraskan_selver"_s, _character());
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_letter("W"_s);
    for (String letter : array_of<String>({"I"_s, "R"_s, "T"_s})) {
        steps = conversation->handle_letter(letter);
    }
    Int waits = 0;
    for (Variant kind : _kinds(steps)) {
        if (kind == LocationDialogueStep::Kind::WAIT) {
            waits += 1;
        }
    }
    assert_eq(waits, 2);
    assert_true(" "_s.join(PackedStringArray(_texts(steps))).contains("WER NIX WIRD,"_s));
    assert_true(" "_s.join(PackedStringArray(_texts(steps))).contains("SCHEINT, HAHA."_s));
}

// Der Koch und der Gastwirt in Worthal sind verschiedene NPCs: der eine
// kennt ESSE, der andere WIRT.
void TestInnkeeperConversation::test_worthal_cook_and_host_do_not_share_keywords() {
    Ref<InnkeeperConversation> cook = _conversation("worthal_kulinarus"_s, _character());
    cook->start();
    String cook_answer = " "_s.join(PackedStringArray(_type(cook, "WIRT"_s)));
    assert_true(cook_answer.contains("DAZU KANN"_s));
    Ref<InnkeeperConversation> host = _conversation("worthal_dolph"_s, _character());
    host->start();
    String host_answer = " "_s.join(PackedStringArray(_type(host, "ESSE"_s)));
    assert_true(host_answer.contains("DAZU KANN"_s));
}

// --- Gemeinsamer Rahmen: Beleidigungsfilter und Selbstvorstellung -------

// Z. 415/449: gilt fuer jeden NPC, unabhaengig von der Rolle.
void TestInnkeeperConversation::test_insult_is_answered_with_altes_ferkel() {
    for (String word : array_of<String>({"FICK"_s, "PISS"_s, "ARSC"_s, "PORN"_s, "FOTZ"_s})) {
        Ref<InnkeeperConversation> conversation = _conversation("trisdic_quorus"_s, _character());
        conversation->start();
        assert_true(
            " "_s.join(PackedStringArray(_type(conversation, word))).contains("ALTES FERKEL!"_s),
            "%s muss den Beleidigungsfilter ausloesen"_s % word);
        assert_true(conversation->is_active, "das Gespraech laeuft danach weiter"_s);
    }
}

// Z. 298/299: mit 50 % Wahrscheinlichkeit stellt sich der NPC ungefragt
// vor. Ueber viele Laeufe muss beides vorkommen.
void TestInnkeeperConversation::test_self_introduction_appears_about_half_the_time() {
    Int with_intro = 0;
    for (Int i = 0; i < 200; ++i) {
        Ref<InnkeeperConversation> conversation = _conversation("trisdic_quorus"_s, _character());
        if (" "_s.join(PackedStringArray(_texts(conversation->start()))).contains("QUORUS"_s)) {
            with_intro += 1;
        }
    }
    assert_true(with_intro > 40 && with_intro < 160, "erwartet ~100 von 200, gezaehlt %d"_s % with_intro);
}

// Nr. 312, am G64-Original in Trisdic gemessen: nach `DU BEZAHLEN? J`
// stehen DREI Leerzeilen vor `NOCH EINS?` -- Z. 999 (`SYS5681:SYS5681`),
// Z. 1044 (`SYS5681`) und Z. 1045 (`SYS5681`). Das Schloss (`twnc`) hat in
// Z. 1044 kein `SYS5681` und damit nur zwei.
Int TestInnkeeperConversation::_blanks_before_repeat(String innkeeper_id) {
    Ref<CharacterData> character = _character();
    Ref<InnkeeperConversation> conversation = _conversation(innkeeper_id, character);
    conversation->start();
    _type(conversation, "ESSE"_s);
    conversation->handle_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    Int blanks = 0;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            break;
        }
        if (step->kind == LocationDialogueStep::Kind::BLANK) {
            blanks += 1;
        }
    }
    return blanks;
}

void TestInnkeeperConversation::test_three_blank_lines_before_the_repeat_question_in_the_cities() {
    assert_eq(_blanks_before_repeat("trisdic_quorus"_s), 3);
    assert_eq(_blanks_before_repeat("mubrak_raskell"_s), 3);
}

void TestInnkeeperConversation::test_two_blank_lines_before_the_repeat_question_in_the_castle() {
    assert_eq(_blanks_before_repeat("castle_corollus"_s), 2);
}

// Nr. 441: `twne`/`twnh` Z. 409 `IFH=5ANDN$="ESSE"` -- der Wirt ohne Kueche
// laesst das Wort stehen, wie es getippt wurde.
void TestInnkeeperConversation::test_an_innkeeper_without_food_does_not_complete_the_word() {
    for (Array entry : array_of<Array>(
             {array_of<String>({"worthal_dolph"_s, " "_s}), array_of<String>({"damraskan_selver"_s, " "_s}),
              array_of<String>({"worthal_kulinarus"_s, "N"_s})})) {
        Ref<InnkeeperConversation> conversation = _conversation(entry[0].to<String>(), _character());
        conversation->start();
        TypedArray<Ref<LocationDialogueStep>> steps;
        for (String letter : "ESSE"_s) {
            steps = conversation->handle_letter(letter);
        }
        assert_eq(steps[0]->kind, LocationDialogueStep::Kind::APPEND);
        assert_eq(steps[0]->text, entry[1], entry[0].to<String>());
    }
}

static const ClassBinder<TestInnkeeperConversation> binder_TestInnkeeperConversation(
    "TestInnkeeperConversation", "res://tests/test_innkeeper_conversation.gd", [](ClassInfo& c) {
        c.test(
            "test_start_returns_approach_line_and_keeps_active",
            &TestInnkeeperConversation::test_start_returns_approach_line_and_keeps_active);
        c.test("test_castle_greeting_is_two_lines", &TestInnkeeperConversation::test_castle_greeting_is_two_lines);
        c.test(
            "test_start_without_innkeeper_returns_no_answer_and_closes",
            &TestInnkeeperConversation::test_start_without_innkeeper_returns_no_answer_and_closes);
        c.test("test_esse_asks_the_quantity_question_first", &TestInnkeeperConversation::test_esse_asks_the_quantity_question_first);
        c.test(
            "test_yes_on_quantity_question_shows_price_and_second_gate",
            &TestInnkeeperConversation::test_yes_on_quantity_question_shows_price_and_second_gate);
        c.test(
            "test_no_on_quantity_question_leaves_the_loop_without_change",
            &TestInnkeeperConversation::test_no_on_quantity_question_leaves_the_loop_without_change);
        c.test("test_no_on_price_question_has_its_own_text", &TestInnkeeperConversation::test_no_on_price_question_has_its_own_text);
        c.test(
            "test_not_enough_gold_leaves_the_loop_atomically", &TestInnkeeperConversation::test_not_enough_gold_leaves_the_loop_atomically);
        c.test(
            "test_successful_purchase_asks_again_and_returns_to_the_first_gate",
            &TestInnkeeperConversation::test_successful_purchase_asks_again_and_returns_to_the_first_gate);
        c.test(
            "test_repeated_yes_buys_again_without_retyping_the_keyword",
            &TestInnkeeperConversation::test_repeated_yes_buys_again_without_retyping_the_keyword);
        c.test("test_no_on_the_repeat_question_ends_the_loop", &TestInnkeeperConversation::test_no_on_the_repeat_question_ends_the_loop);
        c.test(
            "test_ackbah_uses_noch_mehr_and_its_own_decline_text",
            &TestInnkeeperConversation::test_ackbah_uses_noch_mehr_and_its_own_decline_text);
        c.test("test_food_is_capped_at_250", &TestInnkeeperConversation::test_food_is_capped_at_250);
        c.test(
            "test_name_keyword_answers_with_the_original_name",
            &TestInnkeeperConversation::test_name_keyword_answers_with_the_original_name);
        c.test("test_ackbah_name_answer_is_a_single_line", &TestInnkeeperConversation::test_ackbah_name_answer_is_a_single_line);
        c.test(
            "test_worthal_profession_answer_spans_four_lines", &TestInnkeeperConversation::test_worthal_profession_answer_spans_four_lines);
        c.test(
            "test_speaker_header_uses_the_original_role_name", &TestInnkeeperConversation::test_speaker_header_uses_the_original_role_name);
        c.test(
            "test_unknown_keyword_is_answered_and_returns_to_the_prompt",
            &TestInnkeeperConversation::test_unknown_keyword_is_answered_and_returns_to_the_prompt);
        c.test("test_farewell_closes_the_conversation", &TestInnkeeperConversation::test_farewell_closes_the_conversation);
        c.test("test_empty_enter_sends_wied", &TestInnkeeperConversation::test_empty_enter_sends_wied);
        c.test("test_wirt_keyword_is_dialog_only", &TestInnkeeperConversation::test_wirt_keyword_is_dialog_only);
        c.test("test_selver_dialog_has_two_page_breaks", &TestInnkeeperConversation::test_selver_dialog_has_two_page_breaks);
        c.test(
            "test_worthal_cook_and_host_do_not_share_keywords",
            &TestInnkeeperConversation::test_worthal_cook_and_host_do_not_share_keywords);
        c.test("test_insult_is_answered_with_altes_ferkel", &TestInnkeeperConversation::test_insult_is_answered_with_altes_ferkel);
        c.test(
            "test_self_introduction_appears_about_half_the_time",
            &TestInnkeeperConversation::test_self_introduction_appears_about_half_the_time);
        c.test(
            "test_three_blank_lines_before_the_repeat_question_in_the_cities",
            &TestInnkeeperConversation::test_three_blank_lines_before_the_repeat_question_in_the_cities);
        c.test(
            "test_two_blank_lines_before_the_repeat_question_in_the_castle",
            &TestInnkeeperConversation::test_two_blank_lines_before_the_repeat_question_in_the_castle);
        c.test(
            "test_an_innkeeper_without_food_does_not_complete_the_word",
            &TestInnkeeperConversation::test_an_innkeeper_without_food_does_not_complete_the_word);
    });

}  // namespace ddd
