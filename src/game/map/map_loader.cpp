#include "game/map/map_loader.h"

#include "game/map/map_data.h"

namespace ddd {

Ref<MapData> MapLoader::load_from_file(String path) {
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
    if (is<Array>(parsed)) {
        return _build_from_array_schema(parsed.to<Array>(), path);
    }
    if (is<Dictionary>(parsed)) {
        return _build_from_object_schema(parsed.to<Dictionary>(), path);
    }
    last_error = "Unbekanntes Kartenschema in %s: erwartet Array oder Objekt, erhalten %s"_s % array({path, type_string(typeof_(parsed))});
    return nullptr;
}

Ref<MapData> MapLoader::_build_from_array_schema(Array rows, String path) {
    if (rows.is_empty()) {
        last_error = "Karte in %s ist leer (Hoehe 0)."_s % path;
        return nullptr;
    }
    Int expected_width = 0;
    TypedArray<PackedInt32Array> tiles;
    for (Int y = 0, y_end = rows.size(); y < y_end; ++y) {
        Variant row = rows[y];
        if (!is<Array>(row)) {
            last_error = "Zeile %d in %s ist kein Array."_s % array({y, path});
            return nullptr;
        }
        if (y == 0) {
            expected_width = row.to<Array>().size();
            if (expected_width == 0) {
                last_error = "Karte in %s hat Breite 0."_s % path;
                return nullptr;
            }
        } else if (row.to<Array>().size() != expected_width) {
            last_error = "Zeile %d in %s hat Breite %d, erwartet %d."_s % array({y, path, row.to<Array>().size(), expected_width});
            return nullptr;
        }
        PackedInt32Array packed_row;
        packed_row.resize(row.to<Array>().size());
        for (Int x = 0, x_end = row.to<Array>().size(); x < x_end; ++x) {
            Variant value = row.to<Array>()[x];
            if (!(is<Int>(value) || is<double>(value))) {
                last_error = "Tile (%d,%d) in %s ist kein Zahlenwert: %s"_s % array({x, y, path, str(value)});
                return nullptr;
            }
            Int int_value = to_int(value);
            if (double(int_value) != to_float(value)) {
                last_error = "Tile (%d,%d) in %s ist nicht verlustfrei in int konvertierbar: %s"_s % array({x, y, path, str(value)});
                return nullptr;
            }
            packed_row.set(x, int_value);
        }
        tiles.append(packed_row);
    }
    return make<MapData>(expected_width, rows.size(), tiles);
}

Ref<MapData> MapLoader::_build_from_object_schema(Dictionary root, String path) {
    if (!root.has("width"_s) || !root.has("height"_s)) {
        last_error = "Objektschema in %s fehlt 'width' oder 'height'."_s % path;
        return nullptr;
    }
    Variant layer;
    if (root.has("layers"_s) && is<Dictionary>(root["layers"_s]) && root["layers"_s].to<Dictionary>().has("visual_tiles"_s)) {
        layer = root["layers"_s].to<Dictionary>()["visual_tiles"_s];
    } else if (root.has("tiles"_s)) {
        layer = root["tiles"_s];
    }
    if (!is<Array>(layer)) {
        last_error = ("Objektschema in %s enthaelt keine lesbare Tile-Liste "_s + "(layers.visual_tiles oder tiles)."_s) % path;
        return nullptr;
    }
    Ref<MapData> map_data = _build_from_array_schema(layer.to<Array>(), path);
    if (map_data == nullptr) {
        return nullptr;
    }
    Int declared_width = to_int(root["width"_s]);
    Int declared_height = to_int(root["height"_s]);
    if (map_data->width != declared_width || map_data->height != declared_height) {
        last_error = "Objektschema in %s: deklarierte Groesse %dx%d passt nicht zu Tile-Daten %dx%d."_s
                     % array({path, declared_width, declared_height, map_data->width, map_data->height});
        return nullptr;
    }
    return map_data;
}

static const ClassBinder<MapLoader> binder_MapLoader("MapLoader", "res://scripts/map/map_loader.gd", [](ClassInfo& c) {
    c.method("load_from_file", &MapLoader::load_from_file);
});

}  // namespace ddd
