// Uebersetzt aus scripts/locations/location_tileset_builder.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class LocationMapData;

// Baut ein TileSet aus dem in einer LocationMapData referenzierten
// Atlasbild. Anders als MapTilesetBuilder (feste Kachelanzahl 20) ist die
// Kachelanzahl hier nicht fest, sondern ergibt sich aus der geladenen
// Ortskarte (ein Atlas-Slot je im Original vorkommendem Rohwert).
class LocationTilesetBuilder : public RefCounted {
    DDD_CLASS(LocationTilesetBuilder, RefCounted)
public:
    static constexpr Int SOURCE_ID = 0;

    static Ref<TileSet> build_tileset(Ref<LocationMapData> map_data, Int tile_size = 16);
};

}  // namespace ddd
