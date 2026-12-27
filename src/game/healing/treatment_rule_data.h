// Uebersetzt aus scripts/healing/treatment_rule_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Eine belegte Behandlungsregel (siehe docs/healing_system_analysis.md
// Abschnitt 5/6). `cost_rule` und `effect_rule` sind Modus-Dictionaries
// (analog `TrainingRuleData.increment_rule`) -- keine Formel ist im
// Programmcode hartkodiert, nur die Modusnamen und ihre Parameter kommen
// aus den Daten.
//
// Belegte `cost_rule`-Modi (ddd.twnd.prg Z. 1032/1038, identisch an allen
// 8 Orten):
// - "poison_scaled": cost = max(minimum_gold_cost, poison_multiplier *
//   character.poison_level - character.charisma)
// - "vitality_scaled": cost = max(minimum_gold_cost, base_cost -
//   charisma_multiplier * (character.charisma - character.level))
//
// Belegte `effect_rule`-Modi:
// - "set_zero": Zielwert (Giftwert) wird auf 0 gesetzt.
// - "full_restore": Zielwert (Vitalitaet) wird auf das jeweilige Maximum
//   gesetzt.
//
// `confirmation_required` ist bei beiden belegten Regeln `true`
// (GOSUB9001/GOSUB970 -- immer eine J/N-Preisbestaetigung, siehe
// Abschnitt 5). Es gibt keinen Original-Beleg fuer eine Regel ohne
// Bestaetigung, anders als bei ATOR im Trainingssystem.
//
// Wichtiger Negativbefund (Abschnitt 7.1): Es gibt keine Pruefung "bereits
// voll" oder "kein Gift" vor der Bezahlung -- HealingService darf dafuer
// keine Blockade einfuehren.
class TreatmentRuleData : public RefCounted {
    DDD_CLASS(TreatmentRuleData, RefCounted)
public:
    String rule_id;
    String healer_id;
    Int treatment_type = -1;
    String target_field;
    Dictionary effect_rule;
    Dictionary cost_rule;
    bool confirmation_required = true;
    String source_reference;
    String confidence;

    static Ref<TreatmentRuleData> from_dict(Dictionary entry);
};

}  // namespace ddd
