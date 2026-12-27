#include "game/training/training_rule_data.h"

#include "game/training/trainable_stat.h"
#include "game/training/training_point_type.h"

namespace ddd {

Ref<TrainingRuleData> TrainingRuleData::from_dict(Dictionary entry) {
    Ref<TrainingRuleData> data = make<TrainingRuleData>();
    data->rule_id = to_string(entry.get("rule_id"_s, ""_s));
    data->trainer_id = to_string(entry.get("trainer_id"_s, ""_s));
    data->target_stat = TrainableStat::from_string(to_string(entry.get("target_stat"_s, ""_s)));
    data->point_type = TrainingPointType::from_string(to_string(entry.get("point_type"_s, ""_s)));
    data->point_cost = to_int(entry.get("point_cost"_s, 1));
    data->gold_cost = to_int(entry.get("gold_cost"_s, 0));
    data->increment_rule = entry.get("increment_rule"_s, Dictionary()).to<Dictionary>();
    data->minimum_value = to_int(entry.get("minimum_value"_s, 0));
    data->maximum_value = to_int(entry.get("maximum_value"_s, 0));
    data->level_requirement = to_int(entry.get("level_requirement"_s, 0));
    data->refusal_gate_value = to_int(entry.get("refusal_gate_value"_s, data->maximum_value));
    data->additional_requirements = entry.get("additional_requirements"_s, Dictionary()).to<Dictionary>();
    data->current_value_behavior = to_string(entry.get("current_value_behavior"_s, ""_s));
    data->selection_keyword = to_string(entry.get("selection_keyword"_s, ""_s));
    data->confirmation_required = truthy(entry.get("confirmation_required"_s, false));
    data->source_reference = to_string(entry.get("source_reference"_s, ""_s));
    data->confidence = to_string(entry.get("confidence"_s, ""_s));
    return data;
}

Int TrainingRuleData::get_increment_amount() {
    return to_int(increment_rule.get("amount"_s, 1));
}

static const ClassBinder<TrainingRuleData> binder_TrainingRuleData(
    "TrainingRuleData", "res://scripts/training/training_rule_data.gd", [](ClassInfo& c) {
        c.field("rule_id", &TrainingRuleData::rule_id);
        c.field("trainer_id", &TrainingRuleData::trainer_id);
        c.field("target_stat", &TrainingRuleData::target_stat);
        c.field("point_type", &TrainingRuleData::point_type);
        c.field("point_cost", &TrainingRuleData::point_cost);
        c.field("gold_cost", &TrainingRuleData::gold_cost);
        c.field("increment_rule", &TrainingRuleData::increment_rule);
        c.field("minimum_value", &TrainingRuleData::minimum_value);
        c.field("maximum_value", &TrainingRuleData::maximum_value);
        c.field("level_requirement", &TrainingRuleData::level_requirement);
        c.field("refusal_gate_value", &TrainingRuleData::refusal_gate_value);
        c.field("additional_requirements", &TrainingRuleData::additional_requirements);
        c.field("current_value_behavior", &TrainingRuleData::current_value_behavior);
        c.field("selection_keyword", &TrainingRuleData::selection_keyword);
        c.field("confirmation_required", &TrainingRuleData::confirmation_required);
        c.field("source_reference", &TrainingRuleData::source_reference);
        c.field("confidence", &TrainingRuleData::confidence);
    });

}  // namespace ddd
