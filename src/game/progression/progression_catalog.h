// Uebersetzt aus scripts/progression/progression_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;

// Oeffentliche Abfrage-API fuer Stufenschwellen (siehe ProgressionData fuer
// die Formel/Konstanten, docs/progression_system_analysis.md). Reine
// Leseklasse -- veraendert nie CharacterData, enthaelt keine UI-Logik.
class ProgressionCatalog : public RefCounted {
    DDD_CLASS(ProgressionCatalog, RefCounted)
public:
    static Int get_max_level();
    static bool is_max_level(Int level);
    static Int get_threshold_for_level(Int level);
    static Int get_next_level_threshold(Int level);
    static Int get_level_for_experience(Int experience);
    static Int get_attribute_cap();
    static Int get_available_level_ups(Ref<CharacterData> character);
    static bool can_level_up(Ref<CharacterData> character);
};

}  // namespace ddd
