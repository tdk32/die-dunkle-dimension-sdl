// Uebersetzt aus scripts/cities/city_turn_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CityNPCMoveResult;

class CityTurnResult : public RefCounted {
    DDD_CLASS(CityTurnResult, RefCounted)
public:
    // Zaehlt nur die Zuege DIESER Szeneninstanz -- fuer die NPC-Bewegung, die
    // im Original ueber `GOSUB7` an keinen dauerhaften Zaehler gebunden ist.
    Int turn_index = 0;
    // Der Stand des EINEN Zugzaehlers (49208-49210) nach diesem Zug, also nach
    // `SYS5440`. Ohne geteilten Zaehler gleich turn_index.
    Int turn_number = 0;
    String player_action_type;
    TypedArray<Ref<CityNPCMoveResult>> npc_move_results;
    Array status_effect_results;
    bool world_turn_processed = false;
    TypedArray<String> messages;
    TypedArray<String> errors;
};

}  // namespace ddd
