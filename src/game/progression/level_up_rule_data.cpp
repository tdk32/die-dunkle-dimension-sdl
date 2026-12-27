#include "game/progression/level_up_rule_data.h"

namespace ddd {

Ref<LevelUpRuleData> LevelUpRuleData::from_dict(Dictionary entry) {
    Ref<LevelUpRuleData> data = make<LevelUpRuleData>();
    data->rule_id = to_string(entry.get("rule_id"_s, ""_s));
    data->level_increment = to_int(entry.get("level_increment"_s, 1));
    data->vitality_rule = entry.get("vitality_rule"_s, Dictionary()).to<Dictionary>();
    data->astral_rule = entry.get("astral_rule"_s, Dictionary()).to<Dictionary>();
    data->attribute_rules = entry.get("attribute_rules"_s, Dictionary()).to<Dictionary>();
    data->attack_rule = entry.get("attack_rule"_s, Dictionary()).to<Dictionary>();
    data->healing_rule = entry.get("healing_rule"_s, Dictionary()).to<Dictionary>();
    data->status_clear_rules = entry.get("status_clear_rules"_s, Array()).to<Array>();
    data->maximum_values = entry.get("maximum_values"_s, Dictionary()).to<Dictionary>();
    data->multiple_level_policy = to_string(entry.get("multiple_level_policy"_s, "all_available"_s));
    data->experience_policy = to_string(entry.get("experience_policy"_s, "retained"_s));
    data->confirmation_required = truthy(entry.get("confirmation_required"_s, false));
    data->source_reference = to_string(entry.get("source_reference"_s, ""_s));
    data->confidence = to_string(entry.get("confidence"_s, ""_s));
    return data;
}

static const ClassBinder<LevelUpRuleData> binder_LevelUpRuleData(
    "LevelUpRuleData", "res://scripts/progression/level_up_rule_data.gd", [](ClassInfo& c) {
        c.field("rule_id", &LevelUpRuleData::rule_id);
        c.field("level_increment", &LevelUpRuleData::level_increment);
        c.field("vitality_rule", &LevelUpRuleData::vitality_rule);
        c.field("astral_rule", &LevelUpRuleData::astral_rule);
        c.field("attribute_rules", &LevelUpRuleData::attribute_rules);
        c.field("attack_rule", &LevelUpRuleData::attack_rule);
        c.field("healing_rule", &LevelUpRuleData::healing_rule);
        c.field("status_clear_rules", &LevelUpRuleData::status_clear_rules);
        c.field("maximum_values", &LevelUpRuleData::maximum_values);
        c.field("multiple_level_policy", &LevelUpRuleData::multiple_level_policy);
        c.field("experience_policy", &LevelUpRuleData::experience_policy);
        c.field("confirmation_required", &LevelUpRuleData::confirmation_required);
        c.field("source_reference", &LevelUpRuleData::source_reference);
        c.field("confidence", &LevelUpRuleData::confidence);
    });

}  // namespace ddd
