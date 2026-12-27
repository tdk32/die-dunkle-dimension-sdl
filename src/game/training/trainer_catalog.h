// Uebersetzt aus scripts/training/trainer_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class TrainerData;
class TrainingRuleData;

// Quelle der Trainerdaten und Trainingsregeln (siehe
// docs/training_system_analysis.md). Reine Ladeklasse -- veraendert nie
// CharacterData und enthaelt keine UI-Logik (analog zu KingCatalog).
class TrainerCatalog : public RefCounted {
    DDD_CLASS(TrainerCatalog, RefCounted)
public:
    inline static const String TRAINERS_PATH = "res://data/training/trainers.json"_s;
    inline static const String TRAINING_RULES_PATH = "res://data/training/training_rules.json"_s;

    static Variant _load_json(String path);
    static TypedArray<Ref<TrainerData>> get_all_trainers(String path = TRAINERS_PATH);
    static Ref<TrainerData> get_trainer(String id, String path = TRAINERS_PATH);
    static Ref<TrainerData> get_trainer_for_npc(String city_id, String npc_id, String path = TRAINERS_PATH);
    static TypedArray<Ref<TrainingRuleData>> get_all_rules(String path = TRAINING_RULES_PATH);
    static Ref<TrainingRuleData> get_rule(String rule_id, String path = TRAINING_RULES_PATH);
    static TypedArray<Ref<TrainingRuleData>> get_training_rules(
        String trainer_id, String trainers_path = TRAINERS_PATH, String rules_path = TRAINING_RULES_PATH);
    static Ref<TrainingRuleData> get_rule_for_selection_keyword(
        String trainer_id, String keyword, String trainers_path = TRAINERS_PATH, String rules_path = TRAINING_RULES_PATH);
    static TypedArray<String> validate_data(String trainers_path = TRAINERS_PATH, String rules_path = TRAINING_RULES_PATH);
};

}  // namespace ddd
