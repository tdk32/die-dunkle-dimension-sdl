// Uebersetzt aus tests/test_innkeeper_catalog.gd
#include "tests/suite.h"

#include "game/innkeepers/innkeeper_catalog.h"
#include "game/innkeepers/innkeeper_data.h"
#include "game/innkeepers/innkeeper_rule_data.h"

namespace ddd {

class TestInnkeeperCatalog : public McpTestSuite {
    DDD_CLASS(TestInnkeeperCatalog, McpTestSuite)
public:
    String suite_name() override;
    void test_loads_all_original_innkeeper_entries();
    void test_worthal_has_both_a_cook_and_a_separate_innkeeper();
    void test_worthal_dolph_mapping();
    void test_food_rule_for_trisdic_quorus();
    void test_unknown_innkeeper_returns_null();
    void test_validate_data_has_no_errors();
};

String TestInnkeeperCatalog::suite_name() {
    return "innkeeper_catalog"_s;
}

void TestInnkeeperCatalog::test_loads_all_original_innkeeper_entries() {
    // 8x H=5 (Essensverkauf, Tile 111, in jedem Ort) + 2x H=7 (reiner Dialog:
    // Dolph in Worthal, Selver in Damraskan). Die zweite Kachel 16 auf (23|19)
    // in Damraskan ist NICHT ein zweiter Selver, sondern der Saeufer EDIPON --
    // siehe docs/damraskan_drunkard_analysis.md.
    TypedArray<Ref<InnkeeperData>> innkeepers = InnkeeperCatalog::get_all_innkeepers();
    assert_eq(innkeepers.size(), 10);
    Int food = 0;
    Int dialog = 0;
    for (Ref<InnkeeperData> innkeeper : innkeepers) {
        for (String rule_id : innkeeper->innkeeper_rule_ids) {
            const String subject = InnkeeperCatalog::get_rule(rule_id)->service_type;
            if (subject == "food"_s) {
                food += 1;
            } else if (subject == "dialog_only"_s) {
                dialog += 1;
            }
        }
    }
    assert_eq(food, 8);
    assert_eq(dialog, 2);
}

void TestInnkeeperCatalog::test_worthal_has_both_a_cook_and_a_separate_innkeeper() {
    // ddd.twne.prg: Z. 263 J=111 -> H=5 Koch Kulinarus (ESSE),
    // Z. 266 J=16 und Y=16/17 -> H=7 Gastwirt Dolph (WIRT). Zwei NPCs.
    Ref<InnkeeperData> cook = InnkeeperCatalog::get_innkeeper("worthal_kulinarus"_s);
    Ref<InnkeeperData> host = InnkeeperCatalog::get_innkeeper("worthal_dolph"_s);
    assert_true(cook != nullptr);
    assert_true(host != nullptr);
    assert_eq(cook->keyword, "ESSE"_s);
    assert_eq(host->keyword, "WIRT"_s);
    assert_true(cook->npc_id != host->npc_id);
}

void TestInnkeeperCatalog::test_worthal_dolph_mapping() {
    Ref<InnkeeperData> innkeeper = InnkeeperCatalog::get_innkeeper("worthal_dolph"_s);
    assert_true(innkeeper != nullptr);
    assert_eq(innkeeper->city_id, "worthal"_s);
    assert_eq(innkeeper->npc_id, "worthal_innkeeper_01"_s);
    assert_eq(innkeeper->keyword, "WIRT"_s);
}

void TestInnkeeperCatalog::test_food_rule_for_trisdic_quorus() {
    Ref<InnkeeperRuleData> rule = InnkeeperCatalog::get_rule_for_keyword("trisdic_quorus"_s, "ESSE"_s);
    assert_true(rule != nullptr);
    assert_eq(rule->rule_id, "food_trisdic_quorus"_s);
    assert_eq(to_int(rule->food_rule.get("amount"_s, 0)), 20);
}

void TestInnkeeperCatalog::test_unknown_innkeeper_returns_null() {
    assert_true(InnkeeperCatalog::get_innkeeper("missing"_s) == nullptr);
    assert_true(InnkeeperCatalog::get_innkeeper_for_npc("trisdic"_s, "missing"_s) == nullptr);
}

void TestInnkeeperCatalog::test_validate_data_has_no_errors() {
    assert_eq(InnkeeperCatalog::validate_data(), Array());
}

static const ClassBinder<TestInnkeeperCatalog> binder_TestInnkeeperCatalog(
    "TestInnkeeperCatalog", "res://tests/test_innkeeper_catalog.gd", [](ClassInfo& c) {
        c.test("test_loads_all_original_innkeeper_entries", &TestInnkeeperCatalog::test_loads_all_original_innkeeper_entries);
        c.test(
            "test_worthal_has_both_a_cook_and_a_separate_innkeeper",
            &TestInnkeeperCatalog::test_worthal_has_both_a_cook_and_a_separate_innkeeper);
        c.test("test_worthal_dolph_mapping", &TestInnkeeperCatalog::test_worthal_dolph_mapping);
        c.test("test_food_rule_for_trisdic_quorus", &TestInnkeeperCatalog::test_food_rule_for_trisdic_quorus);
        c.test("test_unknown_innkeeper_returns_null", &TestInnkeeperCatalog::test_unknown_innkeeper_returns_null);
        c.test("test_validate_data_has_no_errors", &TestInnkeeperCatalog::test_validate_data_has_no_errors);
    });

}  // namespace ddd
