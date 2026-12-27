#include "game/healing/healer_data.h"

namespace ddd {

Ref<HealerData> HealerData::from_dict(Dictionary entry) {
    Ref<HealerData> data = make<HealerData>();
    data->id = to_string(entry.get("id"_s, ""_s));
    data->display_name = to_string(entry.get("display_name"_s, ""_s));
    data->title = to_string(entry.get("title"_s, ""_s));
    data->city_id = to_string(entry.get("city_id"_s, ""_s));
    data->npc_id = to_string(entry.get("npc_id"_s, ""_s));
    for (Variant value : each<Variant>(entry.get("treatment_rule_ids"_s, Array()))) {
        data->treatment_rule_ids.append(to_string(value));
    }
    data->keyword = to_string(entry.get("keyword"_s, ""_s));
    for (Variant value : each<Variant>(entry.get("dialogue_keys"_s, Array()))) {
        data->dialogue_keys.append(to_string(value));
    }
    data->source_reference = to_string(entry.get("source_reference"_s, ""_s));
    data->confidence = to_string(entry.get("confidence"_s, ""_s));
    return data;
}

static const ClassBinder<HealerData> binder_HealerData("HealerData", "res://scripts/healing/healer_data.gd", [](ClassInfo& c) {
    c.field("id", &HealerData::id);
    c.field("display_name", &HealerData::display_name);
    c.field("title", &HealerData::title);
    c.field("city_id", &HealerData::city_id);
    c.field("npc_id", &HealerData::npc_id);
    c.field("treatment_rule_ids", &HealerData::treatment_rule_ids);
    c.field("keyword", &HealerData::keyword);
    c.field("dialogue_keys", &HealerData::dialogue_keys);
    c.field("source_reference", &HealerData::source_reference);
    c.field("confidence", &HealerData::confidence);
});

}  // namespace ddd
