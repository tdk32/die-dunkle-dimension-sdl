#include "game/locations/location_map_data.h"

namespace ddd {

bool LocationMapData::is_in_bounds(Vector2i pos) {
    return pos.x >= 0 && pos.x < width && pos.y >= 0 && pos.y < height;
}

Int LocationMapData::get_tile_id(Vector2i pos) {
    if (!is_in_bounds(pos)) {
        push_error("LocationMapData.get_tile_id: Position %s liegt ausserhalb der Karte (%dx%d)."_s % array({pos, width, height}));
        return -1;
    }
    return tiles[pos.y][pos.x];
}

// Registriert Atlas-Index und Begehbarkeit fuer einen rohen Kartenwert.
// Wird ausschliesslich von LocationMapLoader beim Laden befuellt.
void LocationMapData::set_tile_info(Int value, Int atlas_index, bool walkable) {
    _atlas_index_by_value.set(value, atlas_index);
    _walkable_by_value.set(value, walkable);
}

Int LocationMapData::get_atlas_index(Int value) {
    return to_int(_atlas_index_by_value.get(value, -1));
}

// Anzahl der im Atlasbild enthaltenen Kacheln (ein Slot je registriertem
// Rohwert, Slot-Indizes sind luecklos 0..N-1 laut Converter-Manifest).
Int LocationMapData::get_atlas_tile_count() {
    return _atlas_index_by_value.size();
}

// Kollisionsregel aus dem Original (ddd.twnb.prg-Bewegungscode): ein
// Rohwert ist begehbar, sofern LocationMapLoader ihn beim Laden als
// begehbar markiert hat.
bool LocationMapData::is_walkable(Int value) {
    return truthy(_walkable_by_value.get(value, false));
}

// Setzt die Laufzeitpositionen aller NPCs auf ihre Startaufstellung zurueck.
// Vom Loader nach dem Befuellen von `npcs` aufzurufen.
void LocationMapData::reset_npc_positions() {
    _npc_positions.clear();
    for (Dictionary npc : npcs) {
        _npc_positions.append(Vector2i(to_int(npc.get("x"_s, -1)), to_int(npc.get("y"_s, -1))));
    }
}

Int LocationMapData::npc_count() {
    return npcs.size();
}

Dictionary LocationMapData::get_npc(Int index) {
    if (index < 0 || index >= npcs.size()) {
        return Dictionary();
    }
    return npcs[index];
}

bool LocationMapData::is_npc_movable(Int index) {
    return truthy(get_npc(index).get("movable"_s, false));
}

Vector2i LocationMapData::get_npc_position(Int index) {
    _ensure_npc_positions();
    if (index < 0 || index >= _npc_positions.size()) {
        return Vector2i(-1, -1);
    }
    return _npc_positions[index];
}

void LocationMapData::set_npc_position(Int index, Vector2i pos) {
    _ensure_npc_positions();
    if (index < 0 || index >= _npc_positions.size()) {
        return;
    }
    _npc_positions.set(index, pos);
}

Dictionary LocationMapData::get_npc_at(Vector2i pos) {
    _ensure_npc_positions();
    for (Int index = 0, index_end = _npc_positions.size(); index < index_end; ++index) {
        if (_npc_positions[index] == pos) {
            return npcs[index];
        }
    }
    return Dictionary();
}

// Sicherheitsnetz fuer Aufrufer, die LocationMapData von Hand befuellen
// (Tests) und reset_npc_positions() nicht aufgerufen haben.
void LocationMapData::_ensure_npc_positions() {
    if (_npc_positions.size() != npcs.size()) {
        reset_npc_positions();
    }
}

// Ein Zielfeld ist blockiert, wenn es ausserhalb der Karte liegt, sein
// Terrainwert nicht begehbar ist, oder ein fester NPC darauf steht.
bool LocationMapData::is_position_blocked(Vector2i pos) {
    if (!is_in_bounds(pos)) {
        return true;
    }
    if (!is_walkable(get_tile_id(pos))) {
        return true;
    }
    return !get_npc_at(pos).is_empty();
}

static const ClassBinder<LocationMapData> binder_LocationMapData(
    "LocationMapData", "res://scripts/locations/location_map_data.gd", [](ClassInfo& c) {
        c.field("area_id", &LocationMapData::area_id);
        c.field("width", &LocationMapData::width);
        c.field("height", &LocationMapData::height);
        c.field("tileset_path", &LocationMapData::tileset_path);
        c.field("tiles", &LocationMapData::tiles);
        c.field("player_start", &LocationMapData::player_start);
        c.field("player_marker_raw_value", &LocationMapData::player_marker_raw_value);
        c.field("npcs", &LocationMapData::npcs);
        c.method("get_npc_at", &LocationMapData::get_npc_at);
    });

}  // namespace ddd
