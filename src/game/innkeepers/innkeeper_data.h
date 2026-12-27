// Uebersetzt aus scripts/innkeepers/innkeeper_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class InnkeeperData : public RefCounted {
    DDD_CLASS(InnkeeperData, RefCounted)
public:
    String id;
    String display_name;
    String title;
    String city_id;
    String npc_id;
    TypedArray<String> innkeeper_rule_ids;
    String keyword;
    TypedArray<String> dialogue_keys;
    String source_reference;
    String confidence;

    static Ref<InnkeeperData> from_dict(Dictionary entry);
};

}  // namespace ddd
