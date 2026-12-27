#include "game/healing/healer_catalog.h"

#include "game/healing/healer_data.h"
#include "game/healing/treatment_rule_data.h"
#include "game/healing/treatment_type.h"

namespace ddd {

Variant HealerCatalog::_load_json(String path) {
    if (!FileAccess::file_exists(path)) {
        push_error("HealerCatalog: Datendatei nicht gefunden: %s"_s % path);
        return Variant();
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        push_error("HealerCatalog: Datendatei konnte nicht geoeffnet werden: %s"_s % path);
        return Variant();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    return parsed;
}

TypedArray<Ref<HealerData>> HealerCatalog::get_all_healers(String path) {
    Variant parsed = _load_json(path);
    TypedArray<Ref<HealerData>> healers;
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        return healers;
    }
    for (Variant entry : each<Variant>(parsed.to<Dictionary>().get("healers"_s, Array()))) {
        healers.append(HealerData::from_dict(entry.to<Dictionary>()));
    }
    return healers;
}

Ref<HealerData> HealerCatalog::get_healer(String id, String path) {
    for (Ref<HealerData> healer : get_all_healers(path)) {
        if (healer->id == id) {
            return healer;
        }
    }
    return nullptr;
}

Ref<HealerData> HealerCatalog::get_healer_for_npc(String city_id, String npc_id, String path) {
    if (npc_id.is_empty()) {
        return nullptr;
    }
    for (Ref<HealerData> healer : get_all_healers(path)) {
        if (healer->city_id == city_id && healer->npc_id == npc_id) {
            return healer;
        }
    }
    return nullptr;
}

TypedArray<Ref<TreatmentRuleData>> HealerCatalog::get_all_rules(String path) {
    Variant parsed = _load_json(path);
    TypedArray<Ref<TreatmentRuleData>> rules;
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        return rules;
    }
    for (Variant entry : each<Variant>(parsed.to<Dictionary>().get("rules"_s, Array()))) {
        rules.append(TreatmentRuleData::from_dict(entry.to<Dictionary>()));
    }
    return rules;
}

Ref<TreatmentRuleData> HealerCatalog::get_rule(String rule_id, String path) {
    for (Ref<TreatmentRuleData> rule : get_all_rules(path)) {
        if (rule->rule_id == rule_id) {
            return rule;
        }
    }
    return nullptr;
}

TypedArray<Ref<TreatmentRuleData>> HealerCatalog::get_treatment_rules(String healer_id, String healers_path, String rules_path) {
    Ref<HealerData> healer = get_healer(healer_id, healers_path);
    TypedArray<Ref<TreatmentRuleData>> rules;
    if (healer == nullptr) {
        return rules;
    }
    for (String rule_id : healer->treatment_rule_ids) {
        Ref<TreatmentRuleData> rule = get_rule(rule_id, rules_path);
        if (rule != nullptr) {
            rules.append(rule);
        }
    }
    return rules;
}

// Findet die Regel, die zum gegebenen Auswahl-Schluesselwort (z. B. "ENTG",
// "REGE") gehoert. Das Schluesselwort selbst ist nicht Teil von
// TreatmentRuleData -- es wird ueber TreatmentType abgeleitet, da die
// Original-Zuordnung Keyword->Behandlung projektweit fest ist (siehe
// docs/healing_system_analysis.md Abschnitt 2).
Ref<TreatmentRuleData> HealerCatalog::get_rule_for_selection_keyword(
    String healer_id, String keyword, String healers_path, String rules_path) {
    Int treatment_type = -1;
    if (keyword == "REGE"_s) {
        treatment_type = TreatmentType::Type::VITALITY;
    } else if (keyword == "ENTG"_s) {
        treatment_type = TreatmentType::Type::POISON;
    } else {
        return nullptr;
    }
    for (Ref<TreatmentRuleData> rule : get_treatment_rules(healer_id, healers_path, rules_path)) {
        if (rule->treatment_type == treatment_type) {
            return rule;
        }
    }
    return nullptr;
}

TypedArray<String> HealerCatalog::validate_data(String healers_path, String rules_path) {
    TypedArray<String> errors;
    Dictionary seen_healers;
    for (Ref<HealerData> healer : get_all_healers(healers_path)) {
        if (healer->id.is_empty()) {
            errors.append("Heiler ohne ID."_s);
        }
        if (seen_healers.has(healer->id)) {
            errors.append("Doppelte Heiler-ID: %s"_s % healer->id);
        }
        seen_healers.set(healer->id, true);
        for (String rule_id : healer->treatment_rule_ids) {
            if (get_rule(rule_id, rules_path) == nullptr) {
                errors.append("%s: unbekannte Behandlungsregel %s"_s % array({healer->id, rule_id}));
            }
        }
    }
    Dictionary seen_rules;
    for (Ref<TreatmentRuleData> rule : get_all_rules(rules_path)) {
        if (rule->rule_id.is_empty()) {
            errors.append("Behandlungsregel ohne ID."_s);
        }
        if (seen_rules.has(rule->rule_id)) {
            errors.append("Doppelte Regel-ID: %s"_s % rule->rule_id);
        }
        seen_rules.set(rule->rule_id, true);
        if (rule->treatment_type < 0) {
            errors.append("%s: unbekannter treatment_type."_s % rule->rule_id);
        }
    }
    return errors;
}

static const ClassBinder<HealerCatalog> binder_HealerCatalog("HealerCatalog", "res://scripts/healing/healer_catalog.gd", [](ClassInfo&) {

});

}  // namespace ddd
