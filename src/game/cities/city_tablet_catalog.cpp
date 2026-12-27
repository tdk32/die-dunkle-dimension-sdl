#include "game/cities/city_tablet_catalog.h"

namespace ddd {

Dictionary CityTabletCatalog::load_data(String data_file_path) {
    if (!FileAccess::file_exists(data_file_path)) {
        push_error("CityTabletCatalog: Datendatei nicht gefunden: %s"_s % data_file_path);
        return Dictionary();
    }
    Ref<FileAccess> file = FileAccess::open(data_file_path, FileAccess::READ);
    if (file == nullptr) {
        push_error("CityTabletCatalog: Datendatei konnte nicht geoeffnet werden: %s"_s % data_file_path);
        return Dictionary();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        push_error("CityTabletCatalog: Ungueltiges JSON-Format in %s"_s % data_file_path);
        return Dictionary();
    }
    return parsed.to<Dictionary>();
}

// Alle Tafeleintraege, aufsteigend nach ihrer Position im Loesungswort.
TypedArray<Dictionary> CityTabletCatalog::build(String data_file_path) {
    TypedArray<Dictionary> result;
    for (Variant entry : each<Variant>(load_data(data_file_path).get("tablets"_s, Array()))) {
        result.append(entry.to<Dictionary>());
    }
    result.sort_custom(lambda([=](Variant a, Variant b) mutable -> Variant {
        return to_int(invoke(a, "get"_s, "position_in_word"_s, 0)) < to_int(invoke(b, "get"_s, "position_in_word"_s, 0));
    }));
    return result;
}

// Die Tafel einer Stadt -- leeres Dictionary, wenn dort keine liegt.
// Kein push_error: sechs von sieben Staedten haben eine, Mubrak nicht,
// und die uebrigen Orte (Schloss, Sonderorte) ohnehin keine.
Dictionary CityTabletCatalog::get_for_city(String city_id, String data_file_path) {
    for (Dictionary entry : build(data_file_path)) {
        if (to_string(entry.get("city_id"_s, ""_s)) == city_id) {
            return entry;
        }
    }
    return Dictionary();
}

// Liegt an dieser Stelle der Stadt eine Tafel? (Z. 3202)
Dictionary CityTabletCatalog::find_at(String city_id, Vector2i position, String data_file_path) {
    Dictionary entry = get_for_city(city_id, data_file_path);
    if (entry.is_empty()) {
        return Dictionary();
    }
    Dictionary find_position = entry.get("find_position"_s, Dictionary()).to<Dictionary>();
    Vector2i target = Vector2i(to_int(find_position.get("x"_s, -1)), to_int(find_position.get("y"_s, -1)));
    return target == position ? entry : Dictionary();
}

// `TROFNIH` -- der Name des Boesen, den die Schaedelfeste abfragt.
String CityTabletCatalog::solution_word(String data_file_path) {
    return to_string(load_data(data_file_path).get("solution_word"_s, ""_s));
}

Ref<Texture2D> CityTabletCatalog::texture_for(Dictionary entry) {
    String path = to_string(entry.get("texture_path"_s, ""_s));
    if (path.is_empty() || !ResourceLoader::exists(path)) {
        return nullptr;
    }
    return cast<Texture2D>(load(path));
}

static const ClassBinder<CityTabletCatalog> binder_CityTabletCatalog(
    "CityTabletCatalog", "res://scripts/cities/city_tablet_catalog.gd", [](ClassInfo& c) {
        c.method("solution_word", &CityTabletCatalog::solution_word, [] { return array({CityTabletCatalog::DATA_FILE_PATH}); });
    });

}  // namespace ddd
