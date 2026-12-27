// Uebersetzt aus scripts/training/trainer_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ein belegter Trainer-NPC (siehe docs/training_system_analysis.md,
// Tabelle "Gesicherter Befund -- Trainer vollstaendig"). `keyword` ist das
// Schluesselwort, das den eigentlichen Trainingsablauf ausloest (bei ATOR
// die Zwischenstufe "TRAI", bei den vier allgemeinen Trainern das direkt
// zum Ergebnis fuehrende Wort). `dialogue_keys` enthaelt zusaetzlich alle
// reinen Lore-/Auswahl-Schluesselwoerter (z. B. "SCHW", "ANGR", "VERT",
// "BODY", "GURU", "DENK") -- siehe Tabelle "Schluesselwoerter je Trainer".
class TrainerData : public RefCounted {
    DDD_CLASS(TrainerData, RefCounted)
public:
    String id;
    String display_name;
    String title;
    String city_id;
    String npc_id;
    TypedArray<String> training_rule_ids;
    String keyword;
    TypedArray<String> dialogue_keys;
    String source_reference;
    String confidence;

    static Ref<TrainerData> from_dict(Dictionary entry);
};

}  // namespace ddd
