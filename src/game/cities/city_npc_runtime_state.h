// Uebersetzt aus scripts/cities/city_npc_runtime_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CityNPCMoveResult;

class CityNPCRuntimeState : public RefCounted {
    DDD_CLASS(CityNPCRuntimeState, RefCounted)
public:
    String npc_id;
    String city_id;
    Vector2i current_position = Vector2i::ZERO;
    Vector2i previous_position = Vector2i::ZERO;
    Vector2i start_position = Vector2i::ZERO;
    Vector2i current_direction = Vector2i::ZERO;
    Int movement_type = 0;
    Dictionary movement_parameter;
    Dictionary movement_area;
    bool blocked_last_turn = false;
    bool moved_this_turn = false;
    bool active_interaction = false;
    bool enabled = true;
    // Steht die Figur schon auf der Karte? Die vier Umherlaufenden kommen aus
    // `DATA`, und nur Z. 8 malt sie -- also erst beim ersten gelungenen Schritt.
    // Bis dahin sieht man sie nicht, sie sperren kein Feld und antworten nicht.
    // Der erste Buerger von Worthal startet im Wald ohne freies Nachbarfeld und
    // erscheint deshalb nie (Nr. 547).
    bool is_drawn = true;
    Int turn_index = 0;
    TypedArray<Int> last_rolls;
    Ref<CityNPCMoveResult> last_move_result;
    Dictionary source_data;

    CityNPCRuntimeState();
    static Ref<CityNPCRuntimeState> from_spawn(String city_id_value, Dictionary spawn);
    void configure_from_spawn(String city_id_value, Dictionary spawn);
    Dictionary to_npc_dictionary();
    void reset_to_start();
    static Int _movement_type_from_string(String value);
    static Vector2i _direction_from_string(String value);
};

}  // namespace ddd
