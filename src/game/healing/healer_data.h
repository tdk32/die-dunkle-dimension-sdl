// Uebersetzt aus scripts/healing/healer_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ein belegter Heiler-NPC (siehe docs/healing_system_analysis.md Abschnitt
// 3). Anders als beim Trainersystem sind alle acht Orte belegt und
// verwenden identische Formeln -- `treatment_rule_ids` verweist trotzdem
// auf pro-Heiler-Regeln (analog TrainerData), um Original-Textvarianten
// (z. B. Worthals abweichende Berufsformel) je Heiler unabhaengig
// dokumentieren zu koennen, ohne das Schema zu aendern.
class HealerData : public RefCounted {
    DDD_CLASS(HealerData, RefCounted)
public:
    String id;
    String display_name;
    String title;
    String city_id;
    String npc_id;
    TypedArray<String> treatment_rule_ids;
    String keyword;
    TypedArray<String> dialogue_keys;
    String source_reference;
    String confidence;

    static Ref<HealerData> from_dict(Dictionary entry);
};

}  // namespace ddd
