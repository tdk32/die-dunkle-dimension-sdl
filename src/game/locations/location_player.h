// Uebersetzt aus scripts/locations/location_player.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class LocationMapData;

// Rasterbasierte Spielerlogik innerhalb einer Ortsinnenkarte (z.B.
// Druidenhuette, Trisdic). Analog zu WorldPlayer, aber mit der originalen
// Ausgangsregel: Erreichen/Ueberschreiten der Ausgangszeile (map_data.
// exit_position.y) loest das Verlassen aus (Druidenhuette:
// ddd.twnb.prg Zeile 100 "IFY>9GOTO600", exit_position.y=10 -- die beiden
// Formulierungen sind aequivalent). Kartenspezifisch, deshalb aus
// LocationMapData gelesen statt hier hartkodiert (siehe
// docs/merchant_system_analysis.md: Trisdic braucht eine andere Zeile).
class LocationPlayer : public RefCounted {
    DDD_CLASS(LocationPlayer, RefCounted)
public:
    inline static const String RESULT_NONE = "none"_s;
    inline static const String RESULT_MOVED = "moved"_s;
    inline static const String RESULT_BLOCKED = "blocked"_s;
    inline static const String RESULT_OUT_OF_BOUNDS = "out_of_bounds"_s;
    inline static const String RESULT_LEFT_LOCATION = "left_location"_s;

    Vector2i map_position = Vector2i::ZERO;
    Int tile_size = 16;
    Vector2i last_move_direction = Vector2i::ZERO;
    String last_move_result;
    Vector2i last_attempted_position = Vector2i::ZERO;
    Ref<LocationMapData> _map_data;

    LocationPlayer();
    static Vector2 map_to_pixel_position(Vector2i pos, Int p_tile_size);
    void configure(Ref<LocationMapData> p_map_data, Int p_tile_size, Vector2i start_position);
    String try_move(Vector2i direction);
    Vector2 get_pixel_position();
};

}  // namespace ddd
