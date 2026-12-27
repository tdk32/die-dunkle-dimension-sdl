// Uebersetzt aus scripts/healing/healing_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class HealingQuote;
class HealingRequest;
class HealingResult;
class TreatmentRuleData;

// Wendet eine einzelne Heilbehandlung atomar an (siehe
// docs/healing_system_analysis.md). Reine Logikklasse -- keine UI, keine
// heilerspezifischen Textmeldungen (die gehoeren in HealingConversation,
// Stufe 3).
//
// Pruefreihenfolge (Original, ddd.twnd.prg Z. 1032-1039 und 9000-9004):
// Heiler/Regel-Bezug pruefen, Kosten berechnen, bei Bestaetigung Gold
// pruefen, dann Gold abziehen und Wirkung anwenden. Es gibt KEINE
// Vorabpruefung "bereits voll"/"kein Gift" -- das Original berechnet und
// verlangt den Preis unabhaengig vom tatsaechlichen Bedarf (Abschnitt 7.1,
// gesicherter Negativbefund). Diese Pruefung darf hier nicht nachtraeglich
// eingefuehrt werden.
class HealingService : public RefCounted {
    DDD_CLASS(HealingService, RefCounted)
public:
    inline static const String NO_GOLD_REASON = "no_gold"_s;

    static TypedArray<Ref<TreatmentRuleData>> get_available_rules(String healer_id, Ref<CharacterData> character);
    static Ref<HealingQuote> quote_treatment(String healer_id, String rule_id, Ref<CharacterData> character);
    static String can_apply_treatment(Ref<HealingRequest> request, Ref<CharacterData> character);
    static Ref<HealingResult> apply_treatment(Ref<HealingRequest> request, Ref<CharacterData> character);
    static String _validate_healer_and_rule(Ref<HealingRequest> request, Ref<CharacterData> character);
    static Int _calculate_cost(Ref<TreatmentRuleData> rule, Ref<CharacterData> character);
    static void _apply_effect(Ref<TreatmentRuleData> rule, Ref<CharacterData> character);
};

}  // namespace ddd
