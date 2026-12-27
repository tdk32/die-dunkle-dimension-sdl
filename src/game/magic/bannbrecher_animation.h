// Uebersetzt aus scripts/magic/bannbrecher_animation.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class IngameScreen;

// Der gelungene BANNBRECHER in Bildern (Abweichung Nr. 511), gleich in
// `twnk`, `twnl` und `twnq`:
//
//   3020 PRINT"ES GELINGT!":... Fels in der Karte durch Boden ersetzen
//   3022 POKE53281,14:... Klang an
//   3024 FORI=5TO50STEP5:FORJ=ITOI+10:POKES+1,J:NEXTJ,I:POKE53281,0
//   3026 FORI=0TO500:NEXT:POKE51200,15:SYS4361: ... 12, 11, 0
//
// `SYS4361` faerbt nur das stehende Bild neu; den freien Boden zeichnet erst
// der Rundenkopf (`GOTO100`). Der gebannte Fels ist also bis zuletzt zu sehen.
class BannbrecherAnimation : public RefCounted {
    DDD_CLASS(BannbrecherAnimation, RefCounted)
public:
    static constexpr Int FLASH_COLOR_INDEX = 14;
    // Z. 3022-3024, die Klangschleife. Zyklengenau gemessen.
    static constexpr double FLASH_SECONDS = 0.94;
    // Nach jeder dieser Farben bleibt das Bild einen Schritt lang stehen.
    static const TypedArray<Int>& FADE_COLOR_INDICES();

    static Task<bool> play(
        Ref<Node> owner, Ref<IngameScreen> screen, Callable tile_data, String sound_event_id, double lead_seconds, double step_seconds);
    static Task<bool> _wait(Ref<Node> owner, double seconds);
};

}  // namespace ddd
