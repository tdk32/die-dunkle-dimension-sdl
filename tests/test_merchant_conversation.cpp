// Uebersetzt aus tests/test_merchant_conversation.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/items/armor_data.h"
#include "game/items/equipment_catalog.h"
#include "game/items/weapon_data.h"
#include "game/merchant/merchant_catalog.h"
#include "game/merchant/merchant_conversation.h"
#include "game/merchant/merchant_data.h"
#include "game/merchant/merchant_inventory_entry.h"
#include "game/merchant/merchant_price_result.h"
#include "game/merchant/merchant_price_service.h"
#include "game/quests/npc_keyword_conversation.h"
#include "game/quests/npc_keyword_conversation_state.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Prueft den Handelszweig (MerchantConversation, siehe
// docs/merchant_system_analysis.md Abschnitt 1-3) an dem Weg, den das Spiel
// nimmt: `RUES`/`WAFF` sind zwei Zweige des gemeinsamen
// Schluesselwortverteilers (Z. 404/405), deshalb fuehrt
// NpcKeywordConversation das Gespraech und reicht die Handelstasten weiter.
// Reine Zustandsmaschinentests ohne Szene -- fuer die Einbettung in die
// Stadt siehe tests/test_trisdic_controller.gd (Karte, NPCs,
// Haendlerpositionen) und tests/test_trisdic_city_dialogue.gd (Rollen und
// Schluesselwoerter).
//
// Seit der Umstellung auf das originalgetreue Textfenster liefert die
// Gespraechsklasse LocationDialogueStep statt Fliesstext -- die Texte
// stehen als Original-PRINT-Zeilen da.
class TestMerchantConversation : public McpTestSuite {
    DDD_CLASS(TestMerchantConversation, McpTestSuite)
public:
    // Z. 802/803: die Rollenzeilen des Sprecherkopfs stehen in allen sieben
    // Stadttreibern zeichengleich; im Spiel kommen sie aus data/cities/*.json.
    static const TypedArray<String>& ARMORER_HEADER();
    static const TypedArray<String>& WEAPONSMITH_HEADER();
    // Z. 281/282.
    static const TypedArray<String>& ARMORER_GREETING();
    static const TypedArray<String>& WEAPONSMITH_GREETING();

    String suite_name() override;
    TypedArray<String> _texts(TypedArray<Ref<LocationDialogueStep>> steps);
    Ref<GameStateData> _state(Int charisma = 12, Int gold = 1000);
    Ref<NpcKeywordConversation> _talk_to(String merchant_id, Ref<GameStateData> state);
    Ref<NpcKeywordConversation> _casparius(Ref<GameStateData> state);
    Ref<NpcKeywordConversation> _gundolf(Ref<GameStateData> state);
    TypedArray<String> _type(Ref<NpcKeywordConversation> conversation, String word);
    Int _trade_state(Ref<NpcKeywordConversation> conversation);
    void test_start_shows_greeting_with_role();
    void test_talking_to_gundolf_shows_armorer_role();
    void test_correct_keyword_leads_to_buy_or_sell_prompt();
    void test_wrong_keyword_shows_default_response_and_stays_awaiting_keyword();
    void test_gold_is_answered_like_every_other_role();
    void test_name_still_answers_beside_the_trade_branch();
    void test_armor_keyword_does_not_work_on_weaponsmith();
    void test_farewell_keyword_ends_conversation();
    void test_empty_enter_is_farewell();
    void test_buy_flow_lists_all_offered_items_regardless_of_ownership();
    void test_buy_success_full_flow_grants_item_and_deducts_gold();
    void test_after_a_purchase_the_distributor_answers_again();
    void test_buy_with_insufficient_gold_reports_message_without_side_effects();
    void test_buy_already_owned_item_shows_hast_du_doch();
    void test_buy_invalid_letter_returns_to_keyword_state_without_reasking();
    void test_an_invalid_letter_echoes_a_blank_not_the_key();
    void test_a_non_letter_key_ends_the_selection_too();
    void test_sell_flow_has_no_item_list();
    void test_sell_non_equipped_item_success();
    void test_sell_equipped_item_falls_back_to_base_equipment();
    void test_sell_not_owned_shows_hast_du_nicht();
    void test_sell_near_gold_cap_respects_cap();
    void test_declining_confirmation_does_not_transact();
    void test_repeated_confirmation_key_does_not_duplicate_transaction();
    void test_charisma_divisor_differs_between_cities();
    void test_every_city_buys_with_its_own_divisor_and_sells_alike();
    void test_damraskan_armorer_answers_its_quest_keyword_and_trades();
    void test_gaht_and_mubrak_weaponsmiths_keep_their_quest_keywords();
    void test_a_non_merchant_npc_has_no_trade_branch();
    TypedArray<String> _texts_with_blanks(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_the_catalogue_header_is_followed_by_a_blank_line();
    void test_the_catalogue_items_follow_each_other_without_blanks();
    void test_the_catalogue_writes_the_long_names();
    void test_the_inventory_keeps_the_short_names();
    void test_a_catalogue_page_break_is_followed_by_a_blank_line();
    void test_a_catalogue_page_break_is_followed_by_exactly_one_blank_line();
    void test_the_armorer_catalogue_has_no_page_break_at_all();
};

String TestMerchantConversation::suite_name() {
    return "merchant_conversation"_s;
}

const TypedArray<String>& TestMerchantConversation::ARMORER_HEADER() {
    static const TypedArray<String> value = array_of<String>({"DER RÜSTUNGS-"_s, "MACHER"_s});
    return value;
}

const TypedArray<String>& TestMerchantConversation::WEAPONSMITH_HEADER() {
    static const TypedArray<String> value = array_of<String>({"DER WAFFEN-"_s, "SCHMIED"_s});
    return value;
}

const TypedArray<String>& TestMerchantConversation::ARMORER_GREETING() {
    static const TypedArray<String> value = array_of<String>({"DU SPRICHST"_s, "DEN RÜSTUNGS-"_s, "MACHER AN."_s});
    return value;
}

const TypedArray<String>& TestMerchantConversation::WEAPONSMITH_GREETING() {
    static const TypedArray<String> value = array_of<String>({"DU SPRICHST"_s, "DEN WAFFEN-"_s, "SCHMIED AN."_s});
    return value;
}

TypedArray<String> TestMerchantConversation::_texts(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            out.append(step->text);
        }
    }
    return out;
}

Ref<GameStateData> TestMerchantConversation::_state(Int charisma, Int gold) {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    state->character->charisma = charisma;
    state->character->gold = gold;
    return state;
}

// Baut das Gespraech genauso auf wie CityController._begin_npc_keyword_conversation().
Ref<NpcKeywordConversation> TestMerchantConversation::_talk_to(String merchant_id, Ref<GameStateData> state) {
    Ref<MerchantData> merchant = MerchantCatalog::get_merchant(merchant_id);
    assert_true(merchant != nullptr, "Haendler %s fehlt im Katalog"_s % merchant_id);
    bool is_armorer = merchant->npc_dialogue_keyword == "RUES"_s;
    Ref<NpcKeywordConversation> conversation = make<NpcKeywordConversation>(
        merchant_id, merchant->location_id, merchant->display_name, state->character, state,
        is_armorer ? ARMORER_HEADER().duplicate() : WEAPONSMITH_HEADER().duplicate(), false,
        is_armorer ? ARMORER_GREETING().duplicate() : WEAPONSMITH_GREETING().duplicate());
    // Ohne festen Wurf waere jeder Test ein Muenzwurf (Z. 298).
    conversation->self_introduction_chance = 0.0;
    conversation->attach_merchant(merchant);
    return conversation;
}

Ref<NpcKeywordConversation> TestMerchantConversation::_casparius(Ref<GameStateData> state) {
    return _talk_to("trisdic_weaponsmith"_s, state);
}

Ref<NpcKeywordConversation> TestMerchantConversation::_gundolf(Ref<GameStateData> state) {
    return _talk_to("trisdic_armorer"_s, state);
}

TypedArray<String> TestMerchantConversation::_type(Ref<NpcKeywordConversation> conversation, String word) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (Int i = 0, i_end = word.length(); i < i_end; ++i) {
        steps = conversation->handle_letter(word.substr(i, 1));
    }
    return _texts(steps);
}

Int TestMerchantConversation::_trade_state(Ref<NpcKeywordConversation> conversation) {
    return conversation->merchant_conversation->state;
}

// --- Ansprechen / Begruessung ---

void TestMerchantConversation::test_start_shows_greeting_with_role() {
    Ref<NpcKeywordConversation> conversation = _casparius(_state());
    TypedArray<String> lines = _texts(conversation->start());
    assert_true(conversation->is_active);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
    assert_eq(lines.slice(0, 3), WEAPONSMITH_GREETING());
}

void TestMerchantConversation::test_talking_to_gundolf_shows_armorer_role() {
    Ref<NpcKeywordConversation> conversation = _gundolf(_state());
    TypedArray<String> lines = _texts(conversation->start());
    assert_eq(lines.slice(0, 3), ARMORER_GREETING());
}

// --- Schluesselwort ---

void TestMerchantConversation::test_correct_keyword_leads_to_buy_or_sell_prompt() {
    Ref<NpcKeywordConversation> conversation = _casparius(_state());
    conversation->start();
    TypedArray<String> lines = _type(conversation, "WAFF"_s);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::MERCHANT_TRADE);
    assert_eq(_trade_state(conversation), MerchantConversation::State::AWAITING_BUY_OR_SELL);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("WILLST DU KAUFEN ODER VERKAUFEN? "_s));
}

void TestMerchantConversation::test_wrong_keyword_shows_default_response_and_stays_awaiting_keyword() {
    // Nicht "GOLD": das beantwortet Z. 403/1016 fuer JEDE Rolle, siehe
    // test_gold_is_answered_like_every_other_role().
    Ref<NpcKeywordConversation> conversation = _casparius(_state());
    conversation->start();
    TypedArray<String> lines = _type(conversation, "XYZQ"_s);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("DAZU KANN ICH DIR NICHTS SAGEN."_s));
    assert_true(conversation->is_active);
}

// Z. 403 `IFN$="GOLD"GOTO1016` steht im gemeinsamen Rahmen und gilt auch
// fuer den Waffenschmied.
void TestMerchantConversation::test_gold_is_answered_like_every_other_role() {
    Ref<NpcKeywordConversation> conversation = _casparius(_state());
    conversation->start();
    TypedArray<String> lines = _type(conversation, "GOLD"_s);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("JA, GOLD HÄTTE"_s), "%s"_s % array({lines}));
    assert_true(" "_s.join(PackedStringArray(lines)).contains("ICH AUCH GERN!"_s));
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
}

// Z. 413 `NAME` -> Z. 822: der Waffenschmied nennt seinen Namen genauso wie
// jeder andere NPC -- der Handelszweig verdeckt den Verteiler nicht.
void TestMerchantConversation::test_name_still_answers_beside_the_trade_branch() {
    Ref<NpcKeywordConversation> conversation = _casparius(_state());
    conversation->start();
    TypedArray<String> lines = _type(conversation, "NAME"_s);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("CASPARIUS"_s), "%s"_s % array({lines}));
}

// Original Z. 401/404/405: das Ruestungs-Schluesselwort funktioniert nur
// beim Ruestungsmacher, nicht beim Waffenschmied (und umgekehrt).
void TestMerchantConversation::test_armor_keyword_does_not_work_on_weaponsmith() {
    Ref<NpcKeywordConversation> conversation = _casparius(_state());
    conversation->start();
    TypedArray<String> lines = _type(conversation, "RUES"_s);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("DAZU KANN ICH DIR NICHTS SAGEN."_s));
}

// --- Abschied ("Haendler verlassen") ---

void TestMerchantConversation::test_farewell_keyword_ends_conversation() {
    Ref<NpcKeywordConversation> conversation = _casparius(_state());
    conversation->start();
    TypedArray<String> lines = _type(conversation, "WIED"_s);
    assert_false(conversation->is_active);
    assert_contains(lines, "ER WENDET SICH"_s);
}

void TestMerchantConversation::test_empty_enter_is_farewell() {
    Ref<NpcKeywordConversation> conversation = _casparius(_state());
    conversation->start();
    TypedArray<String> lines = _texts(conversation->handle_enter());
    assert_false(conversation->is_active);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("BEEHRE MICH BALD WIEDER."_s));
}

// --- Kauf ("Casparius ansprechen" / "Waffe kaufen") ---

void TestMerchantConversation::test_buy_flow_lists_all_offered_items_regardless_of_ownership() {
    Ref<NpcKeywordConversation> conversation = _casparius(_state());
    conversation->start();
    _type(conversation, "WAFF"_s);
    TypedArray<String> lines = _texts(conversation->handle_merchant_buy_or_sell(true));
    assert_contains(lines, "ICH BIETE AN:"_s);
    assert_contains(lines, "B MESSER"_s);
    assert_contains(lines, "P ARMBRUST"_s);
}

void TestMerchantConversation::test_buy_success_full_flow_grants_item_and_deducts_gold() {
    Ref<GameStateData> state = _state(12, 1000);
    Ref<NpcKeywordConversation> conversation = _casparius(state);
    conversation->start();
    _type(conversation, "WAFF"_s);
    conversation->handle_merchant_buy_or_sell(true);
    conversation->handle_merchant_item_letter("F"_s);  // SCHWERT, base 13 -> 104 bei CH12
    assert_eq(_trade_state(conversation), MerchantConversation::State::AWAITING_PRICE_CONFIRMATION);
    TypedArray<String> lines = _texts(conversation->handle_merchant_yes_no(true));
    assert_true(" "_s.join(PackedStringArray(lines)).contains("ABGEMACHT!"_s));
    assert_eq(state->character->gold, 1000 - 104);
    assert_true(state->character->owned_weapon_ids.has(5));
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT, "GOTO400: zurueck in den Verteiler"_s);
    assert_true(conversation->is_active);
}

// GOTO400 heisst: der NPC beantwortet danach wieder JEDES Wort -- nicht nur
// sein Handelswort. Bewegliches Pruefmass zum Test darueber.
void TestMerchantConversation::test_after_a_purchase_the_distributor_answers_again() {
    Ref<GameStateData> state = _state(12, 1000);
    Ref<NpcKeywordConversation> conversation = _casparius(state);
    conversation->start();
    _type(conversation, "WAFF"_s);
    conversation->handle_merchant_buy_or_sell(true);
    conversation->handle_merchant_item_letter("F"_s);
    conversation->handle_merchant_yes_no(true);
    TypedArray<String> lines = _type(conversation, "GESU"_s);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("GANZ GUT"_s), "%s"_s % array({lines}));
}

// "wenig Gold": Kauf scheitert an unzureichendem Gold, kein Teilabzug,
// kein Item.
void TestMerchantConversation::test_buy_with_insufficient_gold_reports_message_without_side_effects() {
    Ref<GameStateData> state = _state(12, 10);
    Ref<NpcKeywordConversation> conversation = _casparius(state);
    conversation->start();
    _type(conversation, "WAFF"_s);
    conversation->handle_merchant_buy_or_sell(true);
    conversation->handle_merchant_item_letter("F"_s);  // kostet 104
    TypedArray<String> lines = _texts(conversation->handle_merchant_yes_no(true));
    assert_true(" "_s.join(PackedStringArray(lines)).contains("DU HAST NICHT GENUG GOLD!"_s));
    assert_eq(state->character->gold, 10);
    assert_false(state->character->owned_weapon_ids.has(5));
}

// "volles Inventar" (kein Original-Mengenlimit fuer Waffen/Ruestung/
// Schild, siehe docs/merchant_system_analysis.md Abschnitt 5 -- der
// naechstliegende Original-Fall ist der Versuch, ein bereits besessenes
// Item erneut zu kaufen: "HAST DU DOCH.").
void TestMerchantConversation::test_buy_already_owned_item_shows_hast_du_doch() {
    Ref<GameStateData> state = _state(12, 1000);
    state->character->owned_weapon_ids = array_of<Int>({5});
    Ref<NpcKeywordConversation> conversation = _casparius(state);
    conversation->start();
    _type(conversation, "WAFF"_s);
    conversation->handle_merchant_buy_or_sell(true);
    TypedArray<String> lines = _texts(conversation->handle_merchant_item_letter("F"_s));
    assert_contains(lines, "HAST DU DOCH."_s);
    // Z. 2026/2027: ohne Komma, das druckt erst Z. 2028 (Nr. 357).
    assert_true(lines.has("SCHWERT"_s), str(lines));
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
    assert_eq(state->character->gold, 1000);
}

void TestMerchantConversation::test_buy_invalid_letter_returns_to_keyword_state_without_reasking() {
    Ref<NpcKeywordConversation> conversation = _casparius(_state());
    conversation->start();
    _type(conversation, "WAFF"_s);
    conversation->handle_merchant_buy_or_sell(true);
    TypedArray<String> lines = _texts(conversation->handle_merchant_item_letter("Z"_s));
    assert_true(" "_s.join(PackedStringArray(lines)).contains("TUT MIR LEID, ABER DAS HABE ICH NICHT."_s));
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
}

// Z. 2004/2025 quittieren die Taste mit einem **Leerzeichen**
// (`PRINT" {99}{13}"`), waehrend Z. 2006/2026 den Buchstaben selbst
// drucken (`PRINTU$`). Bis 2026-08-17 echote der Port beides gleich -- und
// erreichte die Absage ohnehin nie, weil der Controller schon an der
// Tastenpruefung filterte (Z. 2002 nimmt jede Taste an).
void TestMerchantConversation::test_an_invalid_letter_echoes_a_blank_not_the_key() {
    Ref<NpcKeywordConversation> conversation = _casparius(_state());
    conversation->start();
    _type(conversation, "WAFF"_s);
    conversation->handle_merchant_buy_or_sell(true);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_merchant_item_letter("Z"_s);
    assert_true(steps.size() > 0);
    assert_eq(steps[0]->kind, LocationDialogueStep::Kind::APPEND);
    assert_eq(steps[0]->text, " "_s);
}

// Eine Taste, die gar kein Buchstabe ist (Ziffer, RETURN, DEL), landet im
// Original genauso in `U$` und faellt genauso in Z. 2004/2025.
void TestMerchantConversation::test_a_non_letter_key_ends_the_selection_too() {
    Ref<NpcKeywordConversation> conversation = _casparius(_state());
    conversation->start();
    _type(conversation, "WAFF"_s);
    conversation->handle_merchant_buy_or_sell(false);
    TypedArray<String> lines = _texts(conversation->handle_merchant_item_letter(""_s));
    assert_true(" "_s.join(PackedStringArray(lines)).contains("TUT MIR LEID, ABER DAS NEHME ICH NICHT."_s));
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
}

// --- Verkauf ("nicht ausgeruestetes Item verkaufen") ---

void TestMerchantConversation::test_sell_flow_has_no_item_list() {
    Ref<NpcKeywordConversation> conversation = _casparius(_state());
    conversation->start();
    _type(conversation, "WAFF"_s);
    TypedArray<String> lines = _texts(conversation->handle_merchant_buy_or_sell(false));
    assert_false(lines.any(lambda(this, [=, this](String line) mutable -> bool { return line.begins_with("ICH BIETE AN"_s); })));
    assert_true(" "_s.join(PackedStringArray(lines)).contains("UND WAS? (B-P)"_s));
}

void TestMerchantConversation::test_sell_non_equipped_item_success() {
    Ref<GameStateData> state = _state(12, 100);
    state->character->owned_weapon_ids = array_of<Int>({
        5  // SCHWERT, nicht ausgeruestet (equipped=0=HAENDE)
    });
    Ref<NpcKeywordConversation> conversation = _casparius(state);
    conversation->start();
    _type(conversation, "WAFF"_s);
    conversation->handle_merchant_buy_or_sell(false);
    conversation->handle_merchant_item_letter("F"_s);
    TypedArray<String> lines = _texts(conversation->handle_merchant_yes_no(true));
    assert_true(" "_s.join(PackedStringArray(lines)).contains("ABGEMACHT!"_s));
    // SCHWERT, Basispreis 13. Bei CH 12 rechnet die G64-Verkaufsformel
    // `4 * 13 * (1 + (12-15)/15)` = 41 -- die Referenzauflage kam mit
    // Bezugswert 12 auf 52 (siehe AGENTS.md, Abweichung Nr. 168).
    assert_eq(state->character->gold, 100 + 41);
    assert_false(state->character->owned_weapon_ids.has(5));
    assert_eq(state->character->equipped_weapon_id, EquipmentCatalog::UNARMED_WEAPON_INDEX, "war nicht ausgeruestet, bleibt unbewaffnet"_s);
}

// "ausgeruestetes Item verkaufen und Rueckfall auf Grundausstattung
// pruefen".
void TestMerchantConversation::test_sell_equipped_item_falls_back_to_base_equipment() {
    Ref<GameStateData> state = _state(12, 100);
    state->character->owned_weapon_ids = array_of<Int>({5});
    state->character->equipped_weapon_id = 5;
    Ref<NpcKeywordConversation> conversation = _casparius(state);
    conversation->start();
    _type(conversation, "WAFF"_s);
    conversation->handle_merchant_buy_or_sell(false);
    conversation->handle_merchant_item_letter("F"_s);
    conversation->handle_merchant_yes_no(true);
    assert_eq(state->character->equipped_weapon_id, EquipmentCatalog::UNARMED_WEAPON_INDEX);
    assert_false(state->character->owned_weapon_ids.has(5));
}

void TestMerchantConversation::test_sell_not_owned_shows_hast_du_nicht() {
    Ref<GameStateData> state = _state(12, 100);
    Ref<NpcKeywordConversation> conversation = _casparius(state);
    conversation->start();
    _type(conversation, "WAFF"_s);
    conversation->handle_merchant_buy_or_sell(false);
    TypedArray<String> lines = _texts(conversation->handle_merchant_item_letter("F"_s));
    assert_contains(lines, "HAST DU NICHT."_s);
    assert_true(lines.has("SCHWERT"_s), str(lines));
    assert_eq(state->character->gold, 100);
}

// "Verkauf nahe der Goldobergrenze".
void TestMerchantConversation::test_sell_near_gold_cap_respects_cap() {
    Ref<GameStateData> state = _state(12, 49990);
    state->character->owned_weapon_ids = array_of<Int>({
        5  // Verkaufspreis 52 bei CH12
    });
    Ref<NpcKeywordConversation> conversation = _casparius(state);
    conversation->start();
    _type(conversation, "WAFF"_s);
    conversation->handle_merchant_buy_or_sell(false);
    conversation->handle_merchant_item_letter("F"_s);
    TypedArray<String> lines = _texts(conversation->handle_merchant_yes_no(true));
    assert_true(" "_s.join(PackedStringArray(lines)).contains("ABGEMACHT!"_s));
    assert_eq(state->character->gold, 50000);
    assert_false(state->character->owned_weapon_ids.has(5));
}

// --- Ablehnung / Mehrfachbestaetigung ---

void TestMerchantConversation::test_declining_confirmation_does_not_transact() {
    Ref<GameStateData> state = _state(12, 1000);
    Ref<NpcKeywordConversation> conversation = _casparius(state);
    conversation->start();
    _type(conversation, "WAFF"_s);
    conversation->handle_merchant_buy_or_sell(true);
    conversation->handle_merchant_item_letter("F"_s);
    TypedArray<String> lines = _texts(conversation->handle_merchant_yes_no(false));
    assert_true(" "_s.join(PackedStringArray(lines)).contains("NA, DANN NICHT."_s));
    assert_eq(state->character->gold, 1000);
    assert_false(state->character->owned_weapon_ids.has(5));
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
}

// "mehrfache Bestaetigung ohne doppelte Transaktion": nach der ersten
// erfolgreichen Bestaetigung ist der Verteiler bereits wieder zustaendig --
// ein zweites, "verspaetetes" J fuehrt zu keiner weiteren Transaktion
// (handle_merchant_yes_no() ist nur in MERCHANT_TRADE wirksam, siehe
// Klassendoku).
void TestMerchantConversation::test_repeated_confirmation_key_does_not_duplicate_transaction() {
    Ref<GameStateData> state = _state(12, 1000);
    Ref<NpcKeywordConversation> conversation = _casparius(state);
    conversation->start();
    _type(conversation, "WAFF"_s);
    conversation->handle_merchant_buy_or_sell(true);
    conversation->handle_merchant_item_letter("F"_s);
    conversation->handle_merchant_yes_no(true);
    assert_eq(state->character->gold, 1000 - 104);
    TypedArray<Ref<LocationDialogueStep>> second_lines = conversation->handle_merchant_yes_no(true);
    assert_true(second_lines.is_empty(), "ausserhalb MERCHANT_TRADE wirkungslos"_s);
    assert_eq(state->character->gold, 1000 - 104, "keine zweite Transaktion"_s);
    assert_eq(state->character->owned_weapon_ids.count(5), 1, "kein doppelter Besitzeintrag"_s);
}

// --- Die sechs neuen Staedte (Abweichung Nr. 112) ---

// Z. 2010/2029: der Charisma-Divisor ist 15 in Trisdic/Thorwal und 25 in den
// uebrigen fuenf. Bewegliches Pruefmass: bekaemen alle sieben denselben
// Divisor, waeren beide Preise gleich und der Test rot.
void TestMerchantConversation::test_charisma_divisor_differs_between_cities() {
    Ref<MerchantData> trisdic = MerchantCatalog::get_merchant("trisdic_weaponsmith"_s);
    Ref<MerchantData> gaht = MerchantCatalog::get_merchant("gaht_weaponsmith_01"_s);
    assert_eq(trisdic->charisma_divisor, 15);
    assert_eq(gaht->charisma_divisor, 25);
    Ref<GameStateData> state = _state(18, 5000);
    Ref<MerchantInventoryEntry> entry_trisdic = MerchantCatalog::get_entry("trisdic_weaponsmith"_s, "weapon"_s, 5);
    Ref<MerchantInventoryEntry> entry_gaht = MerchantCatalog::get_entry("gaht_weaponsmith_01"_s, "weapon"_s, 5);
    Int price_trisdic = MerchantPriceService::calculate_buy_price(trisdic, entry_trisdic, state->character)->final_price;
    Int price_gaht = MerchantPriceService::calculate_buy_price(gaht, entry_gaht, state->character)->final_price;
    // INT(13*8*(1-6/15)) = 62 gegen INT(13*8*(1-6/25)) = 79.
    assert_eq(price_trisdic, 62);
    assert_eq(price_gaht, 79);
    assert_true(price_trisdic < price_gaht, "Divisor 15 ist der guenstigere Laden"_s);
}

// Alle sieben Staedte handeln, nicht nur Trisdic: je Stadt ein Kauf- und ein
// Verkaufspreis gegen die Originalformel.
// Der Kaufdivisor bleibt stadteigen, der Verkauf ist seit der G64 ueberall
// gleich -- deshalb pruefen die beiden Zeilen unten Verschiedenes.
void TestMerchantConversation::test_every_city_buys_with_its_own_divisor_and_sells_alike() {
    Dictionary expected_divisors = dict(
        {{"trisdic"_s, 15}, {"worthal"_s, 15}, {"gaht"_s, 25}, {"ackbah"_s, 25}, {"damraskan"_s, 25}, {"muspel"_s, 25}, {"mubrak"_s, 25}});
    Dictionary measured =
        JSON::parse_string(FileAccess::get_file_as_string("res://tests/fixtures/original_price_measurements.json"_s)).to<Dictionary>();
    for (Ref<MerchantData> merchant : MerchantCatalog::get_all_merchants()) {
        Int divisor = to_int(expected_divisors.get(merchant->location_id, -1));
        assert_eq(merchant->charisma_divisor, divisor, "%s"_s % merchant->id);
        TypedArray<Ref<MerchantInventoryEntry>> entries = MerchantCatalog::get_inventory(merchant->id);
        assert_false(entries.is_empty(), "%s hat kein Sortiment"_s % merchant->id);
        Ref<MerchantInventoryEntry> entry = entries[0];
        Ref<GameStateData> state = _state(18, 5000);
        Int buy = MerchantPriceService::calculate_buy_price(merchant, entry, state->character)->final_price;
        Int sell = MerchantPriceService::calculate_sell_price(merchant, entry, state->character)->final_price;
        // Der KAUF behaelt den stadteigenen Divisor und den Bezugswert 12
        // (`twnd`-`twnj` Z. 2029, in beiden Auflagen gleich).
        // Sollwerte: vom Original selbst ausgerechnet (Abweichung Nr. 360).
        Int item = measured["base_prices"_s].to<Array>().find(double(entry->base_price));
        assert_ne(item, -1, "Grundpreis %d ist nicht gemessen"_s % entry->base_price);
        assert_eq(buy, to_int(measured["buy_divisor_%d"_s % divisor][18][item]), "Kaufpreis %s"_s % merchant->id);
        // Der VERKAUF rechnet seit der G64 ueberall mit `(CH-15)/15`
        // (Z. 2010) -- gleicher Preis in allen sieben Staedten, unabhaengig
        // vom Kaufdivisor. Siehe AGENTS.md und Abweichung Nr. 168.
        assert_eq(sell, to_int(measured["sell_divisor_15"_s][18][item]), "Verkaufspreis %s"_s % merchant->id);
    }
}

// Z. 417/418 (`MAGI`/`HELD` in Madraskan) stehen im SELBEN Verteiler wie
// Z. 404 (`RUES`): der Ruestungsmacher beantwortet beides. Genau das ging
// verloren, solange der Handel ein eigenes Gespraech war.
void TestMerchantConversation::test_damraskan_armorer_answers_its_quest_keyword_and_trades() {
    Ref<GameStateData> state = _state(12, 1000);
    Ref<NpcKeywordConversation> conversation = _talk_to("damraskan_armorer_01"_s, state);
    conversation->start();
    TypedArray<String> quest_lines = _type(conversation, "MAGI"_s);
    assert_true(" "_s.join(PackedStringArray(quest_lines)).contains("GISCHE RÜSTUNG"_s), "%s"_s % array({quest_lines}));
    TypedArray<String> trade_lines = _type(conversation, "RUES"_s);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::MERCHANT_TRADE);
    assert_true(" "_s.join(PackedStringArray(trade_lines)).contains("WILLST DU KAUFEN ODER VERKAUFEN? "_s));
}

// Dasselbe fuer Gaht (Z. 416/417 `ELBE`/`THYR`, Elbenbogen) und Mubrak
// (Z. 449 `BLAS`, Blasrohr) -- beide sitzen auf dem Waffenschmied.
void TestMerchantConversation::test_gaht_and_mubrak_weaponsmiths_keep_their_quest_keywords() {
    Ref<GameStateData> gaht_state = _state(12, 1000);
    Ref<NpcKeywordConversation> gaht = _talk_to("gaht_weaponsmith_01"_s, gaht_state);
    gaht->start();
    String gaht_elbe = " "_s.join(PackedStringArray(_type(gaht, "ELBE"_s)));
    assert_true(gaht_elbe.contains("WER HAT DICH ZU"_s), gaht_elbe);
    String gaht_waff = " "_s.join(PackedStringArray(_type(gaht, "WAFF"_s)));
    assert_true(gaht_waff.contains("WILLST DU KAUFEN ODER VERKAUFEN? "_s), gaht_waff);
    Ref<GameStateData> mubrak_state = _state(12, 1000);
    Ref<NpcKeywordConversation> mubrak = _talk_to("mubrak_weaponsmith_01"_s, mubrak_state);
    mubrak->start();
    String mubrak_blas = " "_s.join(PackedStringArray(_type(mubrak, "BLAS"_s)));
    assert_true(mubrak_blas.contains("ABER DAS IST"_s), mubrak_blas);
    // Z. 2200-2230 endet auf GOSUB9000 (Preisfrage) -- erst die Antwort gibt
    // den Verteiler wieder frei.
    assert_eq(mubrak->state->mode, NpcKeywordConversationState::Mode::COST_CONFIRM);
    mubrak->handle_yes_no(false);
    String mubrak_waff = " "_s.join(PackedStringArray(_type(mubrak, "WAFF"_s)));
    assert_true(mubrak_waff.contains("WILLST DU KAUFEN ODER VERKAUFEN? "_s), mubrak_waff);
}

// Ein NPC ohne `merchant_id` bekommt keinen Handelszweig: `RUES` faellt bei
// ihm auf Z. 440 zurueck. Bewegliches Pruefmass -- ohne den Gegenfall
// bewiese der Handelstest nur, dass die Methode aufrufbar ist.
void TestMerchantConversation::test_a_non_merchant_npc_has_no_trade_branch() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = make<NpcKeywordConversation>(
        "trisdic_druid_01"_s, "trisdic"_s, "TEST"_s, state->character, state, array_of<String>({"DER DRUIDE"_s}), false);
    conversation->self_introduction_chance = 0.0;
    conversation->start();
    assert_true(conversation->merchant_conversation == nullptr);
    TypedArray<String> lines = _type(conversation, "RUES"_s);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("DAZU KANN ICH DIR NICHTS SAGEN."_s), "%s"_s % array({lines}));
}

// --- Abweichung Nr. 268: die Leerzeile hinter der Katalogkopfzeile ---

// Wie `_texts()`, aber die Leerzeilen bleiben sichtbar: eine LINE wird zu
// ihrem Text, ein BLANK zu "" -- sonst faellt genau der Schritt heraus, um
// den es hier geht.
TypedArray<String> TestMerchantConversation::_texts_with_blanks(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            out.append(step->text);
        } else if (step->kind == LocationDialogueStep::Kind::BLANK) {
            out.append(""_s);
        }
    }
    return out;
}

// `2020 PRINT"ICH BIETE AN:{13}":SYS5681:FORI=1TO8:IFI=6THENI=7`
// `2021 SYS5681:PRINTCHR$(65+I)" "W$(I+18);:NEXT:...`
//
// Z. 2020 schliesst die Kopfzeile mit einem `SYS5681` ab, der
// Schleifenrumpf Z. 2021 beginnt mit einem ZWEITEN -- dazwischen bleibt
// eine Zeile leer. Der Waffenschmied (Z. 2050/2051) ist zeichengleich.
// Am 2026-09-06 in Trisdic aus dem C64-Bildschirmspeicher gelesen, in
// beiden Katalogen.
void TestMerchantConversation::test_the_catalogue_header_is_followed_by_a_blank_line() {
    for (TypedArray<String> entry : array_of<TypedArray<String>>(
             {array_of<String>({"Waffenschmied"_s, "trisdic_weaponsmith"_s, "WAFF"_s, "B MESSER"_s}),
              array_of<String>({"Rüstungsmacher"_s, "trisdic_armorer"_s, "RUES"_s, "B WAFFENROCK"_s})})) {
        Ref<NpcKeywordConversation> conversation = _talk_to(entry[1], _state());
        conversation->start();
        _type(conversation, entry[2]);
        TypedArray<String> lines = _texts_with_blanks(conversation->handle_merchant_buy_or_sell(true));
        Int header = lines.find("ICH BIETE AN:"_s);
        assert_true(header >= 0, "%s: die Kopfzeile fehlt: %s"_s % array({entry[0], lines}));
        if (header < 0) {
            continue;
        }
        assert_eq(
            lines[header + 1], ""_s,
            "%s: hinter der Kopfzeile gehoert eine Leerzeile (Z. 2020 + Z. 2021): %s"_s % array({entry[0], lines}));
        assert_eq(lines[header + 2], entry[3], "%s: danach kommt die erste Ware: %s"_s % array({entry[0], lines}));
    }
}

// Bewegliches Gegenstueck: zwischen den Waren steht KEINE Leerzeile -- der
// Schleifenrumpf druckt je Durchlauf genau einen Umbruch. Ohne diesen Test
// waere der obige auch dann gruen, wenn vor jeder Zeile umgebrochen wuerde.
void TestMerchantConversation::test_the_catalogue_items_follow_each_other_without_blanks() {
    Ref<NpcKeywordConversation> conversation = _talk_to("trisdic_armorer"_s, _state());
    conversation->start();
    _type(conversation, "RUES"_s);
    TypedArray<String> lines = _texts_with_blanks(conversation->handle_merchant_buy_or_sell(true));
    Int first = lines.find("B WAFFENROCK"_s);
    assert_true(first >= 0, "die erste Ware fehlt: %s"_s % array({lines}));
    if (first < 0) {
        return;
    }
    // Der Ruestungsmacher hat sieben Waren und KEINEN Seitenumbruch
    // (Z. 2020 zaehlt nur bis 8) -- die sieben Zeilen stehen am Stueck.
    for (Int offset = 0; offset < 7; ++offset) {
        assert_ne(lines[first + offset], ""_s, "zwischen den Waren gehoert keine Leerzeile: %s"_s % array({lines}));
    }
}

// --- Abweichung Nr. 269: der Katalog hat eigene Warennamen ---

// Der Haendlerkatalog liest `W$` aus `ddd.twnd.prg` Z. 50000-50003, NICHT
// die Inventarliste aus `ddd.twna.prg` Z. 594/595. Zwei Namen sind dort
// ausgeschrieben, hier abgekuerzt -- weil die Katalogzeile
// "<Buchstabe> <Name>" 16 Zeichen belegen darf und die Inventurspalte nur
// 15 (`twna` Z. 567). Am 2026-09-06 in Trisdic am Bildschirm belegt
// ("I BASTARDSCHWERT" und "E SCHUPPENPANZER", je genau 16 Zeichen).
void TestMerchantConversation::test_the_catalogue_writes_the_long_names() {
    for (TypedArray<String> entry : array_of<TypedArray<String>>(
             {array_of<String>({"trisdic_weaponsmith"_s, "WAFF"_s, "I BASTARDSCHWERT"_s, "BASTARDSCHW."_s}),
              array_of<String>({"trisdic_armorer"_s, "RUES"_s, "E SCHUPPENPANZER"_s, "SCHUPPENPANZ."_s})})) {
        Ref<NpcKeywordConversation> conversation = _talk_to(entry[0], _state());
        conversation->start();
        _type(conversation, entry[1]);
        TypedArray<String> lines = _texts(conversation->handle_merchant_buy_or_sell(true));
        assert_contains(lines, entry[2]);
        for (String line : lines) {
            assert_false(line.contains(entry[3]), "der Katalog darf die Inventurabkuerzung nicht zeigen: %s"_s % array({lines}));
        }
        // Die Katalogzeile fuellt das Textfenster genau aus.
        assert_eq(entry[2].length(), IngameScreen::MESSAGE_LOG_LINE_WIDTH);
    }
}

// Bewegliches Gegenstueck: das INVENTAR behaelt seine Abkuerzung. Ohne das
// waere der Test oben auch dann gruen, wenn einfach beide Tabellen auf den
// langen Namen umgestellt worden waeren -- und die Inventurspalte liefe
// ueber (Abweichung Nr. 47).
void TestMerchantConversation::test_the_inventory_keeps_the_short_names() {
    assert_eq(EquipmentCatalog::get_weapon(8)->item_name, "BASTARDSCHW."_s);
    assert_eq(EquipmentCatalog::get_armor(4)->item_name, "SCHUPPENPANZ."_s);
}

// --- Abweichung Nr. 270: die Leerzeile HINTER dem Seitenumbruch ---

// Der Warenkatalog des Waffenschmieds ist eine der zwoelf Stellen des
// Originals, an denen hinter einem `GOSUB960` wirklich eine Leerzeile
// steht -- sieben der zwoelf, weil sieben Staedte dieselbe Zeile tragen.
//
//     2051 SYS5681:PRINTCHR$(65+I)" "W$(I+18);:...:GOSUB960
//     2052 NEXT
//
// `NEXT` springt in den Schleifenrumpf Z. 2051 zurueck, und der beginnt
// mit einem EIGENEN `SYS5681`. Genau wie bei Nr. 268 eine Zeile hoeher.
// Am 2026-09-06 in Trisdic aus dem Bildschirmspeicher gelesen: zwischen
// "G MORGENSTERN" und "H KAMPFSTAB" stehen ZWEI Leerzeilen -- die
// Wartezeile des Umbruchs und diese hier.
void TestMerchantConversation::test_a_catalogue_page_break_is_followed_by_a_blank_line() {
    Ref<NpcKeywordConversation> conversation = _talk_to("trisdic_weaponsmith"_s, _state());
    conversation->start();
    _type(conversation, "WAFF"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_merchant_buy_or_sell(true);
    Int waits = 0;
    for (Int index = 0, index_end = steps.size(); index < index_end; ++index) {
        if (steps[index]->kind != LocationDialogueStep::Kind::WAIT) {
            continue;
        }
        waits += 1;
        assert_true(index + 1 < steps.size(), "hinter dem Umbruch fehlt jeder Schritt"_s);
        assert_eq(
            steps[index + 1]->kind, LocationDialogueStep::Kind::BLANK,
            "hinter dem Katalogumbruch gehoert eine Leerzeile (Z. 2051 + Z. 2052)"_s);
    }
    // Z. 2050 zaehlt bis 11 und bricht hinter der 6. und der 10. Ware um.
    assert_eq(waits, 2, "der Waffenkatalog hat genau zwei Seitenumbrueche"_s);
}

// Bewegliches Gegenstueck: GENAU eine Leerzeile, nicht zwei. Ohne das waere
// der Test oben auch dann gruen, wenn der Ortscontroller seine alte
// bedingungslose Leerzeile behielte und der Katalog die zweite dazusetzte.
void TestMerchantConversation::test_a_catalogue_page_break_is_followed_by_exactly_one_blank_line() {
    Ref<NpcKeywordConversation> conversation = _talk_to("trisdic_weaponsmith"_s, _state());
    conversation->start();
    _type(conversation, "WAFF"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_merchant_buy_or_sell(true);
    for (Int index = 0, index_end = steps.size(); index < index_end; ++index) {
        if (steps[index]->kind != LocationDialogueStep::Kind::WAIT) {
            continue;
        }
        assert_true(index + 2 < steps.size(), "hinter dem Umbruch fehlen Schritte"_s);
        assert_eq(
            steps[index + 2]->kind, LocationDialogueStep::Kind::LINE,
            "nach der einen Leerzeile kommt die naechste Ware, keine zweite Leerzeile"_s);
    }
}

// Und die Gegenprobe des Originals: der Ruestungsmacher hat gar keinen
// Seitenumbruch (Z. 2020 zaehlt nur bis 8) -- dort darf auch keine
// Leerzeile mitten im Katalog stehen. Ein Bau, der die Leerzeile an den
// Tastendruck haengt statt an die Schrittliste, faellt hier nicht durch;
// einer, der sie an JEDE Warenzeile haengt, schon.
void TestMerchantConversation::test_the_armorer_catalogue_has_no_page_break_at_all() {
    Ref<NpcKeywordConversation> conversation = _talk_to("trisdic_armorer"_s, _state());
    conversation->start();
    _type(conversation, "RUES"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_merchant_buy_or_sell(true);
    for (Ref<LocationDialogueStep> step : steps) {
        assert_ne(step->kind, LocationDialogueStep::Kind::WAIT, "der Ruestungskatalog kennt keinen Seitenumbruch"_s);
    }
}

static const ClassBinder<TestMerchantConversation> binder_TestMerchantConversation(
    "TestMerchantConversation", "res://tests/test_merchant_conversation.gd", [](ClassInfo& c) {
        c.test("test_start_shows_greeting_with_role", &TestMerchantConversation::test_start_shows_greeting_with_role);
        c.test("test_talking_to_gundolf_shows_armorer_role", &TestMerchantConversation::test_talking_to_gundolf_shows_armorer_role);
        c.test(
            "test_correct_keyword_leads_to_buy_or_sell_prompt",
            &TestMerchantConversation::test_correct_keyword_leads_to_buy_or_sell_prompt);
        c.test(
            "test_wrong_keyword_shows_default_response_and_stays_awaiting_keyword",
            &TestMerchantConversation::test_wrong_keyword_shows_default_response_and_stays_awaiting_keyword);
        c.test("test_gold_is_answered_like_every_other_role", &TestMerchantConversation::test_gold_is_answered_like_every_other_role);
        c.test(
            "test_name_still_answers_beside_the_trade_branch", &TestMerchantConversation::test_name_still_answers_beside_the_trade_branch);
        c.test(
            "test_armor_keyword_does_not_work_on_weaponsmith", &TestMerchantConversation::test_armor_keyword_does_not_work_on_weaponsmith);
        c.test("test_farewell_keyword_ends_conversation", &TestMerchantConversation::test_farewell_keyword_ends_conversation);
        c.test("test_empty_enter_is_farewell", &TestMerchantConversation::test_empty_enter_is_farewell);
        c.test(
            "test_buy_flow_lists_all_offered_items_regardless_of_ownership",
            &TestMerchantConversation::test_buy_flow_lists_all_offered_items_regardless_of_ownership);
        c.test(
            "test_buy_success_full_flow_grants_item_and_deducts_gold",
            &TestMerchantConversation::test_buy_success_full_flow_grants_item_and_deducts_gold);
        c.test(
            "test_after_a_purchase_the_distributor_answers_again",
            &TestMerchantConversation::test_after_a_purchase_the_distributor_answers_again);
        c.test(
            "test_buy_with_insufficient_gold_reports_message_without_side_effects",
            &TestMerchantConversation::test_buy_with_insufficient_gold_reports_message_without_side_effects);
        c.test("test_buy_already_owned_item_shows_hast_du_doch", &TestMerchantConversation::test_buy_already_owned_item_shows_hast_du_doch);
        c.test(
            "test_buy_invalid_letter_returns_to_keyword_state_without_reasking",
            &TestMerchantConversation::test_buy_invalid_letter_returns_to_keyword_state_without_reasking);
        c.test(
            "test_an_invalid_letter_echoes_a_blank_not_the_key",
            &TestMerchantConversation::test_an_invalid_letter_echoes_a_blank_not_the_key);
        c.test("test_a_non_letter_key_ends_the_selection_too", &TestMerchantConversation::test_a_non_letter_key_ends_the_selection_too);
        c.test("test_sell_flow_has_no_item_list", &TestMerchantConversation::test_sell_flow_has_no_item_list);
        c.test("test_sell_non_equipped_item_success", &TestMerchantConversation::test_sell_non_equipped_item_success);
        c.test(
            "test_sell_equipped_item_falls_back_to_base_equipment",
            &TestMerchantConversation::test_sell_equipped_item_falls_back_to_base_equipment);
        c.test("test_sell_not_owned_shows_hast_du_nicht", &TestMerchantConversation::test_sell_not_owned_shows_hast_du_nicht);
        c.test("test_sell_near_gold_cap_respects_cap", &TestMerchantConversation::test_sell_near_gold_cap_respects_cap);
        c.test("test_declining_confirmation_does_not_transact", &TestMerchantConversation::test_declining_confirmation_does_not_transact);
        c.test(
            "test_repeated_confirmation_key_does_not_duplicate_transaction",
            &TestMerchantConversation::test_repeated_confirmation_key_does_not_duplicate_transaction);
        c.test("test_charisma_divisor_differs_between_cities", &TestMerchantConversation::test_charisma_divisor_differs_between_cities);
        c.test(
            "test_every_city_buys_with_its_own_divisor_and_sells_alike",
            &TestMerchantConversation::test_every_city_buys_with_its_own_divisor_and_sells_alike);
        c.test(
            "test_damraskan_armorer_answers_its_quest_keyword_and_trades",
            &TestMerchantConversation::test_damraskan_armorer_answers_its_quest_keyword_and_trades);
        c.test(
            "test_gaht_and_mubrak_weaponsmiths_keep_their_quest_keywords",
            &TestMerchantConversation::test_gaht_and_mubrak_weaponsmiths_keep_their_quest_keywords);
        c.test("test_a_non_merchant_npc_has_no_trade_branch", &TestMerchantConversation::test_a_non_merchant_npc_has_no_trade_branch);
        c.test(
            "test_the_catalogue_header_is_followed_by_a_blank_line",
            &TestMerchantConversation::test_the_catalogue_header_is_followed_by_a_blank_line);
        c.test(
            "test_the_catalogue_items_follow_each_other_without_blanks",
            &TestMerchantConversation::test_the_catalogue_items_follow_each_other_without_blanks);
        c.test("test_the_catalogue_writes_the_long_names", &TestMerchantConversation::test_the_catalogue_writes_the_long_names);
        c.test("test_the_inventory_keeps_the_short_names", &TestMerchantConversation::test_the_inventory_keeps_the_short_names);
        c.test(
            "test_a_catalogue_page_break_is_followed_by_a_blank_line",
            &TestMerchantConversation::test_a_catalogue_page_break_is_followed_by_a_blank_line);
        c.test(
            "test_a_catalogue_page_break_is_followed_by_exactly_one_blank_line",
            &TestMerchantConversation::test_a_catalogue_page_break_is_followed_by_exactly_one_blank_line);
        c.test(
            "test_the_armorer_catalogue_has_no_page_break_at_all",
            &TestMerchantConversation::test_the_armorer_catalogue_has_no_page_break_at_all);
    });

}  // namespace ddd
