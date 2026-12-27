// Uebersetzt aus tests/test_equipment_service.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/items/equipment_catalog.h"
#include "game/items/equipment_result.h"
#include "game/items/equipment_service.h"

namespace ddd {

// Prueft CharacterData-Ausruestungsfelder und EquipmentService
// (Aufgabenstufe 2, siehe docs/equipment_system_analysis.md).
class TestEquipmentService : public McpTestSuite {
    DDD_CLASS(TestEquipmentService, McpTestSuite)
public:
    // --- Nr. 206: die Startpruefung des Originals -------------------------------

    static constexpr Int SPELL_WING_INDEX = 18;
    static constexpr Int MAGIC_ARMOR_INDEX = 6;
    static constexpr Int LARGE_SHIELD_INDEX = 1;

    String suite_name() override;
    Ref<CharacterData> _character(Int strength = 10, Int dexterity = 10);
    void test_default_equipment_is_unarmed_no_armor_no_shield();
    void test_owned_lists_are_independent_arrays();
    void test_equip_owned_weapon_succeeds();
    void test_equip_unowned_weapon_is_rejected();
    void test_unarmed_is_always_equippable_without_ownership();
    void test_equip_weapon_checks_minimum_dexterity();
    void test_equip_unknown_weapon_id_is_safe();
    void test_two_handed_weapon_removes_shield();
    void test_one_handed_weapon_auto_equips_best_owned_shield();
    void test_one_handed_weapon_falls_back_to_small_shield();
    void test_one_handed_weapon_leaves_no_shield_if_none_owned();
    void test_incompatible_shield_on_two_handed_weapon_is_rejected();
    void test_equip_owned_armor_succeeds();
    void test_clothing_is_always_equippable_without_ownership();
    void test_equip_armor_checks_minimum_strength();
    void test_equip_unowned_armor_is_rejected();
    void test_equip_unknown_armor_id_is_safe();
    void test_equip_owned_shield_with_compatible_weapon_succeeds();
    void test_unequip_shield_always_succeeds();
    void test_game_state_equip_weapon_emits_character_updated_signal();
    void test_game_state_rejected_equip_does_not_emit_signal();
    Ref<CharacterData> _bare_character();
    void test_an_unowned_weapon_falls_back_to_bare_hands();
    void test_unowned_armor_and_shield_fall_back_too();
    void test_index_zero_is_never_touched();
    void test_owned_equipment_survives_untouched();
};

String TestEquipmentService::suite_name() {
    return "equipment_service"_s;
}

Ref<CharacterData> TestEquipmentService::_character(Int strength, Int dexterity) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->strength = strength;
    character->dexterity = dexterity;
    return character;
}

// --- CharacterData ---

void TestEquipmentService::test_default_equipment_is_unarmed_no_armor_no_shield() {
    Ref<CharacterData> character = _character();
    assert_eq(character->equipped_weapon_id, 0);
    assert_eq(character->equipped_armor_id, 0);
    assert_eq(character->equipped_shield_id, -1);
    assert_true(character->owned_weapon_ids.is_empty());
}

void TestEquipmentService::test_owned_lists_are_independent_arrays() {
    Ref<CharacterData> a = _character();
    Ref<CharacterData> b = _character();
    a->owned_weapon_ids.append(1);
    assert_true(b->owned_weapon_ids.is_empty(), "keine gemeinsame Referenz zwischen Instanzen"_s);
}

// --- EquipmentService: Waffe ---

void TestEquipmentService::test_equip_owned_weapon_succeeds() {
    Ref<CharacterData> character = _character(10, 10);
    character->owned_weapon_ids = array_of<Int>({1});
    Ref<EquipmentResult> result = EquipmentService::equip_weapon(character, 1);
    assert_true(result->success);
    assert_eq(character->equipped_weapon_id, 1);
}

void TestEquipmentService::test_equip_unowned_weapon_is_rejected() {
    Ref<CharacterData> character = _character(10, 10);
    Ref<EquipmentResult> result = EquipmentService::equip_weapon(character, 1);
    assert_false(result->success);
    assert_eq(result->blocked_reason, "not_owned"_s);
    assert_eq(character->equipped_weapon_id, 0, "abgelehnter Wechsel darf den Zustand nicht aendern"_s);
}

void TestEquipmentService::test_unarmed_is_always_equippable_without_ownership() {
    Ref<CharacterData> character = _character(10, 10);
    character->equipped_weapon_id = 1;
    character->owned_weapon_ids = array_of<Int>({1});
    Ref<EquipmentResult> result = EquipmentService::equip_weapon(character, 0);
    assert_true(result->success);
    assert_eq(character->equipped_weapon_id, 0);
}

void TestEquipmentService::test_equip_weapon_checks_minimum_dexterity() {
    // ZWEIHAENDER (Index 10) verlangt Mindestgeschick 13.
    Ref<CharacterData> character = _character(10, 5);
    character->owned_weapon_ids = array_of<Int>({10});
    Ref<EquipmentResult> result = EquipmentService::equip_weapon(character, 10);
    assert_false(result->success);
    assert_eq(result->blocked_reason, "insufficient_dexterity"_s);
}

void TestEquipmentService::test_equip_unknown_weapon_id_is_safe() {
    Ref<CharacterData> character = _character();
    Ref<EquipmentResult> result = EquipmentService::equip_weapon(character, 9999);
    assert_false(result->success);
    assert_eq(result->blocked_reason, "unknown_item"_s);
}

// --- Zweihand/Schild-Interaktion ---

void TestEquipmentService::test_two_handed_weapon_removes_shield() {
    Ref<CharacterData> character = _character(15, 15);
    character->owned_weapon_ids = array_of<Int>({
        10  // ZWEIHAENDER
    });
    character->owned_shield_ids = array_of<Int>({
        1  // GROSSER SCHILD
    });
    character->equipped_shield_id = 1;
    Ref<EquipmentResult> result = EquipmentService::equip_weapon(character, 10);
    assert_true(result->success);
    assert_eq(character->equipped_shield_id, -1, "Zweihandwaffe muss den Schild entfernen"_s);
}

void TestEquipmentService::test_one_handed_weapon_auto_equips_best_owned_shield() {
    Ref<CharacterData> character = _character(10, 10);
    character->owned_weapon_ids = array_of<Int>({1});
    character->owned_shield_ids = array_of<Int>({
        0, 1  // beide Schilde im Besitz
    });
    Ref<EquipmentResult> result = EquipmentService::equip_weapon(character, 1);
    assert_true(result->success);
    assert_eq(character->equipped_shield_id, 1, "grosser Schild wird bevorzugt (Analyse Abschnitt 3)"_s);
}

void TestEquipmentService::test_one_handed_weapon_falls_back_to_small_shield() {
    Ref<CharacterData> character = _character(10, 10);
    character->owned_weapon_ids = array_of<Int>({1});
    character->owned_shield_ids = array_of<Int>({0});
    EquipmentService::equip_weapon(character, 1);
    assert_eq(character->equipped_shield_id, 0);
}

void TestEquipmentService::test_one_handed_weapon_leaves_no_shield_if_none_owned() {
    Ref<CharacterData> character = _character(10, 10);
    character->owned_weapon_ids = array_of<Int>({1});
    EquipmentService::equip_weapon(character, 1);
    assert_eq(character->equipped_shield_id, -1);
}

void TestEquipmentService::test_incompatible_shield_on_two_handed_weapon_is_rejected() {
    Ref<CharacterData> character = _character(15, 15);
    character->owned_weapon_ids = array_of<Int>({10});
    character->owned_shield_ids = array_of<Int>({1});
    EquipmentService::equip_weapon(character, 10);  // ZWEIHAENDER, entfernt Schild
    Ref<EquipmentResult> result = EquipmentService::equip_shield(character, 1);
    assert_false(result->success);
    assert_eq(result->blocked_reason, "weapon_incompatible"_s);
    assert_eq(character->equipped_shield_id, -1);
}

// --- EquipmentService: Ruestung ---

void TestEquipmentService::test_equip_owned_armor_succeeds() {
    Ref<CharacterData> character = _character(10, 10);
    character->owned_armor_ids = array_of<Int>({2});
    Ref<EquipmentResult> result = EquipmentService::equip_armor(character, 2);
    assert_true(result->success);
    assert_eq(character->equipped_armor_id, 2);
}

void TestEquipmentService::test_clothing_is_always_equippable_without_ownership() {
    Ref<CharacterData> character = _character(10, 10);
    character->equipped_armor_id = 2;
    character->owned_armor_ids = array_of<Int>({2});
    Ref<EquipmentResult> result = EquipmentService::equip_armor(character, 0);
    assert_true(result->success);
    assert_eq(character->equipped_armor_id, 0);
}

void TestEquipmentService::test_equip_armor_checks_minimum_strength() {
    // RITTERRUESTUNG (Index 5) verlangt Mindeststaerke 14.
    Ref<CharacterData> character = _character(5, 10);
    character->owned_armor_ids = array_of<Int>({5});
    Ref<EquipmentResult> result = EquipmentService::equip_armor(character, 5);
    assert_false(result->success);
    assert_eq(result->blocked_reason, "insufficient_strength"_s);
}

void TestEquipmentService::test_equip_unowned_armor_is_rejected() {
    Ref<CharacterData> character = _character(10, 10);
    Ref<EquipmentResult> result = EquipmentService::equip_armor(character, 3);
    assert_false(result->success);
    assert_eq(result->blocked_reason, "not_owned"_s);
}

void TestEquipmentService::test_equip_unknown_armor_id_is_safe() {
    Ref<CharacterData> character = _character();
    Ref<EquipmentResult> result = EquipmentService::equip_armor(character, 9999);
    assert_false(result->success);
    assert_eq(result->blocked_reason, "unknown_item"_s);
}

// --- EquipmentService: Schild direkt ---

void TestEquipmentService::test_equip_owned_shield_with_compatible_weapon_succeeds() {
    Ref<CharacterData> character = _character(10, 10);
    character->owned_shield_ids = array_of<Int>({0});
    Ref<EquipmentResult> result = EquipmentService::equip_shield(character, 0);
    assert_true(result->success);
    assert_eq(character->equipped_shield_id, 0);
}

void TestEquipmentService::test_unequip_shield_always_succeeds() {
    Ref<CharacterData> character = _character(10, 10);
    character->owned_shield_ids = array_of<Int>({0});
    EquipmentService::equip_shield(character, 0);
    Ref<EquipmentResult> result = EquipmentService::unequip_shield(character);
    assert_true(result->success);
    assert_eq(character->equipped_shield_id, -1);
}

// --- GameStateData-Debughook + Signal ---

void TestEquipmentService::test_game_state_equip_weapon_emits_character_updated_signal() {
    Ref<GameStateData> state = make<GameStateData>();
    state->reset_for_tests();
    state->character->dexterity = 10;
    state->character->owned_weapon_ids = array_of<Int>({1});
    Array received;
    state->character_updated.connect(lambda(this, [=, this](Ref<CharacterData> character) mutable -> void { received.append(character); }));
    Ref<EquipmentResult> result = state->equip_weapon(1);
    assert_true(result->success);
    assert_eq(received.size(), 1);
    assert_eq(state->character->equipped_weapon_id, 1);
    state->queue_free();
}

void TestEquipmentService::test_game_state_rejected_equip_does_not_emit_signal() {
    Ref<GameStateData> state = make<GameStateData>();
    state->reset_for_tests();
    Array received_count = array({0});
    state->character_updated.connect(lambda(this, [=, this](Variant _c) mutable -> void { received_count.set(0, received_count[0] + 1); }));
    state->equip_weapon(1);  // nicht im Besitz
    assert_eq(received_count[0], 0);
    state->queue_free();
}

Ref<CharacterData> TestEquipmentService::_bare_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->strength = 20;
    character->dexterity = 20;
    return character;
}

// `twna` Z. 471: `J=PEEK(49246):IFJTHENIFPEEK(49247+J)=0THENPOKE49246,0`.
// Wer eine Waffe traegt, die er nicht besitzt, steht danach mit blossen
// Haenden da.
void TestEquipmentService::test_an_unowned_weapon_falls_back_to_bare_hands() {
    Ref<CharacterData> character = _bare_character();
    character->equipped_weapon_id = SPELL_WING_INDEX;
    assert_eq(EquipmentService::normalize_equipment(character), 1);
    assert_eq(character->equipped_weapon_id, EquipmentCatalog::UNARMED_WEAPON_INDEX);
}

// Z. 472 fuer die Ruestung, Z. 473 fuer den Schild -- dieselbe Form.
void TestEquipmentService::test_unowned_armor_and_shield_fall_back_too() {
    Ref<CharacterData> character = _bare_character();
    character->equipped_armor_id = MAGIC_ARMOR_INDEX;
    character->equipped_shield_id = LARGE_SHIELD_INDEX;
    assert_eq(EquipmentService::normalize_equipment(character), 2);
    assert_eq(character->equipped_armor_id, EquipmentCatalog::DEFAULT_ARMOR_INDEX);
    assert_eq(character->equipped_shield_id, EquipmentCatalog::NO_SHIELD_INDEX);
}

// Das `IFJTHEN` vor der Besitzpruefung ueberspringt Index 0: HAENDE und
// KLEIDUNG sind immer verfuegbar und stehen in keiner Besitzliste.
void TestEquipmentService::test_index_zero_is_never_touched() {
    Ref<CharacterData> character = _bare_character();
    character->equipped_weapon_id = EquipmentCatalog::UNARMED_WEAPON_INDEX;
    character->equipped_armor_id = EquipmentCatalog::DEFAULT_ARMOR_INDEX;
    character->equipped_shield_id = EquipmentCatalog::NO_SHIELD_INDEX;
    assert_eq(EquipmentService::normalize_equipment(character), 0, "Index 0 steht in keiner Besitzliste und darf trotzdem bleiben"_s);
    assert_eq(character->equipped_weapon_id, EquipmentCatalog::UNARMED_WEAPON_INDEX);
    assert_eq(character->equipped_armor_id, EquipmentCatalog::DEFAULT_ARMOR_INDEX);
}

// Gegenprobe: was rechtmaessig getragen wird, bleibt. Ohne diesen Test waere
// auch eine Fassung gruen, die alles auf die Grundausstattung zuruecksetzt.
void TestEquipmentService::test_owned_equipment_survives_untouched() {
    Ref<CharacterData> character = _bare_character();
    TypedArray<Int> weapons = array_of<Int>({SPELL_WING_INDEX});
    TypedArray<Int> armors = array_of<Int>({MAGIC_ARMOR_INDEX});
    TypedArray<Int> shields = array_of<Int>({LARGE_SHIELD_INDEX});
    character->owned_weapon_ids = weapons;
    character->owned_armor_ids = armors;
    character->owned_shield_ids = shields;
    character->equipped_weapon_id = SPELL_WING_INDEX;
    character->equipped_armor_id = MAGIC_ARMOR_INDEX;
    character->equipped_shield_id = LARGE_SHIELD_INDEX;
    assert_eq(EquipmentService::normalize_equipment(character), 0);
    assert_eq(character->equipped_weapon_id, SPELL_WING_INDEX);
    assert_eq(character->equipped_armor_id, MAGIC_ARMOR_INDEX);
    assert_eq(character->equipped_shield_id, LARGE_SHIELD_INDEX);
}

static const ClassBinder<TestEquipmentService> binder_TestEquipmentService(
    "TestEquipmentService", "res://tests/test_equipment_service.gd", [](ClassInfo& c) {
        c.test(
            "test_default_equipment_is_unarmed_no_armor_no_shield",
            &TestEquipmentService::test_default_equipment_is_unarmed_no_armor_no_shield);
        c.test("test_owned_lists_are_independent_arrays", &TestEquipmentService::test_owned_lists_are_independent_arrays);
        c.test("test_equip_owned_weapon_succeeds", &TestEquipmentService::test_equip_owned_weapon_succeeds);
        c.test("test_equip_unowned_weapon_is_rejected", &TestEquipmentService::test_equip_unowned_weapon_is_rejected);
        c.test(
            "test_unarmed_is_always_equippable_without_ownership",
            &TestEquipmentService::test_unarmed_is_always_equippable_without_ownership);
        c.test("test_equip_weapon_checks_minimum_dexterity", &TestEquipmentService::test_equip_weapon_checks_minimum_dexterity);
        c.test("test_equip_unknown_weapon_id_is_safe", &TestEquipmentService::test_equip_unknown_weapon_id_is_safe);
        c.test("test_two_handed_weapon_removes_shield", &TestEquipmentService::test_two_handed_weapon_removes_shield);
        c.test(
            "test_one_handed_weapon_auto_equips_best_owned_shield",
            &TestEquipmentService::test_one_handed_weapon_auto_equips_best_owned_shield);
        c.test(
            "test_one_handed_weapon_falls_back_to_small_shield", &TestEquipmentService::test_one_handed_weapon_falls_back_to_small_shield);
        c.test(
            "test_one_handed_weapon_leaves_no_shield_if_none_owned",
            &TestEquipmentService::test_one_handed_weapon_leaves_no_shield_if_none_owned);
        c.test(
            "test_incompatible_shield_on_two_handed_weapon_is_rejected",
            &TestEquipmentService::test_incompatible_shield_on_two_handed_weapon_is_rejected);
        c.test("test_equip_owned_armor_succeeds", &TestEquipmentService::test_equip_owned_armor_succeeds);
        c.test(
            "test_clothing_is_always_equippable_without_ownership",
            &TestEquipmentService::test_clothing_is_always_equippable_without_ownership);
        c.test("test_equip_armor_checks_minimum_strength", &TestEquipmentService::test_equip_armor_checks_minimum_strength);
        c.test("test_equip_unowned_armor_is_rejected", &TestEquipmentService::test_equip_unowned_armor_is_rejected);
        c.test("test_equip_unknown_armor_id_is_safe", &TestEquipmentService::test_equip_unknown_armor_id_is_safe);
        c.test(
            "test_equip_owned_shield_with_compatible_weapon_succeeds",
            &TestEquipmentService::test_equip_owned_shield_with_compatible_weapon_succeeds);
        c.test("test_unequip_shield_always_succeeds", &TestEquipmentService::test_unequip_shield_always_succeeds);
        c.test(
            "test_game_state_equip_weapon_emits_character_updated_signal",
            &TestEquipmentService::test_game_state_equip_weapon_emits_character_updated_signal);
        c.test(
            "test_game_state_rejected_equip_does_not_emit_signal",
            &TestEquipmentService::test_game_state_rejected_equip_does_not_emit_signal);
        c.test("test_an_unowned_weapon_falls_back_to_bare_hands", &TestEquipmentService::test_an_unowned_weapon_falls_back_to_bare_hands);
        c.test("test_unowned_armor_and_shield_fall_back_too", &TestEquipmentService::test_unowned_armor_and_shield_fall_back_too);
        c.test("test_index_zero_is_never_touched", &TestEquipmentService::test_index_zero_is_never_touched);
        c.test("test_owned_equipment_survives_untouched", &TestEquipmentService::test_owned_equipment_survives_untouched);
    });

}  // namespace ddd
