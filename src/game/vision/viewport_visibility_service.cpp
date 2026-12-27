#include "game/vision/viewport_visibility_service.h"

#include "game/cities/city_map_data.h"
#include "game/vision/viewport_visibility.h"

namespace ddd {

PackedInt32Array& ViewportVisibilityService::_pairs() {
    static PackedInt32Array value = PackedInt32Array();
    return value;
}

TypedArray<Int>& ViewportVisibilityService::_blocking_values() {
    static TypedArray<Int> value = TypedArray<Int>();
    return value;
}

bool& ViewportVisibilityService::_loaded() {
    static bool value = false;
    return value;
}

void ViewportVisibilityService::_ensure_loaded() {
    if (_loaded()) {
        return;
    }
    _pairs() = ViewportShadowTable::build_pairs();
    _blocking_values() = ViewportShadowTable::build_blocking_values();
    _loaded() = true;
}

// Nur fuer Tests: erzwingt ein Neuladen der Tabelle.
void ViewportVisibilityService::reset_cache() {
    _loaded() = false;
    _pairs() = PackedInt32Array();
    _blocking_values() = TypedArray<Int>();
}

TypedArray<Int> ViewportVisibilityService::get_blocking_tile_values() {
    _ensure_loaded();
    return _blocking_values().duplicate();
}

// Wendet die Originalregel auf ein bereits aufgebautes 11x11-Feld an
// (zeilenweise, 121 Werte, Spieler in der Mitte). Gibt eine verschattete
// Kopie zurueck, das Eingabefeld bleibt unveraendert.
PackedInt32Array ViewportVisibilityService::shadow_cells(PackedInt32Array cells) {
    _ensure_loaded();
    PackedInt32Array result = cells.duplicate();
    if (result.size() != CELL_COUNT) {
        push_error("ViewportVisibilityService: %d Felder uebergeben, erwartet %d"_s % array({result.size(), CELL_COUNT}));
        return result;
    }
    Int pair_index = 0;
    while (pair_index + 1 < _pairs().size()) {
        Int source_index = _pairs()[pair_index];
        Int target_index = _pairs()[pair_index + 1];
        pair_index += 2;
        if (_blocking_values().has(result[source_index])) {
            result.set(target_index, SHADOW_TILE_VALUE);
        }
    }
    return result;
}

// Sichtbarkeitsmaske zum verschatteten Feld: true = wird gezeichnet.
// Das Spielerfeld ist immer sichtbar (die Tabelle beruehrt es nie).
PackedByteArray ViewportVisibilityService::build_visible_flags(PackedInt32Array shadowed) {
    PackedByteArray flags;
    flags.resize(CELL_COUNT);
    for (Int index = 0, index_end = mini(shadowed.size(), CELL_COUNT); index < index_end; ++index) {
        flags.set(index, shadowed[index] == SHADOW_TILE_VALUE ? 0 : 1);
    }
    return flags;
}

// Berechnet die Sicht fuer einen Ortsplan (Stadt, Schloss, Magierorden,
// Feuerburg, Schaedelfeste -- alle nutzen im Original dieselbe Routine).
// `tile_reader` liefert den Tile-Wert einer Kartenposition, `is_inside`
// entscheidet ueber den Kartenrand; beide als Callable, damit dieser Dienst
// weder CityMapData noch MapData kennen muss.
Ref<ViewportVisibility> ViewportVisibilityService::compute(Vector2i center_position, Callable tile_reader, Callable is_inside) {
    PackedInt32Array cells;
    cells.resize(CELL_COUNT);
    for (Int row = 0; row < VIEWPORT_SIZE; ++row) {
        for (Int column = 0; column < VIEWPORT_SIZE; ++column) {
            Vector2i map_position = center_position + Vector2i(column, row) - CENTER;
            bool inside = is_inside.call(map_position).to<bool>();
            cells.set(row * VIEWPORT_SIZE + column, inside ? to_int(tile_reader.call(map_position)) : OUT_OF_BOUNDS_TILE_VALUE);
        }
    }
    PackedInt32Array shadowed = shadow_cells(cells);
    Ref<ViewportVisibility> result = make<ViewportVisibility>();
    result->center_position = center_position;
    result->shadowed_cells = shadowed;
    for (Int row = 0; row < VIEWPORT_SIZE; ++row) {
        for (Int column = 0; column < VIEWPORT_SIZE; ++column) {
            Int index = row * VIEWPORT_SIZE + column;
            if (shadowed[index] == SHADOW_TILE_VALUE) {
                continue;
            }
            Vector2i map_position = center_position + Vector2i(column, row) - CENTER;
            if (!truthy(is_inside.call(map_position))) {
                continue;
            }
            result->visible_positions.set(map_position, true);
        }
    }
    // Das Spielerfeld traegt im Original die Spielfigur und wird von der
    // Tabelle nie beruehrt -- auch dann nicht, wenn der Spieler auf einem
    // sichtbehindernden Feld steht.
    result->visible_positions.set(center_position, true);
    return result;
}

// Bequemer Einstieg fuer Ortsplaene (CityMapData und alle Sonderorte, die
// dasselbe Kartenformat benutzen).
Ref<ViewportVisibility> ViewportVisibilityService::compute_for_city(Ref<CityMapData> map_data, Vector2i player_position) {
    if (map_data == nullptr) {
        Ref<ViewportVisibility> empty = make<ViewportVisibility>();
        empty->center_position = player_position;
        empty->visible_positions.set(player_position, true);
        return empty;
    }
    return compute(
        player_position, lambda([=](Vector2i position) mutable -> Int { return map_data->get_tile(map_data->wrap_position(position)); }),
        lambda([=](Vector2i position) mutable -> bool { return map_data->is_inside(map_data->wrap_position(position)); }));
}

static const ClassBinder<ViewportVisibilityService> binder_ViewportVisibilityService(
    "ViewportVisibilityService", "res://scripts/vision/viewport_visibility_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
