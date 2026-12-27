#include "game/world/world_position_reading.h"

#include "game/map/world_map_wrap_service.h"
#include "game/quests/game_flag_state.h"

namespace ddd {

// Eine Achse als "<Buchstabe>° <Buchstabe>'".
String WorldPositionReading::format_axis(Int raw_value) {
    Int shifted = raw_value + COORDINATE_OFFSET;
    Int degrees = Int(shifted / double(DEGREES_DIVISOR));
    Int minutes = shifted - DEGREES_DIVISOR * degrees;
    return "%s° %s'"_s % array({_letter(degrees), _letter(minutes)});
}

// Die vier Zeilen, die das Original ausgibt (Z. 425). Die fuehrenden
// Leerzeichen vor "LÄNGE" stehen so im Original -- sie richten den Wert
// unter den der Breite aus.
//
// `world_position` ist die **Rasterkoordinate des Ports**; die x-Achse
// wird auf den Original-PEEK-Wert zurueckgerechnet (siehe PEEK_X_OFFSET).
// `format_axis()` selbst nimmt weiterhin den Originalwert -- so bleibt die
// Formel fuer sich pruefbar.
TypedArray<String> WorldPositionReading::format_lines(Vector2i world_position) {
    return array_of<String>(
        {"POSITION"_s, "BESTIMMEN"_s, " LÄNGE: %s"_s % format_axis(WorldMapWrapService::wrap_column(world_position.x + PEEK_X_OFFSET)),
         "BREITE: %s"_s % format_axis(world_position.y)});
}

bool WorldPositionReading::has_sextant(Ref<GameFlagState> flag_state) {
    if (flag_state == nullptr) {
        return false;
    }
    return truthy(flag_state->get_value(SEXTANT_FLAG));
}

// `CHR$(65+n)`. Werte ausserhalb A-Z kann die Weltkarte nicht erzeugen
// (156 + 12 ergibt hoechstens Quotient 10 und Rest 15), ein Ueberlauf
// bliebe hier trotzdem sichtbar statt still falsch zu sein.
String WorldPositionReading::_letter(Int value) {
    if (value < 0 || value > 25) {
        return "?"_s;
    }
    return chr(65 + value);
}

static const ClassBinder<WorldPositionReading> binder_WorldPositionReading(
    "WorldPositionReading", "res://scripts/world/world_position_reading.gd", [](ClassInfo&) {

    });

}  // namespace ddd
