#include "game/progression/progression_catalog.h"

#include "game/character/character_data.h"
#include "game/progression/progression_data.h"

namespace ddd {

Int ProgressionCatalog::get_max_level() {
    return ProgressionData::MAX_LEVEL;
}

bool ProgressionCatalog::is_max_level(Int level) {
    return ProgressionData::is_max_level(level);
}

// Erfahrung, um `level` zu erreichen. Ungueltige Stufen (< 1) werden auf
// Stufe 1 (Schwelle 0) begrenzt, Stufen oberhalb MAX_LEVEL auf MAX_LEVEL.
Int ProgressionCatalog::get_threshold_for_level(Int level) {
    Int clamped = clampi(level, 1, ProgressionData::MAX_LEVEL);
    return ProgressionData::get_threshold_for_level(clamped);
}

// Schwelle fuer den naechsten Stufenaufstieg, oder -1 auf Maximalstufe
// (kein weiterer Aufstieg moeglich).
Int ProgressionCatalog::get_next_level_threshold(Int level) {
    if (is_max_level(level)) {
        return -1;
    }
    return get_threshold_for_level(level + 1);
}

// Ermittelt die hoechste Stufe, die mit `experience` Erfahrungspunkten
// erreicht ist (nicht ueber MAX_LEVEL hinaus).
Int ProgressionCatalog::get_level_for_experience(Int experience) {
    Int level = 1;
    while (level < ProgressionData::MAX_LEVEL && experience >= get_threshold_for_level(level + 1)) {
        level += 1;
    }
    return level;
}

Int ProgressionCatalog::get_attribute_cap() {
    return ProgressionData::ATTRIBUTE_CAP;
}

// Anzahl theoretisch verfuegbarer Stufenaufstiege, rein aus `experience`
// und `level` berechnet (siehe docs/progression_system_analysis.md
// Abschnitt 5, Punkt 2: "Erkennen eines moeglichen Stufenaufstiegs").
// Veraendert `character` nicht. Kann bei grossen Erfahrungssprancen > 1
// sein, ohne dass bereits ein Aufstieg stattgefunden haette.
Int ProgressionCatalog::get_available_level_ups(Ref<CharacterData> character) {
    if (character == nullptr) {
        return 0;
    }
    Int reachable_level = get_level_for_experience(character->experience);
    return maxi(reachable_level - character->level, 0);
}

bool ProgressionCatalog::can_level_up(Ref<CharacterData> character) {
    return get_available_level_ups(character) > 0;
}

static const ClassBinder<ProgressionCatalog> binder_ProgressionCatalog(
    "ProgressionCatalog", "res://scripts/progression/progression_catalog.gd", [](ClassInfo&) {

    });

}  // namespace ddd
