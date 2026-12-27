// Uebersetzt aus scripts/combat/line_of_sight_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnis einer Sichtlinienpruefung (CombatLineOfSightService.check(), siehe
// docs/combat_ranged_analysis.md Abschnitt 5). Reine Datenklasse, keine
// Zustandsaenderung, keine UI.
class LineOfSightResult : public RefCounted {
    DDD_CLASS(LineOfSightResult, RefCounted)
public:
    // true, wenn die Linie ein lebendes Ziel erreicht hat, OHNE vorher durch
    // Kartenrand, Hindernis oder einen anderen Akteur gestoppt zu werden.
    bool clear = false;
    Vector2i source_position = Vector2i::ZERO;
    Vector2i target_position = Vector2i::ZERO;
    // Alle durchlaufenen Zellen in Reihenfolge (Analyse Abschnitt 5), inklusive
    // der letzten (blockierenden oder treffenden) Zelle.
    TypedArray<Vector2i> checked_cells;
    // Nur gesetzt, wenn die Linie durch Terrain/Kartenrand gestoppt wurde
    // (Vector2i(-1,-1), falls nicht zutreffend).
    Vector2i blocking_position = Vector2i(-1, -1);
    Int blocking_tile_id = -1;
    // Nur gesetzt, wenn ein Akteur (nicht das beabsichtigte Ziel) die Linie
    // blockiert hat.
    String blocking_actor_id;
    // Tatsaechlich zurueckgelegte Distanz bis zum Ziel bzw. Abbruchpunkt
    // (Manhattan-Distanz entlang der Geraden, da nur eine Achse veraendert
    // wird, siehe Analyse Abschnitt 5).
    Int distance = 0;
    // false, wenn Kartenrand erreicht wurde, bevor ein Ziel gefunden wurde.
    bool in_range = true;
    TypedArray<String> errors;
};

}  // namespace ddd
