// Uebersetzt aus scripts/dungeon3d/dungeon_level_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class DungeonCellData;

// Reine Datenklasse fuer eine einzelne Dungeon-Ebene ("Gewoelbe").
// `cells` ist zeilenweise (row-major) abgelegt, siehe get_cell()/get_tile_code().
// Out-of-Bounds-Zugriffe liefern WALL zurueck (entspricht dem
// umschliessenden Wandrand, den jede Original-Ebene besitzt -- siehe
// docs/original_3d_dungeon_inventory.md Abschnitt 2.1: Zeile/Spalte 0 sind
// bei jeder extrahierten Ebene durchgehend Tile 1).
class DungeonLevelData : public RefCounted {
    DDD_CLASS(DungeonLevelData, RefCounted)
public:
    Int level_index = 0;
    Int gewoelbe_nr = 0;
    Int width = 0;
    Int height = 0;
    TypedArray<Ref<DungeonCellData>> cells;

    void _init(Int p_level_index = 0, Int p_gewoelbe_nr = 0, Int p_width = 0, Int p_height = 0);
    bool is_in_bounds(Int row, Int col);
    Ref<DungeonCellData> get_cell(Int row, Int col);
    Int get_tile_code(Int row, Int col);
    Int cell_count();
};

}  // namespace ddd
