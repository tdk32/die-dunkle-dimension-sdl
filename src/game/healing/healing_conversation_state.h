// Uebersetzt aus scripts/healing/healing_conversation_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class HealingQuote;
class HealingResult;
class TreatmentRuleData;

// Zustand einer laufenden HealingConversation (analog
// TrainingConversationState). Beide belegten Behandlungen (ENTG/REGE)
// verlangen immer eine J/N-Preisbestaetigung (GOSUB9001, siehe
// docs/healing_system_analysis.md Abschnitt 5) -- anders als beim
// Trainingssystem gibt es hier keinen bestaetigungsfreien Pfad.
class HealingConversationState : public RefCounted {
    DDD_CLASS(HealingConversationState, RefCounted)
public:
    struct Mode {
        static constexpr Int KEYWORD_INPUT = 0;
        static constexpr Int CONFIRM = 1;
        static constexpr Int CLOSED = 2;
    };

    String healer_id;
    String npc_id;
    Int mode = Mode::KEYWORD_INPUT;
    String keyword_buffer;
    TypedArray<Ref<TreatmentRuleData>> available_rules;
    String selected_rule_id;
    bool pending_confirmation = false;
    Ref<HealingQuote> last_quote;
    Ref<HealingResult> last_result;
    bool interaction_locked = false;
    bool completed = false;
    bool cancelled = false;
};

}  // namespace ddd
