// Uebersetzt aus scripts/locations/location_npc_movement_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class LocationMapData;

// Zufallsbewegung beweglicher NPCs in einer Ortsinnenkarte -- 1:1 nach
// ddd.twnb.prg Zeilen 300-390 (die beiden Katzen der Druidenhuette):
//
// ```basic
// 300 FORI=0TO1:J=INT(4*RND(TI)):DX=X(I)+(J=0)-(J=1):DY=Y(I)+(J=2)-(J=3)
// 310 J=832+DX+11*DY:IFDX<.ORDY<.ORDX>10ORDY>10ORPEEK(J)>20ORPEEK(J)=9GOTO390
// 320 POKE832+X(I)+11*Y(I),Z(I):X(I)=DX:Y(I)=DY:Z(I)=PEEK(J):POKEJ,74
// 390 NEXT:RETURN
// ```
//
// Jeder bewegliche NPC würfelt pro Zyklus **genau einmal** eine der vier
// Himmelsrichtungen. Ist das Zielfeld belegt, bleibt er stehen -- es wird
// **kein** zweiter Versuch unternommen (im Original springt Zeile 310 direkt
// auf `NEXT`).
class LocationNPCMovementService : public RefCounted {
    DDD_CLASS(LocationNPCMovementService, RefCounted)
public:
    // Reihenfolge exakt wie im Original: `J=0` zieht X um 1 ab (Westen), `J=1`
    // addiert 1 (Osten), `J=2` zieht Y ab (Norden), `J=3` addiert (Sueden).
    static const TypedArray<Vector2i>& DIRECTIONS();
    // Original: `PEEK(J)=9` -- die Innenwand blockiert, obwohl ihr Wert unter der
    // allgemeinen Schwelle liegt.
    static constexpr Int WALL_TILE_VALUE = 9;
    // Original: `PEEK(J)>20`. Der Kartenpuffer des Originals enthaelt auch die
    // Figurenmarker, weshalb dieselbe Schwelle Moebel (72-75, 83, 84), den
    // Schriftzug (76-82) UND Spieler/Cerfax/die andere Katze abdeckt. In dieser
    // Umsetzung stehen die Figuren nicht im Gelaenderaster, daher wird die
    // Belegung zusaetzlich ueber die Laufzeitpositionen geprueft.
    static constexpr Int BLOCKING_TILE_THRESHOLD = 20;

    Ref<RandomNumberGenerator> rng;

    void _init(Ref<RandomNumberGenerator> p_rng = nullptr);
    TypedArray<Int> process_turn(Ref<LocationMapData> map_data, Vector2i player_position);
    Vector2i direction_for_roll(Int roll);
    bool is_blocked(Ref<LocationMapData> map_data, Vector2i target, Vector2i player_position, Int moving_npc_index = -1);
};

}  // namespace ddd
