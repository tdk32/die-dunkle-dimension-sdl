#include "game/healing/treatment_rule_data.h"

#include "game/healing/treatment_type.h"

namespace ddd {

Ref<TreatmentRuleData> TreatmentRuleData::from_dict(Dictionary entry) {
    Ref<TreatmentRuleData> data = make<TreatmentRuleData>();
    data->rule_id = to_string(entry.get("rule_id"_s, ""_s));
    data->healer_id = to_string(entry.get("healer_id"_s, ""_s));
    data->treatment_type = TreatmentType::from_string(to_string(entry.get("treatment_type"_s, ""_s)));
    data->target_field = to_string(entry.get("target_field"_s, ""_s));
    data->effect_rule = entry.get("effect_rule"_s, Dictionary()).to<Dictionary>();
    data->cost_rule = entry.get("cost_rule"_s, Dictionary()).to<Dictionary>();
    data->confirmation_required = truthy(entry.get("confirmation_required"_s, true));
    data->source_reference = to_string(entry.get("source_reference"_s, ""_s));
    data->confidence = to_string(entry.get("confidence"_s, ""_s));
    return data;
}

static const ClassBinder<TreatmentRuleData> binder_TreatmentRuleData(
    "TreatmentRuleData", "res://scripts/healing/treatment_rule_data.gd", [](ClassInfo& c) {
        c.field("rule_id", &TreatmentRuleData::rule_id);
        c.field("healer_id", &TreatmentRuleData::healer_id);
        c.field("treatment_type", &TreatmentRuleData::treatment_type);
        c.field("target_field", &TreatmentRuleData::target_field);
        c.field("effect_rule", &TreatmentRuleData::effect_rule);
        c.field("cost_rule", &TreatmentRuleData::cost_rule);
        c.field("confirmation_required", &TreatmentRuleData::confirmation_required);
        c.field("source_reference", &TreatmentRuleData::source_reference);
        c.field("confidence", &TreatmentRuleData::confidence);
    });

}  // namespace ddd
