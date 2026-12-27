// Uebersetzt aus scripts/map/world_viewport_renderer.gd
#pragma once

#include "engine/engine.h"
#include "game/vision/viewport_visibility_service.h"

namespace ddd {

class MapData;

// Erzeugt den originalen 11x11-Aussenwelt-Ausschnitt um die Spielerposition.
// Die Klasse kennt keine Eingabe- oder Bewegungsregeln.
class WorldViewportRenderer : public RefCounted {
    DDD_CLASS(WorldViewportRenderer, RefCounted)
public:
    static constexpr Vector2i VIEWPORT_SIZE = Vector2i(11, 11);
    static constexpr Vector2i CENTER = Vector2i(5, 5);
    static constexpr Vector2i SCREEN_ORIGIN = Vector2i(8, 8);
    static constexpr Int OUT_OF_BOUNDS_TILE_ID = -1;
    // Tile 20 ist im Original kein Gelaende, sondern vier Leerzeichen in Farbe 0
    // (`ddd.code.prg`: $C900-$CC00 fuehren fuer Tile 20 viermal Zeichen 32,
    // $C800 die Farbe $00) -- schlicht ein schwarzes Feld. `SYS4482` schreibt
    // genau diesen Wert in alle Felder, die der Spieler nicht sehen kann.
    // Siehe docs/line_of_sight_analysis.md.
    static constexpr Int SHADOWED_TILE_ID = ViewportVisibilityService::SHADOW_TILE_VALUE;
    // Fahrzeuge stehen als 28 bis 31 im Puffer, keiner dieser Werte sperrt die Sicht.
    static constexpr Int VEHICLE_TILE_ID = 28;

    Int last_out_of_bounds_count = 0;
    Int last_shadowed_count = 0;

    Vector2i get_viewport_size();
    Vector2i get_center();
    Vector2i get_screen_origin();
    Vector2i world_to_viewport(Vector2i world_position, Vector2i center_world_position);
    Vector2i viewport_to_world(Vector2i viewport_position, Vector2i center_world_position);
    bool is_in_viewport(Vector2i viewport_position);
    TypedArray<PackedInt32Array> build_cells(
        Ref<MapData> map_data, Vector2i center_world_position, bool apply_line_of_sight = true,
        TypedArray<Vector2i> vehicle_positions = TypedArray<Vector2i>());
    bool is_cell_drawable(Int tile_id);
};

}  // namespace ddd
