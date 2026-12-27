#include "game/cities/city_map_loader.h"

#include "game/cities/city_map_data.h"

namespace ddd {

Ref<CityMapData> CityMapLoader::load_city(String city_id) {
    if (city_id.is_empty()) {
        last_error = "Leere city_id."_s;
        return nullptr;
    }
    return load_path("%s/%s.json"_s % array({CITY_ROOT, city_id}));
}

Ref<CityMapData> CityMapLoader::load_path(String path) {
    last_error = ""_s;
    if (!FileAccess::file_exists(path)) {
        last_error = "Stadtdatei nicht gefunden: %s"_s % path;
        return nullptr;
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        last_error = "Stadtdatei konnte nicht geoeffnet werden: %s"_s % path;
        return nullptr;
    }
    String text = file->get_as_text();
    file->close();
    Ref<JSON> json = make<JSON>();
    Int result = json->parse(text);
    if (result != OK) {
        last_error = "JSON-Fehler in %s, Zeile %d: %s"_s % array({path, json->get_error_line(), json->get_error_message()});
        return nullptr;
    }
    Variant root = json->get_data();
    if (!is<Dictionary>(root)) {
        last_error = "Stadtdatei %s enthaelt kein Objekt."_s % path;
        return nullptr;
    }
    if (!validate_city_data(root.to<Dictionary>())) {
        return nullptr;
    }
    return _build(root.to<Dictionary>());
}

bool CityMapLoader::validate_city_data(Dictionary data) {
    String city_id = to_string(data.get("city_id"_s, ""_s));
    Int width = to_int(data.get("width"_s, 0));
    Int height = to_int(data.get("height"_s, 0));
    if (to_int(data.get("schema_version"_s, 0)) != 1) {
        last_error = "Ungueltige CityMap-Schema-Version fuer %s."_s % city_id;
        return false;
    }
    if (city_id.is_empty() || to_int(data.get("area_id"_s, 0)) <= 0) {
        last_error = "CityMap ohne city_id oder area_id."_s;
        return false;
    }
    if (width <= 0 || height <= 0) {
        last_error = "Ungueltige CityMap-Groesse fuer %s."_s % city_id;
        return false;
    }
    if (!_validate_grid(data.get("tiles"_s), width, height, "tiles"_s, city_id)) {
        return false;
    }
    if (!_validate_grid(data.get("collision"_s), width, height, "collision"_s, city_id)) {
        return false;
    }
    if (!is<Array>(data.get("entry_positions"_s, Array())) || data.get("entry_positions"_s, Array()).to<Array>().is_empty()) {
        last_error = "CityMap %s hat keinen Eintrittspunkt."_s % city_id;
        return false;
    }
    if (!is<Array>(data.get("exit_positions"_s, Array())) || data.get("exit_positions"_s, Array()).to<Array>().is_empty()) {
        last_error = "CityMap %s hat keinen Ausgang."_s % city_id;
        return false;
    }
    return true;
}

bool CityMapLoader::_validate_grid(Variant raw_grid, Int width, Int height, String label, String city_id) {
    if (!is<Array>(raw_grid) || invoke(raw_grid, "size"_s) != height) {
        last_error = "%s von %s hat falsche Hoehe."_s % array({label, city_id});
        return false;
    }
    for (Int y = 0, y_end = height; y < y_end; ++y) {
        Variant row = raw_grid.to<Array>()[y];
        if (!is<Array>(row) || invoke(row, "size"_s) != width) {
            last_error = "%s von %s hat falsche Breite bei y=%d."_s % array({label, city_id, y});
            return false;
        }
    }
    return true;
}

Ref<CityMapData> CityMapLoader::_build(Dictionary root) {
    Ref<CityMapData> data = make<CityMapData>();
    data->schema_version = to_int(root.get("schema_version"_s, 0));
    data->city_id = to_string(root.get("city_id"_s, ""_s));
    data->area_id = to_int(root.get("area_id"_s, 0));
    data->display_name = to_string(root.get("display_name"_s, ""_s));
    data->width = to_int(root.get("width"_s, 0));
    data->height = to_int(root.get("height"_s, 0));
    data->tile_size = to_int(root.get("tile_size"_s, 16));
    data->tiles = _build_int_grid(root.get("tiles"_s, Array()).to<Array>(), data->width, data->height);
    data->collision_grid = root.get("collision"_s, Array()).to<Array>();
    data->entry_positions = _dict_array(root.get("entry_positions"_s, Array()));
    data->exit_positions = _dict_array(root.get("exit_positions"_s, Array()));
    data->npc_spawns = _dict_array(root.get("npc_spawns"_s, Array()));
    PackedInt32Array walkable;
    for (Variant value : each<Variant>(root.get("walkable_tile_values"_s, Array()))) {
        walkable.append(to_int(value));
    }
    data->walkable_tile_values = walkable;
    PackedInt32Array east_blocked;
    for (Variant value : each<Variant>(root.get("east_blocked_tile_values"_s, Array()))) {
        east_blocked.append(to_int(value));
    }
    data->east_blocked_tile_values = east_blocked;
    // Z. 230/234 der Schaedelfeste (siehe CityMapData.movement_bound_x_min).
    // Der Schluessel stand seit der Kartenextraktion in skull_keep.json --
    // samt Quellenangabe -- und wurde von niemandem gelesen (Nr. 99).
    Dictionary bounds = root.get("movement_bounds"_s, Dictionary()).to<Dictionary>();
    data->movement_bound_x_min = to_int(bounds.get("x_min"_s, -1));
    data->movement_bound_x_max = to_int(bounds.get("x_max"_s, -1));
    return data;
}

TypedArray<PackedInt32Array> CityMapLoader::_build_int_grid(Array raw_grid, Int width, Int height) {
    TypedArray<PackedInt32Array> result;
    for (Int y = 0, y_end = height; y < y_end; ++y) {
        PackedInt32Array row;
        row.resize(width);
        for (Int x = 0, x_end = width; x < x_end; ++x) {
            row.set(x, to_int(raw_grid[y][x]));
        }
        result.append(row);
    }
    return result;
}

TypedArray<Dictionary> CityMapLoader::_dict_array(Variant raw) {
    TypedArray<Dictionary> result;
    if (is<Array>(raw)) {
        for (Variant item : each<Variant>(raw)) {
            if (is<Dictionary>(item)) {
                result.append(item.to<Dictionary>());
            }
        }
    }
    return result;
}

static const ClassBinder<CityMapLoader> binder_CityMapLoader("CityMapLoader", "res://scripts/cities/city_map_loader.gd", [](ClassInfo&) {

});

}  // namespace ddd
