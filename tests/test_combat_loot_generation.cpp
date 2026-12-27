// Uebersetzt aus tests/test_combat_loot_generation.gd
#include "tests/suite.h"

#include "game/combat/combat_state.h"
#include "game/loot/combat_loot_result.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Prueft die Beutewurf-Integration in CombatState.initialize_from_encounter()
// (Aufgabenstufe 2, siehe docs/combat_loot_analysis.md Abschnitt 3: Wurf
// VOR dem ersten Spielerzug, unabhaengig vom Kampfausgang). Nutzt
// "Brueckentrolle" (TROLL, Kategorie Monster) -- identisch zum bereits
// bestehenden Testaufbau in tests/test_combat_completion.gd.
class TestCombatLootGeneration : public McpTestSuite {
    DDD_CLASS(TestCombatLootGeneration, McpTestSuite)
public:
    String suite_name() override;
    Ref<WorldEncounterData> _bridge_encounter(Int level = 3);
    void test_loot_result_is_populated_before_first_player_turn();
    void test_loot_generation_is_deterministic_for_identical_seed();
    void test_clear_resets_loot_fields();
    void test_loot_result_survives_enemy_defeats_during_combat();
};

String TestCombatLootGeneration::suite_name() {
    return "combat_loot_generation"_s;
}

Ref<WorldEncounterData> TestCombatLootGeneration::_bridge_encounter(Int level) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("loot_generation_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = 2;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(58, 84);
    encounter->player_level = level;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

void TestCombatLootGeneration::test_loot_result_is_populated_before_first_player_turn() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(11);
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(_bridge_encounter(), rng);
    assert_true(combat->is_initialized);
    assert_true(combat->loot_result != nullptr);
    assert_true(combat->loot_generated);
    assert_true(combat->loot_generation_processed);
    assert_true(combat->loot_result->generation_processed);
    assert_gt(combat->loot_result->gold_total, 0, "Brueckentrolle ist Kategorie Monster -- Gold muss gewuerfelt sein"_s);
    // Phase steht bereits auf PLAYER_TURN, obwohl der Beutewurf schon
    // abgeschlossen ist -- der Wurf liegt VOR der ersten Spielereingabe.
    assert_eq(combat->phase, CombatState::Phase::PLAYER_TURN);
}

void TestCombatLootGeneration::test_loot_generation_is_deterministic_for_identical_seed() {
    Ref<RandomNumberGenerator> rng_a = make<RandomNumberGenerator>();
    rng_a->set_seed(77);
    Ref<CombatState> combat_a = make<CombatState>();
    combat_a->initialize_from_encounter(_bridge_encounter(), rng_a);
    Ref<RandomNumberGenerator> rng_b = make<RandomNumberGenerator>();
    rng_b->set_seed(77);
    Ref<CombatState> combat_b = make<CombatState>();
    combat_b->initialize_from_encounter(_bridge_encounter(), rng_b);
    assert_eq(combat_a->loot_result->gold_total, combat_b->loot_result->gold_total);
}

void TestCombatLootGeneration::test_clear_resets_loot_fields() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(3);
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(_bridge_encounter(), rng);
    assert_true(combat->loot_result != nullptr);
    combat->clear();
    assert_true(combat->loot_result == nullptr);
    assert_false(combat->loot_generated);
    assert_false(combat->loot_generation_processed);
    assert_false(combat->loot_collection_processed);
    assert_false(combat->gold_awarded);
}

void TestCombatLootGeneration::test_loot_result_survives_enemy_defeats_during_combat() {
    // Original: G wird bei Kampfbeginn EINMALIG gewuerfelt (Z. 70) und bleibt
    // bis zum Sieg unveraendert, auch wenn zwischenzeitlich Gegner sterben.
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(21);
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(_bridge_encounter(), rng);
    Int gold_at_start = combat->loot_result->gold_total;
    combat->enemy_actors.clear();
    combat->combat_finished = true;
    combat->victory = true;
    assert_eq(combat->loot_result->gold_total, gold_at_start, "Beutewurf darf sich durch Kampfverlauf nicht mehr aendern"_s);
}

static const ClassBinder<TestCombatLootGeneration> binder_TestCombatLootGeneration(
    "TestCombatLootGeneration", "res://tests/test_combat_loot_generation.gd", [](ClassInfo& c) {
        c.test(
            "test_loot_result_is_populated_before_first_player_turn",
            &TestCombatLootGeneration::test_loot_result_is_populated_before_first_player_turn);
        c.test(
            "test_loot_generation_is_deterministic_for_identical_seed",
            &TestCombatLootGeneration::test_loot_generation_is_deterministic_for_identical_seed);
        c.test("test_clear_resets_loot_fields", &TestCombatLootGeneration::test_clear_resets_loot_fields);
        c.test(
            "test_loot_result_survives_enemy_defeats_during_combat",
            &TestCombatLootGeneration::test_loot_result_survives_enemy_defeats_during_combat);
    });

}  // namespace ddd
