#include "game/magic_orders/magic_order_tile_catalog.h"

namespace ddd {

bool MagicOrderTileCatalog::load_default() {
    last_error = ""_s;
    if (!FileAccess::file_exists(CATALOG_PATH)) {
        last_error = "Magierorden-Tilekatalog fehlt: %s"_s % CATALOG_PATH;
        return false;
    }
    Ref<FileAccess> file = FileAccess::open(CATALOG_PATH, FileAccess::READ);
    if (file == nullptr) {
        last_error = "Magierorden-Tilekatalog konnte nicht geoeffnet werden."_s;
        return false;
    }
    String text = file->get_as_text();
    file->close();
    Ref<JSON> json = make<JSON>();
    if (json->parse(text) != OK) {
        last_error = "JSON-Fehler im Magierorden-Tilekatalog."_s;
        return false;
    }
    Variant root = json->get_data();
    if (!is<Dictionary>(root)) {
        last_error = "Magierorden-Tilekatalog enthaelt kein Objekt."_s;
        return false;
    }
    Dictionary locations = root.to<Dictionary>().get("locations"_s, Dictionary()).to<Dictionary>();
    for (Variant location_id : locations.keys()) {
        Dictionary info = locations[location_id].to<Dictionary>();
        _atlas_row_by_location.set(to_string(location_id), to_int(info.get("atlas_row"_s, -1)));
        // Abweichung Nr. 256: die weiss gezeichneten Kacheln und ihre
        // Grundfarbe -- siehe TileAtlasCatalog.
        collect_base_colors(to_string(location_id), info.get("tiles"_s, Dictionary()).to<Dictionary>());
    }
    return true;
}

Vector2i MagicOrderTileCatalog::get_atlas_coords(String location_id, Int tile_id) {
    return Vector2i(tile_id, to_int(_atlas_row_by_location.get(location_id, -1)));
}

bool MagicOrderTileCatalog::has_location(String location_id) {
    return _atlas_row_by_location.has(location_id);
}

static const ClassBinder<MagicOrderTileCatalog> binder_MagicOrderTileCatalog(
    "MagicOrderTileCatalog", "res://scripts/magic_orders/magic_order_tile_catalog.gd", [](ClassInfo&) {

    });

}  // namespace ddd
