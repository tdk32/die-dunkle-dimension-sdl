// Uebersetzt aus scripts/cities/city_gate_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ein Stadttor, das den Durchgang gegen Gold freigibt. Bislang gibt es
// genau eines: Mubraks Suedtor (ddd.twnj.prg Z. 402, 1001-1011).
//
// Zwei Wachen stehen im Tor und treten nach der Zahlung zur Seite. Das
// Original erledigt das mit vier POKEs in den Kartenpuffer (Z. 1010):
//
//     POKE7385,8:POKE7386,8:POKE7384,21:POKE7387,21
//
// Kartenbasis 6144 (`$1800`), Offset `y*35 + x` -- also `(16|35)` und
// `(17|35)` werden Boden, `(15|35)` und `(18|35)` werden Wachenfelder.
// Jedes `guard_move` beschreibt genau eines dieser Paare und deckt damit
// Tile, Begehbarkeit und NPC-Position in einem ab.
class CityGateData : public RefCounted {
    DDD_CLASS(CityGateData, RefCounted)
public:
    String gate_id;
    String city_id;
    // Z. 402: `IFH=1ANDN$="STAD"GOTO1001`.
    String keyword = "STAD"_s;
    // Z. 1001 beginnt mit `PRINT"T"` -- aus STAD wird sichtbar STADT.
    String keyword_echo = "T"_s;
    // `H=1` -- jede Wache der Stadt nimmt das Geld, nicht nur die beiden im
    // Tor.
    String guard_role = "guard"_s;
    // Z. 1009: `Z=50:GOSUB9000`.
    Int price = 50;
    Int gate_tile_value = 21;
    Int floor_tile_value = 8;
    // Je Eintrag: `from` (Wachenfeld im Tor), `to` (Ausweichfeld), `npc_id`.
    TypedArray<Dictionary> guard_moves;
    // Z. 1002 prueft genau dieses Feld: `IFPEEK(7385)<>21GOTO400`.
    Vector2i open_check_position = Vector2i::ZERO;
    String source_reference;
    String confidence;

    static Ref<CityGateData> from_dictionary(Dictionary entry);
    static Vector2i _position(Variant raw);
};

}  // namespace ddd
