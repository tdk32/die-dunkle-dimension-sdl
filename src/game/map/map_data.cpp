#include "game/map/map_data.h"

namespace ddd {

void MapData::_init(Int p_width, Int p_height, TypedArray<PackedInt32Array> p_tiles) {
    width = p_width;
    height = p_height;
    tiles = p_tiles;
}

Int MapData::get_width() {
    return width;
}

Int MapData::get_height() {
    return height;
}

bool MapData::is_in_bounds(Vector2i pos) {
    return pos.x >= 0 && pos.x < width && pos.y >= 0 && pos.y < height;
}

bool MapData::has_tile(Vector2i pos) {
    return is_in_bounds(pos);
}

Int MapData::get_tile_id(Vector2i pos) {
    if (!is_in_bounds(pos)) {
        push_error("get_tile_id: Position %s liegt ausserhalb der Karte (%dx%d)."_s % array({pos, width, height}));
        return -1;
    }
    return tiles[pos.y][pos.x];
}

Int MapData::count_distinct_tile_values() {
    Dictionary seen;
    for (PackedInt32Array row : tiles) {
        for (Int value : row) {
            seen.set(value, true);
        }
    }
    return seen.size();
}

Vector2i MapData::get_min_max_tile_value() {
    Int min_value = 0;
    Int max_value = 0;
    bool first = true;
    for (PackedInt32Array row : tiles) {
        for (Int value : row) {
            if (first) {
                min_value = value;
                max_value = value;
                first = false;
            } else if (value < min_value) {
                min_value = value;
            } else if (value > max_value) {
                max_value = value;
            }
        }
    }
    return Vector2i(min_value, max_value);
}

String MapData::describe() {
    Vector2i min_max = get_min_max_tile_value();
    return "Karte geladen: %d x %d Felder, Tile-Werte %d..%d (%d unterschiedliche Werte)."_s
           % array({width, height, min_max.x, min_max.y, count_distinct_tile_values()});
}

static const ClassBinder<MapData> binder_MapData("MapData", "res://scripts/map/map_data.gd", [](ClassInfo& c) {
    c.field("width", &MapData::width);
    c.field("height", &MapData::height);
    c.field("tiles", &MapData::tiles);
});

}  // namespace ddd
