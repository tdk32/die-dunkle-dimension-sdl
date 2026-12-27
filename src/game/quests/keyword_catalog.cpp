#include "game/quests/keyword_catalog.h"

namespace ddd {

bool KeywordCatalog::load_default(String keywords_path, String rules_path) {
    keywords.clear();
    rules.clear();
    last_error = ""_s;
    Variant keyword_root = _load_json(keywords_path);
    if (!is<Dictionary>(keyword_root)) {
        return false;
    }
    for (Variant entry : each<Variant>(keyword_root.to<Dictionary>().get("keywords"_s, Array()))) {
        if (!is<Dictionary>(entry)) {
            continue;
        }
        String keyword_id = to_string(entry.to<Dictionary>().get("id"_s, ""_s));
        if (keyword_id.is_empty()) {
            last_error = "KeywordCatalog: Keyword ohne ID."_s;
            return false;
        }
        keywords.set(keyword_id, entry);
    }
    Variant rule_root = _load_json(rules_path);
    if (!is<Dictionary>(rule_root)) {
        return false;
    }
    for (Variant entry : each<Variant>(rule_root.to<Dictionary>().get("dialogue_rules"_s, Array()))) {
        if (is<Dictionary>(entry)) {
            rules.append(entry.to<Dictionary>());
        }
    }
    return true;
}

String KeywordCatalog::normalize_keyword(String input_text) {
    String text = input_text.strip_edges().to_upper();
    text = text.replace("Ä"_s, "AE"_s).replace("Ö"_s, "OE"_s).replace("Ü"_s, "UE"_s).replace("ß"_s, "SS"_s);
    String clean = ""_s;
    for (Int i = 0, i_end = text.length(); i < i_end; ++i) {
        String c = text[i];
        if (c >= "A"_s && c <= "Z"_s) {
            clean += c;
        }
    }
    return clean.substr(0, 4);
}

Dictionary KeywordCatalog::get_rule(String location_id, String npc_id, String normalized_keyword) {
    for (Dictionary rule : rules) {
        if (to_string(rule.get("location_id"_s, ""_s)) != location_id) {
            continue;
        }
        if (to_string(rule.get("npc_id"_s, ""_s)) != npc_id) {
            continue;
        }
        if (to_string(rule.get("normalized_text"_s, ""_s)) == normalized_keyword) {
            return rule;
        }
    }
    return Dictionary();
}

bool KeywordCatalog::has_binding(String location_id, String npc_id, String normalized_keyword) {
    return !get_rule(location_id, npc_id, normalized_keyword).is_empty();
}

Variant KeywordCatalog::_load_json(String path) {
    if (!FileAccess::file_exists(path)) {
        last_error = "Datei nicht gefunden: %s"_s % path;
        return Variant();
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        last_error = "Datei konnte nicht geoeffnet werden: %s"_s % path;
        return Variant();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    return parsed;
}

static const ClassBinder<KeywordCatalog> binder_KeywordCatalog(
    "KeywordCatalog", "res://scripts/quests/keyword_catalog.gd", [](ClassInfo& c) {
        c.field("keywords", &KeywordCatalog::keywords);
        c.field("rules", &KeywordCatalog::rules);
    });

}  // namespace ddd
