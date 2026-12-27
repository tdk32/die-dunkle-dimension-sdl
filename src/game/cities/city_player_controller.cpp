#include "game/cities/city_player_controller.h"

#include "game/cities/city_map_data.h"

namespace ddd {

CityPlayerController::CityPlayerController() {
    last_move_result = RESULT_NONE;
}

void CityPlayerController::configure(Ref<CityMapData> map_data, Vector2i start_position) {
    _map_data = map_data;
    map_position = start_position;
    last_attempted_position = start_position;
    last_move_direction = Vector2i::ZERO;
    last_move_result = RESULT_NONE;
}

String CityPlayerController::try_move(Vector2i direction) {
    if (direction == Vector2i::ZERO) {
        return last_move_result;
    }
    last_move_direction = direction;
    last_attempted_position = map_position + direction;
    // Z. 230/234 der Schaedelfeste: die waagerechte Bewegungsgrenze haengt an
    // der AUSGANGSspalte, nicht am Zielfeld -- deshalb hier und nicht in
    // is_walkable() (siehe CityMapData.is_horizontal_move_allowed()).
    if (_map_data != nullptr && !_map_data->is_horizontal_move_allowed(map_position, direction)) {
        last_move_result = RESULT_BLOCKED;
        return last_move_result;
    }
    if (_map_data == nullptr || !_map_data->is_walkable(last_attempted_position, direction)) {
        last_move_result = RESULT_BLOCKED;
        return last_move_result;
    }
    map_position = last_attempted_position;
    last_move_result = _map_data->is_exit(map_position) ? RESULT_EXIT_REACHED : RESULT_MOVED;
    return last_move_result;
}

void CityPlayerController::step_back_from_exit() {
    map_position -= last_move_direction;
    last_move_result = RESULT_MOVED;
}

static const ClassBinder<CityPlayerController> binder_CityPlayerController(
    "CityPlayerController", "res://scripts/cities/city_player_controller.gd", [](ClassInfo& c) {
        c.field("map_position", &CityPlayerController::map_position);
        c.field("_map_data", &CityPlayerController::_map_data);
    });

}  // namespace ddd
