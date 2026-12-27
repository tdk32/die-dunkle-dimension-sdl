#include "game/fire_castle/fire_castle_tile_catalog.h"

namespace ddd {

bool FireCastleTileCatalog::load_default() {
    last_error = ""_s;
    if (!FileAccess::file_exists(CATALOG_PATH)) {
        last_error = "Feuerburg-Tilekatalog fehlt: %s"_s % CATALOG_PATH;
        return false;
    }
    Ref<FileAccess> file = FileAccess::open(CATALOG_PATH, FileAccess::READ);
    if (file == nullptr) {
        last_error = "Feuerburg-Tilekatalog konnte nicht geoeffnet werden."_s;
        return false;
    }
    String text = file->get_as_text();
    file->close();
    Ref<JSON> json = make<JSON>();
    if (json->parse(text) != OK) {
        last_error = "JSON-Fehler im Feuerburg-Tilekatalog."_s;
        return false;
    }
    Variant root = json->get_data();
    if (!is<Dictionary>(root)) {
        last_error = "Feuerburg-Tilekatalog enthaelt kein Objekt."_s;
        return false;
    }
    Dictionary locations = root.to<Dictionary>().get("locations"_s, Dictionary()).to<Dictionary>();
    for (Variant location_id : locations.keys()) {
        Dictionary info = locations[location_id].to<Dictionary>();
        _atlas_row_by_location.set(to_string(location_id), to_int(info.get("atlas_row"_s, -1)));
    }
    return true;
}

Vector2i FireCastleTileCatalog::get_atlas_coords(String location_id, Int tile_id) {
    return Vector2i(tile_id, to_int(_atlas_row_by_location.get(location_id, -1)));
}

bool FireCastleTileCatalog::has_location(String location_id) {
    return _atlas_row_by_location.has(location_id);
}

static const ClassBinder<FireCastleTileCatalog> binder_FireCastleTileCatalog(
    "FireCastleTileCatalog", "res://scripts/fire_castle/fire_castle_tile_catalog.gd", [](ClassInfo&) {

    });

}  // namespace ddd
