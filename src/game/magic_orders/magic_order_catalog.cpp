#include "game/magic_orders/magic_order_catalog.h"

#include "game/magic_orders/magic_order_data.h"

namespace ddd {

Variant MagicOrderCatalog::_load_json(String path) {
    if (!FileAccess::file_exists(path)) {
        push_error("MagicOrderCatalog: Datendatei nicht gefunden: %s"_s % path);
        return Variant();
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        push_error("MagicOrderCatalog: Datendatei konnte nicht geoeffnet werden: %s"_s % path);
        return Variant();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    return parsed;
}

TypedArray<Ref<MagicOrderData>> MagicOrderCatalog::get_all_magic_orders(String manifest_path, String location_root) {
    Variant manifest = _load_json(manifest_path);
    TypedArray<Ref<MagicOrderData>> orders;
    if (typeof_(manifest) != TYPE_DICTIONARY) {
        return orders;
    }
    for (Variant entry : each<Variant>(manifest.to<Dictionary>().get("locations"_s, Array()))) {
        String location_id = to_string(entry.to<Dictionary>().get("location_id"_s, ""_s));
        if (location_id.is_empty()) {
            continue;
        }
        String location_path = "%s/%s.json"_s % array({location_root, location_id});
        Variant location_data = _load_json(location_path);
        if (typeof_(location_data) != TYPE_DICTIONARY) {
            continue;
        }
        Dictionary merged = location_data.to<Dictionary>().duplicate();
        merged.set("map_data_path"_s, location_path);
        merged.set("scene_path"_s, "res://scenes/magic_orders/%s.tscn"_s % _scene_file_name(location_id));
        orders.append(MagicOrderData::from_dict(merged));
    }
    return orders;
}

Ref<MagicOrderData> MagicOrderCatalog::get_magic_order(String id, String manifest_path, String location_root) {
    for (Ref<MagicOrderData> order : get_all_magic_orders(manifest_path, location_root)) {
        if (order->id == id) {
            return order;
        }
    }
    return nullptr;
}

Ref<MagicOrderData> MagicOrderCatalog::get_magic_order_for_area(Int area_id, String manifest_path, String location_root) {
    for (Ref<MagicOrderData> order : get_all_magic_orders(manifest_path, location_root)) {
        if (order->area_id == area_id) {
            return order;
        }
    }
    return nullptr;
}

// Findet den Magierorden, dem eine Lehrer- oder Meister-NPC-ID angehoert
// (siehe docs/magic_orders_and_spell_learning_analysis.md Abschnitt 8) --
// noch keine Zauberlern-/Kauflogik (Stufe 4), nur Zuordnung.
Ref<MagicOrderData> MagicOrderCatalog::get_magic_order_for_teacher(String npc_id, String manifest_path, String location_root) {
    if (npc_id.is_empty()) {
        return nullptr;
    }
    for (Ref<MagicOrderData> order : get_all_magic_orders(manifest_path, location_root)) {
        if (order->spell_teacher_ids.has(npc_id) || order->spell_master_ids.has(npc_id)) {
            return order;
        }
    }
    return nullptr;
}

// Scene-Dateiname folgt der in der Aufgabenstellung vorgegebenen stabilen
// technischen Benennung, nicht dem Original-Displaynamen (siehe
// docs/magic_orders_and_spell_learning_analysis.md Abschnitt 0/13).
String MagicOrderCatalog::_scene_file_name(String location_id) {
    if (location_id == "white_circle"_s) {
        return "white_circle_temple"_s;
    } else if (location_id == "black_tower"_s) {
        return "black_circle_tower"_s;
    }
    return location_id;
}

TypedArray<String> MagicOrderCatalog::validate_data(String manifest_path, String location_root) {
    TypedArray<String> errors;
    Dictionary seen_ids;
    for (Ref<MagicOrderData> order : get_all_magic_orders(manifest_path, location_root)) {
        if (order->id.is_empty()) {
            errors.append("Magierorden ohne ID."_s);
        }
        if (seen_ids.has(order->id)) {
            errors.append("Doppelte Magierorden-ID: %s"_s % order->id);
        }
        seen_ids.set(order->id, true);
        if (order->area_id <= 0) {
            errors.append("%s: ungueltige area_id."_s % order->id);
        }
        if (order->display_name.is_empty()) {
            errors.append("%s: fehlender Original-Displayname."_s % order->id);
        }
    }
    return errors;
}

static const ClassBinder<MagicOrderCatalog> binder_MagicOrderCatalog(
    "MagicOrderCatalog", "res://scripts/magic_orders/magic_order_catalog.gd", [](ClassInfo&) {

    });

}  // namespace ddd
