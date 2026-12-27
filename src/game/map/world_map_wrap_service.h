// Uebersetzt aus scripts/map/world_map_wrap_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class MapData;

// Der Kartenrandumschlag der Weltkarte: sie ist in beiden Richtungen ein
// Ring, kein Blatt mit Kante.
//
// Belegt im Assemblat `ddd.asmb.prg` (Disassemblat `ddd.asmb.asm` im
// RE-Projekt), je eine Unterroutine pro Richtung. `$C002` ist die x-, `$C003`
// die y-Koordinate:
//
//   $11D3  Nord   DEC $C003 : CMP #$04 : BEQ -> LDA #$96 : STA $C003
//   $120D  Sued   INC $C003 : CMP #$97 : BEQ -> LDA #$05 : STA $C003
//   $124D  West   DEC $C002 : CMP #$FF : BNE -> LDA #$9B : STA $C002
//   $128F  Ost    INC $C002 : CMP #$9C : BNE -> LDA #$00 : STA $C002
//
// Die x-Achse laeuft voll um (0-155), die y-Achse nur im Band **5-150**. Die
// fuenf Zeilen darueber und darunter sind Rand: das 11x11-Sichtfenster
// braucht fuenf Zeilen Vorlauf, und das Original wuerde sonst Speicher
// ausserhalb der Karte zeichnen (Kommentar im Disassemblat: "the North/South
// wraparound happens with a padding of five tiles each to avoid displaying
// tiles from outside of the map memory").
//
// **Die Kartendaten belegen dasselbe unabhaengig.** In
// `data/maps/world_map.json` sind die Randzeilen exakte Kopien der
// gegenueberliegenden Seite:
//
//   Zeile 0-4    == Zeile 146-150
//   Zeile 151-154 == Zeile 5-8
//
// Wer also von Zeile 5 nach Norden geht, betritt scheinbar Zeile 4 -- und die
// IST Zeile 150. Der Umschlag ist damit nahtlos, nicht nur zulaessig.
//
// Zum Spaltenversatz: `data/maps/world_map.json` ist gegenueber den
// Original-Peekwerten um drei Spalten gedreht (`json_x = peek_x - 3`, siehe
// docs/new_game_start_position_correction.md). Eine Drehung aendert an einem
// vollen Ring nichts -- die x-Grenzen 0 und 155 gelten im Rasterkoordinaten-
// system unveraendert. Die y-Achse ist gar nicht versetzt.
class WorldMapWrapService : public RefCounted {
    DDD_CLASS(WorldMapWrapService, RefCounted)
public:
    // Volle Ringbreite der x-Achse (Original: 0 bis $9B = 155).
    static constexpr Int COLUMN_COUNT = 156;
    // Das begehbare y-Band. Ausserhalb liegt nur der Sichtfensterrand.
    static constexpr Int FIRST_ROW = 5;
    static constexpr Int LAST_ROW = 150;

    static Vector2i wrap(Vector2i position);
    static Vector2i wrap_for_map(Vector2i position, Ref<MapData> map_data);
    static Vector2i wrap_for_view(Vector2i position, Ref<MapData> map_data);
    static Int wrap_column(Int x);
    static Int wrap_row(Int y);
    static bool is_inside_band(Vector2i position);
};

}  // namespace ddd
