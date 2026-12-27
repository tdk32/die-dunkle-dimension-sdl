// Uebersetzt aus scripts/dragon_lair/dragon_lair_encounter_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Laufzeitzustand eines Drachenhort-Besuchs. Rein transient (siehe
// docs/giant_lindworm_escape_and_regeneration.md Abschnitt 5, "einmalig,
// nicht wiederholbar"): Original laesst abgeschlagene Koepfe bei einem
// erneuten Versuch nachwachsen (kein Fortschritt bei Flucht/Tod ausser
// der Erfahrungspunkte-Buchhaltung) -- dieser Zustand wird daher NICHT in
// GameStateData/Savegame gefuehrt, sondern nur innerhalb der laufenden
// Szene gehalten. Ob der Riesenlindwurm insgesamt schon besiegt wurde,
// ergibt sich ausschliesslich aus dem Besitz des Questgegenstands
// `dragon_claw` (siehe Original Zeile 10/5030: `K=PEEK(49358)`).
class DragonLairEncounterState : public RefCounted {
    DDD_CLASS(DragonLairEncounterState, RefCounted)
public:
    // Original-Zeilenwerte, direkt uebernommen (nicht auf ein abstraktes
    // Raster reduziert -- siehe docs/dragon_lair_existing_implementation_audit.md
    // Abschnitt 3.1 und docs/giant_lindworm_escape_and_regeneration.md
    // Abschnitt 1 fuer die vollstaendige Herleitung der Grenzwerte).
    static constexpr Int BATTLE_ROW = 9;
    static constexpr Int RETREAT_ROW = 10;
    static const TypedArray<Int>& HEAD_COLUMNS();
    static constexpr Int WEST_PILLAR_COLUMN = 2;
    static constexpr Int EAST_PILLAR_COLUMN = 7;

    // Original Zeile 20: `Y=10:X=5`.
    Int column = 5;
    Int row = RETREAT_ROW;
    TypedArray<Int> heads;

    void _init();
    bool is_in_battle_position();
    Int head_index_at_position();
};

}  // namespace ddd
