// Uebersetzt aus scripts/locations/skull_keep_tile_catalog.gd
#pragma once

#include "engine/engine.h"
#include "game/locations/tile_atlas_catalog.h"

namespace ddd {

// Tile-Atlas-Katalog der Schaedelfeste (Area 16, siehe
// docs/skull_keep_analysis.md Abschnitt 1). Eigener Atlas, weil der Ort
// einen eigenen Original-Zeichensatz hat (`ddd.chrq.prg`) -- strukturell
// identisch zu CityTileCatalog und MagicOrderTileCatalog, siehe
// TileAtlasCatalog fuer die gemeinsame Wiederverwendungsbegruendung.
//
// Der Atlas hat nur eine Zeile, weil es nur diesen einen Ort gibt.
class SkullKeepTileCatalog : public TileAtlasCatalog {
    DDD_CLASS(SkullKeepTileCatalog, TileAtlasCatalog)
public:
    inline static const String CATALOG_PATH = "res://data/skull_keep/skull_keep_tiles.json"_s;
    inline static const String ATLAS_PATH = "res://assets/generated/skull_keep/skull_keep_tiles.png"_s;
    inline static const String LOCATION_ROOT = "res://data/skull_keep"_s;
    inline static const String LOCATION_ID = "skull_keep"_s;
    static constexpr Int TILE_SIZE = 16;
    static constexpr Int TILE_COUNT = 256;

    String last_error;
    Dictionary _atlas_row_by_location;

    bool load_default();
    Vector2i get_atlas_coords(String location_id, Int tile_id) override;
    bool has_location(String location_id);
};

}  // namespace ddd
