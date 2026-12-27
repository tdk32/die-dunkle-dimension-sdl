// Uebersetzt aus scripts/combat/combat_equipment_calculator.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class CombatEquipmentValues;

// Berechnet effektive Kampfwerte aus CharacterData + EquipmentCatalog
// (siehe docs/equipment_system_analysis.md Abschnitt 5). Reine
// Berechnungsklasse: liest, veraendert nichts, kennt keine UI.
//
// Zentraler, quellenbelegter Befund (Analyse Abschnitt 5): Es gibt KEINEN
// waffenspezifischen Treffer-/Paradenmodifikator im Original -- effective_attack/
// effective_parry entsprechen unveraendert CharacterData.attack/defense,
// unabhaengig von der ausgeruesteten Waffe. Nur Schaden (Waffentabelle),
// Ruestungswert (= ausgeruesteter Index) und Schildwert (feste Konstante
// 1/2) sind ausruestungsabhaengig.
class CombatEquipmentCalculator : public RefCounted {
    DDD_CLASS(CombatEquipmentCalculator, RefCounted)
public:
    inline static const String CRITICAL_RULE_DESCRIPTION =
        "Wurf<=2 umgeht Parade; Wurf==1 umgeht zusaetzlich Ruestung (waffenunabhaengig, siehe Analyse Abschnitt 6)."_s;

    static Ref<CombatEquipmentValues> calculate(Ref<CharacterData> character);
};

}  // namespace ddd
