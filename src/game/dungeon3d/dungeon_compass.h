// Uebersetzt aus scripts/dungeon3d/dungeon_compass.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class GameFlagState;

// Der Kompass der Ego-3D-Dungeons (`ddd.twnm.prg` und `ddd.twnp.prg`
// jeweils Z. 300, siehe docs/navigation_aids_sextant_and_compass.md).
//
// ```
// 300 IFPEEK(49354)THENPRINTD$SPC(7)"{hellblau}▏ {weiss}"
//     MID$("NORDENOSTEN SÜDEN WESTEN",1+6*A,6)" {hellblau}$"
// ```
//
// Ohne Kompass im Gepaeck druckt das Original gar nichts -- die untere
// Kartenkante bleibt dann durchgehend. Mit Kompass unterbricht der
// Richtungstext sie zwischen zwei Endkappen, genau wie der Ortsname die
// obere Kante.
//
// **Nicht mit dem Sextanten verwechseln** (`$C0C3`/49347, Taste `P`,
// Laenge und Breite auf der WELTKARTE, siehe WorldPositionReading): das
// sind zwei verschiedene Gegenstaende an zwei verschiedenen Adressen.
class DungeonCompass : public RefCounted {
    DDD_CLASS(DungeonCompass, RefCounted)
public:
    // Z. 300: `PEEK(49354)`. Gekauft in Mubrak als "Magnet-Eisen" fuer 150
    // Gold (Schluesselwort `PLEI`).
    inline static const String COMPASS_FLAG = "original_49354_kompass_obtained"_s;
    // Z. 300 `MID$(...,1+6*A,6)`: vier Sechserblöcke, in dieser Reihenfolge.
    // "OSTEN" und "SÜDEN" tragen im Original ein angehaengtes Leerzeichen,
    // damit alle Bloecke gleich lang sind; hier stehen sie ohne.
    //
    // **PRAEZISIERT 2026-08-26.** Hier stand, das Leerzeichen werde
    // abgeschnitten, "weil das Textfeld ohnehin zentriert". Das ist der
    // Grund, warum es gutgeht -- aber kein Beleg dafuer, dass es gutgehen
    // MUSS. Das Original zentriert naemlich **nicht**: `SPC(7)` setzt fest
    // links an, und gedruckt wird `" "` + sechs Zeichen + `" "`. Dass
    // `DddMapNameBanner._center_in_field()` dasselbe liefert, ist eine
    // Eigenschaft der Zahlen -- bei acht Spalten und fuenf bis sechs Zeichen
    // Text rundet `leading = total_padding / 2` nach unten und legt den
    // Ueberschuss rechts ab, genau wie das Original. Aufrunden wuerde
    // "OSTEN" und "SÜDEN" um eine Spalte verschieben.
    //
    // Festgehalten in `dungeon_compass::test_the_banner_padding_matches_the_original_fixed_layout`,
    // das die vier Felder gegen den Originalblock rechnet statt gegen
    // Literale.
    static const TypedArray<String>& DIRECTION_TEXTS();

    static bool has_compass(Ref<GameFlagState> flag_state);
    static String direction_text(Int facing);
};

}  // namespace ddd
