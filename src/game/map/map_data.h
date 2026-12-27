// Uebersetzt aus scripts/map/map_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Rechteckiges Tileraster einer bereits geladenen Karte. Reine Datenklasse
// ohne Datei-, Lade- oder Zeichenlogik.
class MapData : public RefCounted {
    DDD_CLASS(MapData, RefCounted)
public:
    Int width = 0;
    Int height = 0;
    TypedArray<PackedInt32Array> tiles;

    void _init(Int p_width = 0, Int p_height = 0, TypedArray<PackedInt32Array> p_tiles = TypedArray<PackedInt32Array>());
    Int get_width();
    Int get_height();
    bool is_in_bounds(Vector2i pos);
    bool has_tile(Vector2i pos);
    Int get_tile_id(Vector2i pos);
    Int count_distinct_tile_values();
    Vector2i get_min_max_tile_value();
    String describe();
};

}  // namespace ddd
