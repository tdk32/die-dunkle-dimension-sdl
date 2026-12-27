#include "game/map/world_map_wrap_service.h"

#include "game/map/map_data.h"

namespace ddd {

// Die Position, auf der ein Schritt tatsaechlich landet. Innerhalb der Karte
// unveraendert; ueber einer Kante am gegenueberliegenden Rand.
//
// Bewusst eine reine Rechnung ohne Gelaende: der Umschlag ist eine
// Eigenschaft der Kartengeometrie. Was auf dem Zielfeld liegt, entscheidet
// danach weiterhin WorldPlayer.
Vector2i WorldMapWrapService::wrap(Vector2i position) {
    return Vector2i(wrap_column(position.x), wrap_row(position.y));
}

// Derselbe Umschlag, aber an der tatsaechlichen Kartengroesse ausgerechnet.
//
// Gebraucht, weil `WorldPlayer` nicht nur die Weltkarte traegt: Testsuiten
// setzen ihn auf 3x3-Raster, und ein Band von Zeile 5 bis 150 gibt es dort
// nicht. Eine Karte, die zu klein fuer den Fuenfzeilenrand ist, schlaegt
// deshalb gar nicht um -- dann greift wieder die alte Randabweisung.
//
// Fuer die echte Weltkarte (156x156) faellt genau das Original heraus:
// Spalten 0-155, Zeilen 5-150. Die Testsuite `world_map_wrap` prueft das
// gegen die Literale der vier Assemblatzeilen.
Vector2i WorldMapWrapService::wrap_for_map(Vector2i position, Ref<MapData> map_data) {
    if (map_data == nullptr || map_data->width <= 0 || map_data->height < 2 * FIRST_ROW + 1) {
        return position;
    }
    Int last_row = map_data->height - 1 - FIRST_ROW;
    Int band_height = last_row - FIRST_ROW + 1;
    return Vector2i(posmod(position.x, map_data->width), FIRST_ROW + posmod(position.y - FIRST_ROW, band_height));
}

// Das Feld, das der Kartenausschnitt an dieser Stelle zeigt: nur die Spalte
// laeuft um, die Zeilen liefert der Fuenfzeilenrand der Karte selbst (Nr. 489).
Vector2i WorldMapWrapService::wrap_for_view(Vector2i position, Ref<MapData> map_data) {
    if (map_data == nullptr || map_data->width <= 0 || map_data->height < 2 * FIRST_ROW + 1) {
        return position;
    }
    return Vector2i(posmod(position.x, map_data->width), position.y);
}

// x laeuft voll um: -1 wird 155, 156 wird 0.
Int WorldMapWrapService::wrap_column(Int x) {
    return posmod(x, COLUMN_COUNT);
}

// y laeuft nur im Band 5-150 um: 4 wird 150, 151 wird 5.
//
// `posmod` ueber die Bandbreite statt zweier Vergleiche, damit auch ein
// Sprung ueber mehr als ein Feld (Galopp) auf dem Ring bleibt -- das Original
// kommt mit Vergleichen aus, weil es immer nur ein Feld weit geht.
Int WorldMapWrapService::wrap_row(Int y) {
    return FIRST_ROW + posmod(y - FIRST_ROW, LAST_ROW - FIRST_ROW + 1);
}

// Liegt die Position im begehbaren Band? Nur fuer Diagnose und Tests -- die
// Bewegung selbst schlaegt um, statt abzulehnen.
bool WorldMapWrapService::is_inside_band(Vector2i position) {
    return position.y >= FIRST_ROW && position.y <= LAST_ROW && position.x >= 0 && position.x < COLUMN_COUNT;
}

static const ClassBinder<WorldMapWrapService> binder_WorldMapWrapService(
    "WorldMapWrapService", "res://scripts/map/world_map_wrap_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
