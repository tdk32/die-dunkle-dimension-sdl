// Uebersetzt aus scripts/locations/location_map_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Rechteckiges Tileraster einer Ortsinnenkarte (z.B. Druidenhuette), samt
// Begehbarkeitsregel je Tile-Wert, Spielerstart, Ausgang und festen NPCs.
// Reine Datenklasse ohne Datei- oder Zeichenlogik, analog zu MapData.
class LocationMapData : public RefCounted {
    DDD_CLASS(LocationMapData, RefCounted)
public:
    Int area_id = 0;
    Int width = 0;
    Int height = 0;
    String tileset_path;
    TypedArray<PackedInt32Array> tiles;
    Vector2i player_start = Vector2i::ZERO;
    Int player_marker_raw_value = -1;
    Vector2i exit_position = Vector2i::ZERO;
    // Startaufstellung aus der Kartendatei. Bleibt unveraendert -- die aktuelle
    // Position eines NPC steht in `_npc_positions` und wird ueber
    // get_npc_position()/set_npc_position() gefuehrt, damit bewegliche NPCs
    // (Original ddd.twnb.prg Z. 300-390) die Kartendatei nicht umschreiben.
    TypedArray<Dictionary> npcs;
    TypedArray<Vector2i> _npc_positions;
    Dictionary _walkable_by_value;
    Dictionary _atlas_index_by_value;

    bool is_in_bounds(Vector2i pos);
    Int get_tile_id(Vector2i pos);
    void set_tile_info(Int value, Int atlas_index, bool walkable);
    Int get_atlas_index(Int value);
    Int get_atlas_tile_count();
    bool is_walkable(Int value);
    void reset_npc_positions();
    Int npc_count();
    Dictionary get_npc(Int index);
    bool is_npc_movable(Int index);
    Vector2i get_npc_position(Int index);
    void set_npc_position(Int index, Vector2i pos);
    Dictionary get_npc_at(Vector2i pos);
    void _ensure_npc_positions();
    bool is_position_blocked(Vector2i pos);
};

}  // namespace ddd
