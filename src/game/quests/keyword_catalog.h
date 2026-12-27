// Uebersetzt aus scripts/quests/keyword_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class KeywordCatalog : public RefCounted {
    DDD_CLASS(KeywordCatalog, RefCounted)
public:
    inline static const String KEYWORDS_PATH = "res://data/quests/keywords.json"_s;
    inline static const String RULES_PATH = "res://data/quests/dialogue_rules.json"_s;

    Dictionary keywords;
    TypedArray<Dictionary> rules;
    String last_error;

    bool load_default(String keywords_path = KEYWORDS_PATH, String rules_path = RULES_PATH);
    static String normalize_keyword(String input_text);
    Dictionary get_rule(String location_id, String npc_id, String normalized_keyword);
    bool has_binding(String location_id, String npc_id, String normalized_keyword);
    Variant _load_json(String path);
};

}  // namespace ddd
