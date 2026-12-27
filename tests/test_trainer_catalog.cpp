// Uebersetzt aus tests/test_trainer_catalog.gd
#include "tests/suite.h"

#include "game/training/trainable_stat.h"
#include "game/training/trainer_catalog.h"
#include "game/training/trainer_data.h"
#include "game/training/training_point_type.h"
#include "game/training/training_rule_data.h"

namespace ddd {

// Prueft TrainerCatalog/TrainerData/TrainingRuleData (siehe
// docs/training_system_analysis.md).
class TestTrainerCatalog : public McpTestSuite {
    DDD_CLASS(TestTrainerCatalog, McpTestSuite)
public:
    String suite_name() override;
    void test_loads_all_five_trainers();
    void test_loads_ator_with_two_rules();
    void test_loads_arnold_strength_trainer();
    void test_get_trainer_for_npc();
    void test_get_trainer_for_npc_wrong_city_returns_null();
    void test_get_trainer_for_unknown_id_returns_null();
    void test_get_trainer_for_npc_with_empty_npc_id_returns_null();
    void test_get_training_rules_for_trainer();
    void test_get_training_rules_for_unknown_trainer_is_empty();
    void test_attack_rule_caps_at_18();
    void test_parry_rule_caps_at_18_like_the_attack_rule();
    void test_ator_rules_require_no_confirmation();
    void test_general_rules_require_confirmation();
    void test_general_rules_cap_at_18();
    void test_get_rule_for_selection_keyword_ator();
    void test_get_rule_for_unknown_selection_keyword_returns_null();
    void test_get_rule_for_unknown_id_returns_null();
    void test_validate_data_has_no_errors();
    void test_three_cities_without_trainer_have_no_entry();
};

String TestTrainerCatalog::suite_name() {
    return "trainer_catalog"_s;
}

void TestTrainerCatalog::test_loads_all_five_trainers() {
    TypedArray<Ref<TrainerData>> trainers = TrainerCatalog::get_all_trainers();
    assert_eq(trainers.size(), 5);
}

void TestTrainerCatalog::test_loads_ator_with_two_rules() {
    Ref<TrainerData> trainer = TrainerCatalog::get_trainer("ator"_s);
    assert_true(trainer != nullptr);
    assert_eq(trainer->city_id, "castle"_s);
    assert_eq(trainer->npc_id, "castle_fighter_01"_s);
    assert_eq(trainer->keyword, "TRAI"_s);
    assert_eq(trainer->training_rule_ids.size(), 2);
    assert_true(trainer->dialogue_keys.has("ANGR"_s));
    assert_true(trainer->dialogue_keys.has("VERT"_s));
}

void TestTrainerCatalog::test_loads_arnold_strength_trainer() {
    Ref<TrainerData> trainer = TrainerCatalog::get_trainer("arnold"_s);
    assert_true(trainer != nullptr);
    assert_eq(trainer->city_id, "worthal"_s);
    assert_eq(trainer->npc_id, "worthal_strongman_01"_s);
    assert_eq(trainer->training_rule_ids.size(), 1);
}

void TestTrainerCatalog::test_get_trainer_for_npc() {
    Ref<TrainerData> trainer = TrainerCatalog::get_trainer_for_npc("worthal"_s, "worthal_strongman_01"_s);
    assert_true(trainer != nullptr);
    assert_eq(trainer->id, "arnold"_s);
}

void TestTrainerCatalog::test_get_trainer_for_npc_wrong_city_returns_null() {
    assert_true(TrainerCatalog::get_trainer_for_npc("trisdic"_s, "worthal_strongman_01"_s) == nullptr);
}

void TestTrainerCatalog::test_get_trainer_for_unknown_id_returns_null() {
    assert_true(TrainerCatalog::get_trainer("does_not_exist"_s) == nullptr);
}

void TestTrainerCatalog::test_get_trainer_for_npc_with_empty_npc_id_returns_null() {
    // QUESTOR (Gaht) hat noch keine verifizierte Kartenposition, siehe
    // docs/training_system_analysis.md Offene Frage 1 -- npc_id bleibt
    // bewusst leer und darf nicht faelschlich matchen.
    assert_true(TrainerCatalog::get_trainer_for_npc("gaht"_s, ""_s) == nullptr);
}

void TestTrainerCatalog::test_get_training_rules_for_trainer() {
    TypedArray<Ref<TrainingRuleData>> rules = TrainerCatalog::get_training_rules("ator"_s);
    assert_eq(rules.size(), 2);
    TypedArray<Int> stats;
    for (Ref<TrainingRuleData> rule : rules) {
        stats.append(rule->target_stat);
    }
    assert_true(stats.has(TrainableStat::Stat::ATTACK));
    assert_true(stats.has(TrainableStat::Stat::PARRY));
}

void TestTrainerCatalog::test_get_training_rules_for_unknown_trainer_is_empty() {
    assert_eq(TrainerCatalog::get_training_rules("does_not_exist"_s).size(), 0);
}

void TestTrainerCatalog::test_attack_rule_caps_at_18() {
    Ref<TrainingRuleData> rule = TrainerCatalog::get_rule("attack_ator"_s);
    assert_true(rule != nullptr);
    assert_eq(rule->maximum_value, 18);
    assert_eq(rule->point_type, TrainingPointType::Type::COMBAT);
    assert_eq(rule->point_cost, 1);
    assert_eq(rule->gold_cost, 0);
}

// UMGESTELLT 2026-08-23: die Referenzauflage deckelt die Parade bei 17
// (`twnc` Z. 1082 `IFJ=17GOTO1078`) und ist damit asymmetrisch zur
// Attacke (Z. 1077 `IFJ<18`). Die G64 schreibt dort `IFJ=18` und hebt
// die Asymmetrie auf; seit der Projektregel "bei Zweifel gilt die G64"
// (AGENTS.md) folgt der Port ihr. Der Handbuchwert 18 passt dazu.
void TestTrainerCatalog::test_parry_rule_caps_at_18_like_the_attack_rule() {
    Ref<TrainingRuleData> rule = TrainerCatalog::get_rule("parry_ator"_s);
    assert_true(rule != nullptr);
    assert_eq(rule->maximum_value, 18, "G64 twnc Z. 1082 IFJ=18"_s);
    Ref<TrainingRuleData> attack = TrainerCatalog::get_rule("attack_ator"_s);
    assert_true(attack != nullptr);
    assert_eq(attack->maximum_value, rule->maximum_value, "in der G64 sind beide Deckel gleich"_s);
}

void TestTrainerCatalog::test_ator_rules_require_no_confirmation() {
    for (String rule_id : array_of<String>({"attack_ator"_s, "parry_ator"_s})) {
        Ref<TrainingRuleData> rule = TrainerCatalog::get_rule(rule_id);
        assert_false(rule->confirmation_required, "%s sollte keine J/N-Bestaetigung verlangen"_s % rule_id);
    }
}

void TestTrainerCatalog::test_general_rules_require_confirmation() {
    for (String rule_id : array_of<String>({"strength_arnold"_s, "dexterity_questor"_s, "charisma_ueselguer"_s, "intelligence_jiovan"_s})) {
        Ref<TrainingRuleData> rule = TrainerCatalog::get_rule(rule_id);
        assert_true(rule->confirmation_required, "%s sollte eine J/N-Bestaetigung verlangen"_s % rule_id);
    }
}

void TestTrainerCatalog::test_general_rules_cap_at_18() {
    for (String rule_id : array_of<String>({"strength_arnold"_s, "dexterity_questor"_s, "charisma_ueselguer"_s, "intelligence_jiovan"_s})) {
        Ref<TrainingRuleData> rule = TrainerCatalog::get_rule(rule_id);
        assert_true(rule != nullptr, "Regel fehlt: %s"_s % rule_id);
        assert_eq(rule->maximum_value, 18, "%s sollte bei 18 deckeln"_s % rule_id);
        assert_eq(rule->point_type, TrainingPointType::Type::GENERAL, "%s sollte allgemeine Punkte verwenden"_s % rule_id);
    }
}

void TestTrainerCatalog::test_get_rule_for_selection_keyword_ator() {
    Ref<TrainingRuleData> attack_rule = TrainerCatalog::get_rule_for_selection_keyword("ator"_s, "ANGR"_s);
    Ref<TrainingRuleData> parry_rule = TrainerCatalog::get_rule_for_selection_keyword("ator"_s, "VERT"_s);
    assert_true(attack_rule != nullptr);
    assert_eq(attack_rule->rule_id, "attack_ator"_s);
    assert_true(parry_rule != nullptr);
    assert_eq(parry_rule->rule_id, "parry_ator"_s);
}

void TestTrainerCatalog::test_get_rule_for_unknown_selection_keyword_returns_null() {
    assert_true(TrainerCatalog::get_rule_for_selection_keyword("ator"_s, "XXXX"_s) == nullptr);
}

void TestTrainerCatalog::test_get_rule_for_unknown_id_returns_null() {
    assert_true(TrainerCatalog::get_rule("does_not_exist"_s) == nullptr);
}

void TestTrainerCatalog::test_validate_data_has_no_errors() {
    assert_eq(TrainerCatalog::validate_data().size(), 0);
}

void TestTrainerCatalog::test_three_cities_without_trainer_have_no_entry() {
    // Trisdic, Damraskan, Mubrak besitzen laut Analyse keinen Trainer.
    for (Ref<TrainerData> trainer : TrainerCatalog::get_all_trainers()) {
        assert_false(trainer->city_id == "trisdic"_s, "Trisdic darf keinen Trainer haben"_s);
        assert_false(trainer->city_id == "damraskan"_s, "Damraskan darf keinen Trainer haben"_s);
        assert_false(trainer->city_id == "mubrak"_s, "Mubrak darf keinen Trainer haben"_s);
    }
}

static const ClassBinder<TestTrainerCatalog> binder_TestTrainerCatalog(
    "TestTrainerCatalog", "res://tests/test_trainer_catalog.gd", [](ClassInfo& c) {
        c.test("test_loads_all_five_trainers", &TestTrainerCatalog::test_loads_all_five_trainers);
        c.test("test_loads_ator_with_two_rules", &TestTrainerCatalog::test_loads_ator_with_two_rules);
        c.test("test_loads_arnold_strength_trainer", &TestTrainerCatalog::test_loads_arnold_strength_trainer);
        c.test("test_get_trainer_for_npc", &TestTrainerCatalog::test_get_trainer_for_npc);
        c.test("test_get_trainer_for_npc_wrong_city_returns_null", &TestTrainerCatalog::test_get_trainer_for_npc_wrong_city_returns_null);
        c.test("test_get_trainer_for_unknown_id_returns_null", &TestTrainerCatalog::test_get_trainer_for_unknown_id_returns_null);
        c.test(
            "test_get_trainer_for_npc_with_empty_npc_id_returns_null",
            &TestTrainerCatalog::test_get_trainer_for_npc_with_empty_npc_id_returns_null);
        c.test("test_get_training_rules_for_trainer", &TestTrainerCatalog::test_get_training_rules_for_trainer);
        c.test(
            "test_get_training_rules_for_unknown_trainer_is_empty",
            &TestTrainerCatalog::test_get_training_rules_for_unknown_trainer_is_empty);
        c.test("test_attack_rule_caps_at_18", &TestTrainerCatalog::test_attack_rule_caps_at_18);
        c.test("test_parry_rule_caps_at_18_like_the_attack_rule", &TestTrainerCatalog::test_parry_rule_caps_at_18_like_the_attack_rule);
        c.test("test_ator_rules_require_no_confirmation", &TestTrainerCatalog::test_ator_rules_require_no_confirmation);
        c.test("test_general_rules_require_confirmation", &TestTrainerCatalog::test_general_rules_require_confirmation);
        c.test("test_general_rules_cap_at_18", &TestTrainerCatalog::test_general_rules_cap_at_18);
        c.test("test_get_rule_for_selection_keyword_ator", &TestTrainerCatalog::test_get_rule_for_selection_keyword_ator);
        c.test(
            "test_get_rule_for_unknown_selection_keyword_returns_null",
            &TestTrainerCatalog::test_get_rule_for_unknown_selection_keyword_returns_null);
        c.test("test_get_rule_for_unknown_id_returns_null", &TestTrainerCatalog::test_get_rule_for_unknown_id_returns_null);
        c.test("test_validate_data_has_no_errors", &TestTrainerCatalog::test_validate_data_has_no_errors);
        c.test("test_three_cities_without_trainer_have_no_entry", &TestTrainerCatalog::test_three_cities_without_trainer_have_no_entry);
    });

}  // namespace ddd
