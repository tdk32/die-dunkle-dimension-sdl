#include "game/locations/location_map_loader.h"

#include "game/locations/location_map_data.h"

namespace ddd {

Ref<LocationMapData> LocationMapLoader::load_from_file(String path) {
    last_error = ""_s;
    if (!FileAccess::file_exists(path)) {
        last_error = "Datei nicht gefunden: %s"_s % path;
        return nullptr;
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        last_error = "Datei konnte nicht geoeffnet werden: %s (Fehler %d)"_s % array({path, FileAccess::get_open_error()});
        return nullptr;
    }
    String text = file->get_as_text();
    file->close();
    Ref<JSON> json = make<JSON>();
    Int parse_result = json->parse(text);
    if (parse_result != OK) {
        last_error = "JSON-Fehler in %s, Zeile %d: %s"_s % array({path, json->get_error_line(), json->get_error_message()});
        return nullptr;
    }
    Variant parsed = json->get_data();
    if (!is<Dictionary>(parsed)) {
        last_error = "Unbekanntes Ortskartenschema in %s: erwartet Objekt, erhalten %s"_s % array({path, type_string(typeof_(parsed))});
        return nullptr;
    }
    return _build_from_object_schema(parsed.to<Dictionary>(), path);
}

Ref<LocationMapData> LocationMapLoader::_build_from_object_schema(Dictionary root, String path) {
    Int width = to_int(root.get("width"_s, 0));
    Int height = to_int(root.get("height"_s, 0));
    if (width <= 0 || height <= 0) {
        last_error = "Ungueltige Kartengroesse in %s."_s % path;
        return nullptr;
    }
    Variant raw_tiles = root.get("tiles"_s);
    if (!is<Array>(raw_tiles) || invoke(raw_tiles, "size"_s) != height) {
        last_error = "Ungueltige tiles-Hoehe in %s, erwartet %d Zeilen."_s % array({path, height});
        return nullptr;
    }
    TypedArray<PackedInt32Array> tiles;
    for (Int y = 0, y_end = height; y < y_end; ++y) {
        Variant raw_row = raw_tiles.to<Array>()[y];
        if (!is<Array>(raw_row) || invoke(raw_row, "size"_s) != width) {
            last_error = "Ungueltige Zeilenbreite bei y=%d in %s, erwartet %d Spalten."_s % array({y, path, width});
            return nullptr;
        }
        PackedInt32Array packed_row;
        packed_row.resize(width);
        for (Int x = 0, x_end = width; x < x_end; ++x) {
            Variant value = raw_row.to<Array>()[x];
            if (!(is<Int>(value) || is<double>(value))) {
                last_error = "Kartenwert (%d,%d) in %s ist kein Zahlenwert: %s"_s % array({x, y, path, str(value)});
                return nullptr;
            }
            packed_row.set(x, to_int(value));
        }
        tiles.append(packed_row);
    }
    Ref<LocationMapData> data = make<LocationMapData>();
    data->area_id = to_int(root.get("area_id"_s, 0));
    data->width = width;
    data->height = height;
    data->tileset_path = to_string(root.get("tileset_path"_s, ""_s));
    data->tiles = tiles;
    Variant player_start_dict = root.get("player_start"_s, Dictionary());
    if (is<Dictionary>(player_start_dict)) {
        data->player_start =
            Vector2i(to_int(player_start_dict.to<Dictionary>().get("x"_s, 0)), to_int(player_start_dict.to<Dictionary>().get("y"_s, 0)));
    }
    data->player_marker_raw_value = to_int(root.get("player_marker_raw_value"_s, -1));
    Variant exit_dict = root.get("exit"_s, Dictionary());
    if (is<Dictionary>(exit_dict)) {
        data->exit_position = Vector2i(to_int(exit_dict.to<Dictionary>().get("x"_s, 0)), to_int(exit_dict.to<Dictionary>().get("y"_s, 0)));
    }
    Variant tile_info = root.get("tile_info"_s, Dictionary());
    if (is<Dictionary>(tile_info)) {
        for (Variant key : tile_info.to<Dictionary>().keys()) {
            Variant info = tile_info.to<Dictionary>()[key];
            if (is<Dictionary>(info)) {
                data->set_tile_info(
                    to_int(key), to_int(info.to<Dictionary>().get("atlas_index"_s, -1)),
                    truthy(info.to<Dictionary>().get("walkable"_s, false)));
            }
        }
    }
    Variant npcs_raw = root.get("npcs"_s, Array());
    TypedArray<Dictionary> npcs;
    if (is<Array>(npcs_raw)) {
        for (Variant npc : each<Variant>(npcs_raw)) {
            if (is<Dictionary>(npc)) {
                npcs.append(npc.to<Dictionary>());
            }
        }
    }
    data->npcs = npcs;
    data->reset_npc_positions();
    return data;
}

static const ClassBinder<LocationMapLoader> binder_LocationMapLoader(
    "LocationMapLoader", "res://scripts/locations/location_map_loader.gd",
    [](ClassInfo& c) { c.method("load_from_file", &LocationMapLoader::load_from_file); });

}  // namespace ddd
