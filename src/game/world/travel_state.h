// Uebersetzt aus scripts/world/travel_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Fortbewegungsart des Spielers auf der Weltkarte und die Standorte der
// abgestellten Fahrzeuge (DDD-Quellcode.bas Z. 389-423, siehe
// docs/ship_system_analysis.md Abschnitt 1).
//
// Das Original fuehrt keinen "Schiff-Besitz", sondern eine Tabelle mit vier
// Steckplaetzen: 49157 haelt die aktuelle Fortbewegungsart, zu jedem Slot J
// gehoert eine abgestellte Weltposition (X in 49156+J, Y in 49160+J). Wer
// auf einem Fahrzeug sitzt, dessen Slot steht auf 255/255 -- es liegt dann
// nicht mehr auf der Karte.
//
// Reine Zustandsklasse: keine UI, keine Kartenkenntnis, keine
// Passierbarkeitsregeln (die stehen im Original im Maschinencode, siehe
// Analyse Abschnitt 2).
class TravelState : public RefCounted {
    DDD_CLASS(TravelState, RefCounted)
public:
    // Z. 418/420-422: die Werte von 49157.
    struct Mode {
        static constexpr Int ON_FOOT = 1;
        static constexpr Int HORSE = 2;
        static constexpr Int MOUNT = 3;
        static constexpr Int SHIP = 4;
        static constexpr Int FLYING_MOUNT = 5;
    };
    // Z. 423: `POKE49156+J,255:POKE49160+J,255` -- Slot ist besetzt, das
    // Fahrzeug liegt nirgends auf der Karte.
    static constexpr Vector2i STOWED = Vector2i(255, 255);
    // Z. 390 prueft `FORJ=5TO2STEP-1`, also nur die Fahrzeugslots.
    static constexpr Int FIRST_VEHICLE_SLOT = Mode::HORSE;
    static constexpr Int LAST_VEHICLE_SLOT = Mode::FLYING_MOUNT;
    // `ddd.twne.prg` Z. 1180: `POKE49160,48:POKE49164,35` -- Slot 4 (Schiff)
    // direkt noerdlich von Thorwal.
    //
    // KORREKTUR gegenueber dem Original-Literal: zwischen den PEEK-Koordinaten
    // des Originals und dem extrahierten Kartenraster des Ports liegt der
    // bekannte Versatz `json_x = peek_x - 3` (siehe Skill vice-live-gameplay-
    // control Abschnitt 2.3). Im Raster liegt Thorwal (Kachel 12) auf (45|36)
    // und das flache Wasser davor auf (45|35) -- (48|35) waere hier Gebirge.
    static constexpr Vector2i SHIP_ANCHOR_POSITION = Vector2i(45, 35);
    // Z. 419-422 und Z. 472 (`FORI=0TO37:READM$(I)`, also 0-basiert): der Name,
    // den `BESTEIGE` nennt. Schiff (4) hat keinen Namen -- es meldet `AN BORD`.
    // M$(12) = EINHORN, M$(7) = FEUERECHSE.
    static const Dictionary& VEHICLE_NAMES();

    Int mode = Mode::ON_FOOT;
    // Original 49346 (`$C0C2`): der Galoppmerker von Pferd und Einhorn, Taste
    // `H` (Z. 21 -> 40-42, siehe WorldGallopService und
    // docs/world_gallop_key_analysis.md). Er steht innerhalb des gespeicherten
    // Bereichs `$C000`-`$C0D0`, gehoert also in den Reisezustand und nicht in
    // eine Szene.
    bool gallop_active = false;
    // Slot (2..5) -> abgestellte Weltposition. Ein fehlender Slot bedeutet
    // "dieses Fahrzeug besitzt der Spieler nicht".
    Dictionary vehicle_positions;

    bool is_on_foot();
    bool is_aboard_ship();
    bool owns_vehicle(Int slot);
    void acquire_vehicle(Int slot, Vector2i position);
    Int vehicle_slot_at(Vector2i position);
    TypedArray<Vector2i> parked_cells();
    bool board(Int slot);
    bool disembark(Vector2i position);
    static String vehicle_name(Int slot);
    static Int to_world_travel_mode(Int travel_mode);
    static Int from_world_travel_mode(Int world_travel_mode);
    Dictionary to_dictionary();
    static Ref<TravelState> from_dictionary(Dictionary data);
};

}  // namespace ddd
