// Uebersetzt aus scripts/dragon_lair/dragon_lair_movement_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class DragonLairEncounterState;

// Bewegungslogik der Drachenhort-Arena (Original Zeile 210-223, siehe
// docs/giant_lindworm_escape_and_regeneration.md Abschnitt 1). Bildet die
// originalen Grenzformeln 1:1 auf echten X/Y-Werten ab (keine Rasterung
// auf ein abstraktes 3x2-Raster) -- entscheidend, damit "DANEBEN!" bei
// falscher Angriffsposition (siehe DragonLairCombatService) ueberhaupt
// auftreten kann.
class DragonLairMovementService : public RefCounted {
    DDD_CLASS(DragonLairMovementService, RefCounted)
public:
    struct Direction {
        static constexpr Int NORTH = 0;
        static constexpr Int SOUTH = 1;
        static constexpr Int EAST = 2;
        static constexpr Int WEST = 3;
    };
    inline static const String RESULT_MOVED = "moved"_s;
    inline static const String RESULT_BLOCKED = "blocked"_s;
    inline static const String RESULT_LEFT = "left"_s;
    inline static const String MSG_BLOCKED = "BLOCKIERT!"_s;

    static String try_move(Ref<DragonLairEncounterState> state, Int direction);
};

}  // namespace ddd
