#include "game/quests/npc_keyword_conversation_state.h"

namespace ddd {

static const ClassBinder<NpcKeywordConversationState> binder_NpcKeywordConversationState(
    "NpcKeywordConversationState", "res://scripts/quests/npc_keyword_conversation_state.gd", [](ClassInfo& c) {
        c.field("npc_id", &NpcKeywordConversationState::npc_id);
        c.field("location_id", &NpcKeywordConversationState::location_id);
        c.field("mode", &NpcKeywordConversationState::mode);
        c.field("last_result", &NpcKeywordConversationState::last_result);
        c.field("quiz_questions", &NpcKeywordConversationState::quiz_questions);
        c.field("quantity", &NpcKeywordConversationState::quantity);
        c.field("quantity_supplied", &NpcKeywordConversationState::quantity_supplied);
        c.field("completed", &NpcKeywordConversationState::completed);
    });

}  // namespace ddd
