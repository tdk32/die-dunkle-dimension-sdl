#include "game/herbalist/herbalist_data.h"

namespace ddd {

Ref<HerbalistData> HerbalistData::from_dictionary(Dictionary data) {
    Ref<HerbalistData> entry = make<HerbalistData>();
    entry->id = to_string(data.get("id"_s, ""_s));
    entry->city_id = to_string(data.get("city_id"_s, ""_s));
    entry->display_name = to_string(data.get("display_name"_s, ""_s));
    entry->fourth_ingredient_id = to_int(data.get("fourth_ingredient_id"_s, -1));
    entry->thanks_leading_blank_lines = to_int(data.get("thanks_leading_blank_lines"_s, 0));
    entry->source_reference = to_string(data.get("source_reference"_s, ""_s));
    return entry;
}

static const ClassBinder<HerbalistData> binder_HerbalistData(
    "HerbalistData", "res://scripts/herbalist/herbalist_data.gd", [](ClassInfo& c) {
        c.field("id", &HerbalistData::id);
        c.field("city_id", &HerbalistData::city_id);
        c.field("display_name", &HerbalistData::display_name);
        c.field("fourth_ingredient_id", &HerbalistData::fourth_ingredient_id);
        c.field("thanks_leading_blank_lines", &HerbalistData::thanks_leading_blank_lines);
        c.field("source_reference", &HerbalistData::source_reference);
    });

}  // namespace ddd
