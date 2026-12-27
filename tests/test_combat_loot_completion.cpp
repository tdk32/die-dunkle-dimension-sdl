// Uebersetzt aus tests/test_combat_loot_completion.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_completion_result.h"
#include "game/combat/combat_completion_service.h"
#include "game/combat/combat_state.h"
#include "game/loot/combat_loot_result.h"
#include "game/loot/loot_item_result.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Prueft die Integration von Beute in CombatCompletionService (Aufgabenstufe
// 3, siehe docs/combat_loot_analysis.md Abschnitt 2.2/2.4/2.5/3). Nutzt
// denselben Bruecken-Begegnungsaufbau wie tests/test_combat_completion.gd
// ("Brueckentrolle" = TROLL, Kategorie Monster, daher immer gold-berechtigt).
class TestCombatLootCompletion : public McpTestSuite {
    DDD_CLASS(TestCombatLootCompletion, McpTestSuite)
public:
    String suite_name() override;
    Ref<WorldEncounterData> _bridge_encounter();
    Ref<CharacterData> _character();
    Ref<CombatState> _victorious_combat(Int seed_value);
    Ref<CombatState> _defeated_combat(Int seed_value);
    Ref<CombatState> _escaped_combat(Int seed_value);
    void test_victory_credits_rolled_gold_to_character();
    void test_victory_block_is_banner_blank_line_then_gold_without_experience();
    void test_repeated_complete_call_does_not_double_credit_gold();
    void test_defeat_awards_no_gold();
    void test_escape_awards_no_gold();
    void test_defeat_message_never_mentions_gold();
    void test_victory_collects_configured_test_items_into_inventory();
    void test_defeat_does_not_collect_items();
};

String TestCombatLootCompletion::suite_name() {
    return "combat_loot_completion"_s;
}

Ref<WorldEncounterData> TestCombatLootCompletion::_bridge_encounter() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("loot_completion_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(58, 84);
    encounter->player_level = 2;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

Ref<CharacterData> TestCombatLootCompletion::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 2;
    character->vitality = 99;
    character->vitality_max = 99;
    character->gold = 0;
    return character;
}

Ref<CombatState> TestCombatLootCompletion::_victorious_combat(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(_bridge_encounter(), rng);
    combat->character = _character();
    combat->return_world_position = Vector2i(58, 84);
    combat->enemy_actors = TypedArray<Ref<CombatActorState>>();
    combat->combat_finished = true;
    combat->victory = true;
    combat->defeated_enemy_ids = array_of<String>({"enemy_0"_s});
    combat->total_experience_awarded = 12;
    combat->character->experience = 12;
    return combat;
}

Ref<CombatState> TestCombatLootCompletion::_defeated_combat(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(_bridge_encounter(), rng);
    combat->character = _character();
    combat->character->vitality = 0;
    combat->return_world_position = Vector2i(58, 84);
    combat->combat_finished = true;
    combat->defeat = true;
    combat->defeat_cause = "MONSTER"_s;
    return combat;
}

Ref<CombatState> TestCombatLootCompletion::_escaped_combat(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(_bridge_encounter(), rng);
    combat->character = _character();
    combat->return_world_position = Vector2i(58, 84);
    combat->player_actor->position = Vector2i(0, 5);
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::MOVE;
    action->direction = Vector2i::LEFT;
    action->source_position = combat->player_actor->position;
    action->target_position = combat->player_actor->position + Vector2i::LEFT;
    combat->apply_player_action(action);
    assert_true(combat->escaped, "Testvoraussetzung: Flucht muss ausgeloest worden sein"_s);
    return combat;
}

// --- Sieg: Gold wird gutgeschrieben ---

void TestCombatLootCompletion::test_victory_credits_rolled_gold_to_character() {
    Ref<CombatState> combat = _victorious_combat(101);
    Int rolled_gold = combat->loot_result->gold_total;
    assert_gt(rolled_gold, 0, "Brueckentrolle ist Kategorie Monster -- Gold muss gewuerfelt worden sein"_s);
    Ref<CombatCompletionResult> result = CombatCompletionService::complete(combat);
    assert_eq(combat->character->gold, rolled_gold);
    assert_eq(result->loot_result->gold_collected, rolled_gold);
    assert_true(combat->gold_awarded);
    assert_true(combat->loot_collection_processed);
}

// Originalaufbau des Kampfabschlusses (Live-VICE-Bildschirmspeicher
// 2026-08-06, siehe docs/combat_message_flow_analysis.md Abschnitt 12):
// "----- SIEG -----" / (Leerzeile) / "DU ERBEUTEST" / "<n> GOLDSTÜCKE!" /
// (Leerzeile). Die Erfahrung erscheint AUSSCHLIESSLICH beim Tod des
// jeweiligen Gegners (GOSUB535) und wird hier NICHT wiederholt -- Z. 157
// springt direkt nach Z. 255-258, ohne jede Erfahrungsausgabe.
void TestCombatLootCompletion::test_victory_block_is_banner_blank_line_then_gold_without_experience() {
    Ref<CombatState> combat = _victorious_combat(102);
    Ref<CombatCompletionResult> result = CombatCompletionService::complete(combat);
    assert_eq(result->messages, array_of<String>({"----- SIEG -----"_s, ""_s}));
    assert_eq(result->loot_messages[0], "DU ERBEUTEST"_s);
    assert_true(result->loot_messages[1].ends_with("GOLDSTÜCKE!"_s));
    assert_eq(result->loot_messages[2], ""_s, "abschliessende Leerzeile (Z. 257)"_s);
    for (String message : result->messages + result->loot_messages) {
        assert_false(message.begins_with("ERFAHRUNG:"_s), "das Original wiederholt die Erfahrung beim Kampfabschluss nicht"_s);
    }
}

void TestCombatLootCompletion::test_repeated_complete_call_does_not_double_credit_gold() {
    Ref<CombatState> combat = _victorious_combat(103);
    Ref<CombatCompletionResult> first = CombatCompletionService::complete(combat);
    Int gold_after_first = combat->character->gold;
    Ref<CombatCompletionResult> second = CombatCompletionService::complete(combat);
    assert_eq(combat->character->gold, gold_after_first, "zweiter complete()-Aufruf darf kein weiteres Gold gutschreiben"_s);
    assert_false(second->progression_processed);
}

// --- Niederlage/Flucht: kein Gold ---

void TestCombatLootCompletion::test_defeat_awards_no_gold() {
    Ref<CombatState> combat = _defeated_combat(104);
    assert_gt(combat->loot_result->gold_total, 0, "Testvoraussetzung: Gold waere gewuerfelt worden"_s);
    Ref<CombatCompletionResult> result = CombatCompletionService::complete(combat);
    assert_eq(combat->character->gold, 0, "Niederlage vergibt niemals Gold (Abschnitt 2.5)"_s);
    assert_eq(result->loot_result->gold_collected, 0);
    assert_false(combat->gold_awarded);
}

void TestCombatLootCompletion::test_escape_awards_no_gold() {
    Ref<CombatState> combat = _escaped_combat(105);
    Ref<CombatCompletionResult> result = CombatCompletionService::complete(combat);
    assert_eq(combat->character->gold, 0, "Flucht vergibt niemals Gold (Abschnitt 2.4, manuals/manual.md Z. 3001)"_s);
    assert_eq(result->loot_result->gold_collected, 0);
}

void TestCombatLootCompletion::test_defeat_message_never_mentions_gold() {
    Ref<CombatState> combat = _defeated_combat(106);
    Ref<CombatCompletionResult> result = CombatCompletionService::complete(combat);
    assert_false(result->messages.any(lambda(this, [=, this](String m) mutable -> bool { return m.contains("GOLDST"_s); })));
}

// --- Items (nur ueber synthetische Testdaten, kein Originalvorbild) ---

void TestCombatLootCompletion::test_victory_collects_configured_test_items_into_inventory() {
    Ref<CombatState> combat = _victorious_combat(107);
    Ref<LootItemResult> item = make<LootItemResult>();
    item->item_id = 1;
    item->category = "weapon"_s;
    item->amount = 1;
    item->supported = true;
    combat->loot_result->item_results = array_of<Ref<LootItemResult>>({item});
    Ref<CombatCompletionResult> result = CombatCompletionService::complete(combat);
    assert_true(combat->character->owned_weapon_ids.has(1));
    assert_eq(result->loot_result->item_collection_results.size(), 1);
    assert_true(result->loot_result->item_collection_results[0]->accepted);
}

void TestCombatLootCompletion::test_defeat_does_not_collect_items() {
    Ref<CombatState> combat = _defeated_combat(108);
    Ref<LootItemResult> item = make<LootItemResult>();
    item->item_id = 1;
    item->category = "weapon"_s;
    item->supported = true;
    combat->loot_result->item_results = array_of<Ref<LootItemResult>>({item});
    CombatCompletionService::complete(combat);
    assert_false(combat->character->owned_weapon_ids.has(1), "Niederlage darf keine Gegenstaende uebernehmen"_s);
}

static const ClassBinder<TestCombatLootCompletion> binder_TestCombatLootCompletion(
    "TestCombatLootCompletion", "res://tests/test_combat_loot_completion.gd", [](ClassInfo& c) {
        c.test("test_victory_credits_rolled_gold_to_character", &TestCombatLootCompletion::test_victory_credits_rolled_gold_to_character);
        c.test(
            "test_victory_block_is_banner_blank_line_then_gold_without_experience",
            &TestCombatLootCompletion::test_victory_block_is_banner_blank_line_then_gold_without_experience);
        c.test(
            "test_repeated_complete_call_does_not_double_credit_gold",
            &TestCombatLootCompletion::test_repeated_complete_call_does_not_double_credit_gold);
        c.test("test_defeat_awards_no_gold", &TestCombatLootCompletion::test_defeat_awards_no_gold);
        c.test("test_escape_awards_no_gold", &TestCombatLootCompletion::test_escape_awards_no_gold);
        c.test("test_defeat_message_never_mentions_gold", &TestCombatLootCompletion::test_defeat_message_never_mentions_gold);
        c.test(
            "test_victory_collects_configured_test_items_into_inventory",
            &TestCombatLootCompletion::test_victory_collects_configured_test_items_into_inventory);
        c.test("test_defeat_does_not_collect_items", &TestCombatLootCompletion::test_defeat_does_not_collect_items);
    });

}  // namespace ddd
