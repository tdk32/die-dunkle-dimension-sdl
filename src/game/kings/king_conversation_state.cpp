#include "game/kings/king_conversation_state.h"

namespace ddd {

static const ClassBinder<KingConversationState> binder_KingConversationState(
    "KingConversationState", "res://scripts/kings/king_conversation_state.gd", [](ClassInfo& c) {
        c.field("king_id", &KingConversationState::king_id);
        c.field("npc_id", &KingConversationState::npc_id);
        c.field("mode", &KingConversationState::mode);
        c.field("last_result", &KingConversationState::last_result);
        c.field("last_keyword_result", &KingConversationState::last_keyword_result);
        c.field("completed", &KingConversationState::completed);
        c.field("cancelled", &KingConversationState::cancelled);
    });

}  // namespace ddd
