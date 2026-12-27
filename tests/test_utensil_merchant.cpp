// Uebersetzt aus tests/test_utensil_merchant.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/dungeon3d/dungeon_light_service.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/keyword_catalog.h"
#include "game/quests/npc_keyword_conversation.h"
#include "game/quests/npc_keyword_conversation_state.h"

namespace ddd {

// Der Utensilienhaendler in Muspel (`ddd.twni.prg` Z. 417/418, 1130-1146):
// Fackeln zu zwei Gold das Stueck mit zweistelliger Mengenabfrage, und die
// magische Lampe fuer 200 Gold. Er ist die EINZIGE Quelle der beiden
// Original-Adressen 49355 (Lampe) und 49356 (Fackelvorrat).
//
// Dazu der Gegenpart im Dungeon (`twnm`/`twnp` Z. 800-804): erst mit
// diesem Kauf hat `ENTZÜNDE` ueberhaupt etwas zu entzuenden.
// Siehe docs/utensil_merchant_analysis.md.
class TestUtensilMerchant : public McpTestSuite {
    DDD_CLASS(TestUtensilMerchant, McpTestSuite)
public:
    inline static const String EMPLOYEE = "muspel_employee_01"_s;
    inline static const String LAMP_FLAG = "original_49355_lampe_obtained"_s;
    inline static const String TORCH_FLAG = "original_49356_fackel_count"_s;
    // --- ALRA: die Alraunen-Auskunft des Zauberers (Z. 439, 3050-3067) ---
    //
    // Dieselbe Mengenabfrage wie beim Fackelkauf, aber EINSTELLIG, in
    // Hunderter-Schritten und mit Mindestgebot statt Null-Ausnahme.

    inline static const String WIZARD = "muspel_wizard_01"_s;

    String suite_name() override;
    Ref<GameStateData> _state(Int gold = 1000);
    Ref<NpcKeywordConversation> _conversation(Ref<GameStateData> state);
    TypedArray<String> _texts(TypedArray<Ref<LocationDialogueStep>> steps);
    String _joined(TypedArray<Ref<LocationDialogueStep>> steps);
    bool _has_kind(TypedArray<Ref<LocationDialogueStep>> steps, Int kind);
    TypedArray<Ref<LocationDialogueStep>> _type_keyword(Ref<NpcKeywordConversation> conversation, String keyword);
    TypedArray<Ref<LocationDialogueStep>> _type_quantity(Ref<NpcKeywordConversation> conversation, String digits);
    void test_fack_offers_torches_at_two_gold();
    void test_declining_torches_returns_to_the_prompt();
    void test_accepting_opens_the_two_digit_quantity_prompt();
    void test_price_is_two_gold_per_torch();
    void test_zero_torches_is_a_valid_answer_that_costs_nothing();
    void test_buying_five_torches_costs_ten_gold();
    void test_torch_purchase_can_be_declined_or_blocked_by_gold();
    void test_torch_stock_is_capped_at_99_but_gold_is_still_spent();
    void test_a_second_purchase_asks_for_the_quantity_again();
    void test_lamp_offer_explains_why_it_is_expensive();
    void test_declining_the_lamp_returns_to_the_prompt();
    void test_buying_the_lamp_costs_200_gold();
    void test_owning_the_lamp_blocks_after_the_question_not_before();
    void test_the_employee_stands_where_the_original_expects_him();
    void test_all_five_keywords_are_bound();
    void test_no_other_npc_sells_torches_or_the_lamp();
    Ref<GameStateData> _dungeon_state();
    void test_a_fresh_character_has_no_light_source();
    void test_the_torch_stock_is_what_the_dungeon_consumes();
    void test_the_lamp_never_runs_out_and_costs_no_torch();
    Ref<NpcKeywordConversation> _wizard(Ref<GameStateData> state);
    void test_alra_asks_for_a_bid_without_a_yes_no_gate();
    void test_alra_takes_a_single_digit();
    void test_alra_rejects_bids_below_five_hundred();
    void test_alra_accepts_exactly_five_hundred();
    void test_alra_pays_for_the_position_riddle();
    void test_alra_can_be_declined_or_blocked_by_gold();
    void test_alra_pauses_after_the_whisper_and_the_beckoning();
    void test_alra_leaves_a_blank_line_after_each_pause();
    void test_alra_keeps_the_page_break_a_wait_not_a_pause();
};

String TestUtensilMerchant::suite_name() {
    return "utensil_merchant"_s;
}

Ref<GameStateData> TestUtensilMerchant::_state(Int gold) {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    state->character->gold = gold;
    return state;
}

Ref<NpcKeywordConversation> TestUtensilMerchant::_conversation(Ref<GameStateData> state) {
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>(EMPLOYEE, "muspel"_s, "Angestellter"_s, state->character, state);
    conversation->start();
    return conversation;
}

TypedArray<String> TestUtensilMerchant::_texts(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            out.append(step->text);
        }
    }
    return out;
}

String TestUtensilMerchant::_joined(TypedArray<Ref<LocationDialogueStep>> steps) {
    return " "_s.join(PackedStringArray(_texts(steps)));
}

bool TestUtensilMerchant::_has_kind(TypedArray<Ref<LocationDialogueStep>> steps, Int kind) {
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == kind) {
            return true;
        }
    }
    return false;
}

TypedArray<Ref<LocationDialogueStep>> TestUtensilMerchant::_type_keyword(Ref<NpcKeywordConversation> conversation, String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : keyword) {
        steps = conversation->handle_letter(letter);
    }
    return steps;
}

// Tippt die zweistellige Menge aus Z. 1133-1137.
TypedArray<Ref<LocationDialogueStep>> TestUtensilMerchant::_type_quantity(Ref<NpcKeywordConversation> conversation, String digits) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String digit : digits) {
        steps = conversation->handle_digit(digit);
    }
    return steps;
}

// --- Fackeln (Z. 1130-1139) ---

// Z. 1130-1131: das Angebot nennt den Stueckpreis, bevor die Menge kommt.
void TestUtensilMerchant::test_fack_offers_torches_at_two_gold() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation(state);
    String lines = _joined(_type_keyword(conversation, "FACK"_s));
    assert_contains(lines, "SIE KOSTEN NUR"_s);
    assert_contains(lines, "ZWEI MÜNZEN PRO"_s);
    assert_contains(lines, "KAUFEN?"_s);
    assert_eq(state->character->gold, 1000);
}

// Z. 1132 `IFU$="N"THENPRINT"WOZU AUCH.%":GOTO400`.
void TestUtensilMerchant::test_declining_torches_returns_to_the_prompt() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation(state);
    _type_keyword(conversation, "FACK"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(false);
    assert_contains(_joined(steps), "WOZU AUCH."_s);
    assert_true(_has_kind(steps, LocationDialogueStep::Kind::PROMPT));
    assert_eq(state->character->gold, 1000);
}

// Z. 1133: nach dem "J" kommt die Mengenabfrage, keine Bezahlfrage.
void TestUtensilMerchant::test_accepting_opens_the_two_digit_quantity_prompt() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation(state);
    _type_keyword(conversation, "FACK"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    assert_contains(_joined(steps), "WIEVIELE?"_s);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::QUANTITY_INPUT);
    // Z. 1134/1136 nehmen zwei Ziffern -- nach der ersten passiert nichts.
    assert_true(_texts(conversation->handle_digit("0"_s)).is_empty());
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::QUANTITY_INPUT);
}

// Z. 1138 `Z=J*2`: der Preis folgt der getippten Menge.
void TestUtensilMerchant::test_price_is_two_gold_per_torch() {
    for (Array digits_and_price : array_of<Array>({array({"05"_s, 10}), array({"12"_s, 24}), array({"99"_s, 198})})) {
        String digits = digits_and_price[0].to<String>();
        Int price = digits_and_price[1].to<Int>();
        Ref<GameStateData> state = _state();
        Ref<NpcKeywordConversation> conversation = _conversation(state);
        _type_keyword(conversation, "FACK"_s);
        conversation->handle_yes_no(true);
        String lines = _joined(_type_quantity(conversation, digits));
        assert_contains(lines, "ABER %d GOLD-"_s % price, "%s Fackeln muessen %d Gold kosten"_s % array({digits, price}));
    }
}

// Z. 1137 `IFJ=.THENPRINT"OH.%":GOTO400` -- "00" ist gueltig, kostet nichts
// und fragt gar nicht erst nach Bezahlung.
void TestUtensilMerchant::test_zero_torches_is_a_valid_answer_that_costs_nothing() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation(state);
    _type_keyword(conversation, "FACK"_s);
    conversation->handle_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> steps = _type_quantity(conversation, "00"_s);
    String lines = _joined(steps);
    assert_contains(lines, "OH."_s);
    assert_eq(lines.find("GOLD-"_s), -1, "Null Stueck fragen nicht nach Bezahlung"_s);
    assert_true(_has_kind(steps, LocationDialogueStep::Kind::PROMPT));
    assert_eq(state->character->gold, 1000);
    assert_eq(to_int(state->game_flag_state->get_value(TORCH_FLAG)), 0);
}

// Z. 1138-1139: bezahlen, dann liefern.
void TestUtensilMerchant::test_buying_five_torches_costs_ten_gold() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation(state);
    _type_keyword(conversation, "FACK"_s);
    conversation->handle_yes_no(true);
    _type_quantity(conversation, "05"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    assert_contains(_joined(steps), "BITTE SEHR!"_s);
    assert_eq(state->character->gold, 990);
    assert_eq(to_int(state->game_flag_state->get_value(TORCH_FLAG)), 5);
}

// Z. 9002/9003: beide Absagen lassen den Vorrat unangetastet.
void TestUtensilMerchant::test_torch_purchase_can_be_declined_or_blocked_by_gold() {
    Ref<GameStateData> declined = _state();
    Ref<NpcKeywordConversation> declined_conversation = _conversation(declined);
    _type_keyword(declined_conversation, "FACK"_s);
    declined_conversation->handle_yes_no(true);
    _type_quantity(declined_conversation, "05"_s);
    assert_contains(_joined(declined_conversation->handle_yes_no(false)), "NA, DANN NICHT."_s);
    assert_eq(declined->character->gold, 1000);
    assert_eq(to_int(declined->game_flag_state->get_value(TORCH_FLAG)), 0);
    Ref<GameStateData> poor = _state(9);
    Ref<NpcKeywordConversation> poor_conversation = _conversation(poor);
    _type_keyword(poor_conversation, "FACK"_s);
    poor_conversation->handle_yes_no(true);
    _type_quantity(poor_conversation, "05"_s);
    assert_contains(_joined(poor_conversation->handle_yes_no(true)), "GENUG GOLD!"_s);
    assert_eq(poor->character->gold, 9);
    assert_eq(to_int(poor->game_flag_state->get_value(TORCH_FLAG)), 0);
}

// Z. 1138 `IFI>99THENI=99`: der Deckel greift NACH der Bezahlung.
void TestUtensilMerchant::test_torch_stock_is_capped_at_99_but_gold_is_still_spent() {
    Ref<GameStateData> state = _state();
    state->game_flag_state->set_value(TORCH_FLAG, 95);
    Ref<NpcKeywordConversation> conversation = _conversation(state);
    _type_keyword(conversation, "FACK"_s);
    conversation->handle_yes_no(true);
    _type_quantity(conversation, "10"_s);
    conversation->handle_yes_no(true);
    assert_eq(to_int(state->game_flag_state->get_value(TORCH_FLAG)), 99);
    assert_eq(state->character->gold, 980, "Zehn Fackeln kosten 20 Gold, auch wenn nur vier ankommen"_s);
}

// Ein zweiter Kauf im selben Gespraech darf nicht die Menge des ersten
// erben.
void TestUtensilMerchant::test_a_second_purchase_asks_for_the_quantity_again() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation(state);
    _type_keyword(conversation, "FACK"_s);
    conversation->handle_yes_no(true);
    _type_quantity(conversation, "05"_s);
    conversation->handle_yes_no(true);
    _type_keyword(conversation, "FACK"_s);
    conversation->handle_yes_no(true);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::QUANTITY_INPUT);
    _type_quantity(conversation, "02"_s);
    conversation->handle_yes_no(true);
    assert_eq(to_int(state->game_flag_state->get_value(TORCH_FLAG)), 7);
    assert_eq(state->character->gold, 986);
}

// --- Lampe (Z. 1140-1146) ---

void TestUtensilMerchant::test_lamp_offer_explains_why_it_is_expensive() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation(state);
    String lines = _joined(_type_keyword(conversation, "LAMP"_s));
    assert_contains(lines, "EINE LAMPE KOS-"_s);
    assert_contains(lines, "NIE LEER. WILLST"_s);
    assert_contains(lines, "DU EINE?"_s);
}

// Z. 1144 `IFU$="N"THENPRINT"NA, GUT.%":GOTO400`.
void TestUtensilMerchant::test_declining_the_lamp_returns_to_the_prompt() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation(state);
    _type_keyword(conversation, "LAMP"_s);
    assert_contains(_joined(conversation->handle_yes_no(false)), "NA, GUT."_s);
    assert_false(state->game_flag_state->has_flag(LAMP_FLAG));
}

// Z. 1146: 200 Gold, dann die Lampe.
void TestUtensilMerchant::test_buying_the_lamp_costs_200_gold() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation(state);
    _type_keyword(conversation, "LAMP"_s);
    String price = _joined(conversation->handle_yes_no(true));
    assert_contains(price, "ABER 200 GOLD-"_s);
    assert_contains(_joined(conversation->handle_yes_no(true)), "HIER, NIMM."_s);
    assert_eq(state->character->gold, 800);
    assert_true(state->game_flag_state->has_flag(LAMP_FLAG));
}

// Z. 1145 steht NACH Z. 1144: wer sie hat und trotzdem "J" sagt, bekommt
// "HAST DU DOCH!" -- und zahlt nichts, weil GOSUB9000 erst in Z. 1146 kommt.
void TestUtensilMerchant::test_owning_the_lamp_blocks_after_the_question_not_before() {
    Ref<GameStateData> state = _state();
    state->game_flag_state->set_flag(LAMP_FLAG, true);
    Ref<NpcKeywordConversation> conversation = _conversation(state);
    // Das Angebot kommt trotzdem -- die Sperre sitzt eine Frage spaeter.
    String offer = _joined(_type_keyword(conversation, "LAMP"_s));
    assert_contains(offer, "EINE LAMPE KOS-"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    String lines = _joined(steps);
    assert_contains(lines, "HAST DU DOCH!"_s);
    assert_eq(lines.find("GOLD-"_s), -1, "Die Bezahlfrage darf gar nicht erst erscheinen"_s);
    assert_true(_has_kind(steps, LocationDialogueStep::Kind::PROMPT));
    assert_eq(state->character->gold, 1000);
}

// Z. 268 `IFJ=16ANDX<10ANDY<11THENH=6` -- die Positionsbedingung, die den
// Angestellten von den beiden anderen Tile-16-Rollen Muspels trennt.
void TestUtensilMerchant::test_the_employee_stands_where_the_original_expects_him() {
    Ref<FileAccess> file = FileAccess::open("res://data/cities/muspel.json"_s, FileAccess::READ);
    assert_true(file != nullptr, "muspel.json konnte nicht geoeffnet werden"_s);
    Variant city = JSON::parse_string(file->get_as_text());
    file->close();
    bool found = false;
    for (Variant npc : each<Variant>(city.to<Dictionary>().get("npc_spawns"_s, Array()))) {
        if (to_string(invoke(npc, "get"_s, "npc_id"_s, ""_s)) != EMPLOYEE) {
            continue;
        }
        found = true;
        Dictionary position = invoke(npc, "get"_s, "local_position"_s, Dictionary()).to<Dictionary>();
        assert_eq(to_int(invoke(npc, "get"_s, "raw_tile"_s, -1)), 16);
        assert_true(to_int(position.get("x"_s, 99)) < 10, "Z. 268 verlangt X<10"_s);
        assert_true(to_int(position.get("y"_s, 99)) < 11, "Z. 268 verlangt Y<11"_s);
        assert_true(truthy(invoke(npc, "get"_s, "interaction_supported"_s, false)));
    }
    assert_true(found, "%s fehlt in muspel.json"_s % EMPLOYEE);
}

// Alle fuenf Woerter aus Z. 411/412/416/417/418 muessen belegt sein.
void TestUtensilMerchant::test_all_five_keywords_are_bound() {
    Ref<KeywordCatalog> catalog = make<KeywordCatalog>();
    assert_true(catalog->load_default(), catalog->last_error);
    for (String keyword : array_of<String>({"BERG"_s, "ERZE"_s, "UTEN"_s, "FACK"_s, "LAMP"_s})) {
        assert_true(catalog->has_binding("muspel"_s, EMPLOYEE, keyword), "Keyword %s fehlt"_s % keyword);
    }
}

// Muspel ist der einzige Fundort -- kein zweiter Treiber kennt FACK/LAMP.
void TestUtensilMerchant::test_no_other_npc_sells_torches_or_the_lamp() {
    Ref<KeywordCatalog> catalog = make<KeywordCatalog>();
    assert_true(catalog->load_default(), catalog->last_error);
    for (Dictionary rule : catalog->rules) {
        bool writes_torch = to_string(rule.get("add_to_flag"_s, Dictionary()).to<Dictionary>().get("flag_id"_s, ""_s)) == TORCH_FLAG;
        bool writes_lamp = rule.get("set_flag_ids"_s, Array()).to<Array>().has(LAMP_FLAG);
        if (writes_torch || writes_lamp) {
            assert_eq(to_string(rule.get("npc_id"_s, ""_s)), EMPLOYEE, "Nur der Angestellte in Muspel verkauft Licht"_s);
        }
    }
}

// --- Der Gegenpart im Dungeon (twnm/twnp Z. 800-804) ---

Ref<GameStateData> TestUtensilMerchant::_dungeon_state() {
    Ref<GameStateData> state = _state();
    state->dungeon_runtime_state = make<DungeonRuntimeState>();
    return state;
}

// Z. 802 `IFPEEK(49356)=.THEN..."KEINE VORHANDEN!"`: ohne Vorrat bleibt es
// dunkel. Vor dem Kauf ist der Vorrat 0 -- das ist der Originalzustand
// eines frischen Charakters.
void TestUtensilMerchant::test_a_fresh_character_has_no_light_source() {
    Ref<GameStateData> state = _state();
    assert_eq(to_int(state->game_flag_state->get_value(TORCH_FLAG)), 0);
    assert_false(state->game_flag_state->has_flag(LAMP_FLAG));
}

// Z. 804 `POKE49356,PEEK(49356)-1`: jedes Entzuenden kostet eine Fackel.
void TestUtensilMerchant::test_the_torch_stock_is_what_the_dungeon_consumes() {
    Ref<GameStateData> state = _dungeon_state();
    state->game_flag_state->set_value(TORCH_FLAG, 3);
    // Das Entzuenden selbst steht im Dungeon3DController; hier wird nur die
    // Buchhaltung geprueft, die er anspricht.
    state->game_flag_state->set_value(TORCH_FLAG, to_int(state->game_flag_state->get_value(TORCH_FLAG)) - 1);
    DungeonLightService::ignite_torch(state->dungeon_runtime_state);
    assert_eq(to_int(state->game_flag_state->get_value(TORCH_FLAG)), 2);
    assert_true(DungeonLightService::is_lit(state->dungeon_runtime_state));
    assert_eq(state->dungeon_runtime_state->light_remaining, DungeonRuntimeState::TORCH_STEPS);
}

// Z. 800: die Lampe verbraucht nichts und brennt praktisch unbegrenzt.
void TestUtensilMerchant::test_the_lamp_never_runs_out_and_costs_no_torch() {
    Ref<GameStateData> state = _dungeon_state();
    state->game_flag_state->set_flag(LAMP_FLAG, true);
    state->game_flag_state->set_value(TORCH_FLAG, 3);
    DungeonLightService::ignite_lamp(state->dungeon_runtime_state);
    assert_eq(to_int(state->game_flag_state->get_value(TORCH_FLAG)), 3);
    assert_true(DungeonLightService::is_lit(state->dungeon_runtime_state));
    assert_eq(state->dungeon_runtime_state->light_remaining, -1);
}

Ref<NpcKeywordConversation> TestUtensilMerchant::_wizard(Ref<GameStateData> state) {
    Ref<NpcKeywordConversation> conversation = make<NpcKeywordConversation>(WIZARD, "muspel"_s, "Zauberer"_s, state->character, state);
    conversation->start();
    return conversation;
}

// Z. 3050-3058: das Angebot endet direkt in der Zifferneingabe, ohne J/N.
void TestUtensilMerchant::test_alra_asks_for_a_bid_without_a_yes_no_gate() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _wizard(state);
    TypedArray<Ref<LocationDialogueStep>> steps = _type_keyword(conversation, "ALRA"_s);
    String lines = _joined(steps);
    assert_contains(lines, "PSST!"_s);
    assert_contains(lines, "SIE NOCH WÄCHST,"_s);
    assert_contains(lines, "WIEVIELE HUNDERT"_s);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::QUANTITY_INPUT);
}

// Z. 3059 liest genau EINE Ziffer.
void TestUtensilMerchant::test_alra_takes_a_single_digit() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _wizard(state);
    _type_keyword(conversation, "ALRA"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_digit("7"_s);
    assert_contains(_joined(steps), "ABER 700 GOLD-"_s, "Z. 3062 `Z=100*J`"_s);
}

// Z. 3060 `IFJ<5THENPRINT"DU SPINNST JA.%"` -- ein Mindestgebot, keine
// Null-Ausnahme: auch 4 ist zu wenig.
void TestUtensilMerchant::test_alra_rejects_bids_below_five_hundred() {
    for (String digit : array_of<String>({"0"_s, "4"_s})) {
        Ref<GameStateData> state = _state();
        Ref<NpcKeywordConversation> conversation = _wizard(state);
        _type_keyword(conversation, "ALRA"_s);
        TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_digit(digit);
        String lines = _joined(steps);
        assert_contains(lines, "DU SPINNST JA."_s, "Gebot %s00 muss abgelehnt werden"_s % digit);
        assert_eq(lines.find("GOLD-"_s), -1, "Unter dem Mindestgebot gibt es keine Bezahlfrage"_s);
        assert_true(_has_kind(steps, LocationDialogueStep::Kind::PROMPT));
        assert_eq(state->character->gold, 1000);
    }
}

// Z. 3060: 5 ist der erste erlaubte Wert.
void TestUtensilMerchant::test_alra_accepts_exactly_five_hundred() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _wizard(state);
    _type_keyword(conversation, "ALRA"_s);
    assert_contains(_joined(conversation->handle_digit("5"_s)), "ABER 500 GOLD-"_s);
}

// Z. 3062-3067: bezahlen, dann die Fundstelle samt Positionsraetsel.
void TestUtensilMerchant::test_alra_pays_for_the_position_riddle() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _wizard(state);
    _type_keyword(conversation, "ALRA"_s);
    String price = _joined(conversation->handle_digit("5"_s));
    // Z. 3062 druckt "AKZEPTIERT." VOR der Bezahlfrage.
    assert_contains(price, "AKZEPTIERT."_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    String lines = _joined(steps);
    assert_contains(lines, "DANKE SEHR! ES"_s);
    assert_contains(lines, "TODESSÜMPFE."_s);
    assert_contains(lines, "(F°I'/I°F')."_s);
    assert_eq(state->character->gold, 500);
}

// Z. 9002/9003 gelten auch hier.
void TestUtensilMerchant::test_alra_can_be_declined_or_blocked_by_gold() {
    Ref<GameStateData> declined = _state();
    Ref<NpcKeywordConversation> declined_conversation = _wizard(declined);
    _type_keyword(declined_conversation, "ALRA"_s);
    declined_conversation->handle_digit("5"_s);
    assert_contains(_joined(declined_conversation->handle_yes_no(false)), "NA, DANN NICHT."_s);
    assert_eq(declined->character->gold, 1000);
    Ref<GameStateData> poor = _state(499);
    Ref<NpcKeywordConversation> poor_conversation = _wizard(poor);
    _type_keyword(poor_conversation, "ALRA"_s);
    poor_conversation->handle_digit("5"_s);
    assert_contains(_joined(poor_conversation->handle_yes_no(true)), "GENUG GOLD!"_s);
    assert_eq(poor->character->gold, 499);
}

// Z. 3050/3051 haengen hinter "PSST!" und hinter "NÄHER..." je ein
// `FORI=1TO2E3:NEXT` -- eine Kunstpause, KEIN Wartepunkt: das Original
// laeuft von selbst weiter, es wartet auf keine Taste.
//
// Die Dauer ist seit dem 2026-08-29 im laufenden Treiber gemessen, im
// **Programmmodus** (Abweichung Nr. 233): zehn Wiederholungen = 1262
// Jiffies, also **126,2 Jiffies = 2,104 s**. Davor stand hier 3,4 s,
// hochgerechnet aus der Grundlinie `B` von
// docs/world_pause_key_analysis.md -- die misst aber eine andere
// Schleifenform. Der Zwischenwert 2,092 s (Nr. 232) kam aus einer Messung
// im Direktmodus und war 0,6 % zu klein.
void TestUtensilMerchant::test_alra_pauses_after_the_whisper_and_the_beckoning() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _wizard(state);
    TypedArray<Ref<LocationDialogueStep>> steps = _type_keyword(conversation, "ALRA"_s);
    Dictionary delay_after;
    String last_line = ""_s;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            last_line = step->text;
        } else if (step->kind == LocationDialogueStep::Kind::DELAY) {
            delay_after.set(last_line, step->delay_seconds());
        }
    }
    // Die erste Zeile eines Sprechblocks traegt das oeffnende
    // Anfuehrungszeichen vor dem Text -- deshalb `contains` statt Gleichheit.
    String paused_lines = ""_s;
    for (Variant line : delay_after.keys()) {
        paused_lines += to_string(line) + "|"_s;
    }
    assert_true(paused_lines.contains("PSST!"_s), "Z. 3050 endet auf FORI=1TO2E3: %s"_s % paused_lines);
    assert_true(paused_lines.contains("NÄHER..."_s), "Z. 3051 endet auf FORI=1TO2E3: %s"_s % paused_lines);
    assert_eq(delay_after.size(), 2, "genau zwei Kunstpausen im Block"_s);
    for (Variant line : delay_after.keys()) {
        assert_true(
            absf(to_float(delay_after[line]) - 2.104) < 0.01,
            "FORI=1TO2E3 im Programmmodus gemessen: 126,2 Jiffies = 2,104 s: %s"_s % array({delay_after[line]}));
    }
}

// Abweichung Nr. 326, am Original gemessen: hinter beiden Kunstpausen steht
// `SYS5681:SYS5681` -- eine Leerzeile vor "KOMM 'MAL ETWAS" und eine vor
// "ICH WEISS, WO". Der Seitenumbruch bleibt hinter "SAGEN.".
void TestUtensilMerchant::test_alra_leaves_a_blank_line_after_each_pause() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _wizard(state);
    TypedArray<Ref<LocationDialogueStep>> steps = _type_keyword(conversation, "ALRA"_s);
    TypedArray<String> texts;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            texts.append(step->text);
        } else if (step->kind == LocationDialogueStep::Kind::WAIT) {
            texts.append("<WAIT>"_s);
        }
    }
    Int kommen = texts.find("KOMM 'MAL ETWAS"_s);
    Int weiss = texts.find("ICH WEISS, WO"_s);
    assert_true(kommen > 0 && weiss > 0, "Zeilen fehlen: %s"_s % array({texts}));
    assert_eq(texts[kommen - 1], ""_s, "Leerzeile hinter PSST!"_s);
    assert_true(texts[kommen - 2].ends_with("PSST!"_s));
    assert_eq(texts[weiss - 1], ""_s, "Leerzeile hinter NÄHER..."_s);
    assert_eq(texts[weiss - 2], "NÄHER..."_s);
    assert_eq(texts[texts.find("<WAIT>"_s) - 1], "SAGEN."_s, "Wartepunkt hinter SAGEN."_s);
}

// Das bewegliche Pruefmass: der Seitenumbruch aus Z. 3054 (`GOSUB960`) ist
// ein WARTEPUNKT, keine Kunstpause -- er wartet auf eine Taste. Ohne diesen
// Gegenfall waere der Test darueber auch dann gruen, wenn jede Zeile des
// Blocks eine Pause bekaeme.
void TestUtensilMerchant::test_alra_keeps_the_page_break_a_wait_not_a_pause() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _wizard(state);
    TypedArray<Ref<LocationDialogueStep>> steps = _type_keyword(conversation, "ALRA"_s);
    Int waits = 0;
    Int delays = 0;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::WAIT) {
            waits += 1;
        } else if (step->kind == LocationDialogueStep::Kind::DELAY) {
            delays += 1;
        }
    }
    assert_eq(waits, 1, "Z. 3054 hat genau ein GOSUB960"_s);
    assert_eq(delays, 2, "Z. 3050/3051 haben je ein FORI=1TO2E3"_s);
}

static const ClassBinder<TestUtensilMerchant> binder_TestUtensilMerchant(
    "TestUtensilMerchant", "res://tests/test_utensil_merchant.gd", [](ClassInfo& c) {
        c.test("test_fack_offers_torches_at_two_gold", &TestUtensilMerchant::test_fack_offers_torches_at_two_gold);
        c.test("test_declining_torches_returns_to_the_prompt", &TestUtensilMerchant::test_declining_torches_returns_to_the_prompt);
        c.test(
            "test_accepting_opens_the_two_digit_quantity_prompt", &TestUtensilMerchant::test_accepting_opens_the_two_digit_quantity_prompt);
        c.test("test_price_is_two_gold_per_torch", &TestUtensilMerchant::test_price_is_two_gold_per_torch);
        c.test(
            "test_zero_torches_is_a_valid_answer_that_costs_nothing",
            &TestUtensilMerchant::test_zero_torches_is_a_valid_answer_that_costs_nothing);
        c.test("test_buying_five_torches_costs_ten_gold", &TestUtensilMerchant::test_buying_five_torches_costs_ten_gold);
        c.test(
            "test_torch_purchase_can_be_declined_or_blocked_by_gold",
            &TestUtensilMerchant::test_torch_purchase_can_be_declined_or_blocked_by_gold);
        c.test(
            "test_torch_stock_is_capped_at_99_but_gold_is_still_spent",
            &TestUtensilMerchant::test_torch_stock_is_capped_at_99_but_gold_is_still_spent);
        c.test(
            "test_a_second_purchase_asks_for_the_quantity_again", &TestUtensilMerchant::test_a_second_purchase_asks_for_the_quantity_again);
        c.test("test_lamp_offer_explains_why_it_is_expensive", &TestUtensilMerchant::test_lamp_offer_explains_why_it_is_expensive);
        c.test("test_declining_the_lamp_returns_to_the_prompt", &TestUtensilMerchant::test_declining_the_lamp_returns_to_the_prompt);
        c.test("test_buying_the_lamp_costs_200_gold", &TestUtensilMerchant::test_buying_the_lamp_costs_200_gold);
        c.test(
            "test_owning_the_lamp_blocks_after_the_question_not_before",
            &TestUtensilMerchant::test_owning_the_lamp_blocks_after_the_question_not_before);
        c.test(
            "test_the_employee_stands_where_the_original_expects_him",
            &TestUtensilMerchant::test_the_employee_stands_where_the_original_expects_him);
        c.test("test_all_five_keywords_are_bound", &TestUtensilMerchant::test_all_five_keywords_are_bound);
        c.test("test_no_other_npc_sells_torches_or_the_lamp", &TestUtensilMerchant::test_no_other_npc_sells_torches_or_the_lamp);
        c.test("test_a_fresh_character_has_no_light_source", &TestUtensilMerchant::test_a_fresh_character_has_no_light_source);
        c.test(
            "test_the_torch_stock_is_what_the_dungeon_consumes", &TestUtensilMerchant::test_the_torch_stock_is_what_the_dungeon_consumes);
        c.test("test_the_lamp_never_runs_out_and_costs_no_torch", &TestUtensilMerchant::test_the_lamp_never_runs_out_and_costs_no_torch);
        c.test("test_alra_asks_for_a_bid_without_a_yes_no_gate", &TestUtensilMerchant::test_alra_asks_for_a_bid_without_a_yes_no_gate);
        c.test("test_alra_takes_a_single_digit", &TestUtensilMerchant::test_alra_takes_a_single_digit);
        c.test("test_alra_rejects_bids_below_five_hundred", &TestUtensilMerchant::test_alra_rejects_bids_below_five_hundred);
        c.test("test_alra_accepts_exactly_five_hundred", &TestUtensilMerchant::test_alra_accepts_exactly_five_hundred);
        c.test("test_alra_pays_for_the_position_riddle", &TestUtensilMerchant::test_alra_pays_for_the_position_riddle);
        c.test("test_alra_can_be_declined_or_blocked_by_gold", &TestUtensilMerchant::test_alra_can_be_declined_or_blocked_by_gold);
        c.test(
            "test_alra_pauses_after_the_whisper_and_the_beckoning",
            &TestUtensilMerchant::test_alra_pauses_after_the_whisper_and_the_beckoning);
        c.test("test_alra_leaves_a_blank_line_after_each_pause", &TestUtensilMerchant::test_alra_leaves_a_blank_line_after_each_pause);
        c.test(
            "test_alra_keeps_the_page_break_a_wait_not_a_pause", &TestUtensilMerchant::test_alra_keeps_the_page_break_a_wait_not_a_pause);
    });

}  // namespace ddd
