#include "game/vision/viewport_shadow_table.h"

namespace ddd {

const TypedArray<Int>& ViewportShadowTable::BLOCKING_TILE_VALUES() {
    static const TypedArray<Int> value = array_of<Int>({20, 5, 9});
    return value;
}

Dictionary ViewportShadowTable::load_data(String data_file_path) {
    if (!FileAccess::file_exists(data_file_path)) {
        push_error("ViewportShadowTable: Datendatei nicht gefunden: %s"_s % data_file_path);
        return Dictionary();
    }
    Ref<FileAccess> file = FileAccess::open(data_file_path, FileAccess::READ);
    if (file == nullptr) {
        push_error("ViewportShadowTable: Datendatei konnte nicht geoeffnet werden: %s"_s % data_file_path);
        return Dictionary();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        push_error("ViewportShadowTable: Ungueltiges JSON-Format in %s"_s % data_file_path);
        return Dictionary();
    }
    return parsed.to<Dictionary>();
}

// Die Paare als flaches Array [quelle0, ziel0, quelle1, ziel1, ...] in
// Originalreihenfolge. Flach statt als Array[Dictionary], weil der Dienst
// sie pro Bildaufbau durchlaeuft.
PackedInt32Array ViewportShadowTable::build_pairs(String data_file_path) {
    PackedInt32Array pairs;
    Array entries = load_data(data_file_path).get("entries"_s, Array()).to<Array>();
    for (Variant entry : entries) {
        Dictionary record = entry.to<Dictionary>();
        pairs.append(to_int(record.get("source_index"_s, -1)));
        pairs.append(to_int(record.get("target_index"_s, -1)));
    }
    return pairs;
}

// Die sichtbehindernden Tile-Werte (Original: die `cmp`-Werte in $1182).
TypedArray<Int> ViewportShadowTable::build_blocking_values(String data_file_path) {
    TypedArray<Int> values;
    for (Variant value : each<Variant>(load_data(data_file_path).get("blocking_tile_values"_s, Array()))) {
        values.append(to_int(value));
    }
    if (values.is_empty()) {
        return BLOCKING_TILE_VALUES().duplicate();
    }
    return values;
}

static const ClassBinder<ViewportShadowTable> binder_ViewportShadowTable(
    "ViewportShadowTable", "res://scripts/vision/viewport_shadow_table.gd", [](ClassInfo&) {

    });

}  // namespace ddd
