#include "game/map/world_player.h"

#include "game/core/game_state.h"
#include "game/map/map_data.h"
#include "game/map/world_map_wrap_service.h"
#include "game/map/world_tile_types.h"
#include "game/world/travel_state.h"

namespace ddd {

WorldPlayer::WorldPlayer() {
    travel_mode = WorldTileTypes::TravelMode::FOOT;
    last_move_result = RESULT_NONE;
}

Vector2 WorldPlayer::map_to_pixel_position(Vector2i pos, Int p_tile_size) {
    double half_tile = double(p_tile_size) * 0.5;
    return Vector2(double(pos.x * p_tile_size) + half_tile, double(pos.y * p_tile_size) + half_tile);
}

void WorldPlayer::configure(Ref<MapData> p_map_data, Int p_tile_size, Vector2i start_position) {
    _map_data = p_map_data;
    tile_size = p_tile_size;
    map_position = start_position;
    last_attempted_position = start_position;
    last_move_direction = Vector2i::ZERO;
    last_move_result = RESULT_NONE;
    _refresh_current_tile();
}

void WorldPlayer::configure_from_game_state(Ref<MapData> p_map_data, Int p_tile_size, Ref<GameStateData> game_state) {
    travel_mode = game_state->get_travel_mode();
    if (game_state->travel_state != nullptr) {
        vehicle_positions = game_state->travel_state->vehicle_positions;
    }
    configure(p_map_data, p_tile_size, game_state->player_map_position);
}

String WorldPlayer::try_move(Vector2i direction) {
    if (direction == Vector2i::ZERO) {
        return last_move_result;
    }
    last_move_direction = direction;
    // Die Weltkarte ist ein Ring, kein Blatt mit Kante (siehe
    // WorldMapWrapService): ein Schritt ueber den Rand landet auf der
    // gegenueberliegenden Seite, statt auszufallen. Der Umschlag steht VOR
    // der Begehbarkeitspruefung -- was auf dem Zielfeld liegt, entscheidet
    // unveraendert das Gelaende.
    last_attempted_position = WorldMapWrapService::wrap_for_map(map_position + direction, _map_data);
    if (_map_data == nullptr) {
        last_move_result = RESULT_BLOCKED;
        push_warning("WorldPlayer: Keine Kartendaten gesetzt. Bewegung blockiert."_s);
        return last_move_result;
    }
    if (!_map_data->is_in_bounds(last_attempted_position)) {
        last_move_result = RESULT_OUT_OF_BOUNDS;
        return last_move_result;
    }
    // Z. 35-38: `IFPEEK(881)>27ANDPEEK(881)<32` -- ein Feld, auf dem ein
    // abgestelltes Fahrzeug liegt (Sichtfensterwerte 28-31), ist IMMER
    // betretbar, auch wenn das Gelaende darunter gesperrt waere. Ohne diese
    // Ausnahme kaeme man vom Land nie an Bord: das Schiff ankert auf Wasser
    // (siehe docs/ship_system_analysis.md Abschnitt 2.2).
    if (has_vehicle_at(last_attempted_position)) {
        map_position = last_attempted_position;
        last_move_result = RESULT_MOVED;
        _refresh_current_tile();
        return last_move_result;
    }
    Int target_tile_id = _map_data->get_tile_id(last_attempted_position);
    // Dieser Zweig ist seit 2026-08-14 unerreichbar: die Registry traegt
    // kein UNKNOWN mehr (alle 20 Kacheln, alle vier Modi entschieden), und
    // unbekannte IDs laufen in den Fallback, der BLOCKED ist. Er bleibt als
    // Netz stehen, falls je wieder eine unbelegte Zelle eingetragen wird.
    //
    // Bis dahin hat er echte Bewegungsfehler verursacht: Sumpf (6) und
    // Huegel (8) standen beritten auf UNKNOWN, ein Spieler zu Pferd wurde
    // dort also abgewiesen. Das Original kennt diese Sperre nicht -- $12DA
    // behandelt Fuss und Pferd gleich (siehe world_tile_types.gd).
    if (!WorldTileTypes::is_access_known(target_tile_id, travel_mode)) {
        Ref<WorldTileTypes::TileInfo> info = WorldTileTypes::get_info(target_tile_id);
        last_move_result = RESULT_UNKNOWN;
        print(
            "WorldPlayer: Bewegung nach %s auf Tile %d (%s) abgelehnt: Zugangsregel fuer FOOT ist UNKNOWN."_s
            % array({last_attempted_position, target_tile_id, info->display_name}));
        return last_move_result;
    }
    if (WorldTileTypes::is_access_blocked(target_tile_id, travel_mode)) {
        last_move_result = RESULT_BLOCKED;
        return last_move_result;
    }
    map_position = last_attempted_position;
    last_move_result = RESULT_MOVED;
    _refresh_current_tile();
    return last_move_result;
}

// Das Zielfeld ist besetzt: dieselbe Antwort wie bei gesperrtem Gelaende.
String WorldPlayer::refuse_move(Vector2i direction) {
    last_move_direction = direction;
    last_attempted_position = WorldMapWrapService::wrap_for_map(map_position + direction, _map_data);
    last_move_result = RESULT_BLOCKED;
    return last_move_result;
}

// Liegt auf diesem Feld ein abgestelltes Fahrzeug? Der Slot, auf dem der
// Spieler gerade sitzt, steht auf TravelState.STOWED (255|255) und liegt
// damit auf keinem erreichbaren Feld.
bool WorldPlayer::has_vehicle_at(Vector2i position) {
    for (Variant slot : vehicle_positions.keys()) {
        if (vehicle_positions[slot] == position) {
            return true;
        }
    }
    return false;
}

// Setzt den Spieler ohne Bewegungspruefung auf ein Feld und schreibt die
// Terrainangaben mit fort. Fuer Versetzungen, die keine Bewegung sind --
// im Original der Rueckschub aus der Lava (Z. 286-289). Ohne diesen Weg
// bliebe `last_tile_id` auf der Kachel stehen, die der Spieler gerade
// verlassen hat.
void WorldPlayer::place_at(Vector2i position) {
    map_position = position;
    _refresh_current_tile();
}

Int WorldPlayer::get_current_tile_id() {
    return last_tile_id;
}

String WorldPlayer::get_current_tile_name() {
    return last_tile_name;
}

Vector2 WorldPlayer::get_pixel_position() {
    return map_to_pixel_position(map_position, tile_size);
}

void WorldPlayer::_refresh_current_tile() {
    if (_map_data == nullptr || !_map_data->is_in_bounds(map_position)) {
        last_tile_id = -1;
        last_tile_name = "Unbekannt"_s;
        return;
    }
    last_tile_id = _map_data->get_tile_id(map_position);
    last_tile_name = WorldTileTypes::get_info(last_tile_id)->display_name;
}

static const ClassBinder<WorldPlayer> binder_WorldPlayer("WorldPlayer", "res://scripts/map/world_player.gd", [](ClassInfo& c) {
    c.field("map_position", &WorldPlayer::map_position);
    c.field("tile_size", &WorldPlayer::tile_size);
    c.field("travel_mode", &WorldPlayer::travel_mode);
    c.field("vehicle_positions", &WorldPlayer::vehicle_positions);
    c.field("_map_data", &WorldPlayer::_map_data);
});

}  // namespace ddd
