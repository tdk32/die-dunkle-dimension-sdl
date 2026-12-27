// Uebersetzt aus scripts/cities/city_map_renderer.gd
#pragma once

#include "engine/engine.h"
#include "game/cities/city_tile_catalog.h"

namespace ddd {

class CityMapData;
class TileAtlasCatalog;
class ViewportVisibility;

class CityMapRenderer : public RefCounted {
    DDD_CLASS(CityMapRenderer, RefCounted)
public:
    static constexpr Int SOURCE_ID = 0;
    static constexpr Vector2i VIEWPORT_SIZE = Vector2i(11, 11);
    static constexpr Vector2i SCREEN_ORIGIN = Vector2i(8, 8);

    Vector2i viewport_origin = Vector2i::ZERO;
    String last_error;
    // Line of Sight des Originals (`SYS4482`, siehe
    // docs/line_of_sight_analysis.md). Alle vier Nutzer dieses Renderers rufen
    // die Routine im Original auf -- die sieben Staedte und das Schloss
    // (`ddd.twnc`-`ddd.twnj` Z. 100), die beiden Magierorden (`twnk`/`twnl`),
    // die Feuerburg (`twno`) und die Schaedelfeste (`twnq`). Der Schalter ist
    // trotzdem vorhanden, weil die Regel nachweislich **nicht** ueberall gilt:
    // die Druidenhuette (`twnb`) und Kroloc-Burg (`twnp`) enthalten kein
    // `SYS4482`. Beide benutzen diesen Renderer heute nicht; kommt spaeter ein
    // solcher Ort dazu, wird hier `false` gesetzt statt die Regel aufzuweichen.
    bool line_of_sight_enabled = true;
    // Ergebnis der letzten Sichtberechnung -- fuer Tests und Debug-Overlays.
    Ref<ViewportVisibility> last_visibility;

    Ref<TileSet> build_tileset(
        Int tile_size = 16, String atlas_path = CityTileCatalog::ATLAS_PATH, Int tile_count = CityTileCatalog::TILE_COUNT,
        Int rows_per_block = 1, Dictionary animated_tile_frame_counts = Dictionary());
    void draw(
        Ref<TileMapLayer> tile_layer, Ref<TileMapLayer> actor_layer, Ref<CityMapData> map_data, Vector2i player_position,
        Ref<TileAtlasCatalog> catalog);
    Vector2i _compute_viewport_origin(Vector2i player_position);
    bool _is_in_sight(Vector2i map_position);
    bool _is_visible(Vector2i position);
};

}  // namespace ddd
