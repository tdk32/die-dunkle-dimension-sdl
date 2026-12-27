// Uebersetzt aus scripts/cities/city_npc_move_request.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CityNPCMoveRequest : public RefCounted {
    DDD_CLASS(CityNPCMoveRequest, RefCounted)
public:
    String npc_id;
    String city_id;
    Vector2i source_position = Vector2i::ZERO;
    Vector2i requested_direction = Vector2i::ZERO;
    Vector2i requested_target = Vector2i::ZERO;
    Int movement_type = 0;
    Int city_turn_index = 0;
    PackedInt32Array allowed_tile_values;
    // Obere Zeilengrenze (exklusiv) fuer das Zielfeld. -1 = keine Grenze, das
    // bisherige Stadtverhalten. Burg Fulgar braucht sie, weil das Original dort
    // nur Zielzellen unter 7400 zulaesst (ddd.twno.prg Z. 8, entspricht Zeile
    // < 35) -- der Torbereich davor bleibt fuer die Wachen gesperrt.
    Int max_row_exclusive = -1;
    // Die GENAUE Form derselben Schranke. Das Original vergleicht ADRESSEN,
    // nicht Zeilen: `IFK<7400` mit `K = 6144 + x + 35*y` (Z. 8 aller sieben
    // Stadttreiber und `twno` Z. 8). 7400 - 6144 = **1256**, und 1256 ist kein
    // Vielfaches von 35 -- die Schranke liegt MITTEN in Zeile 35 (Spalte 31).
    //
    // `max_row_exclusive = 35` sperrt Zeile 35 ganz und ist damit zu streng;
    // die Ganzzahldivision im Erzeuger hat den Rest 31 verschluckt. Siehe
    // Abweichung Nr. 214.8. -1 = keine Schranke.
    Int max_cell_index_exclusive = -1;
    // Blockiert die Zelle des Spielers das Zielfeld? In den sieben Staedten und
    // in Burg Fulgar ja -- deren Z. 7 beginnt mit `IFK=6144+X+35*YGOTO9`. Das
    // Schloss (ddd.twnc.prg Z. 7, Abweichung Nr. 176) hat diese Pruefung als
    // einziger Ort NICHT: dort laeuft eine Wache dem Spieler auf die Zelle. Im
    // Original faellt das kaum auf, weil die Spielerfigur ueber der Kachel
    // gezeichnet wird -- der Port zeichnet sie ebenso zuletzt.
    bool blocks_on_player_cell = true;

    CityNPCMoveRequest();
};

}  // namespace ddd
