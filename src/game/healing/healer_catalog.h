// Uebersetzt aus scripts/healing/healer_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class HealerData;
class TreatmentRuleData;

// Quelle der Heilerdaten und Behandlungsregeln (siehe
// docs/healing_system_analysis.md). Reine Ladeklasse -- veraendert nie
// CharacterData und enthaelt keine UI-Logik (analog zu TrainerCatalog).
class HealerCatalog : public RefCounted {
    DDD_CLASS(HealerCatalog, RefCounted)
public:
    inline static const String HEALERS_PATH = "res://data/healing/healers.json"_s;
    inline static const String TREATMENT_RULES_PATH = "res://data/healing/treatment_rules.json"_s;

    static Variant _load_json(String path);
    static TypedArray<Ref<HealerData>> get_all_healers(String path = HEALERS_PATH);
    static Ref<HealerData> get_healer(String id, String path = HEALERS_PATH);
    static Ref<HealerData> get_healer_for_npc(String city_id, String npc_id, String path = HEALERS_PATH);
    static TypedArray<Ref<TreatmentRuleData>> get_all_rules(String path = TREATMENT_RULES_PATH);
    static Ref<TreatmentRuleData> get_rule(String rule_id, String path = TREATMENT_RULES_PATH);
    static TypedArray<Ref<TreatmentRuleData>> get_treatment_rules(
        String healer_id, String healers_path = HEALERS_PATH, String rules_path = TREATMENT_RULES_PATH);
    static Ref<TreatmentRuleData> get_rule_for_selection_keyword(
        String healer_id, String keyword, String healers_path = HEALERS_PATH, String rules_path = TREATMENT_RULES_PATH);
    static TypedArray<String> validate_data(String healers_path = HEALERS_PATH, String rules_path = TREATMENT_RULES_PATH);
};

}  // namespace ddd
