#include "game/innkeepers/innkeeper_catalog.h"

#include "game/innkeepers/innkeeper_data.h"
#include "game/innkeepers/innkeeper_rule_data.h"

namespace ddd {

Variant InnkeeperCatalog::_load_json(String path) {
    if (!FileAccess::file_exists(path)) {
        push_error("InnkeeperCatalog: Datendatei nicht gefunden: %s"_s % path);
        return Variant();
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        push_error("InnkeeperCatalog: Datendatei konnte nicht geoeffnet werden: %s"_s % path);
        return Variant();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    return parsed;
}

TypedArray<Ref<InnkeeperData>> InnkeeperCatalog::get_all_innkeepers(String path) {
    Variant parsed = _load_json(path);
    TypedArray<Ref<InnkeeperData>> innkeepers;
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        return innkeepers;
    }
    for (Variant entry : each<Variant>(parsed.to<Dictionary>().get("innkeepers"_s, Array()))) {
        innkeepers.append(InnkeeperData::from_dict(entry.to<Dictionary>()));
    }
    return innkeepers;
}

Ref<InnkeeperData> InnkeeperCatalog::get_innkeeper(String id, String path) {
    for (Ref<InnkeeperData> innkeeper : get_all_innkeepers(path)) {
        if (innkeeper->id == id) {
            return innkeeper;
        }
    }
    return nullptr;
}

Ref<InnkeeperData> InnkeeperCatalog::get_innkeeper_for_npc(String city_id, String npc_id, String path) {
    if (npc_id.is_empty()) {
        return nullptr;
    }
    for (Ref<InnkeeperData> innkeeper : get_all_innkeepers(path)) {
        if (innkeeper->city_id == city_id && innkeeper->npc_id == npc_id) {
            return innkeeper;
        }
    }
    return nullptr;
}

TypedArray<Ref<InnkeeperRuleData>> InnkeeperCatalog::get_all_rules(String path) {
    Variant parsed = _load_json(path);
    TypedArray<Ref<InnkeeperRuleData>> rules;
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        return rules;
    }
    for (Variant entry : each<Variant>(parsed.to<Dictionary>().get("rules"_s, Array()))) {
        rules.append(InnkeeperRuleData::from_dict(entry.to<Dictionary>()));
    }
    return rules;
}

Ref<InnkeeperRuleData> InnkeeperCatalog::get_rule(String rule_id, String path) {
    for (Ref<InnkeeperRuleData> rule : get_all_rules(path)) {
        if (rule->rule_id == rule_id) {
            return rule;
        }
    }
    return nullptr;
}

TypedArray<Ref<InnkeeperRuleData>> InnkeeperCatalog::get_innkeeper_rules(String innkeeper_id, String innkeepers_path, String rules_path) {
    Ref<InnkeeperData> innkeeper = get_innkeeper(innkeeper_id, innkeepers_path);
    TypedArray<Ref<InnkeeperRuleData>> rules;
    if (innkeeper == nullptr) {
        return rules;
    }
    for (String rule_id : innkeeper->innkeeper_rule_ids) {
        Ref<InnkeeperRuleData> rule = get_rule(rule_id, rules_path);
        if (rule != nullptr) {
            rules.append(rule);
        }
    }
    return rules;
}

Ref<InnkeeperRuleData> InnkeeperCatalog::get_rule_for_keyword(
    String innkeeper_id, String keyword, String innkeepers_path, String rules_path) {
    for (Ref<InnkeeperRuleData> rule : get_innkeeper_rules(innkeeper_id, innkeepers_path, rules_path)) {
        if (rule->keyword == keyword) {
            return rule;
        }
    }
    return nullptr;
}

TypedArray<String> InnkeeperCatalog::validate_data(String innkeepers_path, String rules_path) {
    TypedArray<String> errors;
    Dictionary seen_innkeepers;
    for (Ref<InnkeeperData> innkeeper : get_all_innkeepers(innkeepers_path)) {
        if (innkeeper->id.is_empty()) {
            errors.append("Wirt ohne ID."_s);
        }
        if (seen_innkeepers.has(innkeeper->id)) {
            errors.append("Doppelte Wirt-ID: %s"_s % innkeeper->id);
        }
        seen_innkeepers.set(innkeeper->id, true);
        for (String rule_id : innkeeper->innkeeper_rule_ids) {
            if (get_rule(rule_id, rules_path) == nullptr) {
                errors.append("%s: unbekannte Wirtregel %s"_s % array({innkeeper->id, rule_id}));
            }
        }
    }
    Dictionary seen_rules;
    for (Ref<InnkeeperRuleData> rule : get_all_rules(rules_path)) {
        if (rule->rule_id.is_empty()) {
            errors.append("Wirtregel ohne ID."_s);
        }
        if (seen_rules.has(rule->rule_id)) {
            errors.append("Doppelte Wirtregel-ID: %s"_s % rule->rule_id);
        }
        seen_rules.set(rule->rule_id, true);
        if (get_innkeeper(rule->innkeeper_id, innkeepers_path) == nullptr) {
            errors.append("%s: unbekannter Wirt %s."_s % array({rule->rule_id, rule->innkeeper_id}));
        }
    }
    return errors;
}

static const ClassBinder<InnkeeperCatalog> binder_InnkeeperCatalog(
    "InnkeeperCatalog", "res://scripts/innkeepers/innkeeper_catalog.gd", [](ClassInfo&) {

    });

}  // namespace ddd
