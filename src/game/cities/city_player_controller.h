// Uebersetzt aus scripts/cities/city_player_controller.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CityMapData;

class CityPlayerController : public RefCounted {
    DDD_CLASS(CityPlayerController, RefCounted)
public:
    inline static const String RESULT_NONE = "none"_s;
    inline static const String RESULT_MOVED = "moved"_s;
    inline static const String RESULT_BLOCKED = "blocked"_s;
    inline static const String RESULT_EXIT_REACHED = "exit_reached"_s;

    Vector2i map_position = Vector2i::ZERO;
    Vector2i last_move_direction = Vector2i::ZERO;
    String last_move_result;
    Vector2i last_attempted_position = Vector2i::ZERO;
    Ref<CityMapData> _map_data;

    CityPlayerController();
    void configure(Ref<CityMapData> map_data, Vector2i start_position);
    String try_move(Vector2i direction);
    void step_back_from_exit();
};

}  // namespace ddd
