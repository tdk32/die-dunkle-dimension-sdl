// Uebersetzt aus tests/test_healer_catalog.gd
#include "tests/suite.h"

#include "game/healing/healer_catalog.h"
#include "game/healing/healer_data.h"
#include "game/healing/treatment_rule_data.h"
#include "game/healing/treatment_type.h"

namespace ddd {

// Prueft HealerCatalog/HealerData/TreatmentRuleData (siehe
// docs/healing_system_analysis.md).
class TestHealerCatalog : public McpTestSuite {
    DDD_CLASS(TestHealerCatalog, McpTestSuite)
public:
    String suite_name() override;
    void test_loads_all_eight_healers();
    void test_loads_hypochondrius_at_castle();
    void test_all_eight_cities_have_a_healer();
    void test_get_healer_for_npc();
    void test_get_healer_for_npc_wrong_city_returns_null();
    void test_get_healer_for_unknown_id_returns_null();
    void test_get_healer_for_npc_with_empty_npc_id_returns_null();
    void test_get_treatment_rules_for_healer();
    void test_get_treatment_rules_for_unknown_healer_is_empty();
    void test_vitality_rule_cost_formula_fields();
    void test_poison_rule_cost_formula_fields();
    void test_get_rule_for_selection_keyword();
    void test_get_rule_for_unknown_selection_keyword_returns_null();
    void test_get_rule_for_unknown_id_returns_null();
    void test_formulas_are_identical_across_all_eight_healers();
    void test_validate_data_has_no_errors();
};

String TestHealerCatalog::suite_name() {
    return "healer_catalog"_s;
}

void TestHealerCatalog::test_loads_all_eight_healers() {
    assert_eq(HealerCatalog::get_all_healers().size(), 8);
}

void TestHealerCatalog::test_loads_hypochondrius_at_castle() {
    Ref<HealerData> healer = HealerCatalog::get_healer("hypochondrius"_s);
    assert_true(healer != nullptr);
    assert_eq(healer->city_id, "castle"_s);
    assert_eq(healer->npc_id, "castle_healer_01"_s);
    assert_eq(healer->treatment_rule_ids.size(), 2);
}

void TestHealerCatalog::test_all_eight_cities_have_a_healer() {
    TypedArray<String> expected_cities =
        array_of<String>({"castle"_s, "trisdic"_s, "worthal"_s, "gaht"_s, "ackbah"_s, "damraskan"_s, "muspel"_s, "mubrak"_s});
    TypedArray<String> found_cities;
    for (Ref<HealerData> healer : HealerCatalog::get_all_healers()) {
        found_cities.append(healer->city_id);
    }
    for (String city_id : expected_cities) {
        assert_true(found_cities.has(city_id), "Ort ohne Heiler: %s"_s % city_id);
    }
}

void TestHealerCatalog::test_get_healer_for_npc() {
    Ref<HealerData> healer = HealerCatalog::get_healer_for_npc("worthal"_s, "worthal_healer_01"_s);
    assert_true(healer != nullptr);
    assert_eq(healer->id, "appendicus"_s);
}

void TestHealerCatalog::test_get_healer_for_npc_wrong_city_returns_null() {
    assert_true(HealerCatalog::get_healer_for_npc("gaht"_s, "worthal_healer_01"_s) == nullptr);
}

void TestHealerCatalog::test_get_healer_for_unknown_id_returns_null() {
    assert_true(HealerCatalog::get_healer("does_not_exist"_s) == nullptr);
}

void TestHealerCatalog::test_get_healer_for_npc_with_empty_npc_id_returns_null() {
    assert_true(HealerCatalog::get_healer_for_npc("gaht"_s, ""_s) == nullptr);
}

void TestHealerCatalog::test_get_treatment_rules_for_healer() {
    TypedArray<Ref<TreatmentRuleData>> rules = HealerCatalog::get_treatment_rules("simulantus"_s);
    assert_eq(rules.size(), 2);
    TypedArray<Int> types;
    for (Ref<TreatmentRuleData> rule : rules) {
        types.append(rule->treatment_type);
    }
    assert_true(types.has(TreatmentType::Type::VITALITY));
    assert_true(types.has(TreatmentType::Type::POISON));
}

void TestHealerCatalog::test_get_treatment_rules_for_unknown_healer_is_empty() {
    assert_eq(HealerCatalog::get_treatment_rules("does_not_exist"_s).size(), 0);
}

void TestHealerCatalog::test_vitality_rule_cost_formula_fields() {
    Ref<TreatmentRuleData> rule = HealerCatalog::get_rule("vitality_hypochondrius"_s);
    assert_true(rule != nullptr);
    assert_eq(rule->treatment_type, TreatmentType::Type::VITALITY);
    assert_eq(to_string(rule->cost_rule.get("mode"_s, ""_s)), "vitality_scaled"_s);
    assert_eq(to_int(rule->cost_rule.get("base_cost"_s, 0)), 80);
    assert_eq(to_int(rule->cost_rule.get("charisma_multiplier"_s, 0)), 4);
    assert_eq(to_int(rule->cost_rule.get("minimum_gold_cost"_s, 0)), 10);
    assert_eq(to_string(rule->effect_rule.get("mode"_s, ""_s)), "full_restore"_s);
    assert_true(rule->confirmation_required);
}

void TestHealerCatalog::test_poison_rule_cost_formula_fields() {
    Ref<TreatmentRuleData> rule = HealerCatalog::get_rule("poison_hypochondrius"_s);
    assert_true(rule != nullptr);
    assert_eq(rule->treatment_type, TreatmentType::Type::POISON);
    assert_eq(to_string(rule->cost_rule.get("mode"_s, ""_s)), "poison_scaled"_s);
    assert_eq(to_int(rule->cost_rule.get("poison_multiplier"_s, 0)), 4);
    assert_eq(to_int(rule->cost_rule.get("minimum_gold_cost"_s, 0)), 2);
    assert_eq(to_string(rule->effect_rule.get("mode"_s, ""_s)), "set_zero"_s);
    assert_true(rule->confirmation_required);
}

void TestHealerCatalog::test_get_rule_for_selection_keyword() {
    Ref<TreatmentRuleData> vitality_rule = HealerCatalog::get_rule_for_selection_keyword("hypochondrius"_s, "REGE"_s);
    Ref<TreatmentRuleData> poison_rule = HealerCatalog::get_rule_for_selection_keyword("hypochondrius"_s, "ENTG"_s);
    assert_true(vitality_rule != nullptr);
    assert_eq(vitality_rule->rule_id, "vitality_hypochondrius"_s);
    assert_true(poison_rule != nullptr);
    assert_eq(poison_rule->rule_id, "poison_hypochondrius"_s);
}

void TestHealerCatalog::test_get_rule_for_unknown_selection_keyword_returns_null() {
    assert_true(HealerCatalog::get_rule_for_selection_keyword("hypochondrius"_s, "XXXX"_s) == nullptr);
}

void TestHealerCatalog::test_get_rule_for_unknown_id_returns_null() {
    assert_true(HealerCatalog::get_rule("does_not_exist"_s) == nullptr);
}

void TestHealerCatalog::test_formulas_are_identical_across_all_eight_healers() {
    // Gesicherter Befund (docs/healing_system_analysis.md Abschnitt 1): kein
    // Heiler weicht in der Formel von einem anderen ab.
    Ref<TreatmentRuleData> reference_vitality = HealerCatalog::get_rule("vitality_hypochondrius"_s);
    Ref<TreatmentRuleData> reference_poison = HealerCatalog::get_rule("poison_hypochondrius"_s);
    for (Ref<HealerData> healer : HealerCatalog::get_all_healers()) {
        for (Ref<TreatmentRuleData> rule : HealerCatalog::get_treatment_rules(healer->id)) {
            if (rule->treatment_type == TreatmentType::Type::VITALITY) {
                assert_eq(rule->cost_rule, reference_vitality->cost_rule, "%s weicht bei Vitalitaet ab"_s % healer->id);
            } else {
                assert_eq(rule->cost_rule, reference_poison->cost_rule, "%s weicht bei Gift ab"_s % healer->id);
            }
        }
    }
}

void TestHealerCatalog::test_validate_data_has_no_errors() {
    assert_eq(HealerCatalog::validate_data().size(), 0);
}

static const ClassBinder<TestHealerCatalog> binder_TestHealerCatalog(
    "TestHealerCatalog", "res://tests/test_healer_catalog.gd", [](ClassInfo& c) {
        c.test("test_loads_all_eight_healers", &TestHealerCatalog::test_loads_all_eight_healers);
        c.test("test_loads_hypochondrius_at_castle", &TestHealerCatalog::test_loads_hypochondrius_at_castle);
        c.test("test_all_eight_cities_have_a_healer", &TestHealerCatalog::test_all_eight_cities_have_a_healer);
        c.test("test_get_healer_for_npc", &TestHealerCatalog::test_get_healer_for_npc);
        c.test("test_get_healer_for_npc_wrong_city_returns_null", &TestHealerCatalog::test_get_healer_for_npc_wrong_city_returns_null);
        c.test("test_get_healer_for_unknown_id_returns_null", &TestHealerCatalog::test_get_healer_for_unknown_id_returns_null);
        c.test(
            "test_get_healer_for_npc_with_empty_npc_id_returns_null",
            &TestHealerCatalog::test_get_healer_for_npc_with_empty_npc_id_returns_null);
        c.test("test_get_treatment_rules_for_healer", &TestHealerCatalog::test_get_treatment_rules_for_healer);
        c.test(
            "test_get_treatment_rules_for_unknown_healer_is_empty",
            &TestHealerCatalog::test_get_treatment_rules_for_unknown_healer_is_empty);
        c.test("test_vitality_rule_cost_formula_fields", &TestHealerCatalog::test_vitality_rule_cost_formula_fields);
        c.test("test_poison_rule_cost_formula_fields", &TestHealerCatalog::test_poison_rule_cost_formula_fields);
        c.test("test_get_rule_for_selection_keyword", &TestHealerCatalog::test_get_rule_for_selection_keyword);
        c.test(
            "test_get_rule_for_unknown_selection_keyword_returns_null",
            &TestHealerCatalog::test_get_rule_for_unknown_selection_keyword_returns_null);
        c.test("test_get_rule_for_unknown_id_returns_null", &TestHealerCatalog::test_get_rule_for_unknown_id_returns_null);
        c.test(
            "test_formulas_are_identical_across_all_eight_healers",
            &TestHealerCatalog::test_formulas_are_identical_across_all_eight_healers);
        c.test("test_validate_data_has_no_errors", &TestHealerCatalog::test_validate_data_has_no_errors);
    });

}  // namespace ddd
