// Uebersetzt aus scripts/world/world_lava_service.gd
#pragma once

#include "engine/engine.h"
#include "game/map/world_tile_types.h"

namespace ddd {

class CharacterData;
class GameFlagState;
class WorldLavaResult;

// Lava auf der WELTKARTE (DDD-Quellcode.bas Z. 6 und 284-290).
//
// ```
// 6   IFPEEK(2)=10GOTO284                  -> Kachel unter dem Spieler ist Lava
// 284 IFPEEK(49348)GOTO7                   -> Feuerring: folgenlos
// 285 ... "LAVA VERBRENNT" / "DICH!" : HP=HP-30 : IFHP<1THENK=4:GOTO530
// 286-289 SYS4621/4563/4751/4685           -> Rueckschub in die Gegenrichtung
// 290 GOSUB466:GOTO4
// ```
//
// **Nicht zu verwechseln mit `LavaHazardService`** (scripts/fire_castle/):
// das ist die Lava IN Burg Fulgar aus `ddd.twno.prg` und folgt anderen
// Regeln -- dort rettet der Feuerdaemon den Spieler, man kann nicht
// sterben, und der Text lautet "HEISSE LAVA VERBRENNT DICH!". Auf der
// Weltkarte toetet die Lava tatsaechlich (Todesursache `K=4`,
// Z. 533 "VERBRANNT").
//
// Die Pruefung laeuft in der Hauptschleife NACH der Bewegung (Z. 6) --
// der Schritt auf die Lava findet also statt, erst danach kommen Schaden
// und Rueckschub. Und weil Z. 290 auf `GOTO4` endet, wird in dieser Runde
// KEIN Begegnungswurf mehr ausgefuehrt.
class WorldLavaService : public RefCounted {
    DDD_CLASS(WorldLavaService, RefCounted)
public:
    // Z. 6: nur Kachel 10.
    static constexpr Int LAVA_TILE_ID = WorldTileTypes::Id::TERRAIN_LAVA;
    // Z. 285: `HP=HP-30`.
    static constexpr Int DAMAGE = 30;
    // Z. 284: `PEEK(49348)` -- der Feuerring aus Burg Fulgar.
    inline static const String FIRE_RING_FLAG = "original_49348_feuerring_obtained"_s;

    static bool burns(Int tile_id, Ref<GameFlagState> flag_state);
    static Ref<WorldLavaResult> evaluate(
        Int tile_id, Ref<CharacterData> character, Ref<GameFlagState> flag_state, Vector2i position, Vector2i direction);
    static bool _has_fire_ring(Ref<GameFlagState> flag_state);
};

}  // namespace ddd
