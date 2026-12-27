#include "game/innkeepers/innkeeper_rule_data.h"

namespace ddd {

Ref<InnkeeperRuleData> InnkeeperRuleData::from_dict(Dictionary entry) {
    Ref<InnkeeperRuleData> data = make<InnkeeperRuleData>();
    data->rule_id = to_string(entry.get("rule_id"_s, ""_s));
    data->innkeeper_id = to_string(entry.get("innkeeper_id"_s, ""_s));
    data->service_type = to_string(entry.get("service_type"_s, ""_s));
    data->keyword = to_string(entry.get("keyword"_s, ""_s));
    data->fixed_gold_cost = to_int(entry.get("fixed_gold_cost"_s, 0));
    data->gold_cost_formula = entry.get("gold_cost_formula"_s, Dictionary()).to<Dictionary>();
    data->food_rule = entry.get("food_rule"_s, Dictionary()).to<Dictionary>();
    data->confirmation_required = truthy(entry.get("confirmation_required"_s, true));
    data->source_reference = to_string(entry.get("source_reference"_s, ""_s));
    data->confidence = to_string(entry.get("confidence"_s, ""_s));
    return data;
}

static const ClassBinder<InnkeeperRuleData> binder_InnkeeperRuleData(
    "InnkeeperRuleData", "res://scripts/innkeepers/innkeeper_rule_data.gd", [](ClassInfo& c) {
        c.field("rule_id", &InnkeeperRuleData::rule_id);
        c.field("innkeeper_id", &InnkeeperRuleData::innkeeper_id);
        c.field("service_type", &InnkeeperRuleData::service_type);
        c.field("keyword", &InnkeeperRuleData::keyword);
        c.field("fixed_gold_cost", &InnkeeperRuleData::fixed_gold_cost);
        c.field("gold_cost_formula", &InnkeeperRuleData::gold_cost_formula);
        c.field("food_rule", &InnkeeperRuleData::food_rule);
        c.field("confirmation_required", &InnkeeperRuleData::confirmation_required);
        c.field("source_reference", &InnkeeperRuleData::source_reference);
        c.field("confidence", &InnkeeperRuleData::confidence);
    });

}  // namespace ddd
