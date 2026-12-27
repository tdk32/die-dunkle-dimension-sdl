#include "game/items/shield_data.h"

namespace ddd {

Ref<ShieldData> ShieldData::from_dict(Dictionary entry) {
    Ref<ShieldData> shield = make<ShieldData>();
    shield->index = to_int(entry.get("index"_s, -1));
    shield->item_name = to_string(entry.get("name"_s, ""_s));
    shield->ownership_address = to_int(entry.get("ownership_address"_s, -1));
    shield->block_value = to_int(entry.get("block_value"_s, 0));
    shield->source_reference = to_string(entry.get("source_reference"_s, ""_s));
    shield->confidence = to_string(entry.get("confidence"_s, "unresolved"_s));
    return shield;
}

static const ClassBinder<ShieldData> binder_ShieldData("ShieldData", "res://scripts/items/shield_data.gd", [](ClassInfo& c) {
    c.field("index", &ShieldData::index);
    c.field("ownership_address", &ShieldData::ownership_address);
    c.field("block_value", &ShieldData::block_value);
    c.field("source_reference", &ShieldData::source_reference);
    c.field("confidence", &ShieldData::confidence);
});

}  // namespace ddd
