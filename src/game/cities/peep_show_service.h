// Uebersetzt aus scripts/cities/peep_show_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class CityMapData;

// Die Peep-Show-Luke in Mubrak (ddd.twnj.prg Z. 277 und 1110-1114) -- die
// siebte Tontafel der Hauptquest haengt hinter der rechten Luke, siehe
// docs/tablet_quest_analysis.md Abschnitt 5.
//
// Die drei Luken sind gewoehnliche Kartenkacheln (Tile 32) auf `(26|4)`,
// `(29|4)` und `(32|4)`, keine NPCs. Z. 277 (`IFJ=32GOTO1110`) faengt sie
// beim Ansprechen ab, noch bevor die Rollenzuweisung `H` ueberhaupt
// anlaeuft -- deshalb faellt fuer die Luke auch die Zeile "DU SPRICHST ...
// AN." (Z. 280) weg.
//
// Was die Muenze bezahlt, ist ein einziger Bildaufbau:
//
//     1112 ... FORI=0TO2:POKE6248+X+I,11:NEXT
//     1113 POKE2,X:POKE182,Y:SYS6052:SYS4482:SYS4537:SYS4361
//          :FORI=0TO2:POKE6248+X+I,9:NEXT
//     1114 FORI=0TO6E3:NEXT:GOTO100
//
// Drei Wandfelder werden auf einen begehbaren Wert gesetzt, das Bild wird
// neu aufgebaut, und die Felder gehen sofort wieder zu. Stehen bleibt nur
// das schon gezeichnete Bild.
//
// Ein Sonderfall im Zeichner ist dafuer nicht noetig: `SYS4482` ist die
// Sichtlinie (siehe ViewportVisibilityService). Sie verschattet ein Feld,
// wenn das davorliegende Quellfeld sichtbehindernd ist -- Tile 11 ist das
// nicht, also faellt die Verschattungskaskade an genau dieser Stelle aus
// und gibt die dahinterliegende Kabine frei. Genau deshalb enthaelt `twnj`
// als einziger Stadttreiber ZWEI `SYS4482`-Aufrufe (Z. 100 und Z. 1113).
class PeepShowService : public RefCounted {
    DDD_CLASS(PeepShowService, RefCounted)
public:
    // Z. 277 steht nur in ddd.twnj.prg; Tile 32 kommt ausserdem in keiner
    // anderen Stadtkarte vor. Beides zusammen macht die Luke zu einer reinen
    // Mubrak-Regel -- die Bindung an die Stadt ist trotzdem explizit, weil die
    // Ortsregeln dieses Spiels JE TREIBER gelten und nicht verallgemeinert
    // werden duerfen.
    inline static const String CITY_ID = "mubrak"_s;
    // Z. 277: `IFJ=32GOTO1110`.
    static constexpr Int HATCH_TILE_VALUE = 32;
    // Z. 1112: `Z=1:GOSUB9004`. Der Einsprung auf 9004 ueberspringt Preisfrage
    // und Goldpruefung der gemeinsamen Bezahlroutine (Z. 9000-9003) und bucht
    // sofort ab -- die Pruefung `GP=.` in Z. 1111 ersetzt sie.
    static constexpr Int COIN_PRICE = 1;
    // Kartenzeile der drei Wandfelder ueber den Luken. Der Kartenpuffer liegt
    // ab 6144 (`$1800`), die Karte ist 35 Felder breit, also ist
    // `6248 + X + I` gleich `6144 + 3 * 35 + (X - 1 + I)`: Zeile 3, Spalten
    // X-1 bis X+1.
    static constexpr Int CABIN_ROW = 3;
    // Z. 1112 oeffnet mit Tile 11 (Boden), Z. 1113 schliesst mit Tile 9 (Wand)
    // wieder. Der Ausgangswert der drei Felder ist ebenfalls 9 -- die Konstante
    // dient nur der Nachvollziehbarkeit; gespeichert und zurueckgeschrieben
    // wird der tatsaechlich vorgefundene Wert.
    static constexpr Int OPEN_TILE_VALUE = 11;
    static constexpr Int CLOSED_TILE_VALUE = 9;
    // `FORI=0TO2` -- drei Felder.
    static constexpr Int OPENED_CELL_COUNT = 3;

    static bool is_hatch(Ref<CityMapData> map_data, Vector2i position);
    static TypedArray<Vector2i> opened_positions(Int player_column);
    static bool can_insert_coin(Ref<CharacterData> character);
};

}  // namespace ddd
