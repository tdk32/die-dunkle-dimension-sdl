// Uebersetzt aus scripts/combat/combat_escape_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnis einer Fluchtberechnung (CombatEscapeService.resolve_escape(), siehe
// docs/combat_escape_analysis.md Abschnitt 4/11). Reine Datenklasse, analog
// zu CombatActionResult/CombatCompletionResult -- keine Zustandsaenderung.
class CombatEscapeResult : public RefCounted {
    DDD_CLASS(CombatEscapeResult, RefCounted)
public:
    // true, sobald der Fluchtschritt ausgeloest wurde (Analyse Abschnitt 2.1:
    // deterministisch, kein Fehlschlag moeglich, sobald der Rand ueberschritten
    // wird).
    bool triggered = false;
    // Summe der experience_reward-Werte aller noch lebenden Gegner (Analyse
    // Abschnitt 4.1, Z. 150: "L=L-PEEK(50634+M(I))"), als positiver Wert -- wird
    // vom Aufrufer von character.experience abgezogen.
    Int experience_penalty = 0;
    // actor_instance_id der noch lebenden Gegner, die durch die Flucht ohne Tod
    // und ohne Beute aus dem Kampf entfernt werden (Analyse Abschnitt 4.1/5).
    TypedArray<String> penalized_enemy_ids;
    // Originaltext (Analyse Abschnitt 8): "-- DU FLIEHST --", danach -- immer,
    // auch bei experience_penalty == 0 (kein bedingter Sprung im Original) --
    // die Strafmeldung.
    TypedArray<String> messages;
};

}  // namespace ddd
