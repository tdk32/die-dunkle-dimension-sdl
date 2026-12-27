// Uebersetzt aus tests/test_new_game_flow.gd
#include "tests/suite.h"

#include "game/boot/runtime_state_rebuild_service.h"
#include "game/character/character_creation_rules.h"
#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/quest_item_state.h"
#include "game/quests/quest_state_service.h"

namespace ddd {

class TestNewGameFlow : public McpTestSuite {
    DDD_CLASS(TestNewGameFlow, McpTestSuite)
public:
    // Beliebiges Beispielflag fuer den Speicher-/Ladedurchlauf. Frueher
    // stand hier ein BANNBRECHER-Flag -- das gibt es nicht mehr, weil die
    // Bannbrecher-Kartenwirkung im Original nicht dauerhaft ist (siehe
    // docs/bannbrecher_persistence_measurement.md).
    inline static const String WORLD_FLAG = "original_49353_treasure_uyrp_found"_s;
    inline static const String QUEST_ID = "king_mubrak_location_reward"_s;

    String suite_name() override;
    void test_rebuild_discards_all_previous_runtime_state();
    void test_character_creation_supplies_original_defaults_after_rebuild();
};

String TestNewGameFlow::suite_name() {
    return "new_game_flow"_s;
}

void TestNewGameFlow::test_rebuild_discards_all_previous_runtime_state() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    Ref<CharacterData> old_character = state->character;
    old_character->character_name = "ALT"_s;
    old_character->gold = 999;
    old_character->known_spell_ids = array_of<Int>({5});
    state->game_flag_state->set_flag(WORLD_FLAG, true);
    state->quest_item_state->amounts.set("crystal_shard"_s, 1);
    state->quest_state_service->mark_completed(QUEST_ID);
    state->enter_location(GameStateData::AREA_TRISDIC, Vector2i(8, 9));
    Ref<RuntimeStateRebuildService> service = make<RuntimeStateRebuildService>();
    assert_true(service->rebuild_for_new_game(state));
    assert_true(state->character == nullptr);
    assert_true(state->character != old_character);
    assert_false(state->game_flag_state->has_flag(WORLD_FLAG));
    assert_eq(to_int(state->quest_item_state->amounts.get("crystal_shard"_s, 0)), 0);
    assert_false(state->quest_state_service->is_completed(QUEST_ID));
    assert_eq(state->player_map_position, GameStateData::NEW_GAME_START_POSITION);
    assert_eq(state->current_area_id, GameStateData::AREA_OVERWORLD);
}

void TestNewGameFlow::test_character_creation_supplies_original_defaults_after_rebuild() {
    Ref<GameStateData> state = make<GameStateData>();
    make<RuntimeStateRebuildService>()->rebuild_for_new_game(state);
    Ref<CharacterCreationRules> rules = make<CharacterCreationRules>();
    Ref<CharacterData> character = rules->create_base_character("GARION"_s, CharacterData::Gender::MALE);
    rules->finalize_start_state(character);
    state->apply_character_creation_result(character);
    assert_eq(state->character->gold, 0);
    assert_eq(state->character->food, 50);
    assert_eq(state->character->known_spell_ids.size(), 0);
    assert_eq(state->character->ingredient_quantities, array({0, 0, 0, 0, 0, 0, 0, 0}));
    assert_eq(state->player_map_position, GameStateData::NEW_GAME_START_POSITION);
}

static const ClassBinder<TestNewGameFlow> binder_TestNewGameFlow("TestNewGameFlow", "res://tests/test_new_game_flow.gd", [](ClassInfo& c) {
    c.test("test_rebuild_discards_all_previous_runtime_state", &TestNewGameFlow::test_rebuild_discards_all_previous_runtime_state);
    c.test(
        "test_character_creation_supplies_original_defaults_after_rebuild",
        &TestNewGameFlow::test_character_creation_supplies_original_defaults_after_rebuild);
});

}  // namespace ddd
