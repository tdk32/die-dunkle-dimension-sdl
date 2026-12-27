#include "game/innkeepers/innkeeper_data.h"

namespace ddd {

Ref<InnkeeperData> InnkeeperData::from_dict(Dictionary entry) {
    Ref<InnkeeperData> data = make<InnkeeperData>();
    data->id = to_string(entry.get("id"_s, ""_s));
    data->display_name = to_string(entry.get("display_name"_s, ""_s));
    data->title = to_string(entry.get("title"_s, ""_s));
    data->city_id = to_string(entry.get("city_id"_s, ""_s));
    data->npc_id = to_string(entry.get("npc_id"_s, ""_s));
    for (Variant value : each<Variant>(entry.get("innkeeper_rule_ids"_s, Array()))) {
        data->innkeeper_rule_ids.append(to_string(value));
    }
    data->keyword = to_string(entry.get("keyword"_s, ""_s));
    for (Variant value : each<Variant>(entry.get("dialogue_keys"_s, Array()))) {
        data->dialogue_keys.append(to_string(value));
    }
    data->source_reference = to_string(entry.get("source_reference"_s, ""_s));
    data->confidence = to_string(entry.get("confidence"_s, ""_s));
    return data;
}

static const ClassBinder<InnkeeperData> binder_InnkeeperData(
    "InnkeeperData", "res://scripts/innkeepers/innkeeper_data.gd", [](ClassInfo& c) {
        c.field("id", &InnkeeperData::id);
        c.field("display_name", &InnkeeperData::display_name);
        c.field("title", &InnkeeperData::title);
        c.field("city_id", &InnkeeperData::city_id);
        c.field("npc_id", &InnkeeperData::npc_id);
        c.field("innkeeper_rule_ids", &InnkeeperData::innkeeper_rule_ids);
        c.field("keyword", &InnkeeperData::keyword);
        c.field("dialogue_keys", &InnkeeperData::dialogue_keys);
        c.field("source_reference", &InnkeeperData::source_reference);
        c.field("confidence", &InnkeeperData::confidence);
    });

}  // namespace ddd
