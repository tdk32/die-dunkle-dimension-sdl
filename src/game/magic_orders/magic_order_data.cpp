#include "game/magic_orders/magic_order_data.h"

namespace ddd {

Ref<MagicOrderData> MagicOrderData::from_dict(Dictionary entry) {
    Ref<MagicOrderData> data = make<MagicOrderData>();
    data->id = to_string(entry.get("location_id"_s, entry.get("id"_s, ""_s)));
    data->display_name = to_string(entry.get("display_name"_s, ""_s));
    data->area_id = to_int(entry.get("area_id"_s, -1));
    data->map_data_path = to_string(entry.get("map_data_path"_s, ""_s));
    data->scene_path = to_string(entry.get("scene_path"_s, ""_s));
    data->order = to_string(entry.get("order"_s, ""_s));
    data->access_type = to_string(entry.get("access_type"_s, "world_map_tile"_s));
    data->world_tile_id = to_int(entry.get("world_tile_id"_s, -1));
    Dictionary world_position = entry.get("world_position"_s, Dictionary()).to<Dictionary>();
    data->world_position = Vector2i(to_int(world_position.get("x"_s, -1)), to_int(world_position.get("y"_s, -1)));
    Array entry_positions = entry.get("entry_positions"_s, Array()).to<Array>();
    if (!entry_positions.is_empty()) {
        Dictionary first = entry_positions[0].to<Dictionary>();
        data->entry_local_position = Vector2i(to_int(first.get("x"_s, 0)), to_int(first.get("y"_s, 0)));
    }
    data->return_area_id = to_int(entry.get("return_area_id"_s, 0));
    TypedArray<String> teacher_ids;
    TypedArray<String> master_ids;
    for (Variant npc : each<Variant>(entry.get("npc_spawns"_s, Array()))) {
        String spell_teacher_id = to_string(npc.to<Dictionary>().get("spell_teacher_id"_s, ""_s));
        if (!spell_teacher_id.is_empty()) {
            teacher_ids.append(spell_teacher_id);
        }
        String spell_master_id = to_string(npc.to<Dictionary>().get("spell_master_id"_s, ""_s));
        if (!spell_master_id.is_empty()) {
            master_ids.append(spell_master_id);
        }
    }
    data->spell_teacher_ids = teacher_ids;
    data->spell_master_ids = master_ids;
    data->source_reference = to_string(entry.get("source_reference"_s, "docs/magic_orders_and_spell_learning_analysis.md"_s));
    // "confidence" ist im extrahierten Ortsdatensatz (data/magic_orders/*.json)
    // ein Dictionary mit Confidence je Aspekt (map_tiles/npc_positions/...),
    // kein einzelner String -- String(Dictionary) waere ein ungueltiger
    // Konstruktoraufruf. MagicOrderData.confidence bleibt bewusst ein
    // einzelner zusammenfassender String; nur ein tatsaechlicher String-Wert
    // (z. B. explizit beim manuellen Zusammenbau) wird uebernommen.
    Variant raw_confidence = entry.get("confidence"_s, "unresolved"_s);
    data->confidence = is<String>(raw_confidence) ? to_string(raw_confidence) : "unresolved"_s;
    return data;
}

static const ClassBinder<MagicOrderData> binder_MagicOrderData(
    "MagicOrderData", "res://scripts/magic_orders/magic_order_data.gd", [](ClassInfo& c) {
        c.field("id", &MagicOrderData::id);
        c.field("display_name", &MagicOrderData::display_name);
        c.field("area_id", &MagicOrderData::area_id);
        c.field("map_data_path", &MagicOrderData::map_data_path);
        c.field("scene_path", &MagicOrderData::scene_path);
        c.field("order", &MagicOrderData::order);
        c.field("access_type", &MagicOrderData::access_type);
        c.field("world_tile_id", &MagicOrderData::world_tile_id);
        c.field("world_position", &MagicOrderData::world_position);
        c.field("return_area_id", &MagicOrderData::return_area_id);
        c.field("source_reference", &MagicOrderData::source_reference);
        c.field("confidence", &MagicOrderData::confidence);
    });

}  // namespace ddd
