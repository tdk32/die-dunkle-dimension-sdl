// Uebersetzt aus scripts/cities/city_tile_catalog.gd
#pragma once

#include "engine/engine.h"
#include "game/locations/tile_atlas_catalog.h"

namespace ddd {

class CityTileCatalog : public TileAtlasCatalog {
    DDD_CLASS(CityTileCatalog, TileAtlasCatalog)
public:
    inline static const String CATALOG_PATH = "res://data/cities/city_tiles.json"_s;
    inline static const String ATLAS_PATH = "res://assets/generated/cities/city_tiles.png"_s;
    static constexpr Int TILE_SIZE = 16;
    static constexpr Int TILE_COUNT = 256;
    // Wasser-/Lava-Animation (siehe docs/water_lava_animation_implementation.md
    // Abschnitt 5): jede Stadt/das Schloss belegt seit
    // tools/extract_city_water_lava_animation.py 16 Atlaszeilen statt 1
    // (Basiszeile + Animationsframes fuer die Tiles 0/1/2/10) -- fuer alle 8
    // Staedte/Schloss identisch gemessen (derselbe Original-Algorithmus,
    // strukturell unabhaengig vom jeweiligen Stadt-Zeichensatz).
    static constexpr Int ROWS_PER_CITY_BLOCK = 16;

    String last_error;
    Dictionary _atlas_row_by_city;

    bool load_default();
    Vector2i get_atlas_coords(String city_id, Int tile_id) override;
    bool has_city(String city_id);
};

}  // namespace ddd
