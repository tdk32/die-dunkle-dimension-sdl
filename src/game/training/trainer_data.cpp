#include "game/training/trainer_data.h"

namespace ddd {

Ref<TrainerData> TrainerData::from_dict(Dictionary entry) {
    Ref<TrainerData> data = make<TrainerData>();
    data->id = to_string(entry.get("id"_s, ""_s));
    data->display_name = to_string(entry.get("display_name"_s, ""_s));
    data->title = to_string(entry.get("title"_s, ""_s));
    data->city_id = to_string(entry.get("city_id"_s, ""_s));
    data->npc_id = to_string(entry.get("npc_id"_s, ""_s));
    for (Variant value : each<Variant>(entry.get("training_rule_ids"_s, Array()))) {
        data->training_rule_ids.append(to_string(value));
    }
    data->keyword = to_string(entry.get("keyword"_s, ""_s));
    for (Variant value : each<Variant>(entry.get("dialogue_keys"_s, Array()))) {
        data->dialogue_keys.append(to_string(value));
    }
    data->source_reference = to_string(entry.get("source_reference"_s, ""_s));
    data->confidence = to_string(entry.get("confidence"_s, ""_s));
    return data;
}

static const ClassBinder<TrainerData> binder_TrainerData("TrainerData", "res://scripts/training/trainer_data.gd", [](ClassInfo& c) {
    c.field("id", &TrainerData::id);
    c.field("display_name", &TrainerData::display_name);
    c.field("title", &TrainerData::title);
    c.field("city_id", &TrainerData::city_id);
    c.field("npc_id", &TrainerData::npc_id);
    c.field("training_rule_ids", &TrainerData::training_rule_ids);
    c.field("keyword", &TrainerData::keyword);
    c.field("dialogue_keys", &TrainerData::dialogue_keys);
    c.field("source_reference", &TrainerData::source_reference);
    c.field("confidence", &TrainerData::confidence);
});

}  // namespace ddd
