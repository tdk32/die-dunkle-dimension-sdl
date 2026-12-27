// Uebersetzt aus scripts/world/world_flight_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Regeln des Feuerechsenflugs (ddd.twna.prg Z. 22 -> 43-56, siehe
// docs/world_flight_analysis.md). Reine Logik ohne Anzeige und ohne Takt --
// die Schleife selbst steht in WorldMapView, weil sie zeichnet.
//
// Der Flug ist im Original **keine Fortbewegungsart**, sondern eine eigene
// Programmschleife: Z. 51-54 rufen die Bewegungsroutinen direkt auf und
// umgehen damit die Begehbarkeitspruefung `SYS4877` der Hauptschleife
// vollstaendig. Deshalb kennt diese Klasse auch keine Zielkachelpruefung
// fuer den Flugschritt -- nur fuers Landen.
class WorldFlightService : public RefCounted {
    DDD_CLASS(WorldFlightService, RefCounted)
public:
    // Z. 44/55: `PRINT"%IN DIE LÜFTE!%"` bzw. `PRINT"%LANDE!%"`. Das `%` ist
    // kein Prozentzeichen, sondern das Anfuehrungszeichen des Ortszeichensatzes:
    // in `ddd.chra.prg` ist Zeichen $25 byte-identisch mit $22 (live in VICE
    // nachgelesen). Dieselbe Stelle benutzt bereits
    // `LocationDialogueStep.QUOTE_GLYPH`.
    inline static const String TAKEOFF_TEXT = "IN DIE LÜFTE!"_s;
    inline static const String LANDING_TEXT = "LANDE!"_s;
    // Z. 56, hellrot (`{96}`) wie "BLOCKIERT!".
    inline static const String BLOCKED_LANDING_TEXT = "NICHT HIER!"_s;
    // Z. 43 springt auf Z. 33, wenn keine Feuerechse geritten wird.
    inline static const String UNKNOWN_COMMAND_TEXT = "WIE BITTE..?"_s;
    // Live in VICE gemessen (siehe docs/world_flight_implementation.md
    // Abschnitt 2): rund 147.000 CPU-Takte je Durchlauf von Z. 50, bei
    // 985.248 Hz also 0,149 s. **Keine Warteschleife** -- das ist schlicht die
    // Ausfuehrungszeit der Zeile mit ihren sieben SYS-Aufrufen.
    static constexpr double STEP_INTERVAL_SECONDS = 0.149;
    // Z. 588 `IFPEEK(49208)AND7THENRETURN`: der Fluegelschlag klingt nur, wenn
    // die unteren drei Bit des Zugzaehlers null sind -- jeder achte Schritt.
    static constexpr Int WING_BEAT_MASK = 7;
    // Z. 44 setzt `J=.`, und `ONJ+1GOSUB51,…` waehlt damit Zeile 51 = `SYS4563`
    // = Norden.
    static constexpr Vector2i INITIAL_DIRECTION = Vector2i::UP;

    static bool can_take_off(Int mode);
    static bool can_land(Int tile_id);
    static bool is_wing_beat_step(Int turn_counter);
};

}  // namespace ddd
