// Uebersetzt aus scripts/magic/bannbrecher_effect_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CityMapData;
class MapMutationService;

// Kartenwirkung des BANNBRECHERs (Zauber-ID 5). Drei Orte haben je einen
// eigenen Ablauf ab Zeile 3000, der bis Z. 3018 wortgleich ist und sich
// erst in Z. 3020 unterscheidet -- siehe
// docs/non_combat_spell_world_effects_analysis.md Abschnitt 3.2:
//
//   twnk Tempel des Weissen Zirkels
//     3020 FORI=6262TO6411:IFPEEK(I)=.THENPOKEI,11
//   twnl Turm des Schwarzen Zirkels
//     3020 FORI=6332TO6411:IFPEEK(I)=.THENPOKEI,11
//   twnq Schaedelfeste
//     3020 H=5934+35*Y+X:FORI=0TO10:H=H+35
//     3021 FORJ=-5TO5:IFPEEK(H+J)=.THENPOKEH+J,11
//
// Regel in allen drei Faellen gleich: Kachel 0 wird zu Kachel 11, alles
// andere bleibt. 35 ist die Kartenbreite, 6144 (`$1800`) die Kartenbasis
// im C64-RAM -- am 2026-08-09 live gegengeprueft: `LOAD"DDD.MAPQ",8,1`
// laedt 1505 Bytes nach `$1800`, byteidentisch mit
// `data/skull_keep/skull_keep.json`.
//
// KEIN ZUSTAND. Die Wirkung lebt ausschliesslich im Kartenpuffer und
// endet mit dem Ortswechsel: `ddd.konj.prg` Z. 60 laedt bei JEDEM
// Ortswechsel `DDD.MAP<X>` neu nach `$1800`, und der Spielstand
// (`twna` Z. 462) enthaelt nur 209 Bytes ab `$C000`, nicht die Karte.
// Deshalb fuehrt auch der Port hier kein Flag -- siehe
// docs/bannbrecher_persistence_measurement.md.
//
// Die Schaedelfeste ist die einzige spielerrelative Variante. `5934` ist
// NICHT die Kartenbasis, sondern `6144 - 6*35`; mit dem `H=H+35` vor der
// ersten Schreiboperation ergibt sich ein **um den Spieler zentrierter**
// 11x11-Block (Zeilen Y-5..Y+5, Spalten X-5..X+5). Gegenprobe an der
// Eintrittsposition (17|36): der Block trifft genau die vierfache
// Barriere in Zeile 31; mit `5934` als Kartenbasis gelesen traefe er
// ueberhaupt keine 0-Kachel.
class BannbrecherEffectService : public RefCounted {
    DDD_CLASS(BannbrecherEffectService, RefCounted)
public:
    static constexpr Int SOURCE_TILE_ID = 0;
    static constexpr Int TARGET_TILE_ID = 11;
    static constexpr Int MAP_BASE_ADDRESS = 6144;
    // Wie viele 0-Kacheln der unberuehrte Tempelbereich enthaelt. NUR fuer
    // Datenpruefungen in Tests -- NICHT als Laufzeitwaechter: das Original
    // kennt keine Sollmenge, es schreibt jede gefundene 0-Kachel um. Ein
    // Waechter hier wuerde einen zweiten, laut Original zulaessigen Spruch
    // faelschlich sperren (siehe docs/bannbrecher_persistence_measurement.md).
    static constexpr Int WHITE_CIRCLE_EXPECTED_CHANGE_COUNT = 9;
    static constexpr Int WHITE_CIRCLE_OFFSET_START = 6262 - MAP_BASE_ADDRESS;
    static constexpr Int WHITE_CIRCLE_OFFSET_END = 6411 - MAP_BASE_ADDRESS;
    static constexpr Int BLACK_TOWER_OFFSET_START = 6332 - MAP_BASE_ADDRESS;
    static constexpr Int BLACK_TOWER_OFFSET_END = 6411 - MAP_BASE_ADDRESS;
    // twnq Z. 3020: `H=5934+35*Y+X`, also sechs Zeilen ueber dem Spieler.
    static constexpr Int SKULL_KEEP_BASE_OFFSET = 5934 - MAP_BASE_ADDRESS;
    // `FORI=0TO10` mit `H=H+35` VOR dem Schreiben, `FORJ=-5TO5`.
    static constexpr Int SKULL_KEEP_ROW_COUNT = 11;
    static constexpr Int SKULL_KEEP_COLUMN_REACH = 5;
    inline static const String LOCATION_WHITE_CIRCLE = "white_circle"_s;
    inline static const String LOCATION_BLACK_TOWER = "black_tower"_s;
    inline static const String LOCATION_SKULL_KEEP = "skull_keep"_s;

    static Dictionary preview_magic_order_map(Ref<CityMapData> map_data, String location_id, Vector2i player_position = Vector2i(-1, -1));
    static Dictionary apply_to_magic_order_map(
        Ref<CityMapData> map_data, String location_id, Ref<MapMutationService> mutation_service = nullptr,
        Vector2i player_position = Vector2i(-1, -1));
    static TypedArray<Int> skull_keep_offsets(Ref<CityMapData> map_data, Vector2i player_position);
    static TypedArray<Int> _range_offsets(Int range_start, Int range_end);
    static Int _count_matching_source_tiles(Ref<CityMapData> map_data, TypedArray<Int> offsets);
};

}  // namespace ddd
