#include "game/dungeon3d/dungeon_cell_data.h"

namespace ddd {

void DungeonCellData::_init(Int p_tile_code, Int p_row, Int p_col) {
    tile_code = p_tile_code;
    row = p_row;
    col = p_col;
}

// true fuer Tile-Codes, die der Original-Renderer als "blockierend" in die
// binaere Sichtmaske eintraegt (siehe Kartenformat-Doku Abschnitt 2/3:
// Codes 1, 2 und 5 -- unabhaengig vom aktuellen T-Flag; die Sichtmaske
// kennt keinen Tuerzustand, nur die Bewegungspruefung tut das).
bool DungeonCellData::blocks_line_of_sight(Int tile_code_value) {
    return tile_code_value == WALL || tile_code_value == DOOR || tile_code_value == LOCKED;
}

bool DungeonCellData::is_ladder(Int tile_code_value) {
    return tile_code_value == LADDER_UP || tile_code_value == LADDER_DOWN;
}

bool DungeonCellData::is_known_tile_code(Int tile_code_value) {
    return tile_code_value >= FREE && tile_code_value <= LOCKED;
}

static const ClassBinder<DungeonCellData> binder_DungeonCellData(
    "DungeonCellData", "res://scripts/dungeon3d/dungeon_cell_data.gd", [](ClassInfo& c) {
        c.field("row", &DungeonCellData::row);
        c.field("col", &DungeonCellData::col);
    });

}  // namespace ddd
