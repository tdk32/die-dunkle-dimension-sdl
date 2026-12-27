#include "game/cities/city_gate_catalog.h"

#include "game/cities/city_gate_data.h"

namespace ddd {

Dictionary CityGateCatalog::load_data(String data_file_path) {
    if (!FileAccess::file_exists(data_file_path)) {
        push_error("CityGateCatalog: Datendatei nicht gefunden: %s"_s % data_file_path);
        return Dictionary();
    }
    Ref<FileAccess> file = FileAccess::open(data_file_path, FileAccess::READ);
    if (file == nullptr) {
        push_error("CityGateCatalog: Datendatei konnte nicht geoeffnet werden: %s"_s % data_file_path);
        return Dictionary();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        push_error("CityGateCatalog: Ungueltiges JSON-Format in %s"_s % data_file_path);
        return Dictionary();
    }
    return parsed.to<Dictionary>();
}

TypedArray<Ref<CityGateData>> CityGateCatalog::build(String data_file_path) {
    TypedArray<Ref<CityGateData>> result;
    for (Variant entry : each<Variant>(load_data(data_file_path).get("city_gates"_s, Array()))) {
        result.append(CityGateData::from_dictionary(entry.to<Dictionary>()));
    }
    return result;
}

// Gibt `null` ohne Fehlermeldung zurueck, wenn die Stadt kein Tor hat --
// sechs der sieben Staedte haben nachweislich keines (das Schluesselwort
// `STAD` als Torfreigabe steht nur in ddd.twnj.prg Z. 402).
Ref<CityGateData> CityGateCatalog::get_for_city(String city_id, String data_file_path) {
    for (Ref<CityGateData> entry : build(data_file_path)) {
        if (entry->city_id == city_id) {
            return entry;
        }
    }
    return nullptr;
}

static const ClassBinder<CityGateCatalog> binder_CityGateCatalog(
    "CityGateCatalog", "res://scripts/cities/city_gate_catalog.gd", [](ClassInfo&) {

    });

}  // namespace ddd
