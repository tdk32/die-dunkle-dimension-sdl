// Uebersetzt aus scripts/combat/combat_movement_rules.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CombatActorState;
class CombatMapData;
class CombatState;

// Reine Regel-Nachschlagelogik fuer Kampffeldbewegung (Aufgabenstufe 2,
// siehe docs/combat_turn_system_analysis.md Abschnitt 2/5). Kennt
// CombatMapData und CombatActorState, veraendert selbst keinen Zustand,
// kennt keine UI. Alle Methoden sind statisch (reine Funktionen).
class CombatMovementRules : public RefCounted {
    DDD_CLASS(CombatMovementRules, RefCounted)
public:
    // Original-Bewegungsregel fuer laufende Akteure (docs/combat_turn_system_analysis.md
    // Abschnitt 2): Zieltile-Wert muss in [3, 11] liegen (Landterrain 3-10 plus
    // Bruecke 11), Wasser 0-2 und alles > 11 (u.a. besetzte Felder) blockiert.
    static constexpr Int WALK_TERRAIN_MIN = 3;
    static constexpr Int WALK_TERRAIN_MAX = 11;
    // Wasser-Bewegungsart (Analyse Abschnitt 5, GOSUB223 Z. 225): nur Tiles 0-2.
    static constexpr Int SWIM_TERRAIN_MAX_EXCLUSIVE = 3;
    // Flug-Bewegungsart, Z. 230 `IFPEEK(Z)<27ORPEEK(Z)=70ORPEEK(Z)=85`: jedes
    // Gelaende, dazu der hohe Bewuchs und die Schiffsaufbauten (Nr. 485).
    static constexpr Int FLY_TERRAIN_MAX_EXCLUSIVE = 27;
    static const TypedArray<Int>& FLY_TERRAIN_TALL_TILES();
    // Ergebnis eines Gegnerschritts, die beiden Werte von `K` aus `GOSUB223`:
    // `K=1` ist ein ausgefuehrter Schritt, `K=2` das Verlassen des Kampffelds
    // im Fluchtzustand (Z. 214 "IFK=2GOTO216" -> "IST GEFLOHEN"), `K=0` kein
    // Zug. `direction` ist bei `fled` die Richtung, die aus dem Feld fuehrt.
    static constexpr Int STEP_NONE = 0;
    static constexpr Int STEP_MOVE = 1;
    static constexpr Int STEP_FLED = 2;

    static Vector2i get_target_position(Ref<CombatActorState> actor, Vector2i direction);
    static bool is_occupied(Ref<CombatState> combat_state, Vector2i position);
    static bool is_terrain_allowed(Int movement_type, Ref<CombatMapData> map_data, Vector2i position);
    static bool is_spawn_allowed(Int movement_type, Ref<CombatMapData> map_data, Vector2i position);
    static String get_block_reason(Ref<CombatState> combat_state, Ref<CombatActorState> actor, Vector2i direction);
    static bool can_move_actor(Ref<CombatState> combat_state, Ref<CombatActorState> actor, Vector2i direction);
    static bool is_chebyshev_adjacent(Vector2i position_a, Vector2i position_b);
    static Dictionary resolve_enemy_step(
        Ref<CombatState> combat_state, Ref<CombatActorState> actor, Vector2i target_position, bool flee,
        Ref<RandomNumberGenerator> rng = nullptr);
    static Int _random_offset(Ref<RandomNumberGenerator> rng);
    static Int _check_candidate(
        Ref<CombatState> combat_state, Ref<CombatActorState> actor, Vector2i candidate, Vector2i bounds_offset, bool may_flee_off_field);
    static bool _flier_reaches_bounds_check(Ref<CombatState> combat_state, Vector2i target);
    static Vector2i choose_step_direction(
        Ref<CombatState> combat_state, Ref<CombatActorState> actor, Vector2i target_position, bool flee,
        Ref<RandomNumberGenerator> rng = nullptr);
};

}  // namespace ddd
