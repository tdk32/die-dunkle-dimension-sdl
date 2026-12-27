// Uebersetzt aus scripts/innkeepers/innkeeper_rule_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class InnkeeperRuleData : public RefCounted {
    DDD_CLASS(InnkeeperRuleData, RefCounted)
public:
    String rule_id;
    String innkeeper_id;
    String service_type;
    String keyword;
    Int fixed_gold_cost = 0;
    Dictionary gold_cost_formula;
    Dictionary food_rule;
    bool confirmation_required = true;
    String source_reference;
    String confidence;

    static Ref<InnkeeperRuleData> from_dict(Dictionary entry);
};

}  // namespace ddd
