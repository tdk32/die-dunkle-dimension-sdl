#include "game/locations/tile_atlas_catalog.h"

#include "game/ui/c64_palette.h"

namespace ddd {

Vector2i TileAtlasCatalog::get_atlas_coords(String _id, Int _tile_id) {
    return Vector2i(-1, -1);
}

// Fuellt die Grundfarbtabelle aus einem `tiles`-Objekt des Katalog-JSON.
// Jede Unterklasse ruft das in ihrer Ladefunktion auf.
void TileAtlasCatalog::collect_base_colors(String location_id, Dictionary tiles) {
    Dictionary entries;
    for (Variant key : tiles.keys()) {
        Dictionary tile = tiles[key].to<Dictionary>();
        if (!truthy(tile.get("runtime_recoloured"_s, false))) {
            continue;
        }
        entries.set(to_int(key), to_int(tile.get("color_index"_s, 1)));
    }
    _base_color_index_by_location.set(location_id, entries);
}

// { tile_id: color_index } der Kacheln, die weiss im Atlas liegen.
Dictionary TileAtlasCatalog::get_base_color_indices(String location_id) {
    return _base_color_index_by_location.get(location_id, Dictionary()).to<Dictionary>();
}

// Setzt die Grundfarbe jeder laufzeitumgefaerbten Kachel als `modulate` und
// gibt zurueck, wie viele Kacheln getroffen wurden. `TileData.modulate` gilt
// fuer alle Zellen einer Kachelart -- genau wie `$C800 + tile_id` im
// Original, das ebenfalls nicht eine Zelle faerbt, sondern die Kachelart.
Int TileAtlasCatalog::apply_base_colors(Ref<TileSet> tile_set, String location_id, Int source_id) {
    if (tile_set == nullptr || !tile_set->has_source(source_id)) {
        return 0;
    }
    Ref<TileSetAtlasSource> source = cast<TileSetAtlasSource>(tile_set->get_source(source_id));
    if (source == nullptr) {
        return 0;
    }
    Int applied = 0;
    Dictionary base_colors = get_base_color_indices(location_id);
    for (Variant tile_id : base_colors.keys()) {
        Vector2i coords = get_atlas_coords(location_id, to_int(tile_id));
        if (coords.x < 0 || coords.y < 0 || !source->has_tile(coords)) {
            continue;
        }
        Ref<TileData> tile_data = source->get_tile_data(coords, 0);
        if (tile_data == nullptr) {
            continue;
        }
        tile_data->modulate = C64Palette::color(to_int(base_colors[tile_id]));
        applied += 1;
    }
    return applied;
}

static const ClassBinder<TileAtlasCatalog> binder_TileAtlasCatalog(
    "TileAtlasCatalog", "res://scripts/locations/tile_atlas_catalog.gd", [](ClassInfo&) {

    });

}  // namespace ddd
