// Uebersetzt aus scripts/items/armor_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reine Datenklasse fuer eine Original-Ruestung (siehe
// docs/equipment_system_analysis.md Abschnitt 2/4). armor_value ist der
// Original-Index selbst (kein separates Werte-Table im Original).
class ArmorData : public RefCounted {
    DDD_CLASS(ArmorData, RefCounted)
public:
    Int index = -1;
    String item_name;
    Int minimum_strength = 0;
    Int armor_value = 0;
    // Nur fuer Magische Ruestung belegt (Index 6, siehe Analyse Abschnitt 2):
    // ab dieser Staerke wird minimum_strength ignoriert. -1 = keine Sonderregel.
    //
    // ACHTUNG, die Ausnahme hat eine ORTSGRENZE (2026-08-11 nachgeprueft, siehe
    // docs/dungeon_equipment_change_analysis.md Abschnitt 2): sie steht
    // ausschliesslich in `ddd.twna.prg` Z. 251. Die einzigen beiden anderen
    // Treiber mit einem Ruestungs-Unterprogramm, `ddd.twnm.prg`/`ddd.twnp.prg`
    // Z. 3100-3150, haben die Zeile NICHT -- im Dungeon gelten die vollen 16
    // Staerkepunkte. Deshalb entscheidet der Aufrufer per `allow_override`, ob
    // sie greift.
    Int minimum_strength_override = -1;
    String source_reference;
    String confidence = "unresolved"_s;

    static Ref<ArmorData> from_dict(Dictionary entry);
    bool meets_strength_requirement(Int strength, bool allow_override = true);
};

}  // namespace ddd
