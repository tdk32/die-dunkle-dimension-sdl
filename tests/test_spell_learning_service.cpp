// Uebersetzt aus tests/test_spell_learning_service.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/magic/spell_learning_quote.h"
#include "game/magic/spell_learning_request.h"
#include "game/magic/spell_learning_result.h"
#include "game/magic/spell_learning_service.h"
#include "game/magic_orders/spell_offer_catalog.h"
#include "game/magic_orders/spell_offer_data.h"
#include "game/magic_orders/spell_teacher_catalog.h"

namespace ddd {

// Prueft SpellLearningService gegen die echten extrahierten Lehrer-/
// Angebotsdaten (siehe docs/magic_orders_and_spell_learning_analysis.md
// Abschnitt 3-6/9). Deckt gueltigen Kauf, Klugheitsvoraussetzung,
// Goldmangel, bereits bekannten Zauber, atomare Anwendung und falsche
// Lehrer-/Ort-/NPC-Zuordnung ab. Kein Astralabzug beim Lernen (Analyse
// Abschnitt 4/6 -- Astral wird nur beim spaeteren Wirken im Kampf faellig).
class TestSpellLearningService : public McpTestSuite {
    DDD_CLASS(TestSpellLearningService, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character();
    Ref<SpellLearningRequest> _request(String teacher_id, Int spell_id, Ref<CharacterData> character);
    void test_ralph_teaches_mag_licht_deducts_exact_gold_and_grants_spell();
    void test_ortwin_teaches_donnerkeil_with_correct_price();
    void test_learning_does_not_consume_action_or_astral();
    void test_insufficient_intelligence_blocks_learning();
    void test_exactly_sufficient_intelligence_succeeds();
    void test_not_enough_gold_blocks_learning();
    void test_exactly_enough_gold_succeeds();
    void test_one_gold_short_fails();
    void test_a_known_spell_can_be_bought_again();
    void test_blocked_learning_never_partially_changes_state();
    void test_multiple_purchases_in_one_session();
    void test_wrong_magic_order_id_is_rejected();
    void test_wrong_npc_id_is_rejected();
    void test_spell_not_offered_by_teacher_is_rejected();
    void test_spell_master_teaches_nothing_is_rejected();
    void test_unknown_teacher_is_rejected();
    void test_no_character_is_rejected();
    void test_quote_does_not_change_character_state();
    void test_quote_reports_price_and_requirement();
    void test_can_learn_spell_returns_empty_string_when_allowed();
    void test_can_learn_spell_reports_reason_without_changing_state();
    void test_get_available_offers_returns_single_offer_per_teacher();
    void test_spell_teacher_catalog_validates_without_errors();
    void test_spell_offer_catalog_validates_without_errors();
    void test_all_sixteen_spells_have_exactly_one_offer();
    void test_furchtfluch_uses_the_g64_price_and_requirement();
    void test_borallus_npc_entry_carries_the_same_g64_values();
};

String TestSpellLearningService::suite_name() {
    return "spell_learning_service"_s;
}

Ref<CharacterData> TestSpellLearningService::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 5;
    character->intelligence = 20;
    character->charisma = 10;
    character->gold = 1000;
    character->astral_energy = 50;
    character->astral_energy_max = 50;
    return character;
}

Ref<SpellLearningRequest> TestSpellLearningService::_request(String teacher_id, Int spell_id, Ref<CharacterData> character) {
    Ref<SpellTeacherData> teacher = SpellTeacherCatalog::get_teacher(teacher_id);
    Ref<SpellOfferData> offer = SpellOfferCatalog::get_offer_for_teacher_and_spell(teacher_id, spell_id);
    return SpellLearningRequest::from_character(character, teacher, offer, true);
}

// --- Gueltiger Kauf ---

void TestSpellLearningService::test_ralph_teaches_mag_licht_deducts_exact_gold_and_grants_spell() {
    Ref<CharacterData> character = _character();
    Ref<SpellLearningResult> result = SpellLearningService::learn_spell(_request("white_circle_ralph"_s, 1, character), character);
    assert_true(result->success, result->blocked_reason);
    assert_true(character->known_spell_ids.has(1));
    assert_eq(result->calculated_cost, 50);
    assert_eq(character->gold, 950);
    assert_eq(character->astral_energy, 50, "kein Astralabzug beim Lernen"_s);
}

void TestSpellLearningService::test_ortwin_teaches_donnerkeil_with_correct_price() {
    Ref<CharacterData> character = _character();
    Ref<SpellLearningResult> result = SpellLearningService::learn_spell(_request("black_tower_ortwin"_s, 9, character), character);
    assert_true(result->success, result->blocked_reason);
    assert_true(character->known_spell_ids.has(9));
    assert_eq(result->calculated_cost, 100);
    assert_eq(character->gold, 900);
}

void TestSpellLearningService::test_learning_does_not_consume_action_or_astral() {
    Ref<CharacterData> character = _character();
    SpellLearningService::learn_spell(_request("white_circle_ralph"_s, 1, character), character);
    assert_eq(character->astral_energy, 50);
    assert_eq(character->astral_energy_max, 50);
}

// --- Klugheitsvoraussetzung ---

void TestSpellLearningService::test_insufficient_intelligence_blocks_learning() {
    Ref<CharacterData> character = _character();
    character->intelligence = 5;  // Archaror (P/MAG.BOMBE) verlangt 15
    Ref<SpellLearningResult> result = SpellLearningService::learn_spell(_request("black_tower_archaror"_s, 16, character), character);
    assert_false(result->success);
    assert_eq(result->blocked_reason, SpellLearningService::INTELLIGENCE_NOT_MET_REASON);
    assert_false(result->prerequisites_met);
    assert_false(character->known_spell_ids.has(16));
    assert_eq(character->gold, 1000, "kein Goldverbrauch bei fehlender Klugheit"_s);
}

void TestSpellLearningService::test_exactly_sufficient_intelligence_succeeds() {
    Ref<CharacterData> character = _character();
    character->intelligence = 15;  // exakt Archarors Schwelle
    Ref<SpellLearningResult> result = SpellLearningService::learn_spell(_request("black_tower_archaror"_s, 16, character), character);
    assert_true(result->success, result->blocked_reason);
}

// --- Goldmangel ---

void TestSpellLearningService::test_not_enough_gold_blocks_learning() {
    Ref<CharacterData> character = _character();
    character->gold = 10;
    Ref<SpellLearningResult> result = SpellLearningService::learn_spell(_request("white_circle_ralph"_s, 1, character), character);
    assert_false(result->success);
    assert_eq(result->blocked_reason, SpellLearningService::NO_GOLD_REASON);
    assert_eq(character->gold, 10, "kein Goldverbrauch bei Ablehnung"_s);
    assert_false(character->known_spell_ids.has(1));
}

void TestSpellLearningService::test_exactly_enough_gold_succeeds() {
    Ref<CharacterData> character = _character();
    character->gold = 50;
    Ref<SpellLearningResult> result = SpellLearningService::learn_spell(_request("white_circle_ralph"_s, 1, character), character);
    assert_true(result->success);
    assert_eq(character->gold, 0);
}

void TestSpellLearningService::test_one_gold_short_fails() {
    Ref<CharacterData> character = _character();
    character->gold = 49;
    Ref<SpellLearningResult> result = SpellLearningService::learn_spell(_request("white_circle_ralph"_s, 1, character), character);
    assert_false(result->success);
    assert_eq(character->gold, 49);
}

// --- Bereits bekannter Zauber ---

// Nr. 442: `twnk`/`twnl` pruefen das nirgends -- Z. 2030 kassiert jedes Mal.
void TestSpellLearningService::test_a_known_spell_can_be_bought_again() {
    Ref<CharacterData> character = _character();
    Ref<SpellLearningResult> first = SpellLearningService::learn_spell(_request("white_circle_ralph"_s, 1, character), character);
    assert_true(first->success);
    Int gold_after_first = character->gold;
    Ref<SpellLearningResult> second = SpellLearningService::learn_spell(_request("white_circle_ralph"_s, 1, character), character);
    assert_true(second->success);
    assert_eq(character->gold, gold_after_first - 50);
    assert_eq(character->known_spell_ids.count(1), 1, "Zauber darf nicht doppelt in known_spell_ids stehen"_s);
}

// --- Atomare Anwendung ---

void TestSpellLearningService::test_blocked_learning_never_partially_changes_state() {
    Ref<CharacterData> character = _character();
    character->gold = 0;
    TypedArray<Int> known_before = character->known_spell_ids.duplicate();
    SpellLearningService::learn_spell(_request("white_circle_ralph"_s, 1, character), character);
    assert_eq(character->known_spell_ids, known_before);
    assert_eq(character->gold, 0);
}

// --- Mehrfachkauf im selben Gespraech ---

void TestSpellLearningService::test_multiple_purchases_in_one_session() {
    Ref<CharacterData> character = _character();
    Ref<SpellLearningResult> first = SpellLearningService::learn_spell(_request("white_circle_ralph"_s, 1, character), character);
    Ref<SpellLearningResult> second = SpellLearningService::learn_spell(_request("white_circle_jaanth"_s, 2, character), character);
    assert_true(first->success);
    assert_true(second->success);
    assert_true(character->known_spell_ids.has(1));
    assert_true(character->known_spell_ids.has(2));
    assert_eq(character->gold, 1000 - 50 - 100);
}

// --- Falsche Zuordnung ---

void TestSpellLearningService::test_wrong_magic_order_id_is_rejected() {
    Ref<CharacterData> character = _character();
    Ref<SpellLearningRequest> request = _request("white_circle_ralph"_s, 1, character);
    request->magic_order_id = "black_tower"_s;
    Ref<SpellLearningResult> result = SpellLearningService::learn_spell(request, character);
    assert_false(result->success);
    assert_eq(character->gold, 1000);
}

void TestSpellLearningService::test_wrong_npc_id_is_rejected() {
    Ref<CharacterData> character = _character();
    Ref<SpellLearningRequest> request = _request("white_circle_ralph"_s, 1, character);
    request->npc_id = "wrong_npc"_s;
    Ref<SpellLearningResult> result = SpellLearningService::learn_spell(request, character);
    assert_false(result->success);
}

void TestSpellLearningService::test_spell_not_offered_by_teacher_is_rejected() {
    Ref<CharacterData> character = _character();
    Ref<SpellLearningRequest> request = _request("white_circle_ralph"_s, 9, character);  // Ralph lehrt nur Zauber 1
    Ref<SpellLearningResult> result = SpellLearningService::learn_spell(request, character);
    assert_false(result->success);
    assert_eq(character->gold, 1000);
}

void TestSpellLearningService::test_spell_master_teaches_nothing_is_rejected() {
    Ref<CharacterData> character = _character();
    Ref<SpellLearningRequest> request = make<SpellLearningRequest>();
    request->teacher_id = "white_circle_garthim"_s;
    request->magic_order_id = "white_circle"_s;
    request->npc_id = "white_circle_garthim"_s;
    request->spell_id = 1;
    Ref<SpellLearningResult> result = SpellLearningService::learn_spell(request, character);
    assert_false(result->success);
    assert_eq(character->gold, 1000);
}

void TestSpellLearningService::test_unknown_teacher_is_rejected() {
    Ref<CharacterData> character = _character();
    Ref<SpellLearningRequest> request = make<SpellLearningRequest>();
    request->teacher_id = "does_not_exist"_s;
    request->spell_id = 1;
    Ref<SpellLearningResult> result = SpellLearningService::learn_spell(request, character);
    assert_false(result->success);
}

void TestSpellLearningService::test_no_character_is_rejected() {
    Ref<SpellLearningRequest> request = _request("white_circle_ralph"_s, 1, _character());
    Ref<SpellLearningResult> result = SpellLearningService::learn_spell(request, nullptr);
    assert_false(result->success);
}

// --- quote_offer() / can_learn_spell() ---

void TestSpellLearningService::test_quote_does_not_change_character_state() {
    Ref<CharacterData> character = _character();
    Int gold_before = character->gold;
    SpellLearningService::quote_offer("white_circle_ralph"_s, "white_circle_ralph_offer"_s, character);
    assert_eq(character->gold, gold_before);
    assert_false(character->known_spell_ids.has(1));
}

void TestSpellLearningService::test_quote_reports_price_and_requirement() {
    Ref<CharacterData> character = _character();
    Ref<SpellLearningQuote> quote = SpellLearningService::quote_offer("white_circle_ralph"_s, "white_circle_ralph_offer"_s, character);
    assert_true(quote->valid);
    assert_eq(quote->spell_id, 1);
    assert_eq(quote->gold_cost, 50);
    assert_eq(quote->intelligence_requirement, 8);
    assert_true(quote->intelligence_met);
    assert_true(quote->affordable);
}

void TestSpellLearningService::test_can_learn_spell_returns_empty_string_when_allowed() {
    Ref<CharacterData> character = _character();
    assert_eq(SpellLearningService::can_learn_spell(_request("white_circle_ralph"_s, 1, character), character), ""_s);
}

void TestSpellLearningService::test_can_learn_spell_reports_reason_without_changing_state() {
    Ref<CharacterData> character = _character();
    character->gold = 0;
    String reason = SpellLearningService::can_learn_spell(_request("white_circle_ralph"_s, 1, character), character);
    assert_eq(reason, SpellLearningService::NO_GOLD_REASON);
    assert_eq(character->gold, 0);
}

void TestSpellLearningService::test_get_available_offers_returns_single_offer_per_teacher() {
    TypedArray<Ref<SpellOfferData>> offers = SpellLearningService::get_available_offers("white_circle_ralph"_s);
    assert_eq(offers.size(), 1);
    assert_eq(offers[0]->spell_id, 1);
}

// --- Katalog-Validierung (Regression) ---

void TestSpellLearningService::test_spell_teacher_catalog_validates_without_errors() {
    TypedArray<String> errors = SpellTeacherCatalog::validate_data();
    assert_eq(errors.size(), 0, "\n"_s.join(PackedStringArray(errors)));
}

void TestSpellLearningService::test_spell_offer_catalog_validates_without_errors() {
    TypedArray<String> errors = SpellOfferCatalog::validate_data();
    assert_eq(errors.size(), 0, "\n"_s.join(PackedStringArray(errors)));
}

void TestSpellLearningService::test_all_sixteen_spells_have_exactly_one_offer() {
    TypedArray<Ref<SpellOfferData>> offers = SpellOfferCatalog::get_all_offers();
    assert_eq(offers.size(), 16);
    Dictionary seen;
    for (Ref<SpellOfferData> offer : offers) {
        assert_false(seen.has(offer->spell_id));
        seen.set(offer->spell_id, true);
    }
    for (Int spell_id = 1; spell_id < 17; ++spell_id) {
        assert_true(seen.has(spell_id), "Zauber-ID %d hat kein Angebot"_s % spell_id);
    }
}

// --- Die eine Zeile, in der die Auflagen bei den Zaubern auseinandergehen ---

// `ddd.twnl.prg` DATA 50001 (READ Z$,KG,KA,KS aus Z. 4):
//
//     Referenzauflage  ...,FURCHTFLUCH,11,15,250,...
//     G64              ...,FURCHTFLUCH, 7,15,200,...
//
// Es gilt die G64 (Projektregel, Abweichung Nr. 173.4 / Nr. 177): das
// Handbuch nennt fuer keinen Zauber Zahlen, die erste Ausnahme der Regel
// kann also nicht greifen. FURCHTFLUCH ist damit der billigste Spruch des
// Schwarzen Zirkels -- in der Referenzauflage war die Reihe nicht monoton.
void TestSpellLearningService::test_furchtfluch_uses_the_g64_price_and_requirement() {
    Ref<CharacterData> character = _character();
    Ref<SpellLearningQuote> quote = SpellLearningService::quote_offer("black_tower_borallus"_s, "black_tower_borallus_offer"_s, character);
    assert_true(quote->valid);
    assert_eq(quote->spell_id, 13);
    assert_eq(quote->gold_cost, 200, "G64: FURCHTFLUCH kostet 200, nicht 250"_s);
    assert_eq(quote->intelligence_requirement, 7, "G64: FURCHTFLUCH verlangt Klugheit 7, nicht 11"_s);
}

// Die zweite Fundstelle derselben Zahl: `black_tower.json` fuehrt sie beim
// NPC noch einmal, und `SpellLearningService` liest sie dort NICHT. Ein
// Wert, den niemand liest, faellt beim Aendern durch -- deshalb liest ihn
// dieser Test von Hand aus der Datei.
void TestSpellLearningService::test_borallus_npc_entry_carries_the_same_g64_values() {
    Ref<FileAccess> file = FileAccess::open("res://data/magic_orders/black_tower.json"_s, FileAccess::READ);
    assert_true(file != nullptr, "black_tower.json nicht lesbar"_s);
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    assert_eq(typeof_(parsed), TYPE_DICTIONARY);
    bool found = false;
    for (Variant npc : each<Variant>(parsed.to<Dictionary>().get("npc_spawns"_s, Array()))) {
        if (!is<Dictionary>(npc)) {
            continue;
        }
        if (to_string(npc.to<Dictionary>().get("npc_id"_s, ""_s)) != "black_tower_borallus"_s) {
            continue;
        }
        found = true;
        assert_eq(to_int(npc.to<Dictionary>().get("gold_cost"_s, -1)), 200);
        assert_eq(to_int(npc.to<Dictionary>().get("intelligence_requirement"_s, -1)), 7);
    }
    assert_true(found, "black_tower_borallus steht nicht in black_tower.json"_s);
}

static const ClassBinder<TestSpellLearningService> binder_TestSpellLearningService(
    "TestSpellLearningService", "res://tests/test_spell_learning_service.gd", [](ClassInfo& c) {
        c.test(
            "test_ralph_teaches_mag_licht_deducts_exact_gold_and_grants_spell",
            &TestSpellLearningService::test_ralph_teaches_mag_licht_deducts_exact_gold_and_grants_spell);
        c.test(
            "test_ortwin_teaches_donnerkeil_with_correct_price",
            &TestSpellLearningService::test_ortwin_teaches_donnerkeil_with_correct_price);
        c.test(
            "test_learning_does_not_consume_action_or_astral", &TestSpellLearningService::test_learning_does_not_consume_action_or_astral);
        c.test("test_insufficient_intelligence_blocks_learning", &TestSpellLearningService::test_insufficient_intelligence_blocks_learning);
        c.test("test_exactly_sufficient_intelligence_succeeds", &TestSpellLearningService::test_exactly_sufficient_intelligence_succeeds);
        c.test("test_not_enough_gold_blocks_learning", &TestSpellLearningService::test_not_enough_gold_blocks_learning);
        c.test("test_exactly_enough_gold_succeeds", &TestSpellLearningService::test_exactly_enough_gold_succeeds);
        c.test("test_one_gold_short_fails", &TestSpellLearningService::test_one_gold_short_fails);
        c.test("test_a_known_spell_can_be_bought_again", &TestSpellLearningService::test_a_known_spell_can_be_bought_again);
        c.test(
            "test_blocked_learning_never_partially_changes_state",
            &TestSpellLearningService::test_blocked_learning_never_partially_changes_state);
        c.test("test_multiple_purchases_in_one_session", &TestSpellLearningService::test_multiple_purchases_in_one_session);
        c.test("test_wrong_magic_order_id_is_rejected", &TestSpellLearningService::test_wrong_magic_order_id_is_rejected);
        c.test("test_wrong_npc_id_is_rejected", &TestSpellLearningService::test_wrong_npc_id_is_rejected);
        c.test("test_spell_not_offered_by_teacher_is_rejected", &TestSpellLearningService::test_spell_not_offered_by_teacher_is_rejected);
        c.test("test_spell_master_teaches_nothing_is_rejected", &TestSpellLearningService::test_spell_master_teaches_nothing_is_rejected);
        c.test("test_unknown_teacher_is_rejected", &TestSpellLearningService::test_unknown_teacher_is_rejected);
        c.test("test_no_character_is_rejected", &TestSpellLearningService::test_no_character_is_rejected);
        c.test("test_quote_does_not_change_character_state", &TestSpellLearningService::test_quote_does_not_change_character_state);
        c.test("test_quote_reports_price_and_requirement", &TestSpellLearningService::test_quote_reports_price_and_requirement);
        c.test(
            "test_can_learn_spell_returns_empty_string_when_allowed",
            &TestSpellLearningService::test_can_learn_spell_returns_empty_string_when_allowed);
        c.test(
            "test_can_learn_spell_reports_reason_without_changing_state",
            &TestSpellLearningService::test_can_learn_spell_reports_reason_without_changing_state);
        c.test(
            "test_get_available_offers_returns_single_offer_per_teacher",
            &TestSpellLearningService::test_get_available_offers_returns_single_offer_per_teacher);
        c.test(
            "test_spell_teacher_catalog_validates_without_errors",
            &TestSpellLearningService::test_spell_teacher_catalog_validates_without_errors);
        c.test(
            "test_spell_offer_catalog_validates_without_errors",
            &TestSpellLearningService::test_spell_offer_catalog_validates_without_errors);
        c.test("test_all_sixteen_spells_have_exactly_one_offer", &TestSpellLearningService::test_all_sixteen_spells_have_exactly_one_offer);
        c.test(
            "test_furchtfluch_uses_the_g64_price_and_requirement",
            &TestSpellLearningService::test_furchtfluch_uses_the_g64_price_and_requirement);
        c.test(
            "test_borallus_npc_entry_carries_the_same_g64_values",
            &TestSpellLearningService::test_borallus_npc_entry_carries_the_same_g64_values);
    });

}  // namespace ddd
