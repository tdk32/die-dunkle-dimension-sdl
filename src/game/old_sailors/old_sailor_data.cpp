#include "game/old_sailors/old_sailor_data.h"

namespace ddd {

Ref<OldSailorData> OldSailorData::from_dictionary(Dictionary entry) {
    Ref<OldSailorData> data = make<OldSailorData>();
    data->id = to_string(entry.get("id"_s, ""_s));
    data->city_id = to_string(entry.get("city_id"_s, ""_s));
    data->npc_id = to_string(entry.get("npc_id"_s, ""_s));
    data->display_name = to_string(entry.get("display_name"_s, ""_s));
    data->keyword = to_string(entry.get("keyword"_s, "SEEM"_s));
    return data;
}

static const ClassBinder<OldSailorData> binder_OldSailorData(
    "OldSailorData", "res://scripts/old_sailors/old_sailor_data.gd", [](ClassInfo& c) {
        c.field("id", &OldSailorData::id);
        c.field("city_id", &OldSailorData::city_id);
        c.field("npc_id", &OldSailorData::npc_id);
        c.field("display_name", &OldSailorData::display_name);
        c.field("keyword", &OldSailorData::keyword);
    });

}  // namespace ddd
