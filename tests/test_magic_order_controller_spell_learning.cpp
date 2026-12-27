// Uebersetzt aus tests/test_magic_order_controller_spell_learning.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/magic/spell_learning_conversation.h"
#include "game/magic/spell_learning_quote.h"
#include "game/magic/spell_learning_result.h"
#include "game/magic/spell_learning_service.h"
#include "game/magic_orders/spell_offer_catalog.h"
#include "game/magic_orders/spell_offer_data.h"
#include "game/magic_orders/spell_teacher_catalog.h"
#include "game/magic_orders/spell_teacher_data.h"

namespace ddd {

// Deckt die Controller-relevanten Integrationsaspekte von Stufe 5 ab, ohne
// MagicOrderController als Szene zu instanziieren (siehe
// test_trisdic_controller.gd fuer die Begruendung -- MCP instanziiert
// Controller-Szenen zeitweise als Placeholder; Live-Verhalten wird separat
// ueber project_run geprueft). Prueft die Datenpfade, die
// _begin_spell_learning_conversation()/_handle_talk_direction_input() im
// Controller tatsaechlich verwenden: SpellTeacherCatalog.get_teacher_for_npc()
// je Ort, korrekte Organisationszuordnung, keine fremden Angebote,
// kein Zustandstransfer zwischen Tempel und Turm.
class TestMagicOrderControllerSpellLearning : public McpTestSuite {
    DDD_CLASS(TestMagicOrderControllerSpellLearning, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character();
    void test_teacher_lookup_uses_location_id_and_npc_id_like_controller();
    void test_teacher_lookup_fails_for_wrong_location();
    void test_teacher_lookup_fails_for_unknown_npc();
    void test_spell_master_has_no_teacher_offer_and_is_excluded_from_conversation_start();
    void test_white_circle_teacher_only_offers_white_magic_spells();
    void test_black_tower_teacher_only_offers_black_magic_spells();
    void test_black_tower_teacher_cannot_be_reached_via_white_circle_offer_lookup();
    void test_successful_learn_updates_gold_and_known_spells_exactly_once();
    void test_declined_learn_produces_no_success_result_worth_signaling();
    void test_learning_at_white_circle_does_not_affect_black_tower_offer_state();
    void assert_null_or_new_conversation_is_independent(Ref<SpellLearningConversation> conversation);
};

String TestMagicOrderControllerSpellLearning::suite_name() {
    return "magic_order_controller_spell_learning"_s;
}

Ref<CharacterData> TestMagicOrderControllerSpellLearning::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->intelligence = 20;
    character->gold = 1000;
    return character;
}

// --- Lehrerzuordnung wie im Controller (get_teacher_for_npc) ---

void TestMagicOrderControllerSpellLearning::test_teacher_lookup_uses_location_id_and_npc_id_like_controller() {
    Ref<SpellTeacherData> teacher = SpellTeacherCatalog::get_teacher_for_npc("white_circle"_s, "white_circle_ralph"_s);
    assert_true(teacher != nullptr);
    assert_eq(teacher->id, "white_circle_ralph"_s);
    assert_eq(teacher->magic_order_id, "white_circle"_s);
}

void TestMagicOrderControllerSpellLearning::test_teacher_lookup_fails_for_wrong_location() {
    // Ein Ralph-NPC gibt es im Turm nicht -- kein Zustandstransfer zwischen
    // den Orten (Aufgabenstellung Abschnitt 11).
    Ref<SpellTeacherData> teacher = SpellTeacherCatalog::get_teacher_for_npc("black_tower"_s, "white_circle_ralph"_s);
    assert_true(teacher == nullptr);
}

void TestMagicOrderControllerSpellLearning::test_teacher_lookup_fails_for_unknown_npc() {
    Ref<SpellTeacherData> teacher = SpellTeacherCatalog::get_teacher_for_npc("white_circle"_s, "does_not_exist"_s);
    assert_true(teacher == nullptr);
}

void TestMagicOrderControllerSpellLearning::test_spell_master_has_no_teacher_offer_and_is_excluded_from_conversation_start() {
    Ref<SpellTeacherData> teacher = SpellTeacherCatalog::get_teacher_for_npc("white_circle"_s, "white_circle_garthim"_s);
    assert_true(teacher != nullptr);
    assert_true(teacher->is_spell_master());
    // Z. 1010/1011: GARTHIM lehrt selbst keinen Zauber. Der Verteiler
    // haengt ihm deshalb gar keinen Lernzweig an -- er antwortet trotzdem
    // auf NAME/BERU/GESU und die Loreworte (Z. 430-432).
    Ref<SpellLearningConversation> conversation = make<SpellLearningConversation>(teacher, _character());
    assert_true(conversation->begin_learning().is_empty());
    assert_false(conversation->is_active);
}

// --- Organisationstrennung (keine fremden Angebote) ---

void TestMagicOrderControllerSpellLearning::test_white_circle_teacher_only_offers_white_magic_spells() {
    for (Ref<SpellTeacherData> teacher : SpellTeacherCatalog::get_all_teachers()) {
        if (teacher->magic_order_id != "white_circle"_s || teacher->is_spell_master()) {
            continue;
        }
        for (String offer_id : teacher->spell_offer_ids) {
            Ref<SpellOfferData> offer = SpellOfferCatalog::get_offer(offer_id);
            assert_true(
                offer->spell_id >= 1 && offer->spell_id <= 8,
                "%s bietet Zauber-ID %d ausserhalb 1-8 an"_s % array({teacher->id, offer->spell_id}));
        }
    }
}

void TestMagicOrderControllerSpellLearning::test_black_tower_teacher_only_offers_black_magic_spells() {
    for (Ref<SpellTeacherData> teacher : SpellTeacherCatalog::get_all_teachers()) {
        if (teacher->magic_order_id != "black_tower"_s) {
            continue;
        }
        for (String offer_id : teacher->spell_offer_ids) {
            Ref<SpellOfferData> offer = SpellOfferCatalog::get_offer(offer_id);
            assert_true(
                offer->spell_id >= 9 && offer->spell_id <= 16,
                "%s bietet Zauber-ID %d ausserhalb 9-16 an"_s % array({teacher->id, offer->spell_id}));
        }
    }
}

void TestMagicOrderControllerSpellLearning::test_black_tower_teacher_cannot_be_reached_via_white_circle_offer_lookup() {
    Ref<SpellOfferData> offer = SpellOfferCatalog::get_offer_for_teacher_and_spell("white_circle_ralph"_s, 9);
    assert_true(offer == nullptr, "Weisser-Zirkel-Lehrer darf keinen Schwarzmagie-Zauber anbieten"_s);
}

// --- Gold-/known_spell_ids-Aktualisierung inkl. Signal-Bedingung ---

void TestMagicOrderControllerSpellLearning::test_successful_learn_updates_gold_and_known_spells_exactly_once() {
    Ref<CharacterData> character = _character();
    Ref<SpellLearningConversation> conversation =
        make<SpellLearningConversation>(SpellTeacherCatalog::get_teacher("black_tower_ortwin"_s), character);
    conversation->begin_learning();
    conversation->handle_yes_no(true);
    conversation->handle_yes_no(true);
    assert_true(conversation->last_result->success);
    assert_eq(character->gold, 900);
    assert_eq(character->known_spell_ids.count(9), 1);
}

void TestMagicOrderControllerSpellLearning::test_declined_learn_produces_no_success_result_worth_signaling() {
    Ref<CharacterData> character = _character();
    character->gold = 0;
    Ref<SpellLearningConversation> conversation =
        make<SpellLearningConversation>(SpellTeacherCatalog::get_teacher("white_circle_ralph"_s), character);
    conversation->begin_learning();
    conversation->handle_yes_no(true);
    conversation->handle_yes_no(true);
    assert_false(conversation->last_result->success);
    assert_eq(character->gold, 0);
    assert_true(character->known_spell_ids.is_empty());
}

// --- Kein Zustandstransfer zwischen Tempel und Turm (getrennte Sitzungen) ---

void TestMagicOrderControllerSpellLearning::test_learning_at_white_circle_does_not_affect_black_tower_offer_state() {
    Ref<CharacterData> character = _character();
    Ref<SpellLearningConversation> white_conversation =
        make<SpellLearningConversation>(SpellTeacherCatalog::get_teacher("white_circle_ralph"_s), character);
    white_conversation->begin_learning();
    white_conversation->handle_yes_no(true);
    white_conversation->handle_yes_no(true);
    assert_true(character->known_spell_ids.has(1));
    Ref<SpellLearningConversation> black_conversation =
        make<SpellLearningConversation>(SpellTeacherCatalog::get_teacher("black_tower_ortwin"_s), character);
    Ref<SpellLearningQuote> quote = SpellLearningService::quote_offer("black_tower_ortwin"_s, "black_tower_ortwin_offer"_s, character);
    assert_false(character->known_spell_ids.has(quote->spell_id), "Kauf im Tempel darf den Turm-Zauber nicht als bekannt markieren"_s);
    assert_null_or_new_conversation_is_independent(black_conversation);
}

void TestMagicOrderControllerSpellLearning::assert_null_or_new_conversation_is_independent(Ref<SpellLearningConversation> conversation) {
    assert_false(conversation->is_active);
    assert_eq(conversation->state, SpellLearningConversation::State::FINISHED);
}

static const ClassBinder<TestMagicOrderControllerSpellLearning> binder_TestMagicOrderControllerSpellLearning(
    "TestMagicOrderControllerSpellLearning", "res://tests/test_magic_order_controller_spell_learning.gd", [](ClassInfo& c) {
        c.test(
            "test_teacher_lookup_uses_location_id_and_npc_id_like_controller",
            &TestMagicOrderControllerSpellLearning::test_teacher_lookup_uses_location_id_and_npc_id_like_controller);
        c.test(
            "test_teacher_lookup_fails_for_wrong_location",
            &TestMagicOrderControllerSpellLearning::test_teacher_lookup_fails_for_wrong_location);
        c.test(
            "test_teacher_lookup_fails_for_unknown_npc", &TestMagicOrderControllerSpellLearning::test_teacher_lookup_fails_for_unknown_npc);
        c.test(
            "test_spell_master_has_no_teacher_offer_and_is_excluded_from_conversation_start",
            &TestMagicOrderControllerSpellLearning::test_spell_master_has_no_teacher_offer_and_is_excluded_from_conversation_start);
        c.test(
            "test_white_circle_teacher_only_offers_white_magic_spells",
            &TestMagicOrderControllerSpellLearning::test_white_circle_teacher_only_offers_white_magic_spells);
        c.test(
            "test_black_tower_teacher_only_offers_black_magic_spells",
            &TestMagicOrderControllerSpellLearning::test_black_tower_teacher_only_offers_black_magic_spells);
        c.test(
            "test_black_tower_teacher_cannot_be_reached_via_white_circle_offer_lookup",
            &TestMagicOrderControllerSpellLearning::test_black_tower_teacher_cannot_be_reached_via_white_circle_offer_lookup);
        c.test(
            "test_successful_learn_updates_gold_and_known_spells_exactly_once",
            &TestMagicOrderControllerSpellLearning::test_successful_learn_updates_gold_and_known_spells_exactly_once);
        c.test(
            "test_declined_learn_produces_no_success_result_worth_signaling",
            &TestMagicOrderControllerSpellLearning::test_declined_learn_produces_no_success_result_worth_signaling);
        c.test(
            "test_learning_at_white_circle_does_not_affect_black_tower_offer_state",
            &TestMagicOrderControllerSpellLearning::test_learning_at_white_circle_does_not_affect_black_tower_offer_state);
    });

}  // namespace ddd
