// Uebersetzt aus scripts/training/training_conversation_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class TrainingResult;
class TrainingRuleData;

// Zustand einer laufenden TrainingConversation (siehe
// docs/training_system_analysis.md, Abschnitt "Dialogablauf und
// Auswahlmechanik").
//
// ATOR bestaetigt durch die Schluesselwortauswahl selbst (`ANGR`/`VERT`
// wirken sofort, kein J/N). Die vier allgemeinen Trainer haben eine
// J/N-Abfrage; JIOVAN hat davor eine zweite, vorgeschaltete Fangfrage.
// Beide Fragen sind eigene Modi, damit `mode` allein sagt, welche gerade
// offen ist -- der frueher noetige private `_ConfirmStage`-Unterzustand
// entfaellt damit (gleiches Muster wie beim Gastwirt).
//
// `QUALIFIER_CONFIRM` -- Z. 1310 "BIST DU KLUG GENUG?" (nur JIOVAN).
// `TRAINING_CONFIRM`  -- die eigentliche Trainingsfrage.
//
// Ein eigener GREETING-/RESULT-Modus ist nicht belegt: Training hat anders
// als der Koenig keine automatische Aktion bei Gespraechsbeginn.
class TrainingConversationState : public RefCounted {
    DDD_CLASS(TrainingConversationState, RefCounted)
public:
    struct Mode {
        static constexpr Int KEYWORD_INPUT = 0;
        static constexpr Int QUALIFIER_CONFIRM = 1;
        static constexpr Int TRAINING_CONFIRM = 2;
        static constexpr Int CLOSED = 3;
    };

    String trainer_id;
    String npc_id;
    Int mode = Mode::KEYWORD_INPUT;
    String keyword_buffer;
    TypedArray<Ref<TrainingRuleData>> available_rules;
    String selected_rule_id;
    bool pending_confirmation = false;
    Ref<TrainingResult> last_result;
    bool interaction_locked = false;
    bool completed = false;
    bool cancelled = false;
};

}  // namespace ddd
