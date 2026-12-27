// Uebersetzt aus scripts/dungeon3d/dungeon_move_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnisstruktur eines einzelnen Bewegungs-/Drehversuchs
// (DungeonMovementService). Reine Diagnosedaten, keine Anzeigelogik.
class DungeonMoveResult : public RefCounted {
    DDD_CLASS(DungeonMoveResult, RefCounted)
public:
    inline static const String MOVED = "moved"_s;
    inline static const String TURNED = "turned"_s;
    inline static const String BLOCKED_WALL = "blocked_wall"_s;
    inline static const String BLOCKED_LOCKED = "blocked_locked"_s;

    String outcome;
    // Die Meldung als ORIGINAL-PRINT-Zeilen (16 Zeichen), nicht als Satz --
    // `twnm`/`twnp` Z. 214/216 drucken "DIE TÜR LÄSST" / "SICH NICHT" /
    // "ÖFFNEN." in drei Schritten (Abweichung Nr. 118). `message` bleibt als
    // Einzelzeilen-Bequemlichkeit erhalten und liefert die erste Zeile.
    TypedArray<String> message_lines;
    // Die erste Meldungszeile. Fuer Aufrufer, die nur wissen wollen, OB etwas
    // gemeldet wurde -- wer sie anzeigt, nimmt `message_lines`.
    String message;

    String get_message();
    static Ref<DungeonMoveResult> make(String p_outcome, Variant p_message = ""_s);
    bool is_blocked();
};

}  // namespace ddd
