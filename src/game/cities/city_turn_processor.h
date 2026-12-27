// Uebersetzt aus scripts/cities/city_turn_processor.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CityMapData;
class CityNPCMovementService;
class CityNPCRuntimeState;
class CityTurnResult;
class TurnCounterState;

// Der Rundenkopf der Ortsschleife -- Z. 100 von `twnc` bis `twnl` und
// `twno`:
//
//     100 POKE2,X:POKE182,Y:SYS6052:SYS4482:SYS4537:GOSUB7:SYS4361:SYS5440:SYS5681
//
// Zwei Dinge stehen dort: `GOSUB7` bewegt die NPCs (in `twnk`/`twnl` fehlt
// es -- die Magierorden haben keine wandernden Bewohner), und `SYS5440`
// (`$1540`, "inc $C038") erhoeht den **einen** Zugzaehler des Spiels.
//
// Der Zaehler war bis 2026-08-17 nur an `WorldMapView` und die 3D-Dungeons
// angeschlossen (Nr. 69). Die Belegliste dort war aber ueber die
// LESEstellen von `PEEK(49208)` erhoben, nicht ueber die SCHREIBstelle:
// `SYS5440` steht in **allen siebzehn** Ortstreibern. Wer eine Stunde in
// einer Stadt verbrachte, alterte im Port deshalb nicht -- der Nahrungstakt
// (`PEEK(49208)AND31`) sah diese Zuege nie.
class CityTurnProcessor : public RefCounted {
    DDD_CLASS(CityTurnProcessor, RefCounted)
public:
    inline static const String ACTION_PLAYER_MOVED = "player_moved"_s;
    inline static const String ACTION_PLAYER_BLOCKED = "player_blocked"_s;
    inline static const String ACTION_WAIT = "wait"_s;
    inline static const String ACTION_DIALOG_ENDED = "dialog_ended"_s;
    inline static const String ACTION_EXIT_REACHED = "exit_reached"_s;
    // Jede Taste, die im Original auf `GOTO100` endet, ohne den Spieler zu
    // bewegen: Z. 190 "WIE BITTE..?", Z. 191 "MACH DAS DRAUSSEN!" und Z. 258
    // "NEIN" der abgebrochenen Richtungsabfrage.
    inline static const String ACTION_NON_MOVING_KEY = "non_moving_key"_s;
    // Der Rundenkopf, der beim BETRETEN des Ortes laeuft, bevor die erste
    // Taste gelesen wird. Die Initialisierung endet auf Z. 100 -- `twnc`-`twnj`
    // per `30 GOTO100`, `twnk`/`twnl`/`twno` durch Durchfallen von Z. 25.
    inline static const String ACTION_LOCATION_ENTERED = "location_entered"_s;

    Int turn_index = 0;
    // Der geteilte Zugzaehler des Spiels. Ohne use_shared_counter() bleibt er
    // null und der Prozessor zaehlt nur seinen eigenen turn_index weiter -- so
    // laufen Testaufbauten ohne GameState unveraendert.
    Ref<TurnCounterState> _turn_counter;

    void use_shared_counter(Ref<TurnCounterState> counter);
    Ref<CityTurnResult> process_turn(
        String player_action_type, Ref<CityMapData> map_data, Vector2i player_position, TypedArray<Ref<CityNPCRuntimeState>> runtime_states,
        Ref<CityNPCMovementService> movement_service, bool movement_locked = false);
};

}  // namespace ddd
