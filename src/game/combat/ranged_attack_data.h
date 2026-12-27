// Uebersetzt aus scripts/combat/ranged_attack_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reines Ergebnisobjekt eines Fernkampfschuss-Versuchs (Aufgabenstufe 2/3,
// siehe docs/combat_ranged_analysis.md). Fasst Geschossbahn, Munitions-/
// Ladezustand und das gefundene Ziel zusammen -- reine Datenklasse, keine
// Zustandsaenderung, keine UI.
//
// Munition ist im Original ausdruecklich unbegrenzt (Analyse Abschnitt 4,
// Handbuch Z. 2504-2509: "Zwar hast Du immer genug Munition ..."). Die
// einzige Einschraenkung ist der Ladezustand (siehe CombatAmmunitionService).
// `ammunition_before`/`ammunition_after` bleiben deshalb auf dem Sentinel
// `UNLIMITED_AMMUNITION` (-1) -- kein erfundener Munitionszaehler.
class RangedAttackData : public RefCounted {
    DDD_CLASS(RangedAttackData, RefCounted)
public:
    static constexpr Int UNLIMITED_AMMUNITION = -1;

    String attacker_id;
    Int weapon_id = -1;
    String ammunition_type = "none"_s;
    Vector2i source_position = Vector2i::ZERO;
    Vector2i target_position = Vector2i::ZERO;
    Vector2i direction = Vector2i::ZERO;
    Int distance = 0;
    // Alle entlang der Schusslinie durchlaufenen Zellen, in Reihenfolge
    // (Analyse Abschnitt 5), fuer Diagnose/Debugoverlay.
    TypedArray<Vector2i> line_cells;
    String target_actor_id;
    Int ammunition_before = UNLIMITED_AMMUNITION;
    Int ammunition_after = UNLIMITED_AMMUNITION;
    // Ladezustand NACH diesem Versuch (0=entladen,1=laedt,2=einsatzbereit),
    // siehe CombatAmmunitionService.
    Int reload_state = 0;
};

}  // namespace ddd
