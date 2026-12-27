// Uebersetzt aus scripts/progression/experience_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnis einer Erfahrungsgutschrift (siehe ProgressionService.
// grant_experience(), docs/progression_system_analysis.md Abschnitt 6).
// Reine Datenklasse. Traegt nur die ERKENNUNG eines moeglichen
// Stufenaufstiegs -- niemals dessen Anwendung (kein `levels_gained`, kein
// `level_up_results`: `level_before`/`level_after` sind im normalen Kampf
// immer identisch, siehe ProgressionService-Klassendoku).
class ExperienceResult : public RefCounted {
    DDD_CLASS(ExperienceResult, RefCounted)
public:
    Int experience_before = 0;
    Int experience_gained = 0;
    Int experience_after = 0;
    Int level_before = 0;
    // Bleibt im normalen Kampf identisch zu level_before -- grant_experience()
    // veraendert CharacterData.level nicht (siehe
    // docs/progression_system_analysis.md Abschnitt 3).
    Int level_after = 0;
    // true, sobald mindestens ein Stufenaufstieg theoretisch verfuegbar waere
    // (siehe ProgressionCatalog.can_level_up()). Bedeutet NICHT, dass ein
    // Aufstieg stattgefunden hat -- der bleibt dem kuenftigen Koenig-NPC
    // vorbehalten.
    bool level_up_available = false;
    // Anzahl theoretisch verfuegbarer Aufstiege (siehe
    // ProgressionCatalog.get_available_level_ups()).
    Int available_level_ups = 0;
    // Schwelle fuer den naechsten Aufstieg, -1 auf Maximalstufe.
    Int next_level_threshold = -1;
    bool reached_max_level = false;
    // false, wenn die Gutschrift abgelehnt wurde (negativer Betrag,
    // siehe ProgressionService.grant_experience()).
    bool applied = false;
    bool duplicate_prevented = false;
    TypedArray<String> messages;
};

}  // namespace ddd
