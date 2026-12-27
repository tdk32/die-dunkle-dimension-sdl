#include "game/cities/city_turn_processor.h"

#include "game/cities/city_npc_movement_service.h"
#include "game/cities/city_turn_result.h"
#include "game/world/turn_counter_state.h"

namespace ddd {

// Haengt diesen Prozessor an den Zaehler aus dem GameState (dieselbe
// Verdrahtung wie WorldTurnProcessor.use_shared_counter()).
void CityTurnProcessor::use_shared_counter(Ref<TurnCounterState> counter) {
    _turn_counter = counter;
}

Ref<CityTurnResult> CityTurnProcessor::process_turn(
    String player_action_type, Ref<CityMapData> map_data, Vector2i player_position, TypedArray<Ref<CityNPCRuntimeState>> runtime_states,
    Ref<CityNPCMovementService> movement_service, bool movement_locked) {
    Ref<CityTurnResult> result = make<CityTurnResult>();
    result->player_action_type = player_action_type;
    if (movement_locked) {
        result->turn_index = turn_index;
        return result;
    }
    turn_index += 1;
    result->turn_index = turn_index;
    // `SYS5440` steht in Z. 100 hinter `GOSUB7`, aber vor jeder Pruefung der
    // folgenden Zeilen -- der laufende Zug ist damit schon gezaehlt.
    if (_turn_counter != nullptr) {
        _turn_counter->advance();
    }
    result->turn_number = _turn_counter != nullptr ? _turn_counter->turns : turn_index;
    if (movement_service == nullptr) {
        result->errors.append("missing_movement_service"_s);
        return result;
    }
    result->npc_move_results = movement_service->process_all_npcs(map_data, player_position, runtime_states, turn_index);
    return result;
}

static const ClassBinder<CityTurnProcessor> binder_CityTurnProcessor(
    "CityTurnProcessor", "res://scripts/cities/city_turn_processor.gd", [](ClassInfo&) {

    });

}  // namespace ddd
