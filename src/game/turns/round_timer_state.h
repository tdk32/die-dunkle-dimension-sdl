// Uebersetzt aus scripts/turns/round_timer_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Zustaende des Rundentimers (siehe
// docs/original_round_timer_and_auto_wait_analysis.md). Original-Mechanik:
// `ddd.twna.prg` Z. 9/13/14 -- ein reiner Iterationszaehler `Z`, der bei
// jedem Hauptschleifendurchlauf auf 0 zurueckgesetzt wird und bei
// Ueberschreiten eines festen Grenzwerts denselben Codepfad wie die
// manuelle WARTEN-Aktion (Leertaste) ausloest. Diese Klasse bildet das
// Godot-Aequivalent als expliziten Zustandsautomaten ab, damit Pausen/
// Doppelschutz nicht ueber verstreute Bools laufen.
class RoundTimerState : public RefCounted {
    DDD_CLASS(RoundTimerState, RefCounted)
public:
    struct State {
        static constexpr Int IDLE = 0;                 // Noch nie gestartet (z.B. vor dem ersten Weltkarten-Frame).
        static constexpr Int RUNNING = 1;              // Zaehlt aktiv, keine Pausegruende aktiv.
        static constexpr Int PAUSED = 2;               // Mindestens ein Pausegrund aktiv (siehe RoundTimerService.pause_reasons).
        static constexpr Int EXPIRED = 3;              // Zeit abgelaufen, Auto-Wait-Anfrage noch nicht bestaetigt.
        static constexpr Int AUTO_WAIT_REQUESTED = 4;  // Aufrufer wurde ueber advance() informiert, wartet auf acknowledge_auto_wait().
        static constexpr Int RESOLVING = 5;            // Auto-Wait wird gerade als Aktion ausgefuehrt (Doppelschutz waehrend WorldTurn).
        static constexpr Int RESETTING =
            6;  // Kurzzustand waehrend reset() -- fuer Tests/Debug sichtbar, sofort gefolgt von RUNNING/PAUSED.
    };

    static String name_for(Int state);
};

}  // namespace ddd
