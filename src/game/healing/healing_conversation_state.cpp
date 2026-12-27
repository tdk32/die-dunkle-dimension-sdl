#include "game/healing/healing_conversation_state.h"

namespace ddd {

static const ClassBinder<HealingConversationState> binder_HealingConversationState(
    "HealingConversationState", "res://scripts/healing/healing_conversation_state.gd", [](ClassInfo& c) {
        c.field("healer_id", &HealingConversationState::healer_id);
        c.field("npc_id", &HealingConversationState::npc_id);
        c.field("mode", &HealingConversationState::mode);
        c.field("last_quote", &HealingConversationState::last_quote);
        c.field("last_result", &HealingConversationState::last_result);
        c.field("completed", &HealingConversationState::completed);
        c.field("cancelled", &HealingConversationState::cancelled);
    });

}  // namespace ddd
