// Uebersetzt aus scripts/kings/king_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class KingData : public RefCounted {
    DDD_CLASS(KingData, RefCounted)
public:
    String id;
    String display_name;
    String title;
    String city_id;
    String npc_id;
    Int area_id = 0;
    bool level_up_enabled = false;
    String level_up_rule_id;
    String keyword;
    TypedArray<String> dialogue_keys;
    String source_reference;
    String confidence;

    static Ref<KingData> from_dict(Dictionary entry);
};

}  // namespace ddd
