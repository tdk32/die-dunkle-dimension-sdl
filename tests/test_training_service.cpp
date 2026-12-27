// Uebersetzt aus tests/test_training_service.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/kings/king_catalog.h"
#include "game/kings/king_level_up_result.h"
#include "game/progression/progression_service.h"
#include "game/training/trainer_catalog.h"
#include "game/training/trainer_data.h"
#include "game/training/training_request.h"
#include "game/training/training_result.h"
#include "game/training/training_service.h"

namespace ddd {

// Prueft TrainingService (siehe docs/training_system_analysis.md). Deckt
// gueltiges Training, fehlende Punkte, Caps, atomare Anwendung,
// Mehrfachtraining und Regression bestehender Systeme ab.
class TestTrainingService : public McpTestSuite {
    DDD_CLASS(TestTrainingService, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character();
    Ref<TrainingRequest> _request(String trainer_id, String rule_id);
    void test_valid_attack_training_increases_value_and_spends_combat_point();
    void test_valid_general_training_increases_value_and_spends_general_point();
    void test_no_gold_cost_is_ever_charged();
    void test_missing_combat_points_blocks_training();
    void test_missing_general_points_blocks_training();
    void test_exactly_enough_points_succeeds();
    void test_capped_attack_value_blocks_training();
    void test_capped_parry_value_blocks_at_18();
    void test_parry_below_18_still_trainable();
    void test_capped_general_stat_blocks_training();
    void test_cap_takes_priority_over_missing_points();
    void test_parry_at_cap_without_points_names_the_experience_line();
    void test_attack_at_cap_without_points_still_names_the_refusal();
    void test_general_trainer_at_cap_without_points_still_names_the_refusal();
    void test_parry_at_seventeen_without_points_refuses_instead_of_the_original_crash();
    void test_can_train_reports_the_same_reason_as_apply_for_parry_at_cap();
    void test_wrong_trainer_for_rule_is_rejected();
    void test_unknown_trainer_is_rejected();
    void test_wrong_city_is_rejected_atomically();
    void test_wrong_npc_is_rejected_atomically();
    void test_no_character_is_rejected();
    void test_blocked_training_never_partially_changes_state();
    void test_multiple_trainings_in_one_session_accumulate();
    void test_repeated_training_stops_at_cap_without_error();
    void test_can_train_returns_empty_string_when_allowed();
    void test_can_train_reports_reason_without_changing_state();
    void test_get_available_rules_returns_both_ator_rules();
    void test_king_still_grants_training_points_correctly();
    void test_gold_service_and_inventory_fields_untouched_by_catalog_load();
};

String TestTrainingService::suite_name() {
    return "training_service"_s;
}

Ref<CharacterData> TestTrainingService::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 5;
    character->gold = 100;
    character->attack = 10;
    character->defense = 10;
    character->strength = 10;
    character->dexterity = 10;
    character->intelligence = 10;
    character->charisma = 10;
    character->pending_combat_training_points = 2;
    character->pending_attribute_training_points = 3;
    return character;
}

Ref<TrainingRequest> TestTrainingService::_request(String trainer_id, String rule_id) {
    Ref<TrainerData> trainer = TrainerCatalog::get_trainer(trainer_id);
    Ref<TrainingRequest> request = make<TrainingRequest>();
    request->trainer_id = trainer_id;
    request->city_id = trainer->city_id;
    request->npc_id = trainer->npc_id;
    request->rule_id = rule_id;
    request->confirmed = true;
    request->interaction_id = "%s:%s"_s % array({trainer->city_id, trainer->npc_id});
    return request;
}

// --- Gueltiges Training ---

void TestTrainingService::test_valid_attack_training_increases_value_and_spends_combat_point() {
    Ref<CharacterData> character = _character();
    Ref<TrainingResult> result = TrainingService::apply_training(_request("ator"_s, "attack_ator"_s), character);
    assert_true(result->success);
    assert_eq(character->attack, 11);
    assert_eq(character->pending_combat_training_points, 1);
    assert_eq(character->pending_attribute_training_points, 3, "allgemeine Punkte bleiben unveraendert"_s);
}

void TestTrainingService::test_valid_general_training_increases_value_and_spends_general_point() {
    Ref<CharacterData> character = _character();
    Ref<TrainingResult> result = TrainingService::apply_training(_request("arnold"_s, "strength_arnold"_s), character);
    assert_true(result->success);
    assert_eq(character->strength, 11);
    assert_eq(character->pending_attribute_training_points, 2);
    assert_eq(character->pending_combat_training_points, 2, "Kampfpunkte bleiben unveraendert"_s);
}

void TestTrainingService::test_no_gold_cost_is_ever_charged() {
    Ref<CharacterData> character = _character();
    TrainingService::apply_training(_request("arnold"_s, "strength_arnold"_s), character);
    assert_eq(character->gold, 100, "Training kostet laut Analyse kein Gold"_s);
}

// --- Fehlende Punkte ---

void TestTrainingService::test_missing_combat_points_blocks_training() {
    Ref<CharacterData> character = _character();
    character->pending_combat_training_points = 0;
    Ref<TrainingResult> result = TrainingService::apply_training(_request("ator"_s, "attack_ator"_s), character);
    assert_false(result->success);
    assert_eq(character->attack, 10, "kein Punktverbrauch bei Ablehnung"_s);
    assert_eq(result->blocked_reason, TrainingService::NO_TRAINING_POINTS_REASON);
}

void TestTrainingService::test_missing_general_points_blocks_training() {
    Ref<CharacterData> character = _character();
    character->pending_attribute_training_points = 0;
    Ref<TrainingResult> result = TrainingService::apply_training(_request("arnold"_s, "strength_arnold"_s), character);
    assert_false(result->success);
    assert_eq(character->strength, 10);
    assert_eq(result->blocked_reason, TrainingService::NO_TRAINING_POINTS_REASON);
}

void TestTrainingService::test_exactly_enough_points_succeeds() {
    Ref<CharacterData> character = _character();
    character->pending_combat_training_points = 1;
    Ref<TrainingResult> result = TrainingService::apply_training(_request("ator"_s, "attack_ator"_s), character);
    assert_true(result->success);
    assert_eq(character->pending_combat_training_points, 0);
}

// --- Maximalwert ---

void TestTrainingService::test_capped_attack_value_blocks_training() {
    Ref<CharacterData> character = _character();
    character->attack = 18;
    Ref<TrainingResult> result = TrainingService::apply_training(_request("ator"_s, "attack_ator"_s), character);
    assert_false(result->success);
    assert_true(result->capped);
    assert_eq(character->attack, 18);
    assert_eq(character->pending_combat_training_points, 2, "kein Punktverbrauch am Cap"_s);
    assert_eq(result->blocked_reason, TrainingService::CAPPED_REASON);
}

// UMGESTELLT 2026-08-23: die Referenzauflage deckelt die Parade bei 17
// (`twnc` Z. 1082 `IFJ=17GOTO1078`) und ist damit asymmetrisch zur
// Attacke (Z. 1077 `IFJ<18`). Die G64 schreibt dort `IFJ=18` und hebt
// die Asymmetrie auf; seit der Projektregel "bei Zweifel gilt die G64"
// (AGENTS.md) folgt der Port ihr. Der Handbuchwert 18 passt dazu.
void TestTrainingService::test_capped_parry_value_blocks_at_18() {
    Ref<CharacterData> character = _character();
    character->defense = 18;
    Ref<TrainingResult> result = TrainingService::apply_training(_request("ator"_s, "parry_ator"_s), character);
    assert_false(result->success);
    assert_true(result->capped);
    assert_eq(character->defense, 18);
}

// Gegenprobe: 17 ist in der G64 keine Sperre mehr, sondern der
// vorletzte Schritt.
void TestTrainingService::test_parry_below_18_still_trainable() {
    Ref<CharacterData> character = _character();
    character->defense = 17;
    Ref<TrainingResult> result = TrainingService::apply_training(_request("ator"_s, "parry_ator"_s), character);
    assert_true(result->success, "in der Referenzauflage waere hier Schluss"_s);
    assert_eq(character->defense, 18);
}

void TestTrainingService::test_capped_general_stat_blocks_training() {
    Ref<CharacterData> character = _character();
    character->strength = 18;
    Ref<TrainingResult> result = TrainingService::apply_training(_request("arnold"_s, "strength_arnold"_s), character);
    assert_false(result->success);
    assert_true(result->capped);
    assert_eq(character->pending_attribute_training_points, 3);
}

void TestTrainingService::test_cap_takes_priority_over_missing_points() {
    // Original prueft den Maximalwert vor dem Punktestand (siehe
    // docs/training_system_analysis.md, ddd.twnc.prg Z. 1084).
    Ref<CharacterData> character = _character();
    character->attack = 18;
    character->pending_combat_training_points = 0;
    Ref<TrainingResult> result = TrainingService::apply_training(_request("ator"_s, "attack_ator"_s), character);
    assert_eq(result->blocked_reason, TrainingService::CAPPED_REASON);
}

// --- Abweichung Nr. 297: ATORs Torzeile traegt ein eigenes Literal ---
//
// `twnc` Z. 1084/1086 entscheiden, ob der Spieler OHNE Kampfpunkt
// ueberhaupt in die Trainingsroutine kommt, und vergleichen dabei gegen
// ein Literal: 18 bei der Attacke, **17** bei der Parade. Weil die G64 die
// Obergrenze der Parade auf 18 gehoben hat (Z. 1082 `IFJ=18`), die
// Torzeile aber unveraendert 17 nennt, faellt PA=18 ohne Punkt durch das
// Tor -- und das Original nennt dann Z. 1073, den Erfahrungssatz, nicht
// die Absage des Trainers.

void TestTrainingService::test_parry_at_cap_without_points_names_the_experience_line() {
    Ref<CharacterData> character = _character();
    character->defense = 18;
    character->pending_combat_training_points = 0;
    Ref<TrainingResult> result = TrainingService::apply_training(_request("ator"_s, "parry_ator"_s), character);
    assert_false(result->success);
    assert_false(result->capped, "PA=18 verfehlt die Torzeile (17) -- das Original kommt gar nicht bis zur Absage"_s);
    assert_eq(result->blocked_reason, TrainingService::NO_TRAINING_POINTS_REASON);
    assert_eq(character->defense, 18, "kein Punkt, keine Steigerung"_s);
}

// Das bewegliche Prueffmass dazu: bei der ATTACKE faellt das Torliteral
// mit der Obergrenze zusammen, dort bleibt es bei der Absage. Ohne diesen
// Test waere ein Bau gruen, der die Absage ueberall durch den
// Erfahrungssatz ersetzt.
void TestTrainingService::test_attack_at_cap_without_points_still_names_the_refusal() {
    Ref<CharacterData> character = _character();
    character->attack = 18;
    character->pending_combat_training_points = 0;
    Ref<TrainingResult> result = TrainingService::apply_training(_request("ator"_s, "attack_ator"_s), character);
    assert_true(result->capped, "AT=18 trifft die Torzeile (18) und erreicht die Absage"_s);
    assert_eq(result->blocked_reason, TrainingService::CAPPED_REASON);
}

// Und die vier allgemeinen Trainer haben ueberhaupt keine Torzeile
// (`twne` Z. 1158/1159 und die drei Gegenstuecke): dort steht die Absage
// weiterhin vor dem Punktestand.
void TestTrainingService::test_general_trainer_at_cap_without_points_still_names_the_refusal() {
    Ref<CharacterData> character = _character();
    character->strength = 18;
    character->pending_attribute_training_points = 0;
    Ref<TrainingResult> result = TrainingService::apply_training(_request("arnold"_s, "strength_arnold"_s), character);
    assert_true(result->capped);
    assert_eq(result->blocked_reason, TrainingService::CAPPED_REASON);
}

// **Bewusste Abweichung, hier festgehalten, damit sie nicht still
// verschwindet:** Parade auf 17 ohne Kampfpunkt trifft im Original die
// Torzeile, traegt in Z. 1083 einen freien Punkt ein und stirbt danach in
// Z. 1079 an `POKE49344,-1`. Der Port sagt stattdessen ab.
void TestTrainingService::test_parry_at_seventeen_without_points_refuses_instead_of_the_original_crash() {
    Ref<CharacterData> character = _character();
    character->defense = 17;
    character->pending_combat_training_points = 0;
    Ref<TrainingResult> result = TrainingService::apply_training(_request("ator"_s, "parry_ator"_s), character);
    assert_false(result->success);
    assert_eq(character->defense, 17, "der freie Punkt des Originals wird NICHT vergeben"_s);
    assert_eq(result->blocked_reason, TrainingService::NO_TRAINING_POINTS_REASON);
}

// `can_train()` muss dieselbe Reihenfolge melden wie `apply_training()` --
// sonst kuendigt das Gespraech eine andere Absage an, als es dann zeigt.
void TestTrainingService::test_can_train_reports_the_same_reason_as_apply_for_parry_at_cap() {
    Ref<CharacterData> character = _character();
    character->defense = 18;
    character->pending_combat_training_points = 0;
    assert_eq(TrainingService::can_train(_request("ator"_s, "parry_ator"_s), character), TrainingService::NO_TRAINING_POINTS_REASON);
}

// --- Ungueltiger Wert / falscher Trainer / falsche Stadt / falscher NPC ---

void TestTrainingService::test_wrong_trainer_for_rule_is_rejected() {
    Ref<CharacterData> character = _character();
    Ref<TrainingRequest> request = _request("ator"_s, "strength_arnold"_s);
    Ref<TrainingResult> result = TrainingService::apply_training(request, character);
    assert_false(result->success);
    assert_eq(character->strength, 10);
}

void TestTrainingService::test_unknown_trainer_is_rejected() {
    Ref<CharacterData> character = _character();
    Ref<TrainingRequest> request = make<TrainingRequest>();
    request->trainer_id = "does_not_exist"_s;
    request->rule_id = "attack_ator"_s;
    Ref<TrainingResult> result = TrainingService::apply_training(request, character);
    assert_false(result->success);
}

void TestTrainingService::test_wrong_city_is_rejected_atomically() {
    Ref<CharacterData> character = _character();
    Ref<TrainingRequest> request = _request("ator"_s, "attack_ator"_s);
    request->city_id = "trisdic"_s;
    Ref<TrainingResult> result = TrainingService::apply_training(request, character);
    assert_false(result->success);
    assert_eq(character->attack, 10);
    assert_eq(character->pending_combat_training_points, 2);
}

void TestTrainingService::test_wrong_npc_is_rejected_atomically() {
    Ref<CharacterData> character = _character();
    Ref<TrainingRequest> request = _request("ator"_s, "attack_ator"_s);
    request->npc_id = "wrong_npc"_s;
    Ref<TrainingResult> result = TrainingService::apply_training(request, character);
    assert_false(result->success);
    assert_eq(character->attack, 10);
}

void TestTrainingService::test_no_character_is_rejected() {
    Ref<TrainingRequest> request = _request("ator"_s, "attack_ator"_s);
    Ref<TrainingResult> result = TrainingService::apply_training(request, nullptr);
    assert_false(result->success);
}

// --- Atomare Anwendung / keine Teiländerung ---

void TestTrainingService::test_blocked_training_never_partially_changes_state() {
    Ref<CharacterData> character = _character();
    character->pending_combat_training_points = 0;
    Int attack_before = character->attack;
    Int points_before = character->pending_combat_training_points;
    TrainingService::apply_training(_request("ator"_s, "attack_ator"_s), character);
    assert_eq(character->attack, attack_before);
    assert_eq(character->pending_combat_training_points, points_before);
}

// --- Mehrfachtraining ---

void TestTrainingService::test_multiple_trainings_in_one_session_accumulate() {
    Ref<CharacterData> character = _character();
    character->pending_combat_training_points = 2;
    TrainingService::apply_training(_request("ator"_s, "attack_ator"_s), character);
    TrainingService::apply_training(_request("ator"_s, "parry_ator"_s), character);
    assert_eq(character->attack, 11);
    assert_eq(character->defense, 11);
    assert_eq(character->pending_combat_training_points, 0);
}

void TestTrainingService::test_repeated_training_stops_at_cap_without_error() {
    Ref<CharacterData> character = _character();
    character->strength = 17;
    character->pending_attribute_training_points = 5;
    Ref<TrainingResult> first = TrainingService::apply_training(_request("arnold"_s, "strength_arnold"_s), character);
    Ref<TrainingResult> second = TrainingService::apply_training(_request("arnold"_s, "strength_arnold"_s), character);
    assert_true(first->success);
    assert_eq(character->strength, 18);
    assert_false(second->success);
    assert_true(second->capped);
    assert_eq(character->pending_attribute_training_points, 4, "nur der erste, erfolgreiche Versuch verbraucht einen Punkt"_s);
}

// --- can_train() / get_available_rules() ---

void TestTrainingService::test_can_train_returns_empty_string_when_allowed() {
    Ref<CharacterData> character = _character();
    assert_eq(TrainingService::can_train(_request("arnold"_s, "strength_arnold"_s), character), ""_s);
}

void TestTrainingService::test_can_train_reports_reason_without_changing_state() {
    Ref<CharacterData> character = _character();
    character->pending_attribute_training_points = 0;
    String reason = TrainingService::can_train(_request("arnold"_s, "strength_arnold"_s), character);
    assert_eq(reason, TrainingService::NO_TRAINING_POINTS_REASON);
    assert_eq(character->pending_attribute_training_points, 0);
}

void TestTrainingService::test_get_available_rules_returns_both_ator_rules() {
    Ref<CharacterData> character = _character();
    TypedArray<Ref<TrainingRuleData>> rules = TrainingService::get_available_rules("ator"_s, character);
    assert_eq(rules.size(), 2);
}

// --- Regression: bestehende Systeme unveraendert ---

void TestTrainingService::test_king_still_grants_training_points_correctly() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 1;
    character->experience = 100;
    character->vitality_max = 99;
    Ref<KingData> king = KingCatalog::get_king("casiodorus_rex"_s);
    Ref<KingLevelUpResult> result = ProgressionService::apply_level_up_at_king(character, king);
    assert_true(result->success);
    assert_eq(character->pending_combat_training_points, 1);
    assert_eq(character->pending_attribute_training_points, 2);
}

void TestTrainingService::test_gold_service_and_inventory_fields_untouched_by_catalog_load() {
    Ref<CharacterData> character = _character();
    Int gold_before = character->gold;
    TypedArray<Int> owned_before = character->owned_weapon_ids.duplicate();
    TrainerCatalog::get_all_trainers();
    assert_eq(character->gold, gold_before);
    assert_eq(character->owned_weapon_ids, owned_before);
}

static const ClassBinder<TestTrainingService> binder_TestTrainingService(
    "TestTrainingService", "res://tests/test_training_service.gd", [](ClassInfo& c) {
        c.test(
            "test_valid_attack_training_increases_value_and_spends_combat_point",
            &TestTrainingService::test_valid_attack_training_increases_value_and_spends_combat_point);
        c.test(
            "test_valid_general_training_increases_value_and_spends_general_point",
            &TestTrainingService::test_valid_general_training_increases_value_and_spends_general_point);
        c.test("test_no_gold_cost_is_ever_charged", &TestTrainingService::test_no_gold_cost_is_ever_charged);
        c.test("test_missing_combat_points_blocks_training", &TestTrainingService::test_missing_combat_points_blocks_training);
        c.test("test_missing_general_points_blocks_training", &TestTrainingService::test_missing_general_points_blocks_training);
        c.test("test_exactly_enough_points_succeeds", &TestTrainingService::test_exactly_enough_points_succeeds);
        c.test("test_capped_attack_value_blocks_training", &TestTrainingService::test_capped_attack_value_blocks_training);
        c.test("test_capped_parry_value_blocks_at_18", &TestTrainingService::test_capped_parry_value_blocks_at_18);
        c.test("test_parry_below_18_still_trainable", &TestTrainingService::test_parry_below_18_still_trainable);
        c.test("test_capped_general_stat_blocks_training", &TestTrainingService::test_capped_general_stat_blocks_training);
        c.test("test_cap_takes_priority_over_missing_points", &TestTrainingService::test_cap_takes_priority_over_missing_points);
        c.test(
            "test_parry_at_cap_without_points_names_the_experience_line",
            &TestTrainingService::test_parry_at_cap_without_points_names_the_experience_line);
        c.test(
            "test_attack_at_cap_without_points_still_names_the_refusal",
            &TestTrainingService::test_attack_at_cap_without_points_still_names_the_refusal);
        c.test(
            "test_general_trainer_at_cap_without_points_still_names_the_refusal",
            &TestTrainingService::test_general_trainer_at_cap_without_points_still_names_the_refusal);
        c.test(
            "test_parry_at_seventeen_without_points_refuses_instead_of_the_original_crash",
            &TestTrainingService::test_parry_at_seventeen_without_points_refuses_instead_of_the_original_crash);
        c.test(
            "test_can_train_reports_the_same_reason_as_apply_for_parry_at_cap",
            &TestTrainingService::test_can_train_reports_the_same_reason_as_apply_for_parry_at_cap);
        c.test("test_wrong_trainer_for_rule_is_rejected", &TestTrainingService::test_wrong_trainer_for_rule_is_rejected);
        c.test("test_unknown_trainer_is_rejected", &TestTrainingService::test_unknown_trainer_is_rejected);
        c.test("test_wrong_city_is_rejected_atomically", &TestTrainingService::test_wrong_city_is_rejected_atomically);
        c.test("test_wrong_npc_is_rejected_atomically", &TestTrainingService::test_wrong_npc_is_rejected_atomically);
        c.test("test_no_character_is_rejected", &TestTrainingService::test_no_character_is_rejected);
        c.test(
            "test_blocked_training_never_partially_changes_state",
            &TestTrainingService::test_blocked_training_never_partially_changes_state);
        c.test(
            "test_multiple_trainings_in_one_session_accumulate", &TestTrainingService::test_multiple_trainings_in_one_session_accumulate);
        c.test(
            "test_repeated_training_stops_at_cap_without_error", &TestTrainingService::test_repeated_training_stops_at_cap_without_error);
        c.test("test_can_train_returns_empty_string_when_allowed", &TestTrainingService::test_can_train_returns_empty_string_when_allowed);
        c.test(
            "test_can_train_reports_reason_without_changing_state",
            &TestTrainingService::test_can_train_reports_reason_without_changing_state);
        c.test("test_get_available_rules_returns_both_ator_rules", &TestTrainingService::test_get_available_rules_returns_both_ator_rules);
        c.test("test_king_still_grants_training_points_correctly", &TestTrainingService::test_king_still_grants_training_points_correctly);
        c.test(
            "test_gold_service_and_inventory_fields_untouched_by_catalog_load",
            &TestTrainingService::test_gold_service_and_inventory_fields_untouched_by_catalog_load);
    });

}  // namespace ddd
