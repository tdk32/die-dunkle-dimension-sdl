// Uebersetzt aus scripts/combat/combat_action.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reine Datenklasse fuer eine angeforderte Kampfhandlung (Aufgabenstufe 2,
// siehe docs/combat_turn_system_analysis.md Abschnitt 1.2/1.3). Enthaelt
// keine Regeln/Logik -- Pruefung und Ausfuehrung erfolgen in CombatState
// via CombatMovementRules.
class CombatAction : public RefCounted {
    DDD_CLASS(CombatAction, RefCounted)
public:
    // `PASS` ist ein Zug ohne eigene Wirkung und ohne eigene Meldung: die
    // Tasten `W` (Waffenwechsel), `I` (Inventur), `_` (Pause) und jede
    // unbekannte Taste enden im Original auf `GOTO153`, also im Gegnerzug
    // (Z. 82/84/85/86, byteweise belegt in
    // docs/combat_turn_head_analysis.md Abschnitt 4). Ihre Bildschirmausgabe
    // erzeugt der Controller vorher selbst -- anders als bei `WAIT`, dessen
    // "WARTEN..." aus CombatState kommt.
    struct Type {
        static constexpr Int MOVE = 0;
        static constexpr Int MELEE_ATTACK = 1;
        static constexpr Int RANGED_ATTACK = 2;
        static constexpr Int CAST_SPELL = 3;
        static constexpr Int WAIT = 4;
        static constexpr Int PASS = 5;
        static constexpr Int INVALID = 6;
    };

    String actor_instance_id;
    Int action_type = Type::INVALID;
    // Nur bei CAST_SPELL relevant (Aufgabenstufe 3, siehe
    // docs/combat_magic_analysis.md).
    Int spell_id = -1;
    Int spell_variable_amount = -1;
    // Nur bei MOVE/MELEE_ATTACK/RANGED_ATTACK relevant: eine der vier
    // Kardinalrichtungen (Vector2i.UP/DOWN/LEFT/RIGHT) -- keine Diagonale, siehe
    // docs/combat_turn_system_analysis.md Abschnitt 2/3.1 und
    // docs/combat_ranged_analysis.md Abschnitt 3/5 (auch Fernkampf kennt nur die
    // vier Kardinalrichtungen, keine freie Zielwahl).
    Vector2i direction = Vector2i::ZERO;
    Vector2i source_position = Vector2i(-1, -1);
    Vector2i target_position = Vector2i(-1, -1);
};

}  // namespace ddd
