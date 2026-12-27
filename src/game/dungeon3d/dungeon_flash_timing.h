// Uebersetzt aus scripts/dungeon3d/dungeon_flash_timing.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class DungeonFlashTiming : public RefCounted {
    DDD_CLASS(DungeonFlashTiming, RefCounted)
public:
    // Wie lange die Farbe eines Kampf- oder Fallenblitzes steht, am 2026-12-26
    // zyklengenau in `twnm` gemessen (Abweichung Nr. 510): vom `POKE53281,<n>` bis
    // zum `POKE53281,0`. Dazwischen liegen Klang, Wurf und Text, deshalb dauert
    // jeder verschieden lang.
    static constexpr double DEFAULT_SECONDS = 0.089;  // `GOSUB30054` allein, z. B. der Graf (`twnp` Z. 5634)
    static const Dictionary& SECONDS();
    // Z. 2920-2930: trifft der Zauber, steht Weiss, bis der Text gedruckt ist.
    static constexpr double SPELL_HITS_SECONDS = 0.222;
    // Vom Ende der Zauberschleife (`POKE53281,0`) bis zum Trefferblitz.
    static constexpr double SPELL_TO_HIT_SECONDS = 0.19;

    static double seconds_for(Dictionary step);
};

}  // namespace ddd
