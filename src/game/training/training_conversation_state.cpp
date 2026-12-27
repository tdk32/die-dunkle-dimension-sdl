#include "game/training/training_conversation_state.h"

namespace ddd {

static const ClassBinder<TrainingConversationState> binder_TrainingConversationState(
    "TrainingConversationState", "res://scripts/training/training_conversation_state.gd", [](ClassInfo& c) {
        c.field("trainer_id", &TrainingConversationState::trainer_id);
        c.field("npc_id", &TrainingConversationState::npc_id);
        c.field("mode", &TrainingConversationState::mode);
        c.field("last_result", &TrainingConversationState::last_result);
        c.field("completed", &TrainingConversationState::completed);
        c.field("cancelled", &TrainingConversationState::cancelled);
    });

}  // namespace ddd
