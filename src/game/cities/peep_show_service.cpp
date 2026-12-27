#include "game/cities/peep_show_service.h"

#include "game/character/character_data.h"
#include "game/cities/city_map_data.h"

namespace ddd {

// Wird an dieser Position eine Luke angesprochen?
bool PeepShowService::is_hatch(Ref<CityMapData> map_data, Vector2i position) {
    if (map_data == nullptr || map_data->city_id != CITY_ID) {
        return false;
    }
    if (!map_data->is_inside(position)) {
        return false;
    }
    return map_data->get_tile(position) == HATCH_TILE_VALUE;
}

// Die drei Felder, die der eine Bildaufbau geoeffnet sieht.
//
// `X` ist die SPIELERspalte (Z. 1113 setzt mit `POKE2,X:POKE182,Y` dieselbe
// Position als Fenstermitte wie die Hauptschleife in Z. 100), nicht die
// Spalte der Luke. In Mubrak fallen beide zusammen, weil die Luken links
// und rechts von Wand eingefasst sind und sich nur von Sueden ansprechen
// lassen -- die Original-Formel bleibt trotzdem massgeblich.
TypedArray<Vector2i> PeepShowService::opened_positions(Int player_column) {
    TypedArray<Vector2i> positions;
    for (Int offset = 0; offset < OPENED_CELL_COUNT; ++offset) {
        positions.append(Vector2i(player_column - 1 + offset, CABIN_ROW));
    }
    return positions;
}

// Z. 1111: `IFU$="N"ORGP=. GOTO100`. Ohne jedes Gold geht es kommentarlos
// zurueck in die Bewegungsschleife -- nicht erst nach einer Fehlermeldung
// und ohne die sonst uebliche "DU HAST NICHT GENUG GOLD!"-Zeile.
bool PeepShowService::can_insert_coin(Ref<CharacterData> character) {
    return character != nullptr && character->gold > 0;
}

static const ClassBinder<PeepShowService> binder_PeepShowService(
    "PeepShowService", "res://scripts/cities/peep_show_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
