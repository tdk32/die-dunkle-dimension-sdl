#include "game/map/map_tile_palette.h"

namespace ddd {

const TypedArray<Color>& MapTilePalette::COLORS() {
    static const TypedArray<Color> value = array_of<Color>({
        Color(0.0, 0.0, 0.35),  // 0  TERRAIN_WATER_DEEP

        Color(0.0, 0.55, 0.0),  // 1  TERRAIN_WATER_SHALLOW

        Color(0.4, 0.85, 0.4),  // 2  TERRAIN_WATER_SHOAL

        Color(0.7, 0.85, 0.2),  // 3  TERRAIN_GRASSLAND

        Color(0.45, 0.3, 0.15),  // 4  TERRAIN_BUSHLAND

        Color(0.5, 0.5, 0.5),  // 5  TERRAIN_FOREST

        Color(0.0, 0.3, 0.0),  // 6  TERRAIN_SWAMP

        Color(0.85, 0.75, 0.45),  // 7  TERRAIN_DESERT

        Color(0.8, 0.8, 0.8),  // 8  TERRAIN_HILLS

        Color(0.0, 0.8, 0.8),  // 9  TERRAIN_MOUNTAIN

        Color(0.9, 0.5, 0.0),  // 10 TERRAIN_LAVA

        Color(0.55, 0.2, 0.1),  // 11 TERRAIN_BRIDGE

        Color(1.0, 1.0, 1.0),  // 12 LOCATION_TOWN

        Color(0.6, 0.0, 0.55),  // 13 LOCATION_CASTLE

        Color(0.0, 0.6, 0.55),  // 14 LOCATION_DRUID_HUT

        Color(0.85, 0.0, 0.4),  // 15 LOCATION_TOWER

        Color(0.85, 0.7, 0.0),  // 16 LOCATION_TEMPLE

        Color(0.5, 0.0, 0.0),  // 17 LOCATION_SKULL_KEEP

        Color(0.35, 0.4, 0.45),  // 18 LOCATION_KEEP

        Color(0.25, 0.25, 0.25)  // 19 LOCATION_CAVE
    });
    return value;
}

Color MapTilePalette::get_color_for_tile(Int tile_id) {
    if (WorldTileTypes::is_valid_id(tile_id)) {
        return COLORS()[tile_id];
    }
    return FALLBACK_COLOR;
}

Int MapTilePalette::get_atlas_index_for_tile(Int tile_id) {
    if (WorldTileTypes::is_valid_id(tile_id)) {
        return tile_id;
    }
    return FALLBACK_ATLAS_INDEX;
}

static const ClassBinder<MapTilePalette> binder_MapTilePalette("MapTilePalette", "res://scripts/map/map_tile_palette.gd", [](ClassInfo&) {

});

}  // namespace ddd
