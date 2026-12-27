#include "game/merchant/merchant_data.h"

namespace ddd {

Ref<MerchantData> MerchantData::from_dict(Dictionary entry) {
    Ref<MerchantData> data = make<MerchantData>();
    data->id = to_string(entry.get("id"_s, ""_s));
    data->display_name = to_string(entry.get("display_name"_s, ""_s));
    data->npc_role = to_string(entry.get("npc_role"_s, ""_s));
    data->location_id = to_string(entry.get("location_id"_s, ""_s));
    Dictionary position = entry.get("world_position"_s, Dictionary()).to<Dictionary>();
    data->world_position = Vector2i(to_int(position.get("x"_s, 0)), to_int(position.get("y"_s, 0)));
    data->shop_type = to_string(entry.get("shop_type"_s, ""_s));
    data->buy_enabled = truthy(entry.get("buy_enabled"_s, false));
    data->sell_enabled = truthy(entry.get("sell_enabled"_s, false));
    data->stock_mode = to_string(entry.get("stock_mode"_s, "unlimited"_s));
    data->charisma_divisor = to_int(entry.get("charisma_divisor"_s, 1));
    data->npc_dialogue_keyword = to_string(entry.get("npc_dialogue_keyword"_s, ""_s));
    data->source_reference = to_string(entry.get("source_reference"_s, ""_s));
    data->confidence = to_string(entry.get("confidence"_s, ""_s));
    return data;
}

static const ClassBinder<MerchantData> binder_MerchantData("MerchantData", "res://scripts/merchant/merchant_data.gd", [](ClassInfo& c) {
    c.field("id", &MerchantData::id);
    c.field("display_name", &MerchantData::display_name);
    c.field("npc_role", &MerchantData::npc_role);
    c.field("location_id", &MerchantData::location_id);
    c.field("world_position", &MerchantData::world_position);
    c.field("shop_type", &MerchantData::shop_type);
    c.field("buy_enabled", &MerchantData::buy_enabled);
    c.field("sell_enabled", &MerchantData::sell_enabled);
    c.field("stock_mode", &MerchantData::stock_mode);
    c.field("charisma_divisor", &MerchantData::charisma_divisor);
    c.field("npc_dialogue_keyword", &MerchantData::npc_dialogue_keyword);
    c.field("source_reference", &MerchantData::source_reference);
    c.field("confidence", &MerchantData::confidence);
});

}  // namespace ddd
