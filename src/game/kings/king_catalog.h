// Uebersetzt aus scripts/kings/king_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class KingData;
class LevelUpRuleData;

class KingCatalog : public RefCounted {
    DDD_CLASS(KingCatalog, RefCounted)
public:
    inline static const String KINGS_PATH = "res://data/kings/kings.json"_s;
    inline static const String LEVEL_UP_RULES_PATH = "res://data/progression/level_up_rules.json"_s;

    static Variant _load_json(String path);
    static TypedArray<Ref<KingData>> get_all_kings(String path = KINGS_PATH);
    static Ref<KingData> get_king(String id, String path = KINGS_PATH);
    static Ref<KingData> get_king_for_npc(String city_id, String npc_id, String path = KINGS_PATH);
    static bool can_offer_level_up(String king_id);
    static Ref<LevelUpRuleData> get_level_up_rule(String rule_id, String path = LEVEL_UP_RULES_PATH);
    static TypedArray<String> validate_data(String kings_path = KINGS_PATH, String rules_path = LEVEL_UP_RULES_PATH);
};

}  // namespace ddd
