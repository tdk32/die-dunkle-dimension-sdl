// Uebersetzt aus scripts/world/world_search_dot_cadence.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Wartezeit zwischen den fuenf SUCHEN-Punkten auf der WELTKARTE
// (ddd.twna.prg Z. 426):
//
//     PRINT"SUCHEN";:FORI=1TO5:PRINT".";:WAIT2568,48:WAIT2568,12:NEXT
//
// Das ist keine Zaehlschleife, sondern zweimal `WAIT` auf **dieselbe**
// Speicherzelle: `2568` = `$0A08` = Reihe 0 des animierten Wasserzeichens
// `$41` (der Zeichensatz liegt zur Laufzeit ab `$0800`, also
// `$0800 + 8*$41`). Der Wasser-Animations-IRQ (ddd.asmb.asm `$101B`-`$1082`,
// eingehaengt in CINV) schiebt den Block der acht Zeichen `$41`-`$48` alle
// 12 IRQs um eine Reihe weiter; diese Zelle laeuft dadurch zyklisch durch
// 16 Werte. Die Punkte erscheinen deshalb NICHT gleichmaessig.
//
// `WAIT` prueft sofort und blockiert dann, solange
// `(PEEK(adresse) AND maske) = 0` ist.
//
// Vollstaendige Herleitung und Messung: docs/search_dot_delay_analysis.md.
// Der Stadt-Ableger derselben Ausgabe ist eine gewoehnliche Zaehlschleife und
// deshalb gleichmaessig -- siehe CityController.SEARCH_DOT_DELAY_SECONDS.
class WorldSearchDotCadence : public RefCounted {
    DDD_CLASS(WorldSearchDotCadence, RefCounted)
public:
    // Byte-Folge an `$0A08` je Animationsschritt, aus `ddd.chra.prg` durch
    // Nachsimulation der Original-Schiebe-/Swizzle-Routine gewonnen (siehe
    // Analysedokument Abschnitt 3). Zykluslaenge 16, nicht 8 -- die Zeichen
    // `$41` und `$43` tauschen beim Umlauf ihre Reihen.
    static const TypedArray<Int>& ANIMATION_CELL_SEQUENCE();
    // Z. 426: erst `WAIT2568,48`, dann `WAIT2568,12`.
    static constexpr Int FIRST_WAIT_MASK = 48;
    static constexpr Int SECOND_WAIT_MASK = 12;
    // Z. 426 `FORI=1TO5`.
    static constexpr Int DOT_COUNT = 5;
    // Portsicherung: die beiden Masken treffen in der Folge oben garantiert, ein
    // Umlauf genuegt. Das Budget verhindert eine Endlosschleife, falls die Folge
    // je veraendert wird.
    static constexpr Int MAX_STEPS_PER_WAIT = 64;

    static Int phase_at(double seconds);
    static TypedArray<Int> step_counts(Int start_phase);
    static TypedArray<double> delays_seconds(Int start_phase);
    static double total_seconds(Int start_phase);
    static Int _steps_until(Int phase, Int mask, Int minimum_steps);
};

}  // namespace ddd
