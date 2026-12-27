#include "game/training/trainer_catalog.h"

#include "game/training/trainer_data.h"
#include "game/training/training_rule_data.h"

namespace ddd {

Variant TrainerCatalog::_load_json(String path) {
    if (!FileAccess::file_exists(path)) {
        push_error("TrainerCatalog: Datendatei nicht gefunden: %s"_s % path);
        return Variant();
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        push_error("TrainerCatalog: Datendatei konnte nicht geoeffnet werden: %s"_s % path);
        return Variant();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    return parsed;
}

TypedArray<Ref<TrainerData>> TrainerCatalog::get_all_trainers(String path) {
    Variant parsed = _load_json(path);
    TypedArray<Ref<TrainerData>> trainers;
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        return trainers;
    }
    for (Variant entry : each<Variant>(parsed.to<Dictionary>().get("trainers"_s, Array()))) {
        trainers.append(TrainerData::from_dict(entry.to<Dictionary>()));
    }
    return trainers;
}

Ref<TrainerData> TrainerCatalog::get_trainer(String id, String path) {
    for (Ref<TrainerData> trainer : get_all_trainers(path)) {
        if (trainer->id == id) {
            return trainer;
        }
    }
    return nullptr;
}

Ref<TrainerData> TrainerCatalog::get_trainer_for_npc(String city_id, String npc_id, String path) {
    if (npc_id.is_empty()) {
        return nullptr;
    }
    for (Ref<TrainerData> trainer : get_all_trainers(path)) {
        if (trainer->city_id == city_id && trainer->npc_id == npc_id) {
            return trainer;
        }
    }
    return nullptr;
}

TypedArray<Ref<TrainingRuleData>> TrainerCatalog::get_all_rules(String path) {
    Variant parsed = _load_json(path);
    TypedArray<Ref<TrainingRuleData>> rules;
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        return rules;
    }
    for (Variant entry : each<Variant>(parsed.to<Dictionary>().get("rules"_s, Array()))) {
        rules.append(TrainingRuleData::from_dict(entry.to<Dictionary>()));
    }
    return rules;
}

Ref<TrainingRuleData> TrainerCatalog::get_rule(String rule_id, String path) {
    for (Ref<TrainingRuleData> rule : get_all_rules(path)) {
        if (rule->rule_id == rule_id) {
            return rule;
        }
    }
    return nullptr;
}

TypedArray<Ref<TrainingRuleData>> TrainerCatalog::get_training_rules(String trainer_id, String trainers_path, String rules_path) {
    Ref<TrainerData> trainer = get_trainer(trainer_id, trainers_path);
    TypedArray<Ref<TrainingRuleData>> rules;
    if (trainer == nullptr) {
        return rules;
    }
    for (String rule_id : trainer->training_rule_ids) {
        Ref<TrainingRuleData> rule = get_rule(rule_id, rules_path);
        if (rule != nullptr) {
            rules.append(rule);
        }
    }
    return rules;
}

// Findet die Regel, die zum gegebenen Auswahl-Schluesselwort gehoert (siehe
// TrainingRuleData.selection_keyword). Bei den vier allgemeinen Trainern
// ist das dasselbe Wort wie trainer.keyword, bei ATOR unterscheidet es
// "ANGR" von "VERT".
Ref<TrainingRuleData> TrainerCatalog::get_rule_for_selection_keyword(
    String trainer_id, String keyword, String trainers_path, String rules_path) {
    for (Ref<TrainingRuleData> rule : get_training_rules(trainer_id, trainers_path, rules_path)) {
        if (rule->selection_keyword == keyword) {
            return rule;
        }
    }
    return nullptr;
}

TypedArray<String> TrainerCatalog::validate_data(String trainers_path, String rules_path) {
    TypedArray<String> errors;
    Dictionary seen_trainers;
    for (Ref<TrainerData> trainer : get_all_trainers(trainers_path)) {
        if (trainer->id.is_empty()) {
            errors.append("Trainer ohne ID."_s);
        }
        if (seen_trainers.has(trainer->id)) {
            errors.append("Doppelte Trainer-ID: %s"_s % trainer->id);
        }
        seen_trainers.set(trainer->id, true);
        for (String rule_id : trainer->training_rule_ids) {
            if (get_rule(rule_id, rules_path) == nullptr) {
                errors.append("%s: unbekannte Trainingsregel %s"_s % array({trainer->id, rule_id}));
            }
        }
    }
    Dictionary seen_rules;
    for (Ref<TrainingRuleData> rule : get_all_rules(rules_path)) {
        if (rule->rule_id.is_empty()) {
            errors.append("Trainingsregel ohne ID."_s);
        }
        if (seen_rules.has(rule->rule_id)) {
            errors.append("Doppelte Regel-ID: %s"_s % rule->rule_id);
        }
        seen_rules.set(rule->rule_id, true);
        if (rule->target_stat < 0) {
            errors.append("%s: unbekannter target_stat."_s % rule->rule_id);
        }
        if (rule->point_type < 0) {
            errors.append("%s: unbekannter point_type."_s % rule->rule_id);
        }
    }
    return errors;
}

static const ClassBinder<TrainerCatalog> binder_TrainerCatalog(
    "TrainerCatalog", "res://scripts/training/trainer_catalog.gd", [](ClassInfo&) {

    });

}  // namespace ddd
