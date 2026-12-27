// Uebersetzt aus scripts/world/world_gallop_service.gd
#pragma once

#include "engine/engine.h"
#include "game/map/world_tile_types.h"
#include "game/world/travel_state.h"

namespace ddd {

// Der Galopp von Pferd und Einhorn (`ddd.twna.prg` Z. 21 -> 40-42, Wirkung
// in Z. 582). Analyse: docs/world_gallop_key_analysis.md.
//
// Reine Regelklasse: kein Node, keine Anzeige, kein Klang. Der Merker selbst
// liegt in TravelState.gallop_active (Original 49346 = `$C0C2`).
//
// ```
//  40 IFPEEK(49157)<2ORPEEK(49157)>3GOTO33
//  41 POKE49346,1-PEEK(49346):IFPEEK(49346)THENPRINT"%H]HAA!%{13}":GOTO4
//  42 PRINT"%HOOH!%{13}":GOTO4
// 582 ONPEEK(49157)GOSUB584,585,585,586,584:WH=WH-1:IFWH=.ORWH>2ORPEEK(2)=5ORPEEK(49346)=.GOTO4
// 583 SYS4229:SYS4537:SYS5868:SYS5998:SYS4482:SYS5107:SYS4361:SYS5681:GOTO15
// ```
class WorldGallopService : public RefCounted {
    DDD_CLASS(WorldGallopService, RefCounted)
public:
    // Z. 41/42. Das `%` im Original ist KEIN Prozentzeichen, sondern das
    // Anfuehrungszeichen des Ortszeichensatzes -- die Klammer setzt der
    // Aufrufer mit LocationDialogueStep.QUOTE_GLYPH.
    //
    // Das Zeichen zwischen `H` und `HAA` ist PETSCII `$5D`, im Zeichensatz des
    // Spiels ein **Ü** (dieselbe Stelle wie in `S]DEN`/`GOLDST]CKE`/`L]FTE`).
    // Live aus dem Bildschirmspeicher gelesen: `00 25 08 1D 08 01 01 21 25`.
    // Die Uebergabe der vierzehnten Sitzung schrieb "HÖHAA" -- das war falsch.
    inline static const String GALLOP_ON_TEXT = "HÜHAA!"_s;
    inline static const String GALLOP_OFF_TEXT = "HOOH!"_s;
    // Z. 582 `PEEK(2)=5`. `$02` ist die Kachel-ID unter dem Spieler.
    //
    // **Etikett geklaert (2026-08-14)**: Kachel 5 ist der WALD, nicht das
    // Buschland -- die frueher hier vermutete Katalogvertauschung ist belegt und
    // in WorldTileTypes korrigiert (Klassendoku dort nennt die fuenf Belege).
    // Damit stimmt die Regel jetzt auch mit dem Handbuch (9.2.2) ueberein, das
    // den fehlenden Galoppvorteil ausdruecklich dem WALD zuschreibt, und mit
    // Z. 12, die auf Kachel 5 die WALDSCHRATE ansetzt. Der Wert 5 selbst stand
    // schon immer richtig hier; geaendert hat sich nur sein Name.
    static constexpr Int NO_GALLOP_TILE_ID = WorldTileTypes::Id::TERRAIN_FOREST;
    // Z. 40: nur Reisemodus 2 (Pferd) und 3 (Einhorn) duerfen umschalten.
    static constexpr Int FIRST_GALLOP_MODE = TravelState::Mode::HORSE;
    static constexpr Int LAST_GALLOP_MODE = TravelState::Mode::MOUNT;
    // Z. 582 bricht ab, sobald `WH` groesser als 2 ist -- damit sind Schiff (4)
    // und Feuerechse (5) auch dann bei einem Schritt, wenn der Merker gesetzt
    // waere. Zweite, unabhaengige Sperre neben Z. 40.
    static constexpr Int MAX_REMAINING_STEPS = 2;
    // Zeit zwischen zwei Galoppschritten. Es gibt in Z. 582/583 KEINE
    // Warteschleife -- das ist die reine Ausfuehrungszeit von Z. 582, Z. 583
    // (acht SYS-Aufrufe) und dem Kopf von Z. 15.
    //
    // Live gemessen (Ausfuehrungs-Checkpoint auf `$11D3`, Zyklenstoppuhr
    // zwischen zwei Treffern desselben Tastendrucks): **216 216 Takte** bei
    // 985 248 Hz (PAL) = 0,2194 s. Rechenweg und Gegenprobe:
    // docs/world_gallop_key_analysis.md Abschnitt 5.
    static constexpr double STEP_INTERVAL_SECONDS = 0.219;

    static bool can_toggle(Int mode);
    static String toggle_message(bool gallop_active_after);
    static Int steps_per_turn(Int mode, bool gallop_active, Int origin_tile_id);
};

}  // namespace ddd
