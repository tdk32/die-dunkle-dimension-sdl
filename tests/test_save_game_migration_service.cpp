// Uebersetzt aus tests/test_save_game_migration_service.gd
#include "tests/suite.h"

#include "game/savegame/save_game_migration_service.h"

namespace ddd {

class TestSaveGameMigrationService : public McpTestSuite {
    DDD_CLASS(TestSaveGameMigrationService, McpTestSuite)
public:
    String suite_name() override;
    void test_version_one_is_identity();
    void test_newer_unknown_version_is_blocked();
};

String TestSaveGameMigrationService::suite_name() {
    return "save_game_migration_service"_s;
}

void TestSaveGameMigrationService::test_version_one_is_identity() {
    Dictionary data = dict({{"format_version"_s, 1}, {"value"_s, "ok"_s}});
    Dictionary migrated = make<SaveGameMigrationService>()->migrate_dictionary(data);
    assert_eq(migrated["value"_s], "ok"_s);
}

void TestSaveGameMigrationService::test_newer_unknown_version_is_blocked() {
    Ref<SaveGameMigrationService> service = make<SaveGameMigrationService>();
    assert_false(service->can_load_dictionary(dict({{"format_version"_s, 2}})));
    assert_true(service->migrate_dictionary(dict({{"format_version"_s, 2}})).is_empty());
}

static const ClassBinder<TestSaveGameMigrationService> binder_TestSaveGameMigrationService(
    "TestSaveGameMigrationService", "res://tests/test_save_game_migration_service.gd", [](ClassInfo& c) {
        c.test("test_version_one_is_identity", &TestSaveGameMigrationService::test_version_one_is_identity);
        c.test("test_newer_unknown_version_is_blocked", &TestSaveGameMigrationService::test_newer_unknown_version_is_blocked);
    });

}  // namespace ddd
