#include "game/locations/location_tileset_builder.h"

#include "game/locations/location_map_data.h"

namespace ddd {

Ref<TileSet> LocationTilesetBuilder::build_tileset(Ref<LocationMapData> map_data, Int tile_size) {
    if (map_data == nullptr || map_data->tileset_path.is_empty()) {
        push_error("LocationTilesetBuilder: keine Ortskarte oder kein tileset_path gesetzt."_s);
        return nullptr;
    }
    if (!ResourceLoader::exists(map_data->tileset_path)) {
        push_error("Ortsatlas fehlt: %s"_s % map_data->tileset_path);
        return nullptr;
    }
    Ref<Texture2D> texture = cast<Texture2D>(load(map_data->tileset_path));
    if (texture == nullptr) {
        push_error("Ortsatlas konnte nicht geladen werden: %s"_s % map_data->tileset_path);
        return nullptr;
    }
    Int tile_count = map_data->get_atlas_tile_count();
    Vector2 texture_size = texture->get_size();
    Vector2i expected_size = Vector2i(tile_count * tile_size, tile_size);
    if (Vector2i(Int(texture_size.x), Int(texture_size.y)) != expected_size) {
        push_error("Ortsatlas hat Groesse %s, erwartet %s."_s % array({texture_size, expected_size}));
        return nullptr;
    }
    Ref<TileSetAtlasSource> atlas_source = make<TileSetAtlasSource>();
    atlas_source->texture = texture;
    atlas_source->texture_region_size = Vector2i(tile_size, tile_size);
    for (Int atlas_x = 0, atlas_x_end = tile_count; atlas_x < atlas_x_end; ++atlas_x) {
        atlas_source->create_tile(Vector2i(atlas_x, 0));
    }
    Ref<TileSet> tile_set = make<TileSet>();
    tile_set->tile_size = Vector2i(tile_size, tile_size);
    tile_set->add_source(atlas_source, SOURCE_ID);
    return tile_set;
}

static const ClassBinder<LocationTilesetBuilder> binder_LocationTilesetBuilder(
    "LocationTilesetBuilder", "res://scripts/locations/location_tileset_builder.gd", [](ClassInfo&) {

    });

}  // namespace ddd
