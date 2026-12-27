#include "game/cities/city_map_renderer.h"

#include "game/cities/city_map_data.h"
#include "game/locations/tile_atlas_catalog.h"
#include "game/map/map_tileset_builder.h"
#include "game/vision/viewport_visibility.h"
#include "game/vision/viewport_visibility_service.h"

namespace ddd {

// atlas_path/tile_count sind ueberschreibbar, damit derselbe Renderer auch
// den Magierorden-Atlas laden kann (eigener Zeichensatz, siehe
// MagicOrderTileCatalog) -- Standardwerte entsprechen unveraendert dem
// bisherigen Stadt-Atlas, bestehende Aufrufe ohne Argumente verhalten sich
// exakt wie zuvor. Gleiches Muster wie CombatTilesetBuilder.build_tileset().
//
// rows_per_block/animated_tile_frame_counts (Aufgabe "Wasser-/Lava-Animation
// in Staedten", siehe docs/water_lava_animation_implementation.md Abschnitt
// 5): jede Stadt belegt seit tools/extract_city_water_lava_animation.py
// nicht mehr genau 1, sondern `rows_per_block` Atlaszeilen (Basiszeile +
// Animationsframes darunter, siehe MapTilesetBuilder.ANIMATED_TILE_FRAME_COUNTS
// fuer dieselbe Zuordnung wie die Weltkarte -- identisch gemessen fuer alle
// 8 Staedte/Schloss). Default `rows_per_block=1`/leeres Dictionary erhaelt
// das Verhalten fuer Atlanten ohne Animationszeilen. Tempel, Turm,
// Schaedelfeste und Burg Fulgar haben seit Nr. 378 ebenfalls 16 Zeilen.
Ref<TileSet> CityMapRenderer::build_tileset(
    Int tile_size, String atlas_path, Int tile_count, Int rows_per_block, Dictionary animated_tile_frame_counts) {
    last_error = ""_s;
    if (!ResourceLoader::exists(atlas_path)) {
        last_error = "Atlas fehlt: %s"_s % atlas_path;
        return nullptr;
    }
    Ref<Texture2D> texture = cast<Texture2D>(load(atlas_path));
    if (texture == nullptr) {
        last_error = "Atlas konnte nicht geladen werden: %s"_s % atlas_path;
        return nullptr;
    }
    Ref<TileSetAtlasSource> atlas_source = make<TileSetAtlasSource>();
    atlas_source->texture = texture;
    atlas_source->texture_region_size = Vector2i(tile_size, tile_size);
    Int total_rows = idiv(texture->get_height(), tile_size);
    Int blocks = idiv(total_rows, rows_per_block);
    for (Int block = 0, block_end = blocks; block < block_end; ++block) {
        Int base_row = block * rows_per_block;
        for (Int x = 0, x_end = tile_count; x < x_end; ++x) {
            Vector2i coords = Vector2i(x, base_row);
            atlas_source->create_tile(coords);
            if (animated_tile_frame_counts.has(x)) {
                Int frame_count = animated_tile_frame_counts[x].to<Int>();
                // Spalten=1 -> Frames vertikal (nach unten) angeordnet,
                // siehe MapTilesetBuilder.build_original_tileset() fuer
                // dieselbe Konvention.
                atlas_source->set_tile_animation_columns(coords, 1);
                atlas_source->set_tile_animation_frames_count(coords, frame_count);
                for (Int frame_index = 0, frame_index_end = frame_count; frame_index < frame_index_end; ++frame_index) {
                    atlas_source->set_tile_animation_frame_duration(
                        coords, frame_index, MapTilesetBuilder::ANIMATION_FRAME_DURATION_SECONDS);
                }
            }
        }
    }
    Ref<TileSet> tile_set = make<TileSet>();
    tile_set->tile_size = Vector2i(tile_size, tile_size);
    tile_set->add_source(atlas_source, SOURCE_ID);
    return tile_set;
}

// catalog ist bewusst als gemeinsamer Basistyp TileAtlasCatalog typisiert
// (nicht CityTileCatalog), damit derselbe Renderer auch mit
// MagicOrderTileCatalog aufgerufen werden kann (siehe TileAtlasCatalog).
void CityMapRenderer::draw(
    Ref<TileMapLayer> tile_layer, Ref<TileMapLayer> actor_layer, Ref<CityMapData> map_data, Vector2i player_position,
    Ref<TileAtlasCatalog> catalog) {
    viewport_origin = _compute_viewport_origin(player_position);
    last_visibility =
        line_of_sight_enabled ? ViewportVisibilityService::compute_for_city(map_data, player_position) : Ref<ViewportVisibility>(nullptr);
    tile_layer->clear();
    actor_layer->clear();
    for (Int y = 0, y_end = VIEWPORT_SIZE.y; y < y_end; ++y) {
        for (Int x = 0, x_end = VIEWPORT_SIZE.x; x < x_end; ++x) {
            Vector2i map_position = viewport_origin + Vector2i(x, y);
            Vector2i source_position = map_data->wrap_position(map_position);
            if (!map_data->is_inside(source_position)) {
                continue;
            }
            if (!_is_in_sight(map_position)) {
                continue;
            }
            Int tile_id = map_data->get_tile(source_position);
            tile_layer->set_cell(Vector2i(x, y), SOURCE_ID, catalog->get_atlas_coords(map_data->city_id, tile_id));
        }
    }
    // NPCs stehen im Original als Kacheln in der Karte selbst (`GOSUB7`
    // pokt sie hinein) und unterliegen damit derselben Verschattung -- ein
    // NPC hinter einer Wand bleibt unsichtbar.
    for (Dictionary npc : map_data->get_npc_draw_entries()) {
        Vector2i npc_position = Vector2i(
            to_int(npc.get("local_position"_s, Dictionary()).to<Dictionary>().get("x"_s, -1)),
            to_int(npc.get("local_position"_s, Dictionary()).to<Dictionary>().get("y"_s, -1)));
        Int raw_tile = to_int(npc.get("raw_tile"_s, -1));
        // Ueber den linken/rechten Rand gelesene Zeilen zeigen auch ihre NPCs.
        Vector2i row_step = Vector2i(map_data->width, -1);
        for (Vector2i shown_position : array_of<Vector2i>({npc_position, npc_position + row_step, npc_position - row_step})) {
            if (!_is_visible(shown_position) || !_is_in_sight(shown_position)) {
                continue;
            }
            actor_layer->set_cell(shown_position - viewport_origin, SOURCE_ID, catalog->get_atlas_coords(map_data->city_id, raw_tile));
        }
    }
    if (_is_visible(player_position)) {
        actor_layer->set_cell(player_position - viewport_origin, SOURCE_ID, catalog->get_atlas_coords(map_data->city_id, 27));
    }
}

// Der Spieler steht immer in der Bildmitte, auch am Kartenrand. Bis
// Abweichung Nr. 359 klemmte das Fenster in die Karte: die Figur wanderte an
// den Rand und gegenueber blieb ein schwarzer Streifen.
Vector2i CityMapRenderer::_compute_viewport_origin(Vector2i player_position) {
    return player_position - VIEWPORT_SIZE / 2;
}

// Sichtlinie (`SYS4482`). Getrennt von `_is_visible()`, das nur prueft, ob
// ein Feld ueberhaupt im Bildausschnitt liegt.
bool CityMapRenderer::_is_in_sight(Vector2i map_position) {
    if (last_visibility == nullptr) {
        return true;
    }
    return last_visibility->is_visible(map_position);
}

bool CityMapRenderer::_is_visible(Vector2i position) {
    return position.x >= viewport_origin.x && position.y >= viewport_origin.y && position.x < viewport_origin.x + VIEWPORT_SIZE.x
           && position.y < viewport_origin.y + VIEWPORT_SIZE.y;
}

static const ClassBinder<CityMapRenderer> binder_CityMapRenderer(
    "CityMapRenderer", "res://scripts/cities/city_map_renderer.gd", [](ClassInfo&) {

    });

}  // namespace ddd
