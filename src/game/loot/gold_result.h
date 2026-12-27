// Uebersetzt aus scripts/loot/gold_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnis einer Goldgutschrift ODER eines Goldabzugs (siehe
// GoldService.add_gold()/remove_gold(), docs/combat_loot_analysis.md
// Abschnitt 4, docs/merchant_system_analysis.md Abschnitt 7). Reine
// Datenklasse, von beiden Operationen gemeinsam genutzt (kein Grund fuer
// zwei fast identische Ergebnisklassen).
//
// `messages` zeigt originalgetreu immer den VOLLEN gewuerfelten Betrag
// (DDD-Quellcode.bas Z. 256 druckt G, bevor die Obergrenze in Z. 257
// angewendet wird) -- `gold_added` kann bei `capped=true` kleiner als der
// urspruenglich gewuerfelte Betrag sein (siehe GoldService).
class GoldResult : public RefCounted {
    DDD_CLASS(GoldResult, RefCounted)
public:
    Int gold_before = 0;
    Int gold_added = 0;
    Int gold_after = 0;
    bool capped = false;
    // Nur von GoldService.remove_gold() befuellt (Auftrag Merchant-Stufe 2.9).
    // Original kennt keine Untergrenze ausser 0 -- IFGP<ZGOTO... verhindert im
    // Original bereits vorher jeden negativen Zustand (siehe
    // docs/merchant_system_analysis.md Abschnitt 3/7), kein Sonderfall noetig.
    Int gold_removed = 0;
    bool insufficient_gold = false;
    // Original kennt keinen Ueberlauf (Saettigung vor dem Schreiben, siehe
    // Analyse Abschnitt 4) -- Feld bleibt trotzdem als strukturierte
    // Diagnoseinformation vorbereitet, immer false im aktuellen Codepfad.
    bool overflow = false;
    bool applied = false;
    TypedArray<String> messages;
    TypedArray<String> errors;
};

}  // namespace ddd
