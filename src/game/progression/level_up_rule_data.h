// Uebersetzt aus scripts/progression/level_up_rule_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class LevelUpRuleData : public RefCounted {
    DDD_CLASS(LevelUpRuleData, RefCounted)
public:
    String rule_id;
    Int level_increment = 1;
    Dictionary vitality_rule;
    Dictionary astral_rule;
    Dictionary attribute_rules;
    // `twnc` Z. 1206 `POKE49344,PEEK(49344)+1` -- EIN Kampfpunkt je Stufe,
    // kein Angriffs- und kein Paradepunkt. ATOR laesst ihn wahlweise nach
    // ATTA oder PARA fliessen. Es gab hier bis zum 2026-08-22 ein zweites
    // Feld `parry_rule` auf dasselbe Zielfeld -- geladen, nie gelesen, und
    // bei einer spaeteren "Vervollstaendigung" haette es die Punkte je
    // Stufe verdoppelt (Abweichung Nr. 160).
    Dictionary attack_rule;
    Dictionary healing_rule;
    Array status_clear_rules;
    Dictionary maximum_values;
    String multiple_level_policy = "all_available"_s;
    String experience_policy = "retained"_s;
    bool confirmation_required = false;
    String source_reference;
    String confidence;

    static Ref<LevelUpRuleData> from_dict(Dictionary entry);
};

}  // namespace ddd
