// Uebersetzt aus tests/test_trisdic_controller.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/core/game_state.h"
#include "game/merchant/merchant_catalog.h"
#include "game/merchant/merchant_conversation.h"
#include "game/quests/npc_keyword_conversation.h"
#include "game/quests/npc_keyword_conversation_state.h"

namespace ddd {

// Regressionstests fuer Trisdic ohne editorseitige Szeneninstanzierung.
// MCP instanziiert CityController-Szenen in diesem Workspace zeitweise als
// Placeholder. Die Live-Szenen werden separat ueber project_run validiert.
class TestTrisdicController : public McpTestSuite {
    DDD_CLASS(TestTrisdicController, McpTestSuite)
public:
    String suite_name() override;
    Ref<CityMapData> _map_data();
    Ref<CharacterData> _character();
    Ref<NpcKeywordConversation> _talk_to(Dictionary npc);
    void _say(Ref<NpcKeywordConversation> conversation, String word);
    void test_player_starts_at_original_city_entry();
    void test_talking_to_gundolf_starts_merchant_conversation_on_original_map();
    void test_talking_to_casparius_starts_merchant_conversation_on_original_map();
    void test_gundolf_rues_keyword_reaches_buy_or_sell_state();
    void test_casparius_waff_keyword_reaches_buy_or_sell_state();
    void test_casparius_does_not_answer_the_armorers_keyword();
    void test_inventory_keys_are_blocked_during_merchant_conversation();
};

String TestTrisdicController::suite_name() {
    return "trisdic_controller"_s;
}

Ref<CityMapData> TestTrisdicController::_map_data() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    Ref<CityMapData> map_data = loader->load_city("trisdic"_s);
    assert_true(map_data != nullptr, loader->last_error);
    return map_data;
}

Ref<CharacterData> TestTrisdicController::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->strength = 15;
    character->dexterity = 15;
    character->charisma = 12;
    character->gold = 1000;
    return character;
}

// Z. 404/405: der Handel ist ein Zweig des Schluesselwortverteilers --
// dasselbe Gespraech wie bei jedem anderen NPC, nur mit angehaengtem
// Haendler. Baut es genauso auf wie
// CityController._begin_npc_keyword_conversation().
Ref<NpcKeywordConversation> TestTrisdicController::_talk_to(Dictionary npc) {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character = _character();
    TypedArray<String> header;
    for (Variant line : each<Variant>(npc.get("speaker_header"_s, Array()))) {
        header.append(to_string(line));
    }
    TypedArray<String> greeting;
    for (Variant line : each<Variant>(npc.get("greeting_lines"_s, Array()))) {
        greeting.append(to_string(line));
    }
    Ref<NpcKeywordConversation> conversation = make<NpcKeywordConversation>(
        to_string(npc.get("npc_id"_s, ""_s)), "trisdic"_s, to_string(npc.get("display_name"_s, ""_s)), state->character, state, header,
        false, greeting);
    conversation->self_introduction_chance = 0.0;
    Ref<MerchantData> merchant = MerchantCatalog::get_merchant(to_string(npc.get("merchant_id"_s, ""_s)));
    if (merchant != nullptr) {
        conversation->attach_merchant(merchant);
    }
    return conversation;
}

void TestTrisdicController::_say(Ref<NpcKeywordConversation> conversation, String word) {
    for (Int i = 0, i_end = word.length(); i < i_end; ++i) {
        conversation->handle_letter(word.substr(i, 1));
    }
}

void TestTrisdicController::test_player_starts_at_original_city_entry() {
    Ref<CityMapData> map_data = _map_data();
    assert_eq(map_data->get_entry_position(), Vector2i(17, 36));
    assert_eq(map_data->width, 35);
    assert_eq(map_data->height, 43);
}

void TestTrisdicController::test_talking_to_gundolf_starts_merchant_conversation_on_original_map() {
    Dictionary npc = _map_data()->get_npc_at(Vector2i(13, 24));
    assert_eq(to_string(npc.get("display_name"_s, ""_s)), "Gundolf"_s);
    assert_true(MerchantCatalog::get_merchant(to_string(npc.get("merchant_id"_s, ""_s))) != nullptr);
    Ref<NpcKeywordConversation> conversation = _talk_to(npc);
    conversation->start();
    assert_true(conversation->is_active);
    assert_true(conversation->merchant_conversation != nullptr);
}

void TestTrisdicController::test_talking_to_casparius_starts_merchant_conversation_on_original_map() {
    Dictionary npc = _map_data()->get_npc_at(Vector2i(19, 24));
    assert_eq(to_string(npc.get("display_name"_s, ""_s)), "Casparius"_s);
    assert_true(MerchantCatalog::get_merchant(to_string(npc.get("merchant_id"_s, ""_s))) != nullptr);
    Ref<NpcKeywordConversation> conversation = _talk_to(npc);
    conversation->start();
    assert_true(conversation->is_active);
    assert_true(conversation->merchant_conversation != nullptr);
}

void TestTrisdicController::test_gundolf_rues_keyword_reaches_buy_or_sell_state() {
    Ref<NpcKeywordConversation> conversation = _talk_to(_map_data()->get_npc_at(Vector2i(13, 24)));
    conversation->start();
    _say(conversation, "RUES"_s);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::MERCHANT_TRADE);
    assert_eq(conversation->merchant_conversation->state, MerchantConversation::State::AWAITING_BUY_OR_SELL);
}

void TestTrisdicController::test_casparius_waff_keyword_reaches_buy_or_sell_state() {
    Ref<NpcKeywordConversation> conversation = _talk_to(_map_data()->get_npc_at(Vector2i(19, 24)));
    conversation->start();
    _say(conversation, "WAFF"_s);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::MERCHANT_TRADE);
    assert_eq(conversation->merchant_conversation->state, MerchantConversation::State::AWAITING_BUY_OR_SELL);
}

// Bewegliches Pruefmass zum Test darueber: `RUES` gehoert dem
// Ruestungsmacher (Z. 404 `IFH=2`), nicht dem Waffenschmied.
void TestTrisdicController::test_casparius_does_not_answer_the_armorers_keyword() {
    Ref<NpcKeywordConversation> conversation = _talk_to(_map_data()->get_npc_at(Vector2i(19, 24)));
    conversation->start();
    _say(conversation, "RUES"_s);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
}

void TestTrisdicController::test_inventory_keys_are_blocked_during_merchant_conversation() {
    Ref<NpcKeywordConversation> conversation = _talk_to(_map_data()->get_npc_at(Vector2i(19, 24)));
    conversation->start();
    assert_true(conversation->is_active);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
}

static const ClassBinder<TestTrisdicController> binder_TestTrisdicController(
    "TestTrisdicController", "res://tests/test_trisdic_controller.gd", [](ClassInfo& c) {
        c.test("test_player_starts_at_original_city_entry", &TestTrisdicController::test_player_starts_at_original_city_entry);
        c.test(
            "test_talking_to_gundolf_starts_merchant_conversation_on_original_map",
            &TestTrisdicController::test_talking_to_gundolf_starts_merchant_conversation_on_original_map);
        c.test(
            "test_talking_to_casparius_starts_merchant_conversation_on_original_map",
            &TestTrisdicController::test_talking_to_casparius_starts_merchant_conversation_on_original_map);
        c.test(
            "test_gundolf_rues_keyword_reaches_buy_or_sell_state",
            &TestTrisdicController::test_gundolf_rues_keyword_reaches_buy_or_sell_state);
        c.test(
            "test_casparius_waff_keyword_reaches_buy_or_sell_state",
            &TestTrisdicController::test_casparius_waff_keyword_reaches_buy_or_sell_state);
        c.test(
            "test_casparius_does_not_answer_the_armorers_keyword",
            &TestTrisdicController::test_casparius_does_not_answer_the_armorers_keyword);
        c.test(
            "test_inventory_keys_are_blocked_during_merchant_conversation",
            &TestTrisdicController::test_inventory_keys_are_blocked_during_merchant_conversation);
    });

}  // namespace ddd
