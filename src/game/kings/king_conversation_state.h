// Uebersetzt aus scripts/kings/king_conversation_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class KeywordInteractionResult;
class KingLevelUpResult;

class KingConversationState : public RefCounted {
    DDD_CLASS(KingConversationState, RefCounted)
public:
    struct Mode {
        static constexpr Int GREETING = 0;
        static constexpr Int KEYWORD_INPUT = 1;
        static constexpr Int OFFER = 2;
        static constexpr Int CONFIRM = 3;
        static constexpr Int RESULT = 4;
        static constexpr Int MUBRAK_CONFIRM = 5;
        static constexpr Int MUBRAK_COORDINATES = 6;
        static constexpr Int CLOSED = 7;
    };

    String king_id;
    String npc_id;
    Int mode = Mode::GREETING;
    String keyword_buffer;
    bool level_up_available = false;
    bool pending_confirmation = false;
    Ref<KingLevelUpResult> last_result;
    Ref<KeywordInteractionResult> last_keyword_result;
    String pending_keyword;
    String coordinate_buffer;
    bool interaction_locked = false;
    bool completed = false;
    bool cancelled = false;
};

}  // namespace ddd
