// Uebersetzt aus scripts/innkeepers/innkeeper_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class InnkeeperData;
class InnkeeperRuleData;

class InnkeeperCatalog : public RefCounted {
    DDD_CLASS(InnkeeperCatalog, RefCounted)
public:
    inline static const String INNKEEPERS_PATH = "res://data/innkeepers/innkeepers.json"_s;
    inline static const String INNKEEPER_RULES_PATH = "res://data/innkeepers/innkeeper_rules.json"_s;

    static Variant _load_json(String path);
    static TypedArray<Ref<InnkeeperData>> get_all_innkeepers(String path = INNKEEPERS_PATH);
    static Ref<InnkeeperData> get_innkeeper(String id, String path = INNKEEPERS_PATH);
    static Ref<InnkeeperData> get_innkeeper_for_npc(String city_id, String npc_id, String path = INNKEEPERS_PATH);
    static TypedArray<Ref<InnkeeperRuleData>> get_all_rules(String path = INNKEEPER_RULES_PATH);
    static Ref<InnkeeperRuleData> get_rule(String rule_id, String path = INNKEEPER_RULES_PATH);
    static TypedArray<Ref<InnkeeperRuleData>> get_innkeeper_rules(
        String innkeeper_id, String innkeepers_path = INNKEEPERS_PATH, String rules_path = INNKEEPER_RULES_PATH);
    static Ref<InnkeeperRuleData> get_rule_for_keyword(
        String innkeeper_id, String keyword, String innkeepers_path = INNKEEPERS_PATH, String rules_path = INNKEEPER_RULES_PATH);
    static TypedArray<String> validate_data(String innkeepers_path = INNKEEPERS_PATH, String rules_path = INNKEEPER_RULES_PATH);
};

}  // namespace ddd
