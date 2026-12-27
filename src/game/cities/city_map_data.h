// Uebersetzt aus scripts/cities/city_map_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CityNPCRuntimeState;

class CityMapData : public RefCounted {
    DDD_CLASS(CityMapData, RefCounted)
public:
    Int schema_version = 0;
    String city_id;
    Int area_id = 0;
    String display_name;
    Int width = 0;
    Int height = 0;
    Int tile_size = 16;
    TypedArray<PackedInt32Array> tiles;
    Array collision_grid;
    TypedArray<Dictionary> entry_positions;
    TypedArray<Dictionary> exit_positions;
    TypedArray<Dictionary> npc_spawns;
    TypedArray<Ref<CityNPCRuntimeState>> npc_runtime_states;
    PackedInt32Array walkable_tile_values;
    // Tiles, die nur beim Schritt nach OSTEN blockieren (Z. 234 der
    // Ortstreiber von Muspel und Mubrak: `...ORJ=6ORJ>11`). In allen anderen
    // Staedten leer -- dort ist Z. 234 mit Z. 210/220/230 wortgleich.
    PackedInt32Array east_blocked_tile_values;
    // Waagerechte Bewegungsgrenze eines Ortes (`movement_bounds` in der
    // Kartendatei). `ddd.twnq.prg` ist der einzige Treiber, der sie hat:
    //
    //     230 PRINT"WESTEN{13}":J=PEEK(891):IFJ>11ORJ<10ORX=.GOTO214
    //     234 PRINT"OSTEN{13}":J=PEEK(893):IFJ>11ORJ<10ORX=32GOTO214
    //
    // `X` ist die SPIELERspalte, nicht die Zielspalte -- die Sperre haengt also
    // an der Bewegungsrichtung. Nord und Sued kennen sie nicht (Z. 210/220).
    // Die Schaedelfeste ist 35 Spalten breit; die Spalten 33 und 34 sind damit
    // unerreichbar, obwohl dort je 15 begehbare Zellen liegen (Nr. 99).
    //
    // `-1` heisst "keine Grenze" -- so verhalten sich alle uebrigen Orte
    // unveraendert.
    Int movement_bound_x_min = -1;
    Int movement_bound_x_max = -1;

    bool is_inside(Vector2i position);
    Vector2i wrap_position(Vector2i position);
    Int get_tile(Vector2i position);
    void set_tile(Vector2i position, Int value);
    void replace_tile(Vector2i position, Int value);
    String get_collision(Vector2i position);
    bool is_walkable(Vector2i position, Vector2i direction = Vector2i::ZERO);
    bool is_horizontal_move_allowed(Vector2i from, Vector2i direction);
    bool is_exit(Vector2i position);
    Int get_exit_travel_mode(Vector2i position);
    Vector2i get_entry_position(String entry_id = "south_gate"_s);
    String get_exit_prompt(Vector2i position);
    TypedArray<String> get_exit_prompt_lines(Vector2i position);
    TypedArray<Dictionary> get_npc_spawns();
    void set_npc_runtime_states(TypedArray<Ref<CityNPCRuntimeState>> states);
    void clear_npc_runtime_states();
    TypedArray<Ref<CityNPCRuntimeState>> get_npc_runtime_states();
    TypedArray<Dictionary> get_npc_draw_entries();
    Dictionary get_speaker_at(Vector2i target, Vector2i player_position);
    Dictionary _spawn_by_id(String npc_id);
    Dictionary get_npc_at(Vector2i position);
};

}  // namespace ddd
