// Uebersetzt aus scripts/fire_castle/fire_castle_tile_catalog.gd
#pragma once

#include "engine/engine.h"
#include "game/locations/tile_atlas_catalog.h"

namespace ddd {

// Tile-Atlas-Katalog fuer Burg Fulgar (Area 14). Eigener Atlas, weil die Burg
// einen eigenen Original-Zeichensatz (`ddd.chro.prg`) verwendet UND weil ihr
// Treiber 16 Farbeintraege der gemeinsamen `$C800`-Tabelle sowie die vier
// Zeichen der Kachel 105 ueberschreibt (ddd.twno.prg Z. 11000-11003, siehe
// docs/fire_castle_analysis.md Abschnitt 2.3) -- der Stadt-Atlas zeigt
// dieselben Kachel-IDs deshalb in anderen Farben.
//
// Strukturell identisch zu MagicOrderTileCatalog/CityTileCatalog (siehe
// TileAtlasCatalog fuer die gemeinsame Wiederverwendungsbegruendung); die
// Katalogdatei kommt aus tools/extract_fire_castle_map.py.
class FireCastleTileCatalog : public TileAtlasCatalog {
    DDD_CLASS(FireCastleTileCatalog, TileAtlasCatalog)
public:
    inline static const String CATALOG_PATH = "res://assets/generated/fire_castle/fire_castle_tiles.json"_s;
    inline static const String ATLAS_PATH = "res://assets/generated/fire_castle/fire_castle_tiles.png"_s;
    static constexpr Int TILE_SIZE = 16;
    static constexpr Int TILE_COUNT = 256;

    String last_error;
    Dictionary _atlas_row_by_location;

    bool load_default();
    Vector2i get_atlas_coords(String location_id, Int tile_id) override;
    bool has_location(String location_id);
};

}  // namespace ddd
