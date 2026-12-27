// Uebersetzt aus tests/test_king_catalog.gd
#include "tests/suite.h"

#include "game/kings/king_catalog.h"
#include "game/kings/king_data.h"
#include "game/progression/level_up_rule_data.h"

namespace ddd {

class TestKingCatalog : public McpTestSuite {
    DDD_CLASS(TestKingCatalog, McpTestSuite)
public:
    String suite_name() override;
    void test_loads_casiodorus_rex();
    void test_get_king_for_npc();
    void test_level_up_rule_is_loaded();
    void test_validate_data_has_no_errors();
};

String TestKingCatalog::suite_name() {
    return "king_catalog"_s;
}

void TestKingCatalog::test_loads_casiodorus_rex() {
    Ref<KingData> king = KingCatalog::get_king("casiodorus_rex"_s);
    assert_true(king != nullptr);
    assert_eq(king->display_name, "Casiodorus Rex"_s);
    assert_eq(king->city_id, "castle"_s);
    assert_eq(king->npc_id, "castle_king_01"_s);
    assert_eq(king->keyword, "KOEN"_s);
    assert_true(king->level_up_enabled);
}

void TestKingCatalog::test_get_king_for_npc() {
    Ref<KingData> king = KingCatalog::get_king_for_npc("castle"_s, "castle_king_01"_s);
    assert_true(king != nullptr);
    assert_eq(king->id, "casiodorus_rex"_s);
    assert_true(KingCatalog::get_king_for_npc("trisdic"_s, "castle_king_01"_s) == nullptr);
}

void TestKingCatalog::test_level_up_rule_is_loaded() {
    Ref<LevelUpRuleData> rule = KingCatalog::get_level_up_rule("casiodorus_rex_original"_s);
    assert_true(rule != nullptr);
    assert_eq(rule->multiple_level_policy, "all_available"_s);
    assert_eq(to_string(rule->vitality_rule.get("mode"_s, ""_s)), "absolute_linear_by_level"_s);
    assert_eq(to_string(rule->astral_rule.get("mode"_s, ""_s)), "unchanged"_s);
}

void TestKingCatalog::test_validate_data_has_no_errors() {
    assert_eq(KingCatalog::validate_data().size(), 0);
}

static const ClassBinder<TestKingCatalog> binder_TestKingCatalog("TestKingCatalog", "res://tests/test_king_catalog.gd", [](ClassInfo& c) {
    c.test("test_loads_casiodorus_rex", &TestKingCatalog::test_loads_casiodorus_rex);
    c.test("test_get_king_for_npc", &TestKingCatalog::test_get_king_for_npc);
    c.test("test_level_up_rule_is_loaded", &TestKingCatalog::test_level_up_rule_is_loaded);
    c.test("test_validate_data_has_no_errors", &TestKingCatalog::test_validate_data_has_no_errors);
});

}  // namespace ddd
