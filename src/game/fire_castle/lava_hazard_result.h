// Uebersetzt aus scripts/fire_castle/lava_hazard_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnis eines Lava-Zyklus in Burg Fulgar (ddd.twno.prg Z. 102/6200-6324).
// Reine Ergebnisstruktur ohne Logik -- der Service entscheidet, der
// Controller stellt dar.
class LavaHazardResult : public RefCounted {
    DDD_CLASS(LavaHazardResult, RefCounted)
public:
    // Kein Lavafeld oder Feuerring vorhanden -- Z. 102 hat gar nicht ausgeloest.
    bool triggered = false;
    // Z. 6210: `HP=HP-30`.
    Int damage = 0;
    Int vitality_before = 0;
    Int vitality_after = 0;
    // Z. 6210 `IFHP<1THENHP=.` gefolgt von Z. 6220 `IFHP=.GOTO6300` -- der
    // Todesbildschirm laeuft, danach rettet Z. 6320 (`POKE49230,30`) den
    // Spieler auf 30 Lebenspunkte. In dieser Burg kann man an Lava NICHT
    // sterben.
    bool rescued = false;
    // Z. 6230-6236: der Spieler wird um ein Feld zurueckgeschoben, indem die
    // zuletzt gedrueckte Richtung umgekehrt wird.
    Vector2i push_back_direction = Vector2i::ZERO;
    Vector2i position_before = Vector2i::ZERO;
    Vector2i position_after = Vector2i::ZERO;
    // Bereits auf die 16 Zeichen des Textfensters vorgebrochene Zeilen samt
    // ihrer Original-Farbrolle (siehe LavaHazardService.LINE_ROLE_*).
    TypedArray<Dictionary> lines;
};

}  // namespace ddd
