// Uebersetzt aus tests/test_save_game_serializer.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/savegame/save_game_data.h"
#include "game/savegame/save_game_serializer.h"
#include "game/savegame/save_game_snapshot_service.h"

namespace ddd {

class TestSaveGameSerializer : public McpTestSuite {
    DDD_CLASS(TestSaveGameSerializer, McpTestSuite)
public:
    String suite_name() override;
    Ref<SaveGameData> _save();
    void test_json_roundtrip_with_umlauts_positions_and_arrays();
    void test_unknown_extra_field_is_ignored();
    void test_missing_required_field_and_bad_json_are_blocked();
    void test_wrong_version_is_blocked();
};

String TestSaveGameSerializer::suite_name() {
    return "save_game_serializer"_s;
}

Ref<SaveGameData> TestSaveGameSerializer::_save() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "ÄÖÜ-TEST"_s;
    state->player_map_position = Vector2i(1, 2);
    return make<SaveGameSnapshotService>()->create_snapshot(state, state->character, 1);
}

void TestSaveGameSerializer::test_json_roundtrip_with_umlauts_positions_and_arrays() {
    Ref<SaveGameSerializer> serializer = make<SaveGameSerializer>();
    String text = serializer->to_json(_save());
    assert_contains(text, "ÄÖÜ-TEST"_s);
    assert_contains(text, "\"x\": 1"_s);
    Ref<SaveGameData> loaded = serializer->from_json(text);
    assert_true(loaded != nullptr);
    assert_eq(loaded->character["name"_s], "ÄÖÜ-TEST"_s);
    assert_eq(to_int(invoke(loaded->world["player_map_position"_s], "get"_s, "x"_s, 0)), 1);
    assert_eq(to_int(invoke(loaded->world["player_map_position"_s], "get"_s, "y"_s, 0)), 2);
}

void TestSaveGameSerializer::test_unknown_extra_field_is_ignored() {
    Ref<SaveGameSerializer> serializer = make<SaveGameSerializer>();
    Dictionary data = serializer->to_dictionary(_save());
    data.set("unknown"_s, dict({{"ignored"_s, true}}));
    Ref<SaveGameData> loaded = serializer->from_dictionary(data);
    assert_true(loaded != nullptr);
    assert_false(serializer->to_dictionary(loaded).has("unknown"_s));
}

void TestSaveGameSerializer::test_missing_required_field_and_bad_json_are_blocked() {
    Ref<SaveGameSerializer> serializer = make<SaveGameSerializer>();
    assert_true(serializer->from_json("{broken"_s) == nullptr);
    assert_true(serializer->from_json(""_s) == nullptr);
    Dictionary data = serializer->to_dictionary(_save());
    data.erase("format_name"_s);
    assert_true(serializer->from_dictionary(data) == nullptr);
}

void TestSaveGameSerializer::test_wrong_version_is_blocked() {
    Ref<SaveGameSerializer> serializer = make<SaveGameSerializer>();
    Dictionary data = serializer->to_dictionary(_save());
    data.set("format_version"_s, 999);
    assert_true(serializer->from_dictionary(data) == nullptr);
}

static const ClassBinder<TestSaveGameSerializer> binder_TestSaveGameSerializer(
    "TestSaveGameSerializer", "res://tests/test_save_game_serializer.gd", [](ClassInfo& c) {
        c.test(
            "test_json_roundtrip_with_umlauts_positions_and_arrays",
            &TestSaveGameSerializer::test_json_roundtrip_with_umlauts_positions_and_arrays);
        c.test("test_unknown_extra_field_is_ignored", &TestSaveGameSerializer::test_unknown_extra_field_is_ignored);
        c.test(
            "test_missing_required_field_and_bad_json_are_blocked",
            &TestSaveGameSerializer::test_missing_required_field_and_bad_json_are_blocked);
        c.test("test_wrong_version_is_blocked", &TestSaveGameSerializer::test_wrong_version_is_blocked);
    });

}  // namespace ddd
