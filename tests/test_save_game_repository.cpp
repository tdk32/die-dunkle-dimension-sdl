// Uebersetzt aus tests/test_save_game_repository.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/savegame/save_game_operation_result.h"
#include "game/savegame/save_game_repository.h"
#include "game/savegame/save_game_snapshot_service.h"

namespace ddd {

class TestSaveGameRepository : public McpTestSuite {
    DDD_CLASS(TestSaveGameRepository, McpTestSuite)
public:
    String suite_name() override;
    Ref<SaveGameRepository> _repo();
    Ref<SaveGameData> _save(String name = "TEST"_s);
    void test_save_load_overwrite_and_backup();
    void test_corrupt_primary_uses_backup();
    void test_missing_slot_and_wrong_checksum_fail();
};

String TestSaveGameRepository::suite_name() {
    return "save_game_repository"_s;
}

Ref<SaveGameRepository> TestSaveGameRepository::_repo() {
    return make<SaveGameRepository>("user://savegames_test"_s);
}

Ref<SaveGameData> TestSaveGameRepository::_save(String name) {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = name;
    state->character->vitality = 77;
    state->character->vitality_max = 99;
    return make<SaveGameSnapshotService>()->create_snapshot(state, state->character, 1);
}

void TestSaveGameRepository::test_save_load_overwrite_and_backup() {
    Ref<SaveGameRepository> repo = _repo();
    Ref<SaveGameOperationResult> first_result = repo->save(_save("FIRST"_s));
    assert_true(first_result->success, first_result->blocked_reason);
    Ref<SaveGameOperationResult> second_result = repo->save(_save("SECOND"_s));
    assert_true(second_result->success, second_result->blocked_reason);
    Dictionary loaded = repo->load(1);
    assert_true(prop(loaded["result"_s], "success"_s).to<bool>());
    assert_eq(prop(loaded["save_game_data"_s], "character"_s)["name"_s], "SECOND"_s);
    assert_true(FileAccess::file_exists(repo->get_backup_path(1)));
}

void TestSaveGameRepository::test_corrupt_primary_uses_backup() {
    Ref<SaveGameRepository> repo = _repo();
    Ref<SaveGameOperationResult> backup_save_result = repo->save(_save("BACKUP"_s));
    assert_true(backup_save_result->success, backup_save_result->blocked_reason);
    Ref<SaveGameOperationResult> primary_save_result = repo->save(_save("PRIMARY"_s));
    assert_true(primary_save_result->success, primary_save_result->blocked_reason);
    Ref<FileAccess> file = FileAccess::open(repo->get_slot_path(1), FileAccess::WRITE);
    file->store_string("{broken"_s);
    file->close();
    Dictionary loaded = repo->load(1);
    assert_true(prop(loaded["result"_s], "success"_s).to<bool>());
    assert_true(prop(loaded["result"_s], "used_backup"_s).to<bool>());
    assert_eq(prop(loaded["save_game_data"_s], "character"_s)["name"_s], "BACKUP"_s);
}

void TestSaveGameRepository::test_missing_slot_and_wrong_checksum_fail() {
    Ref<SaveGameRepository> repo = make<SaveGameRepository>("user://savegames_missing"_s);
    Dictionary missing = repo->load(1);
    assert_false(prop(missing["result"_s], "success"_s).to<bool>());
    Ref<SaveGameRepository> good_repo = _repo();
    Ref<SaveGameOperationResult> check_save_result = good_repo->save(_save("CHECK"_s));
    assert_true(check_save_result->success, check_save_result->blocked_reason);
    Ref<FileAccess> file = FileAccess::open(good_repo->get_slot_path(1), FileAccess::WRITE);
    file->store_string("{\"checksum_sha256\":\"wrong\",\"payload\":{}}"_s);
    file->close();
    Dictionary loaded = good_repo->load(1);
    assert_true(!truthy(prop(loaded["result"_s], "success"_s)) || truthy(prop(loaded["result"_s], "used_backup"_s)));
}

static const ClassBinder<TestSaveGameRepository> binder_TestSaveGameRepository(
    "TestSaveGameRepository", "res://tests/test_save_game_repository.gd", [](ClassInfo& c) {
        c.test("test_save_load_overwrite_and_backup", &TestSaveGameRepository::test_save_load_overwrite_and_backup);
        c.test("test_corrupt_primary_uses_backup", &TestSaveGameRepository::test_corrupt_primary_uses_backup);
        c.test("test_missing_slot_and_wrong_checksum_fail", &TestSaveGameRepository::test_missing_slot_and_wrong_checksum_fail);
    });

}  // namespace ddd
