// Uebersetzt aus scripts/magic/combat_spell_targeting_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CombatActorState;
class CombatState;
class LineOfSightResult;
class SpellData;
class SpellTargetResult;

// Reine Regel-Nachschlagelogik fuer Zauberzielwahl (Aufgabenstufe 2, siehe
// docs/combat_magic_analysis.md Abschnitt 5). Kennt CombatState/
// CombatActorState/SpellData, veraendert selbst keinen Zustand, kennt
// keine UI, berechnet keine Wirkung/Astralkosten. Alle Methoden sind
// statisch, analog zu CombatMovementRules/CombatLineOfSightService.
//
// Richtungszauber verwenden denselben Sichtlinienalgorithmus wie
// Fernkampfwaffen (`CombatLineOfSightService`, siehe Analyse Abschnitt 5) --
// keine eigene Implementierung noetig. FLAMMENSPUR (DIRECTION_ALL_IN_LINE)
// ist die einzige Original-Abweichung (die Linie stoppt nicht beim ersten
// Treffer, siehe Analyse Abschnitt 6) und wird hier zentral als eigene
// Methode abgebildet, nicht als Sonderfall im Controller.
class CombatSpellTargetingService : public RefCounted {
    DDD_CLASS(CombatSpellTargetingService, RefCounted)
public:
    static Ref<SpellTargetResult> resolve(
        Ref<CombatState> combat_state, Ref<SpellData> spell, Ref<CombatActorState> caster, Vector2i direction);
    static Ref<SpellTargetResult> _resolve_self(Ref<SpellTargetResult> result, Ref<CombatActorState> caster);
    static Ref<SpellTargetResult> _resolve_direction_first_enemy(
        Ref<CombatState> combat_state, Ref<SpellTargetResult> result, Ref<CombatActorState> caster, Vector2i direction,
        Int maximum_range = -1);
    static TypedArray<Vector2i> _path_without_target(Ref<LineOfSightResult> los);
    static TypedArray<Vector2i> _cells_inside(Ref<CombatState> combat_state, Ref<LineOfSightResult> los);
    static Ref<SpellTargetResult> _resolve_direction_all_in_line(
        Ref<CombatState> combat_state, Ref<SpellTargetResult> result, Ref<CombatActorState> caster, Vector2i direction);
    static Ref<SpellTargetResult> _resolve_all_matching_enemies(
        Ref<CombatState> combat_state, Ref<SpellTargetResult> result, Ref<SpellData> spell);
    static Ref<SpellTargetResult> _resolve_all_enemies_and_self(
        Ref<CombatState> combat_state, Ref<SpellTargetResult> result, Ref<CombatActorState> caster);
    static Ref<SpellTargetResult> _resolve_player_implicit(Ref<CombatState> combat_state, Ref<SpellTargetResult> result);
};

}  // namespace ddd
