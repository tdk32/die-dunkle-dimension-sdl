// Uebersetzt aus tests/test_save_game_data.gd
#include "tests/suite.h"

#include "game/savegame/save_game_data.h"
#include "game/savegame/save_game_operation_result.h"

namespace ddd {

class TestSaveGameData : public McpTestSuite {
    DDD_CLASS(TestSaveGameData, McpTestSuite)
public:
    String suite_name() override;
    void test_default_format_identity();
    void test_validation_requires_sections();
    void test_validation_rejects_wrong_format();
};

String TestSaveGameData::suite_name() {
    return "save_game_data"_s;
}

void TestSaveGameData::test_default_format_identity() {
    Ref<SaveGameData> save = make<SaveGameData>();
    assert_eq(save->format_name, "die_dunkle_dimension_save"_s);
    assert_eq(save->format_version, 1);
    assert_eq(save->slot_id, 1);
}

void TestSaveGameData::test_validation_requires_sections() {
    Ref<SaveGameData> save = make<SaveGameData>();
    Ref<SaveGameOperationResult> result = save->validate();
    assert_false(result->success);
    assert_eq(result->blocked_reason, "missing_required_section"_s);
}

void TestSaveGameData::test_validation_rejects_wrong_format() {
    Ref<SaveGameData> save = make<SaveGameData>();
    save->format_name = "wrong"_s;
    Ref<SaveGameOperationResult> result = save->validate();
    assert_false(result->success);
    assert_eq(result->blocked_reason, "invalid_format_name"_s);
}

static const ClassBinder<TestSaveGameData> binder_TestSaveGameData(
    "TestSaveGameData", "res://tests/test_save_game_data.gd", [](ClassInfo& c) {
        c.test("test_default_format_identity", &TestSaveGameData::test_default_format_identity);
        c.test("test_validation_requires_sections", &TestSaveGameData::test_validation_requires_sections);
        c.test("test_validation_rejects_wrong_format", &TestSaveGameData::test_validation_rejects_wrong_format);
    });

}  // namespace ddd
