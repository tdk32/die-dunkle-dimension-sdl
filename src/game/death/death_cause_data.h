// Uebersetzt aus scripts/death/death_cause_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class DeathCauseData : public RefCounted {
    DDD_CLASS(DeathCauseData, RefCounted)
public:
    // Katalog der belegten Todesursachen (DDD-Quellcode.bas Z. 530-536, siehe
    // docs/death_and_game_over_original_analysis.md Abschnitt 2). Der
    // Originalcode unterscheidet die Ursache ueber die zuletzt gesetzte
    // Variable `K` (1..4).
    //
    // **`K` bedeutet je Treiber etwas anderes** (Abweichung Nr. 139). Der
    // Zahlenwert ist derselbe, der Text nicht:
    //
    //   twna  533 IFK=4THENPRINT"{9F}VERBRANNT{13}
    //   twnm  13028 IFK=4THENPRINT"{9F}IN EINE FALLE{13}":SYS5681:PRINT"GELAUFEN{13}
    //   twnp  13028 dito
    //
    // Bis zum 2026-08-21 stand hier "kein Ertrinken, **keine Falle mit eigenem
    // Code**, keine Sturzschaeden -- Negativbefund". Die Falle HAT einen
    // eigenen Text; sie teilt sich nur die Nummer mit dem Verbrennen. Der
    // Dungeontod durch eine Falle meldete deshalb "VERBRANNT".
    struct Cause {
        static constexpr Int NONE = 0;
        static constexpr Int POISON = 1;
        static constexpr Int STARVATION = 2;
        static constexpr Int MONSTER = 3;
        static constexpr Int BURNED = 4;
        static constexpr Int DRAGON_FIRE = 5;
        static constexpr Int TRAP = 6;
    };
    // `label` ist der Originaltext nach "TODESURSACHE:" (Z. 532-535).
    // `%s` in MONSTER wird durch den Anzeigenamen des toetenden Wesens ersetzt
    // (Z. 532 "M$(M(I))" HAT":SYS5681:PRINT"DICH GET£TET.").
    // DRAGON_FIRE ist ein eigener, ortsspezifischer Ursachentext des
    // Drachenhort-Sonderkampfs (source/full/ddd.twnn.prg Zeile 13022:
    // "TODESURSACHE: DRACHENFEUER") -- bewusst NICHT ueber Cause.BURNED
    // ("VERBRANNT") abgebildet, da dessen Label aus dem allgemeinen
    // Hauptspiel-Todessystem (DDD-Quellcode.bas Z. 530-536) stammt und dort
    // fuer andere Ursachen unveraendert bleiben muss (siehe
    // docs/dragon_lair_existing_implementation_audit.md Abschnitt 4).
    static const Dictionary& _DEFINITIONS();

    static bool is_known(Int cause);
    static String get_id(Int cause);
    static Int from_id(String id);
    static String get_display_text(Int cause, String source_name = ""_s);
};

}  // namespace ddd
