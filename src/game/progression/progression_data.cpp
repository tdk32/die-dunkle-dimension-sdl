#include "game/progression/progression_data.h"

namespace ddd {

const Dictionary& ProgressionData::THRESHOLD_ANCHORS() {
    static const Dictionary value = dict({{1, 100}, {2, 300}, {3, 600}, {20, 21000}});
    return value;
}

// Kumulative Erfahrung, um `level` zu erreichen (`level` 1..MAX_LEVEL).
// `schwelle(n) = 50 * n * (n+1)` fuer den Aufstieg von Stufe n auf n+1,
// siehe Analyse Abschnitt 2.1 -- gegen alle vier bekannten Ankerpunkte
// verifiziert (_verify_formula()).
Int ProgressionData::get_threshold_for_level(Int level) {
    if (level <= 1) {
        return 0;
    }
    Int n = level - 1;
    return 50 * n * (n + 1);
}

bool ProgressionData::is_max_level(Int level) {
    return level >= MAX_LEVEL;
}

// Verifiziert die Formel gegen die vier bekannten Handbuch-Ankerpunkte.
// Wird von Tests aufgerufen, nicht zur Laufzeit (siehe
// docs/progression_system_analysis.md Abschnitt 2.1).
bool ProgressionData::verify_formula_against_anchors() {
    for (Int level : each<Int>(THRESHOLD_ANCHORS().keys())) {
        if (get_threshold_for_level(level + 1) != THRESHOLD_ANCHORS()[level].to<Int>()) {
            return false;
        }
    }
    return true;
}

static const ClassBinder<ProgressionData> binder_ProgressionData(
    "ProgressionData", "res://scripts/progression/progression_data.gd", [](ClassInfo&) {

    });

}  // namespace ddd
