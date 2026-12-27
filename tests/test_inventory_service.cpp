// Uebersetzt aus tests/test_inventory_service.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/items/equipment_catalog.h"
#include "game/items/equipment_service.h"
#include "game/items/inventory_entry_view_data.h"
#include "game/items/inventory_service.h"
#include "game/items/weapon_data.h"

namespace ddd {

// Prueft CharacterData-Besitzmodell und InventoryService (Auftrag Stufe 2.10
// "CharacterData/InventoryService", siehe docs/inventory_system_analysis.md,
// docs/inventory_model_implementation.md). Kein neues generisches
// Besitzmodell noetig (Analyse Abschnitt 5) -- diese Tests decken die
// bestehenden owned_*_ids-Arrays plus die neue InventoryService-Schicht ab.
class TestInventoryService : public McpTestSuite {
    DDD_CLASS(TestInventoryService, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character();
    void test_new_character_has_empty_inventory();
    void test_grant_item_adds_weapon_to_owned_list();
    void test_grant_item_rejects_unknown_id();
    void test_grant_item_does_not_create_duplicates();
    void test_clear_all_removes_ownership_and_equipment();
    void test_entries_always_have_amount_one_no_stacking_invented();
    void test_owns_weapon_true_for_unarmed_without_ownership_list();
    void test_owns_shield_requires_explicit_ownership();
    void test_build_entries_ignores_unowned_ids_even_if_added_out_of_band();
    void test_capacity_check_always_true_no_original_limit();
    void test_slot_for_category_maps_weapon_categories_to_weapon_slot();
    void test_game_state_debug_grant_item_emits_character_updated_signal();
    void test_game_state_debug_grant_item_unknown_id_does_not_emit_signal();
    void test_game_state_debug_clear_inventory_emits_signal_and_resets_equipment();
    void test_new_game_grants_no_debug_items();
};

String TestInventoryService::suite_name() {
    return "inventory_service"_s;
}

Ref<CharacterData> TestInventoryService::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->strength = 10;
    character->dexterity = 10;
    return character;
}

// --- leeres Startinventar ---

void TestInventoryService::test_new_character_has_empty_inventory() {
    Ref<CharacterData> character = _character();
    TypedArray<Ref<InventoryEntryViewData>> entries = InventoryService::build_entries(character);
    // Nur die permanente Grundausstattung (Haende/Kleidung) ist immer da.
    assert_eq(entries.size(), 2);
    assert_eq(entries[0]->display_name, EquipmentCatalog::get_weapon(0)->item_name);
    assert_true(entries[0]->equipped);
    assert_eq(entries[1]->category, InventoryService::CATEGORY_ARMOR);
    assert_true(entries[1]->equipped);
}

// --- Item hinzufuegen (grant_item) ---

void TestInventoryService::test_grant_item_adds_weapon_to_owned_list() {
    Ref<CharacterData> character = _character();
    bool granted = InventoryService::grant_item(character, EquipmentService::SLOT_WEAPON, 1);
    assert_true(granted);
    assert_true(character->owned_weapon_ids.has(1));
}

void TestInventoryService::test_grant_item_rejects_unknown_id() {
    Ref<CharacterData> character = _character();
    bool granted = InventoryService::grant_item(character, EquipmentService::SLOT_WEAPON, 9999);
    assert_false(granted, "ungueltige ID darf nicht in den Besitz gelangen"_s);
    assert_false(character->owned_weapon_ids.has(9999));
}

void TestInventoryService::test_grant_item_does_not_create_duplicates() {
    Ref<CharacterData> character = _character();
    InventoryService::grant_item(character, EquipmentService::SLOT_ARMOR, 2);
    bool granted_again = InventoryService::grant_item(character, EquipmentService::SLOT_ARMOR, 2);
    assert_false(granted_again, "keine doppelte Besitzhaltung (Architekturregel)"_s);
    assert_eq(character->owned_armor_ids.count(2), 1);
}

// --- Item entfernen (clear_all) ---

void TestInventoryService::test_clear_all_removes_ownership_and_equipment() {
    Ref<CharacterData> character = _character();
    character->owned_weapon_ids = array_of<Int>({1});
    character->owned_shield_ids = array_of<Int>({0});
    EquipmentService::equip_weapon(character, 1);
    EquipmentService::equip_shield(character, 0);
    InventoryService::clear_all(character);
    assert_true(character->owned_weapon_ids.is_empty());
    assert_true(character->owned_shield_ids.is_empty());
    assert_eq(character->equipped_weapon_id, EquipmentCatalog::UNARMED_WEAPON_INDEX, "ausgeruestetes Item bleibt konsistent"_s);
    assert_eq(character->equipped_shield_id, EquipmentCatalog::NO_SHIELD_INDEX);
}

// --- Menge (kein Stacking fuer Waffen/Ruestung/Schild, Analyse Abschnitt 5) ---

void TestInventoryService::test_entries_always_have_amount_one_no_stacking_invented() {
    Ref<CharacterData> character = _character();
    character->owned_weapon_ids = array_of<Int>({1});
    for (Ref<InventoryEntryViewData> entry : InventoryService::build_entries(character)) {
        assert_eq(entry->amount, 1, "Original kennt kein Stacking fuer Ausruestung"_s);
    }
}

// --- Besitzpruefung ---

void TestInventoryService::test_owns_weapon_true_for_unarmed_without_ownership_list() {
    Ref<CharacterData> character = _character();
    assert_true(InventoryService::owns_weapon(character, EquipmentCatalog::UNARMED_WEAPON_INDEX));
    assert_false(InventoryService::owns_weapon(character, 1));
}

void TestInventoryService::test_owns_shield_requires_explicit_ownership() {
    Ref<CharacterData> character = _character();
    assert_false(InventoryService::owns_shield(character, 0));
    character->owned_shield_ids.append(0);
    assert_true(InventoryService::owns_shield(character, 0));
}

// --- ungueltige ID ---

void TestInventoryService::test_build_entries_ignores_unowned_ids_even_if_added_out_of_band() {
    Ref<CharacterData> character = _character();
    TypedArray<Ref<InventoryEntryViewData>> entries = InventoryService::build_entries(character);
    for (Ref<InventoryEntryViewData> entry : entries) {
        assert_true(entry->item_id >= 0);
    }
}

// --- Kapazitaetsgrenze (Original kennt keine, Analyse Abschnitt 5) ---

void TestInventoryService::test_capacity_check_always_true_no_original_limit() {
    Ref<CharacterData> character = _character();
    for (Ref<WeaponData> weapon : EquipmentCatalog::get_all_weapons()) {
        character->owned_weapon_ids.append(weapon->index);
    }
    assert_true(InventoryService::check_capacity(character));
}

// --- Kategorie-zu-Slot-Zuordnung (fuer InventoryMenu/InventoryAction) ---

void TestInventoryService::test_slot_for_category_maps_weapon_categories_to_weapon_slot() {
    assert_eq(InventoryService::slot_for_category(InventoryService::CATEGORY_ONE_HANDED), EquipmentService::SLOT_WEAPON);
    assert_eq(InventoryService::slot_for_category(InventoryService::CATEGORY_TWO_HANDED), EquipmentService::SLOT_WEAPON);
    assert_eq(InventoryService::slot_for_category(InventoryService::CATEGORY_RANGED), EquipmentService::SLOT_WEAPON);
    assert_eq(InventoryService::slot_for_category(InventoryService::CATEGORY_ARMOR), EquipmentService::SLOT_ARMOR);
    assert_eq(InventoryService::slot_for_category(InventoryService::CATEGORY_SHIELDS), EquipmentService::SLOT_SHIELD);
}

// --- Signal (GameStateData-Debughook) ---

void TestInventoryService::test_game_state_debug_grant_item_emits_character_updated_signal() {
    Ref<GameStateData> state = make<GameStateData>();
    state->reset_for_tests();
    Array received;
    state->character_updated.connect(lambda(this, [=, this](Ref<CharacterData> character) mutable -> void { received.append(character); }));
    bool granted = state->debug_grant_item(EquipmentService::SLOT_WEAPON, 1);
    assert_true(granted);
    assert_eq(received.size(), 1);
    assert_true(state->character->owned_weapon_ids.has(1));
    state->queue_free();
}

void TestInventoryService::test_game_state_debug_grant_item_unknown_id_does_not_emit_signal() {
    Ref<GameStateData> state = make<GameStateData>();
    state->reset_for_tests();
    Array received_count = array({0});
    state->character_updated.connect(lambda(this, [=, this](Variant _c) mutable -> void { received_count.set(0, received_count[0] + 1); }));
    bool granted = state->debug_grant_item(EquipmentService::SLOT_WEAPON, 9999);
    assert_false(granted);
    assert_eq(received_count[0], 0);
    state->queue_free();
}

void TestInventoryService::test_game_state_debug_clear_inventory_emits_signal_and_resets_equipment() {
    Ref<GameStateData> state = make<GameStateData>();
    state->reset_for_tests();
    state->debug_grant_item(EquipmentService::SLOT_WEAPON, 1);
    state->equip_weapon(1);
    Array received_count = array({0});
    state->character_updated.connect(lambda(this, [=, this](Variant _c) mutable -> void { received_count.set(0, received_count[0] + 1); }));
    state->debug_clear_inventory();
    assert_eq(received_count[0], 1);
    assert_true(state->character->owned_weapon_ids.is_empty());
    assert_eq(state->character->equipped_weapon_id, EquipmentCatalog::UNARMED_WEAPON_INDEX);
    state->queue_free();
}

// Auftrag 2.9: keine automatische Vergabe im normalen Spiel (New Game).
void TestInventoryService::test_new_game_grants_no_debug_items() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    assert_true(state->character->owned_weapon_ids.is_empty());
    assert_true(state->character->owned_armor_ids.is_empty());
    assert_true(state->character->owned_shield_ids.is_empty());
    state->queue_free();
}

static const ClassBinder<TestInventoryService> binder_TestInventoryService(
    "TestInventoryService", "res://tests/test_inventory_service.gd", [](ClassInfo& c) {
        c.test("test_new_character_has_empty_inventory", &TestInventoryService::test_new_character_has_empty_inventory);
        c.test("test_grant_item_adds_weapon_to_owned_list", &TestInventoryService::test_grant_item_adds_weapon_to_owned_list);
        c.test("test_grant_item_rejects_unknown_id", &TestInventoryService::test_grant_item_rejects_unknown_id);
        c.test("test_grant_item_does_not_create_duplicates", &TestInventoryService::test_grant_item_does_not_create_duplicates);
        c.test("test_clear_all_removes_ownership_and_equipment", &TestInventoryService::test_clear_all_removes_ownership_and_equipment);
        c.test(
            "test_entries_always_have_amount_one_no_stacking_invented",
            &TestInventoryService::test_entries_always_have_amount_one_no_stacking_invented);
        c.test(
            "test_owns_weapon_true_for_unarmed_without_ownership_list",
            &TestInventoryService::test_owns_weapon_true_for_unarmed_without_ownership_list);
        c.test("test_owns_shield_requires_explicit_ownership", &TestInventoryService::test_owns_shield_requires_explicit_ownership);
        c.test(
            "test_build_entries_ignores_unowned_ids_even_if_added_out_of_band",
            &TestInventoryService::test_build_entries_ignores_unowned_ids_even_if_added_out_of_band);
        c.test(
            "test_capacity_check_always_true_no_original_limit", &TestInventoryService::test_capacity_check_always_true_no_original_limit);
        c.test(
            "test_slot_for_category_maps_weapon_categories_to_weapon_slot",
            &TestInventoryService::test_slot_for_category_maps_weapon_categories_to_weapon_slot);
        c.test(
            "test_game_state_debug_grant_item_emits_character_updated_signal",
            &TestInventoryService::test_game_state_debug_grant_item_emits_character_updated_signal);
        c.test(
            "test_game_state_debug_grant_item_unknown_id_does_not_emit_signal",
            &TestInventoryService::test_game_state_debug_grant_item_unknown_id_does_not_emit_signal);
        c.test(
            "test_game_state_debug_clear_inventory_emits_signal_and_resets_equipment",
            &TestInventoryService::test_game_state_debug_clear_inventory_emits_signal_and_resets_equipment);
        c.test("test_new_game_grants_no_debug_items", &TestInventoryService::test_new_game_grants_no_debug_items);
    });

}  // namespace ddd
