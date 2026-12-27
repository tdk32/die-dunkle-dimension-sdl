// Uebersetzt aus scripts/combat/combat_line_of_sight_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CombatActorState;
class CombatState;
class LineOfSightResult;

// Reine Regel-Nachschlagelogik fuer Fernkampf-Sichtlinien (Aufgabenstufe 2,
// siehe docs/combat_ranged_analysis.md Abschnitt 5). Kennt CombatState/
// CombatMapData/CombatActorState, veraendert selbst keinen Zustand, kennt
// keine UI, berechnet keinen Treffer/Schaden (das bleibt CombatState
// vorbehalten). Alle Methoden sind statisch, analog zu CombatMovementRules.
//
// Originalbeleg (Z. 116-123): die Geschossbahn ist eine reine
// Ein-Achsen-Geradenbewegung in exakt einer Kardinalrichtung, ein Feld pro
// Schritt -- kein Bresenham, keine Diagonale. Abbruch bei Kartenrand,
// Hindernis oder dem ersten lebenden Akteur in der Bahn.
//
// AUFGELOEST (2026-08-06, siehe docs/combat_message_flow_analysis.md
// Abschnitt 12): die Original-Hindernis-Zeichencodes 5/24/25/>69 sind exakt
// die Original-Tile-IDs, die auch `CombatMapData.tiles` fuehrt -- alle vier
// liegen als eigene Kacheln im Kampf-Tileatlas (5 = Wald, Kachel 4 ist
// das Buschland und blockiert nichts -- belegt 2026-08-14,
// 24/25/70 = Kampfdekoration, siehe assets/combat/tiles/combat_tiles.json).
// Die frueher hier dokumentierte Naeherung "jede nicht begehbare Zelle
// blockiert" ist damit hinfaellig und war nachweislich zu streng: Wasser
// (0/1/2) blockiert im Original KEINE Geschossbahn.
//
// Die blockierenden IDs stehen datengetrieben in combat_tiles.json
// (`blocks_player_projectile`/`blocks_enemy_projectile`, erzeugt von
// tools/extract_combat_tiles.py), nicht im Code. Die ELBENBOGEN-Sonderregel
// (`pierces_terrain=true`, Z. 117 "IFWA<>17ORZZ>.") durchdringt diese
// Terrainblockade weiterhin, nicht aber einen lebenden Akteur in der Bahn.
class CombatLineOfSightService : public RefCounted {
    DDD_CLASS(CombatLineOfSightService, RefCounted)
public:
    static Ref<LineOfSightResult> check(
        Ref<CombatState> combat_state, Ref<CombatActorState> actor, Vector2i direction, bool pierces_terrain = false,
        Int maximum_range = -1);
    static Ref<LineOfSightResult> check_enemy_projectile(Ref<CombatState> combat_state, Ref<CombatActorState> enemy);
    static Ref<CombatActorState> _find_enemy_at(Ref<CombatState> combat_state, Vector2i position);
};

}  // namespace ddd
