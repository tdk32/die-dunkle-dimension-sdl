// Uebersetzt aus scripts/world/world_position_reading.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class GameFlagState;

// Positionsbestimmung mit dem Sextanten (Original-Taste `P`,
// DDD-Quellcode.bas Z. 28 und 424-425).
//
// ```
// 28  IFU$="P"GOTO424
// 424 IFPEEK(49347)=.GOTO33                  -> ohne Sextant "WIE BITTE..?"
// 425 PRINT"POSITION":SYS5681:PRINT"BESTIMMEN":SYS5681:
//     PRINT" LÄNGE: ";:J=PEEK(49154)+12:K=INT(J/16):
//     PRINTCHR$(65+K)"& ";:PRINTCHR$(65+J-16*K)"'":SYS5681:
//     PRINT"BREITE: ";:J=PEEK(49155)+12:K=INT(J/16):
//     PRINTCHR$(65+K)"& "CHR$(65+J-16*K)"'"
// ```
//
// Das Spiel nennt die Koordinate nicht in Zahlen, sondern in einer
// Buchstaben-Notation aus "Grad" und "Minuten": auf die Rohkoordinate
// kommen 12 dazu, das Ergebnis wird durch 16 geteilt, und Quotient wie
// Rest werden als Buchstaben ab `A` ausgegeben. `&` ist dabei kein
// kaufmaennisches Und, sondern das Gradzeichen des Zeichensatzes
// (Zeichenindex 38, siehe tools/extract_ingame_font.py).
class WorldPositionReading : public RefCounted {
    DDD_CLASS(WorldPositionReading, RefCounted)
public:
    // Z. 424: `PEEK(49347)`.
    inline static const String SEXTANT_FLAG = "original_49347_sextant_obtained"_s;
    // Z. 425: `J=PEEK(...)+12`.
    static constexpr Int COORDINATE_OFFSET = 12;
    // Z. 425: `K=INT(J/16)`.
    static constexpr Int DEGREES_DIVISOR = 16;
    // **Der Versatz zwischen Original-PEEK und Portraster** (Abweichung
    // Nr. 191). Z. 425 rechnet mit `PEEK(49154)`, und dieser Wert ist um drei
    // Spalten groesser als die Rasterkoordinate des Ports:
    // `json_x = peek_x - 3` (dreifach belegt, siehe
    // GameStateData-Klassendoku). Live gegengeprueft am 2026-08-25: der
    // Spielstart liegt im Original auf `$C002`/`$C003` = 64/89, im Port auf
    // `WorldPlayer.START_POSITION` = (61|89).
    //
    // Ohne diese Umrechnung zeigt der Sextant drei Minuten zu wenig -- und an
    // jeder Gradgrenze sogar ein Grad zu wenig (Rohwert 52: Original
    // `E° A'`, Port `D° N'`). Die y-Achse ist NICHT betroffen, dort gibt es
    // keinen Versatz.
    //
    // `$C002` laeuft selbst im Ring 0-155 (`$124D`/`$128F`): die Portspalten
    // 153-155 sind im Original 0-2, nicht 156-158 (Nr. 526).
    static constexpr Int PEEK_X_OFFSET = 3;

    static String format_axis(Int raw_value);
    static TypedArray<String> format_lines(Vector2i world_position);
    static bool has_sextant(Ref<GameFlagState> flag_state);
    static String _letter(Int value);
};

}  // namespace ddd
