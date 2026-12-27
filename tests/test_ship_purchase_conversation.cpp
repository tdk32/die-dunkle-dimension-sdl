// Uebersetzt aus tests/test_ship_purchase_conversation.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/quests/keyword_catalog.h"
#include "game/quests/npc_keyword_conversation.h"
#include "game/world/travel_state.h"

namespace ddd {

// Schiffskauf beim Zimmermann in Thorwal (Schiffssystem Schritt 2, siehe
// docs/ship_system_analysis.md Abschnitt 3): Schluesselwort `SCHIFF`,
// ein J/N-Gate ("EINMANN-SEGELJOLLE?"), danach die generische
// Kaufroutine GOSUB9000 mit 1000 Gold.
//
// Der Kauf laeuft ueber das bestehende Keyword-Dialogsystem
// (`data/quests/dialogue_rules.json`); neu ist nur der Effekt
// `grant_vehicle`, der das Schiff auf seinen Ankerplatz legt
// (Z. 1180 `POKE49160,48:POKE49164,35`).
class TestShipPurchaseConversation : public McpTestSuite {
    DDD_CLASS(TestShipPurchaseConversation, McpTestSuite)
public:
    static constexpr Int SHIP_SLOT = TravelState::Mode::SHIP;
    inline static const String CARPENTER = "worthal_carpenter_01"_s;

    String suite_name() override;
    Ref<GameStateData> _state(Int gold = 1000);
    Ref<NpcKeywordConversation> _conversation(Ref<GameStateData> state);
    TypedArray<String> _texts(TypedArray<Ref<LocationDialogueStep>> steps);
    TypedArray<String> _type_keyword(Ref<NpcKeywordConversation> conversation, String keyword);
    void test_schi_offers_the_sailing_dinghy();
    void test_declining_the_offer_changes_nothing();
    void test_declining_the_price_changes_nothing();
    void test_buying_the_ship_costs_1000_gold_and_anchors_it();
    void test_buying_without_enough_gold_is_blocked();
    void test_buying_twice_is_possible_and_returns_the_ship_to_the_anchor();
    void test_werf_is_repeatable_lore_from_the_same_npc();
    void test_all_three_carpenters_sell_the_ship();
    void test_worthal_carpenters_are_talkable_and_have_a_rule();
};

String TestShipPurchaseConversation::suite_name() {
    return "ship_purchase_conversation"_s;
}

Ref<GameStateData> TestShipPurchaseConversation::_state(Int gold) {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    state->character->gold = gold;
    return state;
}

Ref<NpcKeywordConversation> TestShipPurchaseConversation::_conversation(Ref<GameStateData> state) {
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>(CARPENTER, "worthal"_s, "Zimmermann"_s, state->character, state);
    conversation->start();
    return conversation;
}

TypedArray<String> TestShipPurchaseConversation::_texts(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            out.append(step->text);
        }
    }
    return out;
}

TypedArray<String> TestShipPurchaseConversation::_type_keyword(Ref<NpcKeywordConversation> conversation, String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : keyword) {
        steps = conversation->handle_letter(letter);
    }
    return _texts(steps);
}

// Z. 1172-1174: das Angebot ist die erste Reaktion auf `SCHIFF`.
void TestShipPurchaseConversation::test_schi_offers_the_sailing_dinghy() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation(state);
    TypedArray<String> lines = _type_keyword(conversation, "SCHI"_s);
    assert_contains(" "_s.join(PackedStringArray(lines)), "EINMANN-"_s);
    assert_contains(" "_s.join(PackedStringArray(lines)), "SEGELJOLLE?"_s);
    assert_eq(state->character->gold, 1000, "Vor der Bestaetigung darf nichts abgebucht werden"_s);
}

// Z. 1174 `IFU$="N"GOTO1114`: die Absage benutzt den Text des Seebaeren.
void TestShipPurchaseConversation::test_declining_the_offer_changes_nothing() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation(state);
    _type_keyword(conversation, "SCHI"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(false));
    assert_contains(" "_s.join(PackedStringArray(lines)), "EIN SCHIFF IST"_s);
    assert_eq(state->character->gold, 1000);
    assert_false(state->travel_state->owns_vehicle(SHIP_SLOT));
}

// Z. 9000-9002: nach dem Angebot kommt die generische Preisfrage, deren
// Ablehnung ebenfalls folgenlos bleibt.
void TestShipPurchaseConversation::test_declining_the_price_changes_nothing() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation(state);
    _type_keyword(conversation, "SCHI"_s);
    TypedArray<String> price_lines = _texts(conversation->handle_yes_no(true));
    assert_contains(" "_s.join(PackedStringArray(price_lines)), "1000 GOLD-"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(false));
    assert_contains(" "_s.join(PackedStringArray(lines)), "NA, DANN NICHT."_s);
    assert_eq(state->character->gold, 1000);
    assert_false(state->travel_state->owns_vehicle(SHIP_SLOT));
}

// Z. 1175-1180: bezahlen, Bestaetigungstext, Schiff liegt am Ankerplatz.
void TestShipPurchaseConversation::test_buying_the_ship_costs_1000_gold_and_anchors_it() {
    Ref<GameStateData> state = _state(1500);
    Ref<NpcKeywordConversation> conversation = _conversation(state);
    _type_keyword(conversation, "SCHI"_s);
    conversation->handle_yes_no(true);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
    assert_contains(" "_s.join(PackedStringArray(lines)), "AN BORD, DEIN"_s);
    assert_contains(" "_s.join(PackedStringArray(lines)), "VOR ANKER."_s);
    assert_eq(state->character->gold, 500);
    assert_true(state->travel_state->owns_vehicle(SHIP_SLOT));
    assert_eq(
        state->travel_state->vehicle_positions[SHIP_SLOT], TravelState::SHIP_ANCHOR_POSITION,
        "Z. 1180 legt Slot 4 auf den Ankerplatz vor Thorwal"_s);
    // Der Kauf allein setzt den Spieler nicht an Bord -- er steht weiter
    // in der Stadt (Z. 1180 fasst 49157 nicht an).
    assert_true(state->travel_state->is_on_foot());
}

// Z. 9003: zu wenig Gold blockiert, ohne etwas zu veraendern.
void TestShipPurchaseConversation::test_buying_without_enough_gold_is_blocked() {
    Ref<GameStateData> state = _state(999);
    Ref<NpcKeywordConversation> conversation = _conversation(state);
    _type_keyword(conversation, "SCHI"_s);
    conversation->handle_yes_no(true);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
    assert_contains(" "_s.join(PackedStringArray(lines)), "GENUG GOLD!"_s);
    assert_eq(state->character->gold, 999);
    assert_false(state->travel_state->owns_vehicle(SHIP_SLOT));
}

// Z. 1180 sind zwei bedingungslose POKEs: der Kauf traegt keinen
// Wiederholungsschutz. Ein zweiter Kauf kostet erneut und holt das Schiff
// an den Ankerplatz zurueck.
void TestShipPurchaseConversation::test_buying_twice_is_possible_and_returns_the_ship_to_the_anchor() {
    Ref<GameStateData> state = _state(2500);
    Ref<NpcKeywordConversation> conversation = _conversation(state);
    _type_keyword(conversation, "SCHI"_s);
    conversation->handle_yes_no(true);
    conversation->handle_yes_no(true);
    // Schiff woanders abstellen, wie nach einer Seefahrt.
    state->travel_state->vehicle_positions.set(SHIP_SLOT, Vector2i(90, 120));
    _type_keyword(conversation, "SCHI"_s);
    conversation->handle_yes_no(true);
    conversation->handle_yes_no(true);
    assert_eq(state->character->gold, 500);
    assert_eq(state->travel_state->vehicle_positions[SHIP_SLOT], TravelState::SHIP_ANCHOR_POSITION);
}

// Z. 1170: derselbe NPC antwortet auf `WERFTMEISTER` mit reinem
// Flavourtext -- er ist kein zweiter, nichts verkaufender Haendler.
void TestShipPurchaseConversation::test_werf_is_repeatable_lore_from_the_same_npc() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation(state);
    TypedArray<String> first = _type_keyword(conversation, "WERF"_s);
    assert_contains(" "_s.join(PackedStringArray(first)), "ICH BAUE HIER"_s);
    assert_eq(state->character->gold, 1000);
    TypedArray<String> second = _type_keyword(conversation, "WERF"_s);
    assert_eq(first, second);
}

// Z. 267 `IFJ=16ANDY<14THENH=9`: die Bedingung trifft auf alle drei
// Zimmerleute Thorwals zu, das Schiff ist bei jedem von ihnen zu kaufen.
void TestShipPurchaseConversation::test_all_three_carpenters_sell_the_ship() {
    for (String npc_id : array_of<String>({"worthal_carpenter_01"_s, "worthal_carpenter_02"_s, "worthal_carpenter_03"_s})) {
        Ref<GameStateData> state = _state(1000);
        Ref<NpcKeywordConversation> conversation =
            make<NpcKeywordConversation>(npc_id, "worthal"_s, "Zimmermann"_s, state->character, state);
        conversation->start();
        for (String letter : "SCHI"_s) {
            conversation->handle_letter(letter);
        }
        conversation->handle_yes_no(true);
        conversation->handle_yes_no(true);
        assert_true(state->travel_state->owns_vehicle(SHIP_SLOT), "Zimmermann %s verkauft kein Schiff"_s % npc_id);
        assert_eq(state->character->gold, 0);
    }
}

// Datenkonsistenz: Ohne ansprechbare Zimmerleute in den Stadtdaten waere
// der Kauf im Spiel nicht erreichbar, obwohl die Regeln existieren.
void TestShipPurchaseConversation::test_worthal_carpenters_are_talkable_and_have_a_rule() {
    Ref<FileAccess> file = FileAccess::open("res://data/cities/worthal.json"_s, FileAccess::READ);
    assert_true(file != nullptr, "worthal.json konnte nicht geoeffnet werden"_s);
    Variant city = JSON::parse_string(file->get_as_text());
    file->close();
    assert_true(is<Dictionary>(city), "worthal.json ist kein Objekt"_s);
    Ref<KeywordCatalog> catalog = make<KeywordCatalog>();
    assert_true(catalog->load_default(), catalog->last_error);
    Int carpenter_count = 0;
    for (Variant npc : each<Variant>(city.to<Dictionary>().get("npc_spawns"_s, Array()))) {
        if (to_string(invoke(npc, "get"_s, "role"_s, ""_s)) != "carpenter"_s) {
            continue;
        }
        carpenter_count += 1;
        String npc_id = to_string(invoke(npc, "get"_s, "npc_id"_s, ""_s));
        assert_true(truthy(invoke(npc, "get"_s, "interaction_supported"_s, false)), "%s ist nicht ansprechbar"_s % npc_id);
        assert_false(
            invoke(invoke(npc, "get"_s, "speaker_header"_s, Array()), "is_empty"_s).to<bool>(),
            "%s hat keine Sprecherkopfzeile"_s % npc_id);
        assert_true(catalog->has_binding("worthal"_s, npc_id, "SCHI"_s), "%s hat keine SCHIFF-Regel"_s % npc_id);
        assert_true(catalog->has_binding("worthal"_s, npc_id, "WERF"_s), "%s hat keine WERFT-Regel"_s % npc_id);
    }
    assert_eq(carpenter_count, 3, "Thorwal hat drei Zimmerleute (Z. 267 trifft auf alle zu)"_s);
}

static const ClassBinder<TestShipPurchaseConversation> binder_TestShipPurchaseConversation(
    "TestShipPurchaseConversation", "res://tests/test_ship_purchase_conversation.gd", [](ClassInfo& c) {
        c.test("test_schi_offers_the_sailing_dinghy", &TestShipPurchaseConversation::test_schi_offers_the_sailing_dinghy);
        c.test("test_declining_the_offer_changes_nothing", &TestShipPurchaseConversation::test_declining_the_offer_changes_nothing);
        c.test("test_declining_the_price_changes_nothing", &TestShipPurchaseConversation::test_declining_the_price_changes_nothing);
        c.test(
            "test_buying_the_ship_costs_1000_gold_and_anchors_it",
            &TestShipPurchaseConversation::test_buying_the_ship_costs_1000_gold_and_anchors_it);
        c.test("test_buying_without_enough_gold_is_blocked", &TestShipPurchaseConversation::test_buying_without_enough_gold_is_blocked);
        c.test(
            "test_buying_twice_is_possible_and_returns_the_ship_to_the_anchor",
            &TestShipPurchaseConversation::test_buying_twice_is_possible_and_returns_the_ship_to_the_anchor);
        c.test(
            "test_werf_is_repeatable_lore_from_the_same_npc",
            &TestShipPurchaseConversation::test_werf_is_repeatable_lore_from_the_same_npc);
        c.test("test_all_three_carpenters_sell_the_ship", &TestShipPurchaseConversation::test_all_three_carpenters_sell_the_ship);
        c.test(
            "test_worthal_carpenters_are_talkable_and_have_a_rule",
            &TestShipPurchaseConversation::test_worthal_carpenters_are_talkable_and_have_a_rule);
    });

}  // namespace ddd
