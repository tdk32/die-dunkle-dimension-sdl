#include "game/world/world_gallop_service.h"

namespace ddd {

// Z. 40. Alles andere faellt auf Z. 33 ("WIE BITTE..?").
bool WorldGallopService::can_toggle(Int mode) {
    return mode >= FIRST_GALLOP_MODE && mode <= LAST_GALLOP_MODE;
}

// Z. 41: `POKE49346,1-PEEK(49346)` -- ein reiner Umschalter.
String WorldGallopService::toggle_message(bool gallop_active_after) {
    return gallop_active_after ? GALLOP_ON_TEXT : GALLOP_OFF_TEXT;
}

// Wie viele Schritte ein Zug in dieselbe Richtung macht.
//
// Z. 4 setzt `WH=PEEK(49157)`, Z. 582 zaehlt je Schritt herunter und bricht
// bei `WH=0`, `WH>2`, Terrain 5 oder geloeschtem Merker ab. Daraus:
//
//   Modus 1 (zu Fuss)      WH 1->0                    1 Schritt
//   Modus 2 (Pferd)        WH 2->1->0                 2 Schritte
//   Modus 3 (Einhorn)      WH 3->2->1->0              3 Schritte
//   Modus 4 (Schiff)       WH 4->3, 3>2               1 Schritt
//   Modus 5 (Feuerechse)   WH 5->4, 4>2               1 Schritt
//
// Pferd und Einhorn live gegengeprueft (2 bzw. 3 Felder je Tastendruck).
//
// `origin_tile_id` ist das Feld, VON dem der Zug ausgeht -- nicht das Ziel.
// `$02` wird ausschliesslich in `SYS5966` geschrieben, und das steht nur in
// Z. 4, also vor dem Schritt; Z. 583 ruft es zwischen zwei Galoppschritten
// nicht erneut auf (Analyse Abschnitt 2.3, live per Schreib-Checkpoint auf
// `$0002` bestaetigt).
Int WorldGallopService::steps_per_turn(Int mode, bool gallop_active, Int origin_tile_id) {
    if (mode < TravelState::Mode::ON_FOOT) {
        return 1;
    }
    Int remaining = mode;
    Int steps = 0;
    // Obergrenze ist der hoechste Reisemodus -- `WH` startet auf `mode` und
    // faellt je Schritt um eins, mehr Durchlaeufe kann es nicht geben.
    for (Int _attempt = 0; _attempt < TravelState::Mode::FLYING_MOUNT; ++_attempt) {
        steps += 1;
        remaining -= 1;
        if (remaining <= 0 || remaining > MAX_REMAINING_STEPS) {
            break;
        }
        if (!gallop_active || origin_tile_id == NO_GALLOP_TILE_ID) {
            break;
        }
    }
    return steps;
}

static const ClassBinder<WorldGallopService> binder_WorldGallopService(
    "WorldGallopService", "res://scripts/world/world_gallop_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
