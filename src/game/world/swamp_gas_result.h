// Uebersetzt aus scripts/world/swamp_gas_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnis EINES Sumpfgas-Wurfs (siehe SwampGasService und
// docs/combat_swamp_gas_analysis.md). Zwei getrennte Flags, weil das
// Original zwei getrennte Wuerfe hat und die erste Meldung schon vor dem
// zweiten Wurf gedruckt wird:
//
//   271 IFFNR(3)>1THENRETURN                          -> gas_triggered
//   272 PRINT"SUMPFGAS!":IFGE=>FNR(20)THENRETURN       -> resisted
//   273 ...GOSUB591:PRINT"VERGIFTET!"...               -> poisoned
//
// `gas_triggered` heisst also "SUMPFGAS! wird gezeigt", NICHT "der Spieler
// wurde vergiftet" -- eine gelungene Geschicklichkeitsprobe zeigt die
// Meldung trotzdem.
class SwampGasResult : public RefCounted {
    DDD_CLASS(SwampGasResult, RefCounted)
public:
    // Der 1-zu-3-Wurf aus Z. 271/264 ist angeschlagen: "SUMPFGAS!" erscheint.
    bool gas_triggered = false;
    // Die Geschicklichkeitsprobe aus Z. 272/265 (`IFGE=>FNR(20)`) ist gelungen --
    // keine Vergiftung, keine zweite Meldung, kein Klang.
    bool resisted = false;
    // Der Giftfaktor wurde tatsaechlich erhoeht: "VERGIFTET!" und der Klang
    // (`GOSUB591`) gehoeren zu diesem Fall.
    bool poisoned = false;
    // Giftfaktor nach dem Wurf (`PEEK(49245)`-Analogon, gedeckelt bei 9).
    Int poison_level_after = 0;
};

}  // namespace ddd
