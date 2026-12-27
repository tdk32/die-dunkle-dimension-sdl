#include "game/dungeon3d/dungeon_level_data.h"

#include "game/dungeon3d/dungeon_cell_data.h"

namespace ddd {

void DungeonLevelData::_init(Int p_level_index, Int p_gewoelbe_nr, Int p_width, Int p_height) {
    level_index = p_level_index;
    gewoelbe_nr = p_gewoelbe_nr;
    width = p_width;
    height = p_height;
}

bool DungeonLevelData::is_in_bounds(Int row, Int col) {
    return row >= 0 && row < height && col >= 0 && col < width;
}

Ref<DungeonCellData> DungeonLevelData::get_cell(Int row, Int col) {
    if (!is_in_bounds(row, col)) {
        return nullptr;
    }
    Int index = row * width + col;
    if (index < 0 || index >= cells.size()) {
        return nullptr;
    }
    return cells[index];
}

// Sicherer Fallback: WALL fuer jede Koordinate ausserhalb des Rasters oder
// eine unvollstaendig geladene Zellenliste (siehe Klassendoku).
Int DungeonLevelData::get_tile_code(Int row, Int col) {
    Ref<DungeonCellData> cell = get_cell(row, col);
    return cell != nullptr ? cell->tile_code : DungeonCellData::WALL;
}

Int DungeonLevelData::cell_count() {
    return cells.size();
}

static const ClassBinder<DungeonLevelData> binder_DungeonLevelData(
    "DungeonLevelData", "res://scripts/dungeon3d/dungeon_level_data.gd", [](ClassInfo& c) {
        c.field("level_index", &DungeonLevelData::level_index);
        c.field("gewoelbe_nr", &DungeonLevelData::gewoelbe_nr);
        c.field("width", &DungeonLevelData::width);
        c.field("height", &DungeonLevelData::height);
        c.field("cells", &DungeonLevelData::cells);
        c.method("cell_count", &DungeonLevelData::cell_count);
    });

}  // namespace ddd
