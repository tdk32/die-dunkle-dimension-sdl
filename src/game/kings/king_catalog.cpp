#include "game/kings/king_catalog.h"

#include "game/kings/king_data.h"
#include "game/progression/level_up_rule_data.h"

namespace ddd {

Variant KingCatalog::_load_json(String path) {
    if (!FileAccess::file_exists(path)) {
        push_error("KingCatalog: Datendatei nicht gefunden: %s"_s % path);
        return Variant();
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        push_error("KingCatalog: Datendatei konnte nicht geoeffnet werden: %s"_s % path);
        return Variant();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    return parsed;
}

TypedArray<Ref<KingData>> KingCatalog::get_all_kings(String path) {
    Variant parsed = _load_json(path);
    TypedArray<Ref<KingData>> kings;
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        return kings;
    }
    for (Variant entry : each<Variant>(parsed.to<Dictionary>().get("kings"_s, Array()))) {
        kings.append(KingData::from_dict(entry.to<Dictionary>()));
    }
    return kings;
}

Ref<KingData> KingCatalog::get_king(String id, String path) {
    for (Ref<KingData> king : get_all_kings(path)) {
        if (king->id == id) {
            return king;
        }
    }
    return nullptr;
}

Ref<KingData> KingCatalog::get_king_for_npc(String city_id, String npc_id, String path) {
    for (Ref<KingData> king : get_all_kings(path)) {
        if (king->city_id == city_id && king->npc_id == npc_id) {
            return king;
        }
    }
    return nullptr;
}

bool KingCatalog::can_offer_level_up(String king_id) {
    Ref<KingData> king = get_king(king_id);
    return king != nullptr && king->level_up_enabled;
}

Ref<LevelUpRuleData> KingCatalog::get_level_up_rule(String rule_id, String path) {
    Variant parsed = _load_json(path);
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        return nullptr;
    }
    for (Variant entry : each<Variant>(parsed.to<Dictionary>().get("rules"_s, Array()))) {
        Ref<LevelUpRuleData> rule = LevelUpRuleData::from_dict(entry.to<Dictionary>());
        if (rule->rule_id == rule_id) {
            return rule;
        }
    }
    return nullptr;
}

TypedArray<String> KingCatalog::validate_data(String kings_path, String rules_path) {
    TypedArray<String> errors;
    Dictionary seen;
    for (Ref<KingData> king : get_all_kings(kings_path)) {
        if (king->id.is_empty()) {
            errors.append("Koenig ohne ID."_s);
        }
        if (seen.has(king->id)) {
            errors.append("Doppelte Koenigs-ID: %s"_s % king->id);
        }
        seen.set(king->id, true);
        if (king->level_up_enabled && get_level_up_rule(king->level_up_rule_id, rules_path) == nullptr) {
            errors.append("%s: unbekannte Level-up-Regel %s"_s % array({king->id, king->level_up_rule_id}));
        }
    }
    return errors;
}

static const ClassBinder<KingCatalog> binder_KingCatalog("KingCatalog", "res://scripts/kings/king_catalog.gd", [](ClassInfo&) {

});

}  // namespace ddd
