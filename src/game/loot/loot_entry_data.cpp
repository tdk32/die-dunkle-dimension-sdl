#include "game/loot/loot_entry_data.h"

namespace ddd {

Ref<LootEntryData> LootEntryData::from_dict(Dictionary data) {
    Ref<LootEntryData> entry = make<LootEntryData>();
    entry->item_id = to_int(data.get("item_id"_s, -1));
    entry->category = to_string(data.get("category"_s, ""_s));
    entry->weight = to_float(data.get("weight"_s, 0.0));
    entry->minimum_amount = to_int(data.get("minimum_amount"_s, 1));
    entry->maximum_amount = to_int(data.get("maximum_amount"_s, 1));
    entry->guaranteed = truthy(data.get("guaranteed"_s, false));
    entry->unique = truthy(data.get("unique"_s, false));
    entry->conditions = data.get("conditions"_s, Dictionary()).to<Dictionary>();
    entry->source_reference = to_string(data.get("source_reference"_s, ""_s));
    entry->confidence = to_string(data.get("confidence"_s, "unresolved"_s));
    return entry;
}

static const ClassBinder<LootEntryData> binder_LootEntryData("LootEntryData", "res://scripts/loot/loot_entry_data.gd", [](ClassInfo& c) {
    c.field("item_id", &LootEntryData::item_id);
    c.field("category", &LootEntryData::category);
    c.field("weight", &LootEntryData::weight);
    c.field("minimum_amount", &LootEntryData::minimum_amount);
    c.field("maximum_amount", &LootEntryData::maximum_amount);
    c.field("guaranteed", &LootEntryData::guaranteed);
    c.field("unique", &LootEntryData::unique);
    c.field("conditions", &LootEntryData::conditions);
    c.field("source_reference", &LootEntryData::source_reference);
    c.field("confidence", &LootEntryData::confidence);
});

}  // namespace ddd
