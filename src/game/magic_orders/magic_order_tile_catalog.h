// Uebersetzt aus scripts/magic_orders/magic_order_tile_catalog.gd
#pragma once

#include "engine/engine.h"
#include "game/locations/tile_atlas_catalog.h"

namespace ddd {

// Tile-Atlas-Katalog fuer die beiden Magierorden (Tempel des Weissen
// Zirkels / Turm des Schwarzen Zirkels). Eigener Atlas, da beide Orte
// eigene Original-Zeichensaetze verwenden (ddd.chrk.prg/ddd.chrl.prg,
// siehe docs/magic_orders_and_spell_learning_analysis.md Abschnitt 2) --
// kein Duplikat des Stadt-Atlas, nur strukturell identisch zu
// CityTileCatalog (siehe TileAtlasCatalog fuer die gemeinsame
// Wiederverwendungsbegruendung).
class MagicOrderTileCatalog : public TileAtlasCatalog {
    DDD_CLASS(MagicOrderTileCatalog, TileAtlasCatalog)
public:
    inline static const String CATALOG_PATH = "res://data/magic_orders/magic_order_tiles.json"_s;
    inline static const String ATLAS_PATH = "res://assets/generated/magic_orders/magic_order_tiles.png"_s;
    static constexpr Int TILE_SIZE = 16;
    static constexpr Int TILE_COUNT = 256;

    String last_error;
    Dictionary _atlas_row_by_location;

    bool load_default();
    Vector2i get_atlas_coords(String location_id, Int tile_id) override;
    bool has_location(String location_id);
};

}  // namespace ddd
