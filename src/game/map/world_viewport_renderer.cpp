#include "game/map/world_viewport_renderer.h"

#include "game/map/map_data.h"
#include "game/map/world_map_wrap_service.h"

namespace ddd {

Vector2i WorldViewportRenderer::get_viewport_size() {
    return VIEWPORT_SIZE;
}

Vector2i WorldViewportRenderer::get_center() {
    return CENTER;
}

Vector2i WorldViewportRenderer::get_screen_origin() {
    return SCREEN_ORIGIN;
}

Vector2i WorldViewportRenderer::world_to_viewport(Vector2i world_position, Vector2i center_world_position) {
    return world_position - center_world_position + CENTER;
}

Vector2i WorldViewportRenderer::viewport_to_world(Vector2i viewport_position, Vector2i center_world_position) {
    return center_world_position + viewport_position - CENTER;
}

bool WorldViewportRenderer::is_in_viewport(Vector2i viewport_position) {
    return viewport_position.x >= 0 && viewport_position.x < VIEWPORT_SIZE.x && viewport_position.y >= 0
           && viewport_position.y < VIEWPORT_SIZE.y;
}

// `apply_line_of_sight` bildet `SYS4482` nach -- im Original ruft die
// Weltkarte die Routine als Teil ihrer Bildaufbaukette auf (`SYS5966` ->
// `$174E`, dort `jsr $1182` bei `$1765`, live im RAM bestaetigt). Felder,
// die der Spieler nicht sehen kann, tragen danach SHADOWED_TILE_ID.
// Der Standardwert `true` ist das originalgetreue Verhalten; `false` gibt
// den ungefilterten Ausschnitt zurueck und bleibt fuer Aufrufer erhalten,
// die die reinen Kartendaten des Ausschnitts brauchen (z. B. die Pruefung
// der Ortsmarkierungen im Kampfhintergrund).
TypedArray<PackedInt32Array> WorldViewportRenderer::build_cells(
    Ref<MapData> map_data, Vector2i center_world_position, bool apply_line_of_sight, TypedArray<Vector2i> vehicle_positions) {
    TypedArray<PackedInt32Array> rows;
    last_out_of_bounds_count = 0;
    last_shadowed_count = 0;
    // Zwischenschritt als flaches 121er-Feld, weil die Originalregel auf
    // genau dieser Darstellung arbeitet (Kassettenpuffer ab $0340).
    PackedInt32Array cells;
    cells.resize(VIEWPORT_SIZE.x * VIEWPORT_SIZE.y);
    for (Int local_y = 0, local_y_end = VIEWPORT_SIZE.y; local_y < local_y_end; ++local_y) {
        for (Int local_x = 0, local_x_end = VIEWPORT_SIZE.x; local_x < local_x_end; ++local_x) {
            Vector2i local_position = Vector2i(local_x, local_y);
            Vector2i world_position =
                WorldMapWrapService::wrap_for_view(viewport_to_world(local_position, center_world_position), map_data);
            Int index = local_y * VIEWPORT_SIZE.x + local_x;
            if (map_data != nullptr && map_data->is_in_bounds(world_position)) {
                cells.set(index, map_data->get_tile_id(world_position));
            } else {
                cells.set(index, OUT_OF_BOUNDS_TILE_ID);
                last_out_of_bounds_count += 1;
            }
        }
    }
    if (apply_line_of_sight) {
        // Ausserhalb der Karte gilt als sichtbehindernd (siehe
        // ViewportVisibilityService.OUT_OF_BOUNDS_TILE_VALUE); danach wird
        // der urspruengliche Kennwert wiederhergestellt, damit Aufrufer
        // "ausserhalb der Karte" und "verschattet" unterscheiden koennen.
        PackedInt32Array probe = cells.duplicate();
        for (Int index = 0, index_end = probe.size(); index < index_end; ++index) {
            if (probe[index] == OUT_OF_BOUNDS_TILE_ID) {
                probe.set(index, ViewportVisibilityService::OUT_OF_BOUNDS_TILE_VALUE);
            }
        }
        // `$174E` setzt die Fahrzeuge vor `$1182` in den Puffer: ein Pferd im
        // Wald verdeckt den Baum, und man sieht darueber hinweg (Nr. 491).
        for (Vector2i vehicle_position : vehicle_positions) {
            Vector2i vehicle_cell = world_to_viewport(vehicle_position, center_world_position);
            if (is_in_viewport(vehicle_cell)) {
                probe.set(vehicle_cell.y * VIEWPORT_SIZE.x + vehicle_cell.x, VEHICLE_TILE_ID);
            }
        }
        PackedInt32Array shadowed = ViewportVisibilityService::shadow_cells(probe);
        for (Int index = 0, index_end = cells.size(); index < index_end; ++index) {
            if (cells[index] == OUT_OF_BOUNDS_TILE_ID) {
                continue;
            }
            if (shadowed[index] == ViewportVisibilityService::SHADOW_TILE_VALUE) {
                cells.set(index, SHADOWED_TILE_ID);
                last_shadowed_count += 1;
            }
        }
    }
    for (Int local_y = 0, local_y_end = VIEWPORT_SIZE.y; local_y < local_y_end; ++local_y) {
        PackedInt32Array row;
        row.resize(VIEWPORT_SIZE.x);
        for (Int local_x = 0, local_x_end = VIEWPORT_SIZE.x; local_x < local_x_end; ++local_x) {
            row.set(local_x, cells[local_y * VIEWPORT_SIZE.x + local_x]);
        }
        rows.append(row);
    }
    return rows;
}

// Ob das Feld an dieser Viewport-Position gezeichnet wird -- weder
// ausserhalb der Karte noch verschattet.
bool WorldViewportRenderer::is_cell_drawable(Int tile_id) {
    return tile_id != OUT_OF_BOUNDS_TILE_ID && tile_id != SHADOWED_TILE_ID;
}

static const ClassBinder<WorldViewportRenderer> binder_WorldViewportRenderer(
    "WorldViewportRenderer", "res://scripts/map/world_viewport_renderer.gd", [](ClassInfo&) {

    });

}  // namespace ddd
