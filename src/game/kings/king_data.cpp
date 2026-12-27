#include "game/kings/king_data.h"

namespace ddd {

Ref<KingData> KingData::from_dict(Dictionary entry) {
    Ref<KingData> data = make<KingData>();
    data->id = to_string(entry.get("id"_s, ""_s));
    data->display_name = to_string(entry.get("display_name"_s, ""_s));
    data->title = to_string(entry.get("title"_s, ""_s));
    data->city_id = to_string(entry.get("city_id"_s, ""_s));
    data->npc_id = to_string(entry.get("npc_id"_s, ""_s));
    data->area_id = to_int(entry.get("area_id"_s, 0));
    data->level_up_enabled = truthy(entry.get("level_up_enabled"_s, false));
    data->level_up_rule_id = to_string(entry.get("level_up_rule_id"_s, ""_s));
    data->keyword = to_string(entry.get("keyword"_s, ""_s));
    for (Variant value : each<Variant>(entry.get("dialogue_keys"_s, Array()))) {
        data->dialogue_keys.append(to_string(value));
    }
    data->source_reference = to_string(entry.get("source_reference"_s, ""_s));
    data->confidence = to_string(entry.get("confidence"_s, ""_s));
    return data;
}

static const ClassBinder<KingData> binder_KingData("KingData", "res://scripts/kings/king_data.gd", [](ClassInfo& c) {
    c.field("id", &KingData::id);
    c.field("display_name", &KingData::display_name);
    c.field("title", &KingData::title);
    c.field("city_id", &KingData::city_id);
    c.field("npc_id", &KingData::npc_id);
    c.field("area_id", &KingData::area_id);
    c.field("level_up_enabled", &KingData::level_up_enabled);
    c.field("level_up_rule_id", &KingData::level_up_rule_id);
    c.field("keyword", &KingData::keyword);
    c.field("dialogue_keys", &KingData::dialogue_keys);
    c.field("source_reference", &KingData::source_reference);
    c.field("confidence", &KingData::confidence);
});

}  // namespace ddd
