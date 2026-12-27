// Uebersetzt aus scripts/combat/combat_completion_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CombatCompletionResult;
class CombatState;
class ExperienceResult;

// Verarbeitet den regulaeren Abschluss eines beendeten Kampfes (Sieg oder
// Niederlage) und liefert ein CombatCompletionResult (Aufgabenstufe 3,
// siehe docs/combat_completion_analysis.md). Reine Logikklasse -- kein
// Szenenwechsel, keine UI-Ausgabe (das uebernimmt CombatFieldController).
// Erfahrung selbst ist zu diesem Zeitpunkt bereits vollstaendig verarbeitet
// (Aufgabenstufe 2: sofortige Gutschrift pro Toetung) -- diese Klasse fasst
// nur zusammen und berichtet. Stufenaufstieg wird hier NICHT angewendet
// (siehe docs/progression_system_analysis.md Abschnitt 3): ein moeglicher
// Aufstieg bleibt dem Koenig vorbehalten -- der Kampf schreibt nur
// Erfahrung gut. `ProgressionService.apply_level_up_at_king()` wird von
// dieser Klasse nie aufgerufen; ihr einziger Produktionsaufrufer ist
// `KingConversation` (Formulierung 2026-08-21 nachgezogen, der Koenig ist
// seit langem nicht mehr "kuenftig" -- Abweichung Nr. 121).
class CombatCompletionService : public RefCounted {
    DDD_CLASS(CombatCompletionService, RefCounted)
public:
    static Ref<CombatCompletionResult> complete(Ref<CombatState> combat);
    static void _process_loot(Ref<CombatState> combat);
    static Ref<ExperienceResult> _build_experience_summary(Ref<CombatState> combat);
    static TypedArray<String> _build_messages(Ref<CombatState> combat);
    static TypedArray<String> _build_loot_messages(Ref<CombatState> combat);
};

}  // namespace ddd
