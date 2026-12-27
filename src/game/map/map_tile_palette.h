// Uebersetzt aus scripts/map/map_tile_palette.gd
#pragma once

#include "engine/engine.h"
#include "game/map/world_tile_types.h"

namespace ddd {

// Vorlaeufige Platzhalterfarben fuer die sichtbaren Overworld-Subtile-Werte
// 0..19. Keine finale Grafiksemantik, dient nur der technischen
// Unterscheidbarkeit der Werte. Gueltigkeitsbereich und Anzahl der Werte
// kommen zentral aus WorldTileTypes (siehe dort fuer Namen, Kategorien und
// Begehbarkeit); die konkreten Platzhalterfarben bleiben hier unveraendert,
// damit sich die bisherige visuelle Darstellung nicht aendert.
class MapTilePalette : public RefCounted {
    DDD_CLASS(MapTilePalette, RefCounted)
public:
    static constexpr Int TILE_COUNT = WorldTileTypes::TILE_COUNT;
    static constexpr Int FALLBACK_ATLAS_INDEX = TILE_COUNT;
    static constexpr Color FALLBACK_COLOR = Color(1.0, 0.1, 0.75);
    static const TypedArray<Color>& COLORS();

    static Color get_color_for_tile(Int tile_id);
    static Int get_atlas_index_for_tile(Int tile_id);
};

}  // namespace ddd
