// Uebersetzt aus tests/test_loot_collection_service.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/loot/gold_result.h"
#include "game/loot/loot_catalog.h"
#include "game/loot/loot_collection_service.h"
#include "game/loot/loot_item_result.h"

namespace ddd {

// Prueft LootCollectionService (Aufgabenstufen 2/3, siehe
// docs/combat_loot_analysis.md). Gold-Uebernahme hat ein Originalvorbild
// (automatisch, siehe test_gold_service.gd); Item-Uebernahme/-Ablehnung hat
// KEINES (Abschnitt 0) und wird deshalb nur strukturell gegen das bereits
// bestehende InventoryService-/EquipmentCatalog-Besitzmodell geprueft.
class TestLootCollectionService : public McpTestSuite {
    DDD_CLASS(TestLootCollectionService, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character();
    Ref<LootItemResult> _item(Int item_id, String category);
    void test_collect_gold_credits_character();
    void test_collect_gold_with_zero_is_noop();
    void test_collect_items_accepts_supported_weapon();
    void test_collect_items_accepts_supported_armor_and_shield();
    void test_collect_items_rejects_unsupported_category();
    void test_collect_items_rejects_already_owned_item();
    void test_collect_items_rejects_unknown_item_id();
    void test_collect_items_respects_explicit_player_rejection();
    void test_collect_items_with_multiple_entries_processes_each_independently();
};

String TestLootCollectionService::suite_name() {
    return "loot_collection_service"_s;
}

Ref<CharacterData> TestLootCollectionService::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 1;
    return character;
}

Ref<LootItemResult> TestLootCollectionService::_item(Int item_id, String category) {
    Ref<LootItemResult> item = make<LootItemResult>();
    item->item_id = item_id;
    item->category = category;
    item->amount = 1;
    item->supported = LootCatalog::is_item_supported(category);
    return item;
}

void TestLootCollectionService::test_collect_gold_credits_character() {
    Ref<CharacterData> character = _character();
    Ref<GoldResult> result = LootCollectionService::collect_gold(character, 42);
    assert_true(result->applied);
    assert_eq(character->gold, 42);
}

void TestLootCollectionService::test_collect_gold_with_zero_is_noop() {
    Ref<CharacterData> character = _character();
    Ref<GoldResult> result = LootCollectionService::collect_gold(character, 0);
    assert_false(result->applied);
    assert_eq(character->gold, 0);
}

void TestLootCollectionService::test_collect_items_accepts_supported_weapon() {
    Ref<CharacterData> character = _character();
    TypedArray<Ref<LootItemResult>> items = array_of<Ref<LootItemResult>>({_item(1, "weapon"_s)});
    TypedArray<Ref<LootItemResult>> processed = LootCollectionService::collect_items(character, items);
    assert_true(processed[0]->accepted);
    assert_false(processed[0]->rejected);
    assert_true(character->owned_weapon_ids.has(1));
}

void TestLootCollectionService::test_collect_items_accepts_supported_armor_and_shield() {
    Ref<CharacterData> character = _character();
    TypedArray<Ref<LootItemResult>> items = array_of<Ref<LootItemResult>>({_item(2, "armor"_s), _item(0, "shield"_s)});
    TypedArray<Ref<LootItemResult>> processed = LootCollectionService::collect_items(character, items);
    assert_true(processed[0]->accepted);
    assert_true(character->owned_armor_ids.has(2));
    assert_true(processed[1]->accepted);
    assert_true(character->owned_shield_ids.has(0));
}

void TestLootCollectionService::test_collect_items_rejects_unsupported_category() {
    Ref<CharacterData> character = _character();
    TypedArray<Ref<LootItemResult>> items = array_of<Ref<LootItemResult>>({_item(1, "consumable"_s)});
    TypedArray<Ref<LootItemResult>> processed = LootCollectionService::collect_items(character, items);
    assert_true(processed[0]->rejected);
    assert_false(processed[0]->accepted);
    assert_eq(processed[0]->blocked_reason, "unsupported_category"_s);
}

void TestLootCollectionService::test_collect_items_rejects_already_owned_item() {
    Ref<CharacterData> character = _character();
    character->owned_weapon_ids.append(1);
    TypedArray<Ref<LootItemResult>> items = array_of<Ref<LootItemResult>>({_item(1, "weapon"_s)});
    TypedArray<Ref<LootItemResult>> processed = LootCollectionService::collect_items(character, items);
    assert_true(processed[0]->rejected);
    assert_eq(processed[0]->blocked_reason, "already_owned"_s);
}

void TestLootCollectionService::test_collect_items_rejects_unknown_item_id() {
    Ref<CharacterData> character = _character();
    TypedArray<Ref<LootItemResult>> items = array_of<Ref<LootItemResult>>({_item(9999, "weapon"_s)});
    TypedArray<Ref<LootItemResult>> processed = LootCollectionService::collect_items(character, items);
    assert_true(processed[0]->rejected);
    assert_eq(processed[0]->blocked_reason, "unknown_item_id"_s);
}

void TestLootCollectionService::test_collect_items_respects_explicit_player_rejection() {
    Ref<CharacterData> character = _character();
    TypedArray<Ref<LootItemResult>> items = array_of<Ref<LootItemResult>>({_item(1, "weapon"_s), _item(2, "weapon"_s)});
    TypedArray<Ref<LootItemResult>> processed = LootCollectionService::collect_items(character, items, array_of<Int>({0}));
    assert_true(processed[0]->rejected);
    assert_eq(processed[0]->blocked_reason, "rejected_by_player"_s);
    assert_false(character->owned_weapon_ids.has(1));
    assert_true(processed[1]->accepted);
    assert_true(character->owned_weapon_ids.has(2));
}

void TestLootCollectionService::test_collect_items_with_multiple_entries_processes_each_independently() {
    Ref<CharacterData> character = _character();
    TypedArray<Ref<LootItemResult>> items = array_of<Ref<LootItemResult>>({_item(1, "weapon"_s), _item(1, "weapon"_s)});
    TypedArray<Ref<LootItemResult>> processed = LootCollectionService::collect_items(character, items);
    assert_true(processed[0]->accepted, "erste Aufnahme der Waffe muss gelingen"_s);
    assert_true(processed[1]->rejected, "zweite identische Waffe ist bereits im Besitz"_s);
    assert_eq(processed[1]->blocked_reason, "already_owned"_s);
}

static const ClassBinder<TestLootCollectionService> binder_TestLootCollectionService(
    "TestLootCollectionService", "res://tests/test_loot_collection_service.gd", [](ClassInfo& c) {
        c.test("test_collect_gold_credits_character", &TestLootCollectionService::test_collect_gold_credits_character);
        c.test("test_collect_gold_with_zero_is_noop", &TestLootCollectionService::test_collect_gold_with_zero_is_noop);
        c.test("test_collect_items_accepts_supported_weapon", &TestLootCollectionService::test_collect_items_accepts_supported_weapon);
        c.test(
            "test_collect_items_accepts_supported_armor_and_shield",
            &TestLootCollectionService::test_collect_items_accepts_supported_armor_and_shield);
        c.test(
            "test_collect_items_rejects_unsupported_category", &TestLootCollectionService::test_collect_items_rejects_unsupported_category);
        c.test("test_collect_items_rejects_already_owned_item", &TestLootCollectionService::test_collect_items_rejects_already_owned_item);
        c.test("test_collect_items_rejects_unknown_item_id", &TestLootCollectionService::test_collect_items_rejects_unknown_item_id);
        c.test(
            "test_collect_items_respects_explicit_player_rejection",
            &TestLootCollectionService::test_collect_items_respects_explicit_player_rejection);
        c.test(
            "test_collect_items_with_multiple_entries_processes_each_independently",
            &TestLootCollectionService::test_collect_items_with_multiple_entries_processes_each_independently);
    });

}  // namespace ddd
