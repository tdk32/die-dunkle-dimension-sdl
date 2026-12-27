#include "game/cities/city_npc_move_request.h"

#include "game/cities/city_npc_movement_type.h"

namespace ddd {

CityNPCMoveRequest::CityNPCMoveRequest() {
    movement_type = CityNPCMovementType::UNKNOWN;
}

static const ClassBinder<CityNPCMoveRequest> binder_CityNPCMoveRequest(
    "CityNPCMoveRequest", "res://scripts/cities/city_npc_move_request.gd", [](ClassInfo& c) {
        c.field("npc_id", &CityNPCMoveRequest::npc_id);
        c.field("city_id", &CityNPCMoveRequest::city_id);
        c.field("movement_type", &CityNPCMoveRequest::movement_type);
        c.field("allowed_tile_values", &CityNPCMoveRequest::allowed_tile_values);
        c.field("max_row_exclusive", &CityNPCMoveRequest::max_row_exclusive);
        c.field("max_cell_index_exclusive", &CityNPCMoveRequest::max_cell_index_exclusive);
    });

}  // namespace ddd
