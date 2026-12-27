// Uebersetzt aus scripts/training/training_request.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Anfrage fuer einen einzelnen Trainingsversuch (analog zu
// KingLevelUpRequest). Wird von TrainingConversation erzeugt und an
// TrainingService.apply_training() uebergeben.
class TrainingRequest : public RefCounted {
    DDD_CLASS(TrainingRequest, RefCounted)
public:
    String trainer_id;
    String city_id;
    String npc_id;
    String rule_id;
    Int target_stat = -1;
    Int current_value = 0;
    Int combat_training_points = 0;
    Int general_training_points = 0;
    Int gold = 0;
    bool confirmed = false;
    String interaction_id;
};

}  // namespace ddd
