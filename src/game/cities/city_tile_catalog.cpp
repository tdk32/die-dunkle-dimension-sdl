#include "game/cities/city_tile_catalog.h"

namespace ddd {

bool CityTileCatalog::load_default() {
    last_error = ""_s;
    if (!FileAccess::file_exists(CATALOG_PATH)) {
        last_error = "City-Tilekatalog fehlt: %s"_s % CATALOG_PATH;
        return false;
    }
    Ref<FileAccess> file = FileAccess::open(CATALOG_PATH, FileAccess::READ);
    if (file == nullptr) {
        last_error = "City-Tilekatalog konnte nicht geoeffnet werden."_s;
        return false;
    }
    String text = file->get_as_text();
    file->close();
    Ref<JSON> json = make<JSON>();
    if (json->parse(text) != OK) {
        last_error = "JSON-Fehler im City-Tilekatalog."_s;
        return false;
    }
    Variant root = json->get_data();
    if (!is<Dictionary>(root)) {
        last_error = "City-Tilekatalog enthaelt kein Objekt."_s;
        return false;
    }
    Dictionary cities = root.to<Dictionary>().get("cities"_s, Dictionary()).to<Dictionary>();
    for (Variant city_id : cities.keys()) {
        Dictionary info = cities[city_id].to<Dictionary>();
        _atlas_row_by_city.set(to_string(city_id), to_int(info.get("atlas_row"_s, -1)));
    }
    return true;
}

Vector2i CityTileCatalog::get_atlas_coords(String city_id, Int tile_id) {
    return Vector2i(tile_id, to_int(_atlas_row_by_city.get(city_id, -1)));
}

bool CityTileCatalog::has_city(String city_id) {
    return _atlas_row_by_city.has(city_id);
}

static const ClassBinder<CityTileCatalog> binder_CityTileCatalog(
    "CityTileCatalog", "res://scripts/cities/city_tile_catalog.gd", [](ClassInfo&) {

    });

}  // namespace ddd
