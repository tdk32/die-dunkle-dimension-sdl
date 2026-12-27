// Uebersetzt aus tests/test_load_game_flow.gd
#include "tests/suite.h"

#include "game/boot/runtime_state_rebuild_service.h"
#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/quest_item_state.h"
#include "game/quests/quest_state_service.h"
#include "game/savegame/save_game_data.h"
#include "game/savegame/save_game_operation_result.h"
#include "game/savegame/save_game_repository.h"
#include "game/savegame/save_load_controller.h"

namespace ddd {

class TestLoadGameFlow : public McpTestSuite {
    DDD_CLASS(TestLoadGameFlow, McpTestSuite)
public:
    inline static const String BASE_DIR = "user://boot_load_flow_test"_s;
    inline static const String QUEST_ID = "king_mubrak_location_reward"_s;
    // Beliebiges Beispielflag fuer den Speicher-/Ladedurchlauf. Frueher
    // stand hier ein BANNBRECHER-Flag -- das gibt es nicht mehr, weil die
    // Bannbrecher-Kartenwirkung im Original nicht dauerhaft ist (siehe
    // docs/bannbrecher_persistence_measurement.md).
    inline static const String WORLD_FLAG = "original_49353_treasure_uyrp_found"_s;

    String suite_name() override;
    void _remove(String path);
    void _clean();
    Ref<SaveLoadController> _controller();
    Ref<GameStateData> _saved_state(String name = "LADEN"_s);
    void test_valid_save_rebuilds_state_and_emits_once();
    void test_missing_save_does_not_change_target();
    void test_corrupt_primary_uses_valid_backup();
    void test_both_corrupt_do_not_replace_state();
    void test_crystal_shard_bonus_room_state_round_trips_through_save_and_load();
    void test_too_new_version_is_blocked_without_state_change();
};

String TestLoadGameFlow::suite_name() {
    return "load_game_flow"_s;
}

void TestLoadGameFlow::_remove(String path) {
    if (FileAccess::file_exists(path)) {
        DirAccess::remove_absolute(ProjectSettings::globalize_path(path));
    }
}

void TestLoadGameFlow::_clean() {
    _remove("%s/slot_1.json"_s % BASE_DIR);
    _remove("%s/slot_1.json.bak"_s % BASE_DIR);
    _remove("%s/slot_1.json.tmp"_s % BASE_DIR);
}

Ref<SaveLoadController> TestLoadGameFlow::_controller() {
    Ref<SaveLoadController> controller = make<SaveLoadController>();
    controller->repository = make<SaveGameRepository>(BASE_DIR);
    return controller;
}

Ref<GameStateData> TestLoadGameFlow::_saved_state(String name) {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = name;
    state->character->strength = 12;
    state->character->vitality = 42;
    state->character->vitality_max = 99;
    state->character->gold = 2345;
    state->character->food = 44;
    state->character->owned_weapon_ids = array_of<Int>({1, 5});
    state->character->equipped_weapon_id = 5;
    state->character->known_spell_ids = array_of<Int>({5, 7});
    state->character->ingredient_quantities = array_of<Int>({0, 0, 0, 0, 1, 1, 0, 1});
    state->player_map_position = Vector2i(79, 49);
    state->enter_location(GameStateData::AREA_TRISDIC, Vector2i(8, 9));
    state->game_flag_state->set_flag(WORLD_FLAG, true);
    state->quest_item_state->amounts.set("crystal_shard"_s, 1);
    state->quest_state_service->mark_completed(QUEST_ID);
    return state;
}

void TestLoadGameFlow::test_valid_save_rebuilds_state_and_emits_once() {
    _clean();
    Ref<SaveLoadController> controller = _controller();
    assert_true(controller->save_game(_saved_state())->success);
    Ref<GameStateData> target = make<GameStateData>();
    target->begin_new_game();
    Array loaded_count = array({0});
    controller->game_loaded.connect(
        lambda(this, [=, this](Ref<SaveGameOperationResult> _result) mutable -> void { loaded_count.set(0, loaded_count[0] + 1); }));
    Ref<SaveGameOperationResult> result = controller->load_game_with_rebuild(target, make<RuntimeStateRebuildService>());
    assert_true(result->success);
    assert_eq(loaded_count[0], 1);
    assert_eq(target->character->character_name, "LADEN"_s);
    assert_eq(target->character->gold, 2345);
    assert_eq(target->character->known_spell_ids, array({5, 7}));
    assert_true(target->game_flag_state->has_flag(WORLD_FLAG));
    assert_true(target->quest_state_service->is_completed(QUEST_ID));
    assert_eq(to_int(target->quest_item_state->amounts["crystal_shard"_s]), 1);
    assert_eq(target->current_area_id, GameStateData::AREA_TRISDIC);
    assert_eq(target->player_local_position, Vector2i(8, 9));
    _clean();
}

void TestLoadGameFlow::test_missing_save_does_not_change_target() {
    _clean();
    Ref<GameStateData> target = _saved_state("UNVERAENDERT"_s);
    Ref<SaveGameOperationResult> result = _controller()->load_game_with_rebuild(target, make<RuntimeStateRebuildService>());
    assert_false(result->success);
    assert_eq(result->blocked_reason, "slot_missing"_s);
    assert_eq(target->character->character_name, "UNVERAENDERT"_s);
}

void TestLoadGameFlow::test_corrupt_primary_uses_valid_backup() {
    _clean();
    Ref<SaveLoadController> controller = _controller();
    assert_true(controller->save_game(_saved_state("BACKUP"_s))->success);
    assert_true(controller->save_game(_saved_state("HAUPT"_s))->success);
    Ref<FileAccess> file = FileAccess::open(controller->repository->get_slot_path(), FileAccess::WRITE);
    file->store_string("{kaputt"_s);
    file->close();
    Ref<GameStateData> target = make<GameStateData>();
    target->begin_new_game();
    Ref<SaveGameOperationResult> result = controller->load_game_with_rebuild(target, make<RuntimeStateRebuildService>());
    assert_true(result->success);
    assert_true(result->used_backup);
    assert_eq(target->character->character_name, "BACKUP"_s);
    _clean();
}

void TestLoadGameFlow::test_both_corrupt_do_not_replace_state() {
    _clean();
    Ref<SaveLoadController> controller = _controller();
    assert_true(controller->save_game(_saved_state())->success);
    assert_true(controller->save_game(_saved_state())->success);
    for (String path : array_of<String>({controller->repository->get_slot_path(), controller->repository->get_backup_path()})) {
        Ref<FileAccess> file = FileAccess::open(path, FileAccess::WRITE);
        file->store_string("kaputt"_s);
        file->close();
    }
    Ref<GameStateData> target = _saved_state("BLEIBT"_s);
    Ref<SaveGameOperationResult> result = controller->load_game_with_rebuild(target, make<RuntimeStateRebuildService>());
    assert_false(result->success);
    assert_eq(target->character->character_name, "BLEIBT"_s);
    _clean();
}

// Save/Load fuer die neuen Kristallsplitter-Bonusraum-Zustaende (siehe
// docs/crystal_shard_bonus_room_original_analysis.md): Drachenkralle,
// Glasfloete und Kristallsplitter sind Questgegenstaende (generisch ueber
// QuestItemState gesichert), der einmalige 500-Gold-Fund ist ein Weltflag
// (generisch ueber GameFlagState gesichert) -- keine dedizierte
// Persistenzlogik noetig, siehe save_game_snapshot_service.gd/
// save_game_restore_service.gd.
void TestLoadGameFlow::test_crystal_shard_bonus_room_state_round_trips_through_save_and_load() {
    _clean();
    Ref<SaveLoadController> controller = _controller();
    Ref<GameStateData> source = _saved_state("SPLITTERHELD"_s);
    source->quest_item_state->grant_quest_item("dragon_claw"_s);
    source->quest_item_state->grant_quest_item("glass_flute"_s);
    source->quest_item_state->grant_quest_item("crystal_shard"_s);
    source->game_flag_state->set_flag("original_49358_dragon_claw_obtained_from_princess"_s, true);
    source->game_flag_state->set_flag("original_49350_glass_flute_obtained"_s, true);
    source->game_flag_state->set_flag("original_49357_treasure_room_gold_found"_s, true);
    assert_true(controller->save_game(source)->success);
    Ref<GameStateData> target = make<GameStateData>();
    target->begin_new_game();
    Ref<SaveGameOperationResult> result = controller->load_game_with_rebuild(target, make<RuntimeStateRebuildService>());
    assert_true(result->success);
    assert_true(target->quest_item_state->has_quest_item("dragon_claw"_s));
    assert_true(target->quest_item_state->has_quest_item("glass_flute"_s));
    assert_true(target->quest_item_state->has_quest_item("crystal_shard"_s));
    assert_true(target->game_flag_state->has_flag("original_49358_dragon_claw_obtained_from_princess"_s));
    assert_true(target->game_flag_state->has_flag("original_49350_glass_flute_obtained"_s));
    assert_true(target->game_flag_state->has_flag("original_49357_treasure_room_gold_found"_s));
    _clean();
}

void TestLoadGameFlow::test_too_new_version_is_blocked_without_state_change() {
    _clean();
    Ref<SaveLoadController> controller = _controller();
    assert_true(controller->save_game(_saved_state("ZU_NEU"_s))->success);
    String path = controller->repository->get_slot_path();
    Ref<FileAccess> read_file = FileAccess::open(path, FileAccess::READ);
    Dictionary wrapper = JSON::parse_string(read_file->get_as_text()).to<Dictionary>();
    read_file->close();
    Dictionary payload = wrapper["payload"_s].to<Dictionary>();
    payload.set("format_version"_s, SaveGameData::FORMAT_VERSION + 1);
    Variant normalized_payload = JSON::parse_string(JSON::stringify(payload, ""_s, true));
    wrapper.set("checksum_sha256"_s, JSON::stringify(normalized_payload, ""_s, true).sha256_text());
    Ref<FileAccess> write_file = FileAccess::open(path, FileAccess::WRITE);
    write_file->store_string(JSON::stringify(wrapper, "\t"_s, true));
    write_file->close();
    Ref<GameStateData> target = _saved_state("BLEIBT_ALTVERSION"_s);
    Ref<SaveGameOperationResult> result = controller->load_game_with_rebuild(target, make<RuntimeStateRebuildService>());
    assert_false(result->success);
    assert_eq(result->blocked_reason, "save_version_too_new"_s);
    assert_eq(target->character->character_name, "BLEIBT_ALTVERSION"_s);
    _clean();
}

static const ClassBinder<TestLoadGameFlow> binder_TestLoadGameFlow(
    "TestLoadGameFlow", "res://tests/test_load_game_flow.gd", [](ClassInfo& c) {
        c.test("test_valid_save_rebuilds_state_and_emits_once", &TestLoadGameFlow::test_valid_save_rebuilds_state_and_emits_once);
        c.test("test_missing_save_does_not_change_target", &TestLoadGameFlow::test_missing_save_does_not_change_target);
        c.test("test_corrupt_primary_uses_valid_backup", &TestLoadGameFlow::test_corrupt_primary_uses_valid_backup);
        c.test("test_both_corrupt_do_not_replace_state", &TestLoadGameFlow::test_both_corrupt_do_not_replace_state);
        c.test(
            "test_crystal_shard_bonus_room_state_round_trips_through_save_and_load",
            &TestLoadGameFlow::test_crystal_shard_bonus_room_state_round_trips_through_save_and_load);
        c.test(
            "test_too_new_version_is_blocked_without_state_change",
            &TestLoadGameFlow::test_too_new_version_is_blocked_without_state_change);
    });

}  // namespace ddd
