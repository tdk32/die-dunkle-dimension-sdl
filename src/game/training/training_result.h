// Uebersetzt aus scripts/training/training_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnis eines Trainingsversuchs (analog zu KingLevelUpResult). Kein
// RNG-Feld -- Training ist deterministisch (siehe
// docs/training_system_analysis.md Abschnitt "Gesicherter Befund -- RNG").
class TrainingResult : public RefCounted {
    DDD_CLASS(TrainingResult, RefCounted)
public:
    bool success = false;
    String trainer_id;
    String rule_id;
    Int target_stat = -1;
    Int point_type = -1;
    Int value_before = 0;
    Int value_after = 0;
    Int points_before = 0;
    Int points_after = 0;
    Int gold_before = 0;
    Int gold_after = 0;
    bool capped = false;
    String blocked_reason;
    TypedArray<String> messages;
    TypedArray<String> errors;

    void add_error(String message);
};

}  // namespace ddd
