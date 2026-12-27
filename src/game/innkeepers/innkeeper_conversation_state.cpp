#include "game/innkeepers/innkeeper_conversation_state.h"

namespace ddd {

static const ClassBinder<InnkeeperConversationState> binder_InnkeeperConversationState(
    "InnkeeperConversationState", "res://scripts/innkeepers/innkeeper_conversation_state.gd", [](ClassInfo& c) {
        c.field("innkeeper_id", &InnkeeperConversationState::innkeeper_id);
        c.field("npc_id", &InnkeeperConversationState::npc_id);
        c.field("mode", &InnkeeperConversationState::mode);
        c.field("last_result", &InnkeeperConversationState::last_result);
        c.field("completed", &InnkeeperConversationState::completed);
        c.field("cancelled", &InnkeeperConversationState::cancelled);
    });

}  // namespace ddd
