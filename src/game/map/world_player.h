// Uebersetzt aus scripts/map/world_player.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class GameStateData;
class MapData;

// Rasterbasierte Spielerlogik fuer die Weltkarte.
// Speichert ausschliesslich Kartenkoordinate und Bewegungsstatus. Die
// Pixelposition wird nur als Anzeigeprojektion berechnet.
class WorldPlayer : public RefCounted {
    DDD_CLASS(WorldPlayer, RefCounted)
public:
    inline static const String RESULT_NONE = "none"_s;
    inline static const String RESULT_MOVED = "moved"_s;
    inline static const String RESULT_BLOCKED = "blocked"_s;
    inline static const String RESULT_UNKNOWN = "unknown"_s;
    inline static const String RESULT_OUT_OF_BOUNDS = "out_of_bounds"_s;
    // Reiner Rueckfallwert fuer `configure()` und die Feldinitialisierung --
    // der tatsaechliche Spielstart kommt IMMER aus
    // `GameStateData.NEW_GAME_START_POSITION` ueber
    // `configure_from_game_state()`; im Produktivcode gibt es keinen Aufruf
    // ohne explizite Position.
    //
    // KORREKTUR 2026-08-14: hier stand (64,89). Das war das $C002-Literal des
    // Originals, ungerechnet als Rasterkoordinate uebernommen -- genau der
    // Fehler, der den Spieler auf die Druidenhuette statt in den Waldsee
    // setzte und am 2026-08-09 in GameStateData behoben wurde (x-3-Regel,
    // docs/new_game_start_analysis.md Abschnitt 2). Der Rueckfallwert hier war
    // der letzte verbliebene Rest davon; er wurde nie wirksam, hat den falschen
    // Wert aber weiter als "die Startposition" ausgewiesen.
    static constexpr Vector2i START_POSITION = Vector2i(61, 89);
    static constexpr Int DEFAULT_TILE_SIZE = 16;

    Vector2i map_position = START_POSITION;
    Int tile_size = DEFAULT_TILE_SIZE;
    Int travel_mode = 0;
    Vector2i last_move_direction = Vector2i::ZERO;
    String last_move_result;
    Vector2i last_attempted_position = START_POSITION;
    Int last_tile_id = -1;
    String last_tile_name = "Unbekannt"_s;
    // Standorte der abgestellten Fahrzeuge (Slot -> Weltposition, siehe
    // TravelState). Wird von aussen gesetzt, damit diese Klasse weder GameState
    // noch das Fahrzeugsystem kennen muss -- sie braucht nur die Felder, auf
    // denen eines liegt.
    Dictionary vehicle_positions;
    Ref<MapData> _map_data;

    WorldPlayer();
    static Vector2 map_to_pixel_position(Vector2i pos, Int p_tile_size);
    void configure(Ref<MapData> p_map_data, Int p_tile_size, Vector2i start_position = START_POSITION);
    void configure_from_game_state(Ref<MapData> p_map_data, Int p_tile_size, Ref<GameStateData> game_state);
    String try_move(Vector2i direction);
    String refuse_move(Vector2i direction);
    bool has_vehicle_at(Vector2i position);
    void place_at(Vector2i position);
    Int get_current_tile_id();
    String get_current_tile_name();
    Vector2 get_pixel_position();
    void _refresh_current_tile();
};

}  // namespace ddd
