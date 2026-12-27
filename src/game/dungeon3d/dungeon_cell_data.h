// Uebersetzt aus scripts/dungeon3d/dungeon_cell_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reine Datenklasse fuer eine einzelne Rasterzelle einer Ego-3D-Dungeon-
// Ebene. Originalquelle: docs/original_3d_dungeon_map_format.md Abschnitt 2
// (Tile-Code-Tabelle, verifiziert fuer die Schatzhoehle).
//
// Keine Logik ausser reinen Klassifizierungshelfern -- Bewegungs-/
// Sicht-/Tuerregeln leben in den jeweiligen *_service.gd-Klassen.
class DungeonCellData : public RefCounted {
    DDD_CLASS(DungeonCellData, RefCounted)
public:
    static constexpr Int FREE = 0;
    static constexpr Int WALL = 1;
    static constexpr Int DOOR = 2;
    static constexpr Int LADDER_UP = 3;
    static constexpr Int LADDER_DOWN = 4;
    static constexpr Int LOCKED = 5;

    Int tile_code = FREE;
    Int row = 0;
    Int col = 0;

    void _init(Int p_tile_code = FREE, Int p_row = 0, Int p_col = 0);
    static bool blocks_line_of_sight(Int tile_code_value);
    static bool is_ladder(Int tile_code_value);
    static bool is_known_tile_code(Int tile_code_value);
};

}  // namespace ddd
