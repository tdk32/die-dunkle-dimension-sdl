// Uebersetzt aus scripts/map/world_map_debug_view.gd
#pragma once

#include "engine/engine.h"
#include "game/map/world_map_view.h"

namespace ddd {

class MapData;

// Technischer Debug-Prototyp. Gemeinsame Karten- und Bewegungslogik liegt in
// WorldMapView; diese Klasse ergaenzt nur Debug-Status und Tile-Statistik.
class WorldMapDebugView : public WorldMapView {
    DDD_CLASS(WorldMapDebugView, WorldMapView)
public:
    void _ready() override;
    void _after_map_loaded() override;
    String _build_tile_type_report(Ref<MapData> map_data);
    void _update_status() override;
};

}  // namespace ddd
