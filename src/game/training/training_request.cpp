#include "game/training/training_request.h"

namespace ddd {

static const ClassBinder<TrainingRequest> binder_TrainingRequest(
    "TrainingRequest", "res://scripts/training/training_request.gd", [](ClassInfo& c) {
        c.field("trainer_id", &TrainingRequest::trainer_id);
        c.field("city_id", &TrainingRequest::city_id);
        c.field("npc_id", &TrainingRequest::npc_id);
        c.field("rule_id", &TrainingRequest::rule_id);
        c.field("target_stat", &TrainingRequest::target_stat);
        c.field("gold", &TrainingRequest::gold);
        c.field("confirmed", &TrainingRequest::confirmed);
        c.field("interaction_id", &TrainingRequest::interaction_id);
    });

}  // namespace ddd
