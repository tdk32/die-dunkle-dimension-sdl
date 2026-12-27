// Uebersetzt aus scripts/innkeepers/innkeeper_conversation_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class InnkeeperQuote;
class InnkeeperResult;

class InnkeeperConversationState : public RefCounted {
    DDD_CLASS(InnkeeperConversationState, RefCounted)
public:
    // Die beiden J/N-Gates des Essenskaufs sind eigene Zustaende, damit
    // `mode` allein sagt, welche Frage gerade beantwortet wird (siehe
    // InnkeeperConversation).
    // `OFFER_CONFIRM`   -- Z. 1043, die Mengenfrage ("<n> RATIONEN?") und nach
    //                      einem Kauf die Wiederholungsfrage ("NOCH EINS?").
    // `PAYMENT_CONFIRM` -- Z. 9001, die Preisfrage ("WILLST DU BEZAHLEN?").
    struct Mode {
        static constexpr Int KEYWORD_INPUT = 0;
        static constexpr Int OFFER_CONFIRM = 1;
        static constexpr Int PAYMENT_CONFIRM = 2;
        static constexpr Int CLOSED = 3;
    };

    String innkeeper_id;
    String npc_id;
    Int mode = Mode::KEYWORD_INPUT;
    String keyword_buffer;
    String selected_rule_id;
    Ref<InnkeeperQuote> quote;
    bool pending_confirmation = false;
    Ref<InnkeeperResult> last_result;
    bool interaction_locked = false;
    bool completed = false;
    bool cancelled = false;
};

}  // namespace ddd
