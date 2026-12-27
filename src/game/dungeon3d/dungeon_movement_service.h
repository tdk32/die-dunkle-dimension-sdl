// Uebersetzt aus scripts/dungeon3d/dungeon_movement_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class DungeonLevelData;
class DungeonMoveResult;
class DungeonRuntimeState;

// Reine Logik: prueft/validiert Vorwaerts-/Drehbewegung innerhalb einer
// Dungeon-Ebene (Original Zeile 120-230, siehe
// docs/original_3d_dungeon_movement_and_turn_order.md Abschnitt 1/2).
// Kein Node, keine Redraw-/Sound-/Kampflogik, kein RNG (Fallen/Begegnungen
// leben in DungeonTurnProcessor).
class DungeonMovementService : public RefCounted {
    DDD_CLASS(DungeonMovementService, RefCounted)
public:
    inline static const String MSG_WALL = "RUMMS!"_s;
    // Z. 214/216 -- DREI Zeilen, und die dritte steht in einer eigenen
    // BASIC-Zeile mit derselben Bedingung davor (Abweichung Nr. 118).
    static const TypedArray<String>& MSG_LOCKED_LINES();
    // Die zwei Klaenge der Bewegung (data/audio/sound_effect_events.json).
    //
    // Z. 212 ruft `GOSUB30053` -- den Wandstoss mit dem roten Bildschirmblitz;
    // der steht dort auf DERSELBEN Zeile wie die SID-Zugriffe
    // (`POKE53281,2:SYS6041:…:POKE53281,.`) und kommt deshalb aus dem Effekt
    // heraus, nicht aus dem Aufrufer.
    //
    // **Die verschlossene Tuer ist stumm**: Z. 214/216 drucken nur "DIE TÜR
    // LÄSST SICH NICHT ÖFFNEN." und springen mit `GOTO100` zurueck, ohne eine
    // Klangunterroutine zu rufen. Zwei Arten von "blockiert", nur eine klingt.
    inline static const String SOUND_STEP = "dungeon_step"_s;
    inline static const String SOUND_BUMP_INTO_WALL = "dungeon_bump_into_wall"_s;

    static Ref<DungeonMoveResult> try_move_forward(Ref<DungeonLevelData> level, Ref<DungeonRuntimeState> state);
    static Ref<DungeonMoveResult> turn(Ref<DungeonRuntimeState> state, Int new_facing);
    static Ref<DungeonMoveResult> leave_special_room(Ref<DungeonRuntimeState> state);
};

}  // namespace ddd
