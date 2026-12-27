// Uebersetzt aus tests/test_save_load_end_to_end.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/map/world_tile_types.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/quest_item_state.h"
#include "game/quests/quest_state_service.h"
#include "game/savegame/save_game_operation_result.h"
#include "game/savegame/save_game_repository.h"
#include "game/savegame/save_game_serializer.h"
#include "game/savegame/save_game_snapshot_service.h"
#include "game/savegame/save_load_controller.h"
#include "game/world/travel_state.h"

namespace ddd {

class TestSaveLoadEndToEnd : public McpTestSuite {
    DDD_CLASS(TestSaveLoadEndToEnd, McpTestSuite)
public:
    inline static const String QUEST_ID = "king_mubrak_location_reward"_s;
    inline static const String MUBRAK_FLAG = "original_49352_mubrak_reported_to_king"_s;
    // Beliebiges Beispielflag fuer den Durchlauf. Frueher stand hier ein
    // BANNBRECHER-Flag -- die gibt es nicht mehr, siehe
    // docs/bannbrecher_persistence_measurement.md.
    inline static const String WORLD_FLAG = "original_49353_treasure_uyrp_found"_s;
    inline static const String BLASROHR_FLAG = "original_49260_blasrohr_obtained"_s;
    inline static const String MAGIC_ARMOR_FLAG = "original_49272_magic_armor_obtained"_s;
    inline static const String ELBENBOGEN_FLAG = "original_49264_elbenbogen_obtained"_s;
    inline static const String EICHENDOLCH_FLAG = "original_49349_eichendolch_obtained"_s;

    String suite_name() override;
    void test_full_persistent_state_survives_repository_reload();
    void test_newer_version_load_is_rejected_without_state_change();
    void test_travel_mode_and_parked_vehicles_survive_a_save_load_cycle();
};

String TestSaveLoadEndToEnd::suite_name() {
    return "save_load_end_to_end"_s;
}

void TestSaveLoadEndToEnd::test_full_persistent_state_survives_repository_reload() {
    Ref<SaveLoadController> controller = make<SaveLoadController>();
    controller->repository = make<SaveGameRepository>("user://savegames_e2e_test"_s);
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "E2E"_s;
    state->character->strength = 12;
    state->character->level = 4;
    state->character->experience = 2222;
    state->character->vitality = 42;
    state->character->vitality_max = 99;
    state->character->astral_energy = 70;
    state->character->astral_energy_max = 100;
    state->character->gold = 2100;
    state->character->food = 55;
    state->character->equipped_weapon_id = 1;
    state->character->owned_weapon_ids = array_of<Int>({1});
    state->character->known_spell_ids = array_of<Int>({5, 7});
    state->character->ingredient_quantities = array_of<Int>({0, 0, 0, 0, 1, 1, 0, 1});
    state->player_map_position = Vector2i(70, 80);
    state->enter_location(GameStateData::AREA_TRISDIC, Vector2i(8, 9));
    state->game_flag_state->set_flag(MUBRAK_FLAG, true);
    state->game_flag_state->set_flag(WORLD_FLAG, true);
    state->game_flag_state->set_flag(BLASROHR_FLAG, true);
    state->game_flag_state->set_flag(MAGIC_ARMOR_FLAG, true);
    state->game_flag_state->set_flag(ELBENBOGEN_FLAG, true);
    state->game_flag_state->set_flag(EICHENDOLCH_FLAG, true);
    state->quest_item_state->grant_quest_item("blasrohr"_s);
    state->quest_item_state->grant_quest_item("elbenbogen"_s);
    state->quest_item_state->grant_quest_item("eichendolch"_s);
    state->quest_state_service->mark_completed(QUEST_ID);
    assert_true(controller->save_game(state, "world"_s)->success);
    state->character->gold = 1;
    state->character->astral_energy = 1;
    state->game_flag_state->set_flag(MUBRAK_FLAG, false);
    state->quest_item_state->consume_quest_item("blasrohr"_s);
    Ref<SaveLoadController> fresh_controller = make<SaveLoadController>();
    fresh_controller->repository = make<SaveGameRepository>("user://savegames_e2e_test"_s);
    Ref<GameStateData> fresh_state = make<GameStateData>();
    fresh_state->begin_new_game();
    assert_true(fresh_controller->load_game_into(fresh_state)->success);
    assert_eq(fresh_state->character->character_name, "E2E"_s);
    assert_eq(fresh_state->character->gold, 2100);
    assert_eq(fresh_state->character->astral_energy, 70);
    assert_eq(fresh_state->character->known_spell_ids, array({5, 7}));
    assert_true(fresh_state->game_flag_state->has_flag(MUBRAK_FLAG));
    assert_true(fresh_state->game_flag_state->has_flag(WORLD_FLAG));
    assert_true(fresh_state->game_flag_state->has_flag(BLASROHR_FLAG));
    assert_true(fresh_state->game_flag_state->has_flag(MAGIC_ARMOR_FLAG));
    assert_true(fresh_state->game_flag_state->has_flag(ELBENBOGEN_FLAG));
    assert_true(fresh_state->game_flag_state->has_flag(EICHENDOLCH_FLAG));
    assert_true(fresh_state->quest_item_state->has_quest_item("blasrohr"_s));
    assert_true(fresh_state->quest_item_state->has_quest_item("elbenbogen"_s));
    assert_true(fresh_state->quest_item_state->has_quest_item("eichendolch"_s));
    assert_true(fresh_state->quest_state_service->is_completed(QUEST_ID));
    assert_eq(fresh_state->player_map_position, Vector2i(70, 80));
    assert_eq(fresh_state->current_area_id, GameStateData::AREA_TRISDIC);
}

void TestSaveLoadEndToEnd::test_newer_version_load_is_rejected_without_state_change() {
    Ref<SaveGameSerializer> serializer = make<SaveGameSerializer>();
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "OLD"_s;
    Ref<SaveGameData> save = make<SaveGameSnapshotService>()->create_snapshot(state, state->character, 1);
    Dictionary data = serializer->to_dictionary(save);
    data.set("format_version"_s, 99);
    assert_true(serializer->from_dictionary(data) == nullptr);
}

// Fortbewegungsart UND abgestellte Fahrzeuge gehoeren in den Spielstand: im
// Original liegen beide in den 209 gespeicherten Bytes ab $C000 (BASIC
// Z. 612), im Port in `travel_state` (siehe TravelState).
void TestSaveLoadEndToEnd::test_travel_mode_and_parked_vehicles_survive_a_save_load_cycle() {
    Ref<SaveLoadController> controller = make<SaveLoadController>();
    controller->repository = make<SaveGameRepository>("user://savegames_travel_test"_s);
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->travel_state->acquire_vehicle(TravelState::Mode::SHIP, TravelState::SHIP_ANCHOR_POSITION);
    state->travel_state->acquire_vehicle(TravelState::Mode::FLYING_MOUNT, Vector2i(70, 20));
    state->travel_state->board(TravelState::Mode::FLYING_MOUNT);
    assert_true(controller->save_game(state, "world"_s)->success);
    Ref<SaveLoadController> fresh_controller = make<SaveLoadController>();
    fresh_controller->repository = make<SaveGameRepository>("user://savegames_travel_test"_s);
    Ref<GameStateData> fresh_state = make<GameStateData>();
    fresh_state->begin_new_game();
    assert_true(fresh_controller->load_game_into(fresh_state)->success);
    assert_eq(fresh_state->get_travel_mode(), WorldTileTypes::TravelMode::FLIGHT);
    assert_eq(
        fresh_state->travel_state->vehicle_positions[TravelState::Mode::SHIP], TravelState::SHIP_ANCHOR_POSITION,
        "Das abgestellte Schiff muss dort wieder liegen, wo es geankert hat"_s);
    assert_eq(
        fresh_state->travel_state->vehicle_positions[TravelState::Mode::FLYING_MOUNT], TravelState::STOWED,
        "Das bestiegene Flugtier liegt auf keinem Feld (255/255)"_s);
}

static const ClassBinder<TestSaveLoadEndToEnd> binder_TestSaveLoadEndToEnd(
    "TestSaveLoadEndToEnd", "res://tests/test_save_load_end_to_end.gd", [](ClassInfo& c) {
        c.test(
            "test_full_persistent_state_survives_repository_reload",
            &TestSaveLoadEndToEnd::test_full_persistent_state_survives_repository_reload);
        c.test(
            "test_newer_version_load_is_rejected_without_state_change",
            &TestSaveLoadEndToEnd::test_newer_version_load_is_rejected_without_state_change);
        c.test(
            "test_travel_mode_and_parked_vehicles_survive_a_save_load_cycle",
            &TestSaveLoadEndToEnd::test_travel_mode_and_parked_vehicles_survive_a_save_load_cycle);
    });

}  // namespace ddd
