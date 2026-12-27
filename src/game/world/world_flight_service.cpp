#include "game/world/world_flight_service.h"

#include "game/map/world_tile_types.h"
#include "game/world/travel_state.h"

namespace ddd {

// Z. 43: `IFPEEK(49157)<5GOTO33`. `mode` ist ein `TravelState.Mode`-Wert,
// also die Original-Zahl aus $C005 -- nicht der vierstufige
// `WorldTileTypes.TravelMode`.
bool WorldFlightService::can_take_off(Int mode) {
    return mode >= TravelState::Mode::FLYING_MOUNT;
}

// Z. 55: `IFZ>2ANDZ<8ANDZ<>5GOTO4`. Landbar sind damit genau Grasland (3),
// Buschland (4), Sumpf (6) und Wueste (7) -- der Wald (5) ausdruecklich
// nicht, und keine einzige Ortskachel. Dass ausgerechnet der Wald als
// einziges Landterrain der Reihe ausgenommen ist, passt zum
// "undurchdringlichen Blaetterdach" des Handbuchs (3.1).
bool WorldFlightService::can_land(Int tile_id) {
    return tile_id > 2 && tile_id < 8 && tile_id != WorldTileTypes::Id::TERRAIN_FOREST;
}

// Z. 50/588: geprueft wird der Zugzaehlerstand VOR seiner Erhoehung
// (`ONJ+1GOSUB51,…` steht links von `SYS5440`).
bool WorldFlightService::is_wing_beat_step(Int turn_counter) {
    return (turn_counter & WING_BEAT_MASK) == 0;
}

static const ClassBinder<WorldFlightService> binder_WorldFlightService(
    "WorldFlightService", "res://scripts/world/world_flight_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
