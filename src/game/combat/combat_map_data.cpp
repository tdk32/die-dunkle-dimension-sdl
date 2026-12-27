#include "game/combat/combat_map_data.h"

namespace ddd {

bool CombatMapData::is_inside(Vector2i position) {
    return position.x >= 0 && position.y >= 0 && position.x < width && position.y < height;
}

Int CombatMapData::get_tile(Vector2i position) {
    if (!is_inside(position)) {
        return -1;
    }
    return tiles[position.y][position.x];
}

bool CombatMapData::is_walkable(Vector2i position) {
    if (!is_inside(position)) {
        return false;
    }
    return !blocked_cells.has(position);
}

bool CombatMapData::blocks_projectile(Vector2i position) {
    return projectile_blocking_cells.has(position);
}

TypedArray<Vector2i> CombatMapData::get_player_spawn_candidates() {
    return player_spawn_candidates;
}

TypedArray<Vector2i> CombatMapData::get_enemy_spawn_candidates() {
    return enemy_spawn_candidates;
}

static const ClassBinder<CombatMapData> binder_CombatMapData("CombatMapData", "res://scripts/combat/combat_map_data.gd", [](ClassInfo& c) {
    c.field("width", &CombatMapData::width);
    c.field("height", &CombatMapData::height);
    c.field("tile_size", &CombatMapData::tile_size);
    c.field("tiles", &CombatMapData::tiles);
    c.field("metadata", &CombatMapData::metadata);
});

}  // namespace ddd
