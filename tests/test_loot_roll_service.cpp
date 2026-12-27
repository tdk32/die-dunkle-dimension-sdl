// Uebersetzt aus tests/test_loot_roll_service.gd
#include "tests/suite.h"

#include "game/combat/combat_actor_state.h"
#include "game/loot/combat_loot_result.h"
#include "game/loot/loot_item_result.h"
#include "game/loot/loot_roll_result.h"
#include "game/loot/loot_roll_service.h"
#include "game/loot/loot_table_data.h"

namespace ddd {

// Prueft LootRollService (Aufgabenstufe 2, siehe docs/combat_loot_analysis.md).
// Die Item-Wurflogik hat KEIN Originalvorbild (Abschnitt 0/9) -- sie wird
// deshalb ausschliesslich ueber lokal konstruierte Testtabellen geprueft
// (nie ueber data/loot/enemy_loot_tables.json, das item_rolls immer leer
// haelt). Die Goldlogik nutzt echte Produktionskategorien (TROLL=Monster,
// RIESENAFFE=Tier, siehe data/enemies/combat_enemy_stats.json).
class TestLootRollService : public McpTestSuite {
    DDD_CLASS(TestLootRollService, McpTestSuite)
public:
    static constexpr Int TROLL_INDEX = 22;
    static constexpr Int RIESENAFFE_INDEX = 18;

    String suite_name() override;
    Ref<CombatActorState> _actor(Int combat_index, String actor_id = "enemy_0"_s);
    Ref<LootTableData> _table(Dictionary overrides);
    Dictionary _entry(Dictionary overrides);
    void test_no_drop_when_table_has_no_item_rolls();
    void test_guaranteed_drop_always_included_regardless_of_rng();
    void test_weighted_drop_with_weight_one_always_hits();
    void test_weighted_drop_with_weight_zero_never_hits();
    void test_multiple_drops_respect_maximum_drops_cap();
    void test_duplicate_item_id_disallowed_by_default();
    void test_amount_is_rolled_within_configured_range();
    void test_unsupported_category_is_marked_but_not_dropped_silently();
    void test_roll_combat_loot_awards_gold_for_monster_category();
    void test_roll_combat_loot_awards_no_gold_for_animal_category();
    void test_roll_combat_loot_only_first_enemy_slot_decides_gold_eligibility();
    void test_roll_combat_loot_with_no_enemies_reports_error();
    void test_roll_combat_loot_with_unknown_combat_index_reports_error();
};

String TestLootRollService::suite_name() {
    return "loot_roll_service"_s;
}

Ref<CombatActorState> TestLootRollService::_actor(Int combat_index, String actor_id) {
    Ref<CombatActorState> actor = make<CombatActorState>();
    actor->actor_instance_id = actor_id;
    actor->actor_kind = CombatActorState::ActorKind::ENEMY;
    actor->metadata = dict({{"combat_index"_s, combat_index}});
    return actor;
}

Ref<LootTableData> TestLootRollService::_table(Dictionary overrides) {
    Dictionary base = dict(
        {{"id"_s, "test_table"_s},
         {"enemy_id"_s, -1},
         {"category"_s, 1},
         {"gold_rule"_s, dict({{"type"_s, "none"_s}, {"eligible"_s, false}})},
         {"item_rolls"_s, Array()},
         {"maximum_drops"_s, 0},
         {"allow_duplicates"_s, false}});
    base.merge(overrides, true);
    return LootTableData::from_dict(base);
}

Dictionary TestLootRollService::_entry(Dictionary overrides) {
    Dictionary base = dict(
        {{"item_id"_s, 1},
         {"category"_s, "weapon"_s},
         {"weight"_s, 1.0},
         {"minimum_amount"_s, 1},
         {"maximum_amount"_s, 1},
         {"guaranteed"_s, false},
         {"unique"_s, false}});
    base.merge(overrides, true);
    return base;
}

// --- roll_enemy_loot (Item-Infrastruktur, ohne Originalvorbild) ---

void TestLootRollService::test_no_drop_when_table_has_no_item_rolls() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<LootTableData> table = _table(dict({{"item_rolls"_s, Array()}}));
    Ref<LootRollResult> result = LootRollService::roll_enemy_loot(_actor(TROLL_INDEX), table, rng);
    assert_true(result->valid);
    assert_true(result->item_results.is_empty());
}

void TestLootRollService::test_guaranteed_drop_always_included_regardless_of_rng() {
    Ref<LootTableData> table =
        _table(dict({{"item_rolls"_s, array({_entry(dict({{"item_id"_s, 3}, {"guaranteed"_s, true}, {"weight"_s, 0.0}}))})}}));
    for (Int seed_value : array_of<Int>({1, 2, 3, 4, 5})) {
        Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
        rng->set_seed(seed_value);
        Ref<LootRollResult> result = LootRollService::roll_enemy_loot(_actor(TROLL_INDEX), table, rng);
        assert_eq(result->item_results.size(), 1, "Garantierter Drop muss unabhaengig vom Wurf enthalten sein"_s);
        assert_eq(result->item_results[0]->item_id, 3);
        assert_true(result->item_results[0]->guaranteed);
    }
}

void TestLootRollService::test_weighted_drop_with_weight_one_always_hits() {
    Ref<LootTableData> table =
        _table(dict({{"item_rolls"_s, array({_entry(dict({{"item_id"_s, 5}, {"guaranteed"_s, false}, {"weight"_s, 1.0}}))})}}));
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(7);
    Ref<LootRollResult> result = LootRollService::roll_enemy_loot(_actor(TROLL_INDEX), table, rng);
    assert_eq(result->item_results.size(), 1);
}

void TestLootRollService::test_weighted_drop_with_weight_zero_never_hits() {
    Ref<LootTableData> table =
        _table(dict({{"item_rolls"_s, array({_entry(dict({{"item_id"_s, 5}, {"guaranteed"_s, false}, {"weight"_s, 0.0}}))})}}));
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(7);
    Ref<LootRollResult> result = LootRollService::roll_enemy_loot(_actor(TROLL_INDEX), table, rng);
    assert_true(result->item_results.is_empty());
}

void TestLootRollService::test_multiple_drops_respect_maximum_drops_cap() {
    Ref<LootTableData> table = _table(dict(
        {{"item_rolls"_s,
          array({_entry(dict({{"item_id"_s, 1}, {"guaranteed"_s, true}})), _entry(dict({{"item_id"_s, 2}, {"guaranteed"_s, true}}))})},
         {"maximum_drops"_s, 1}}));
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<LootRollResult> result = LootRollService::roll_enemy_loot(_actor(TROLL_INDEX), table, rng);
    assert_eq(result->item_results.size(), 1, "maximum_drops=1 darf nicht ueberschritten werden"_s);
}

void TestLootRollService::test_duplicate_item_id_disallowed_by_default() {
    Ref<LootTableData> table = _table(dict(
        {{"item_rolls"_s,
          array({_entry(dict({{"item_id"_s, 4}, {"guaranteed"_s, true}})), _entry(dict({{"item_id"_s, 4}, {"guaranteed"_s, true}}))})},
         {"allow_duplicates"_s, false}}));
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<LootRollResult> result = LootRollService::roll_enemy_loot(_actor(TROLL_INDEX), table, rng);
    assert_eq(result->item_results.size(), 1, "ohne allow_duplicates darf dieselbe Item-ID nur einmal fallen"_s);
}

void TestLootRollService::test_amount_is_rolled_within_configured_range() {
    Ref<LootTableData> table = _table(dict(
        {{"item_rolls"_s,
          array({_entry(dict({{"item_id"_s, 6}, {"guaranteed"_s, true}, {"minimum_amount"_s, 2}, {"maximum_amount"_s, 5}}))})}}));
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(3);
    for (Int i = 0; i < 10; ++i) {
        Ref<LootRollResult> result = LootRollService::roll_enemy_loot(_actor(TROLL_INDEX), table, rng);
        Int amount = result->item_results[0]->amount;
        assert_true(amount >= 2 && amount <= 5, "Menge %d ausserhalb [2,5]"_s % amount);
    }
}

void TestLootRollService::test_unsupported_category_is_marked_but_not_dropped_silently() {
    Ref<LootTableData> table =
        _table(dict({{"item_rolls"_s, array({_entry(dict({{"item_id"_s, 1}, {"category"_s, "consumable"_s}, {"guaranteed"_s, true}}))})}}));
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<LootRollResult> result = LootRollService::roll_enemy_loot(_actor(TROLL_INDEX), table, rng);
    assert_eq(result->item_results.size(), 1);
    assert_false(result->item_results[0]->supported);
}

// --- roll_combat_loot (Gold, Originalformel) ---

void TestLootRollService::test_roll_combat_loot_awards_gold_for_monster_category() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(5);
    TypedArray<Ref<CombatActorState>> enemies = array_of<Ref<CombatActorState>>({_actor(TROLL_INDEX)});
    Ref<CombatLootResult> result = LootRollService::roll_combat_loot(enemies, 3, 2, rng);
    assert_true(result->errors.is_empty());
    assert_true(result->generation_processed);
    assert_gt(result->gold_total, 0);
    assert_eq(result->eligible_enemy_ids, array({"enemy_0"_s}));
}

void TestLootRollService::test_roll_combat_loot_awards_no_gold_for_animal_category() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(5);
    TypedArray<Ref<CombatActorState>> enemies = array_of<Ref<CombatActorState>>({_actor(RIESENAFFE_INDEX)});
    Ref<CombatLootResult> result = LootRollService::roll_combat_loot(enemies, 3, 2, rng);
    assert_true(result->generation_processed);
    assert_eq(result->gold_total, 0);
}

void TestLootRollService::test_roll_combat_loot_only_first_enemy_slot_decides_gold_eligibility() {
    // Z. 70: PEEK(50900+M(0)) -- nur der erste Slot entscheidet. Gemischte
    // Begegnungen gibt es im Port seit 2026-08-09 wirklich
    // (EnemyGroupCompositionService); der Klammerzusatz "aktuell im Projekt
    // nicht vorkommend" stand hier bis 2026-08-20 und war veraltet.
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(5);
    TypedArray<Ref<CombatActorState>> enemies =
        array_of<Ref<CombatActorState>>({_actor(RIESENAFFE_INDEX, "enemy_0"_s), _actor(TROLL_INDEX, "enemy_1"_s)});
    Ref<CombatLootResult> result = LootRollService::roll_combat_loot(enemies, 3, 2, rng);
    assert_eq(result->gold_total, 0, "erster Slot ist Tier -- kein Gold, obwohl der zweite Slot Monster ist"_s);
}

void TestLootRollService::test_roll_combat_loot_with_no_enemies_reports_error() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<CombatLootResult> result = LootRollService::roll_combat_loot(TypedArray<Ref<CombatActorState>>(), 1, 1, rng);
    assert_false(result->errors.is_empty());
    assert_false(result->generation_processed);
}

void TestLootRollService::test_roll_combat_loot_with_unknown_combat_index_reports_error() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    TypedArray<Ref<CombatActorState>> enemies = array_of<Ref<CombatActorState>>({_actor(-1)});
    Ref<CombatLootResult> result = LootRollService::roll_combat_loot(enemies, 1, 1, rng);
    assert_false(result->errors.is_empty());
}

static const ClassBinder<TestLootRollService> binder_TestLootRollService(
    "TestLootRollService", "res://tests/test_loot_roll_service.gd", [](ClassInfo& c) {
        c.test("test_no_drop_when_table_has_no_item_rolls", &TestLootRollService::test_no_drop_when_table_has_no_item_rolls);
        c.test(
            "test_guaranteed_drop_always_included_regardless_of_rng",
            &TestLootRollService::test_guaranteed_drop_always_included_regardless_of_rng);
        c.test("test_weighted_drop_with_weight_one_always_hits", &TestLootRollService::test_weighted_drop_with_weight_one_always_hits);
        c.test("test_weighted_drop_with_weight_zero_never_hits", &TestLootRollService::test_weighted_drop_with_weight_zero_never_hits);
        c.test("test_multiple_drops_respect_maximum_drops_cap", &TestLootRollService::test_multiple_drops_respect_maximum_drops_cap);
        c.test("test_duplicate_item_id_disallowed_by_default", &TestLootRollService::test_duplicate_item_id_disallowed_by_default);
        c.test("test_amount_is_rolled_within_configured_range", &TestLootRollService::test_amount_is_rolled_within_configured_range);
        c.test(
            "test_unsupported_category_is_marked_but_not_dropped_silently",
            &TestLootRollService::test_unsupported_category_is_marked_but_not_dropped_silently);
        c.test(
            "test_roll_combat_loot_awards_gold_for_monster_category",
            &TestLootRollService::test_roll_combat_loot_awards_gold_for_monster_category);
        c.test(
            "test_roll_combat_loot_awards_no_gold_for_animal_category",
            &TestLootRollService::test_roll_combat_loot_awards_no_gold_for_animal_category);
        c.test(
            "test_roll_combat_loot_only_first_enemy_slot_decides_gold_eligibility",
            &TestLootRollService::test_roll_combat_loot_only_first_enemy_slot_decides_gold_eligibility);
        c.test(
            "test_roll_combat_loot_with_no_enemies_reports_error",
            &TestLootRollService::test_roll_combat_loot_with_no_enemies_reports_error);
        c.test(
            "test_roll_combat_loot_with_unknown_combat_index_reports_error",
            &TestLootRollService::test_roll_combat_loot_with_unknown_combat_index_reports_error);
    });

}  // namespace ddd
