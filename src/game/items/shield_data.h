// Uebersetzt aus scripts/items/shield_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reine Datenklasse fuer einen Original-Schild (siehe
// docs/equipment_system_analysis.md Abschnitt 3). Nur zwei Schilde im
// Original, block_value ist eine feste Original-Konstante (SH=1/SH=2),
// keine Tabelle.
class ShieldData : public RefCounted {
    DDD_CLASS(ShieldData, RefCounted)
public:
    Int index = -1;
    String item_name;
    Int ownership_address = -1;
    Int block_value = 0;
    String source_reference;
    String confidence = "unresolved"_s;

    static Ref<ShieldData> from_dict(Dictionary entry);
};

}  // namespace ddd
