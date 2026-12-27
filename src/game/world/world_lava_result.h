// Uebersetzt aus scripts/world/world_lava_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnis eines Schrittes auf eine Lavakachel der Weltkarte
// (DDD-Quellcode.bas Z. 6 + 284-290, siehe WorldLavaService).
class WorldLavaResult : public RefCounted {
    DDD_CLASS(WorldLavaResult, RefCounted)
public:
    struct Outcome {
        // Keine Lava unter dem Spieler -- nichts passiert.
        static constexpr Int NONE = 0;
        // Z. 284 `IFPEEK(49348)GOTO7`: mit dem Feuerring bleibt der Schritt
        // folgenlos, man steht auf der Lava und geht weiter.
        static constexpr Int PROTECTED = 1;
        // Z. 285-290: 30 Schaden und Rueckschub in die Gegenrichtung.
        static constexpr Int BURNED = 2;
        // Z. 285 `IFHP<1THENK=4:GOTO530`: der Schaden war toedlich.
        static constexpr Int DIED = 3;
    };

    Int outcome = Outcome::NONE;
    Int vitality_before = 0;
    Int vitality_after = 0;
    // Das Feld, auf das der Spieler zurueckgeschoben wird (Z. 286-289). Bei
    // PROTECTED/NONE die unveraenderte Position; bei DIED bleibt der Spieler
    // liegen, wo er ist.
    Vector2i position_after = Vector2i::ZERO;
    // Klang dieses Schrittes, leer wenn stumm (Stufe A4, siehe
    // docs/sound_effect_event_mapping_implementation.md). Steht im
    // Ergebnisobjekt neben `messages()`, weil beides im Original auf derselben
    // Zeile steht: `GOSUB592:...PRINT"LAVA VERBRENNT"`.
    //
    // PROTECTED bleibt stumm -- Z. 284 `IFPEEK(49348)GOTO7` springt VOR Z. 285
    // weg, mit dem Feuerring gibt es weder Meldung noch Ton.
    String sound_event_id;

    bool is_lava();
    bool is_dead();
    TypedArray<String> messages();
};

}  // namespace ddd
