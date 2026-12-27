// Uebersetzt aus scripts/progression/level_up_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnis genau eines Stufenaufstiegs beim Koenig (siehe
// ProgressionService.apply_level_up_at_king(),
// docs/king_level_up_analysis.md). Ein Koenigsbesuch kann mehrere Stufen
// auf einmal vergeben und liefert dann mehrere dieser Ergebnisse in
// KingLevelUpResult.level_up_results. Reine Datenklasse.
//
// KORRIGIERT 2026-08-21 (Abweichung Nr. 121): hier stand "Vorbereitung fuer
// den kuenftigen Koenig-NPC ... wird von KEINEM Produktionscodepfad erzeugt
// ... liefert aktuell immer applied=false". Der Koenig ist gebaut, der
// Aufstieg wird angewendet und `applied` ist im Erfolgsfall true.
class LevelUpResult : public RefCounted {
    DDD_CLASS(LevelUpResult, RefCounted)
public:
    Int level_before = 0;
    Int level_after = 0;
    bool applied = false;
    String error;
    Int vitality_before = 0;
    Int vitality_after = 0;
    Int vitality_max_before = 0;
    Int vitality_max_after = 0;
    Int astral_before = 0;
    Int astral_after = 0;
    Int astral_max_before = 0;
    Int astral_max_after = 0;
    Int attack_before = 0;
    Int attack_after = 0;
    Int parry_before = 0;
    Int parry_after = 0;
    Int strength_before = 0;
    Int strength_after = 0;
    Int dexterity_before = 0;
    Int dexterity_after = 0;
    Int intelligence_before = 0;
    Int intelligence_after = 0;
    Int charisma_before = 0;
    Int charisma_after = 0;
    Int pending_combat_training_before = 0;
    Int pending_combat_training_after = 0;
    Int pending_attribute_training_before = 0;
    Int pending_attribute_training_after = 0;
    // Namen der per RNG gewaehlten Werte (z.B. ["attack", "strength",
    // "charisma"]) -- Diagnose-/Testfeld, siehe docs/progression_system_analysis.md
    // Abschnitt 4 (ein Kampfwert, zwei Eigenschaftswerte, per RNG gewaehlt).
    TypedArray<String> random_rolls;
    TypedArray<String> capped_fields;
    bool healing_applied = false;
    TypedArray<String> status_changes;
    TypedArray<String> messages;
};

}  // namespace ddd
