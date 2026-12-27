// Uebersetzt aus tests/test_save_game_snapshot_service.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/quest_item_state.h"
#include "game/quests/quest_state_service.h"
#include "game/savegame/save_game_data.h"
#include "game/savegame/save_game_snapshot_service.h"

namespace ddd {

class TestSaveGameSnapshotService : public McpTestSuite {
    DDD_CLASS(TestSaveGameSnapshotService, McpTestSuite)
public:
    inline static const String QUEST_ID = "king_mubrak_location_reward"_s;
    inline static const String MUBRAK_FLAG = "original_49352_mubrak_reported_to_king"_s;
    // Beliebiges Beispielflag fuer den Speicher-/Ladedurchlauf. Frueher
    // stand hier ein BANNBRECHER-Flag -- das gibt es nicht mehr, weil die
    // Bannbrecher-Kartenwirkung im Original nicht dauerhaft ist (siehe
    // docs/bannbrecher_persistence_measurement.md).
    inline static const String WORLD_FLAG = "original_49353_treasure_uyrp_found"_s;

    String suite_name() override;
    Ref<GameStateData> _state();
    void test_snapshot_contains_full_runtime_state();
    void test_snapshot_is_deep_copy();
};

String TestSaveGameSnapshotService::suite_name() {
    return "save_game_snapshot_service"_s;
}

Ref<GameStateData> TestSaveGameSnapshotService::_state() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "JÖRG"_s;
    state->character->gender = CharacterData::Gender::MALE;
    state->character->difficulty = CharacterData::Difficulty::HARD;
    state->character->strength = 12;
    state->character->dexterity = 11;
    state->character->intelligence = 10;
    state->character->charisma = 9;
    state->character->attack = 8;
    state->character->defense = 7;
    state->character->level = 3;
    state->character->experience = 1234;
    state->character->vitality = 44;
    state->character->vitality_max = 99;
    state->character->astral_energy = 55;
    state->character->astral_energy_max = 88;
    state->character->gold = 2100;
    state->character->food = 66;
    state->character->poison_level = 2;
    state->character->stunned = true;
    state->character->stun_turns_remaining = 4;
    state->character->equipped_weapon_id = 1;
    state->character->equipped_armor_id = 2;
    state->character->equipped_shield_id = 3;
    state->character->owned_weapon_ids = array_of<Int>({1, 2});
    state->character->owned_armor_ids = array_of<Int>({2});
    state->character->owned_shield_ids = array_of<Int>({3});
    state->character->known_spell_ids = array_of<Int>({1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16});
    state->character->ingredient_quantities = array_of<Int>({1, 2, 3, 4, 5, 6, 7, 8});
    state->character->active_effects = array({"S"_s, "G"_s});
    state->character->active_effect_turns = dict({{"S"_s, 5}, {"G"_s, 9}});
    state->player_map_position = Vector2i(70, 80);
    state->saved_world_position = Vector2i(64, 89);
    state->enter_location(GameStateData::AREA_TRISDIC, Vector2i(5, 6));
    state->game_flag_state->set_flag(MUBRAK_FLAG, true);
    state->game_flag_state->set_flag(WORLD_FLAG, true);
    state->quest_item_state->grant_quest_item("crystal_shard"_s);
    state->quest_state_service->mark_step(QUEST_ID, "report_mubrak_coordinates"_s);
    state->quest_state_service->mark_completed(QUEST_ID);
    return state;
}

void TestSaveGameSnapshotService::test_snapshot_contains_full_runtime_state() {
    Ref<GameStateData> state = _state();
    Ref<SaveGameData> save = make<SaveGameSnapshotService>()->create_snapshot(state, state->character, 1);
    assert_eq(save->character["name"_s], "JÖRG"_s);
    assert_eq(save->inventory["gold"_s], 2100);
    assert_eq(invoke(save->magic["known_spell_ids"_s], "size"_s), 16);
    assert_eq(save->magic["ingredient_quantities"_s][7], 8);
    assert_eq(save->world["player_map_position"_s], dict({{"x"_s, 70}, {"y"_s, 80}}));
    assert_eq(save->locations["current_area_id"_s], GameStateData::AREA_TRISDIC);
    assert_true(save->flags["values"_s][MUBRAK_FLAG].to<bool>());
    assert_true(save->quest_items["amounts"_s]["crystal_shard"_s] >= 1);
    assert_true(invoke(save->quests["completed"_s], "has"_s, QUEST_ID).to<bool>());
    // Bewusst leer: der BANNBRECHER war der einzige Erzeuger, und seine
    // Wirkung ist im Original nicht dauerhaft (siehe
    // docs/bannbrecher_persistence_measurement.md). Der Abschnitt bleibt
    // im Format v1 als Platz fuer eine kuenftige echte Kartenmutation.
    assert_eq(invoke(save->map_mutations["applied"_s], "size"_s), 0);
}

void TestSaveGameSnapshotService::test_snapshot_is_deep_copy() {
    Ref<GameStateData> state = _state();
    Ref<SaveGameData> save = make<SaveGameSnapshotService>()->create_snapshot(state, state->character, 1);
    state->character->known_spell_ids.clear();
    state->character->ingredient_quantities.set(0, 99);
    state->game_flag_state->set_flag(MUBRAK_FLAG, false);
    assert_eq(invoke(save->magic["known_spell_ids"_s], "size"_s), 16);
    assert_eq(save->magic["ingredient_quantities"_s][0], 1);
    assert_true(save->flags["values"_s][MUBRAK_FLAG].to<bool>());
}

static const ClassBinder<TestSaveGameSnapshotService> binder_TestSaveGameSnapshotService(
    "TestSaveGameSnapshotService", "res://tests/test_save_game_snapshot_service.gd", [](ClassInfo& c) {
        c.test("test_snapshot_contains_full_runtime_state", &TestSaveGameSnapshotService::test_snapshot_contains_full_runtime_state);
        c.test("test_snapshot_is_deep_copy", &TestSaveGameSnapshotService::test_snapshot_is_deep_copy);
    });

}  // namespace ddd
