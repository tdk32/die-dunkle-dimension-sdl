#include "game/magic/combat_spell_targeting_service.h"

#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_line_of_sight_service.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_state.h"
#include "game/combat/line_of_sight_result.h"
#include "game/magic/spell_data.h"
#include "game/magic/spell_target_result.h"
#include "game/magic/spell_target_type.h"

namespace ddd {

Ref<SpellTargetResult> CombatSpellTargetingService::resolve(
    Ref<CombatState> combat_state, Ref<SpellData> spell, Ref<CombatActorState> caster, Vector2i direction) {
    Ref<SpellTargetResult> result = make<SpellTargetResult>();
    result->spell_id = spell != nullptr ? spell->id : -1;
    if (combat_state == nullptr || spell == nullptr || caster == nullptr) {
        result->errors.append("missing_context"_s);
        return result;
    }
    result->target_type = spell->target_type;
    switch (spell->target_type) {
        case SpellTargetType::Type::SELF: {
            return _resolve_self(result, caster);
        }
        case SpellTargetType::Type::DIRECTION_FIRST_ENEMY: {
            return _resolve_direction_first_enemy(combat_state, result, caster, direction, spell->maximum_range);
        }
        case SpellTargetType::Type::DIRECTION_ALL_IN_LINE: {
            return _resolve_direction_all_in_line(combat_state, result, caster, direction);
        }
        case SpellTargetType::Type::ALL_MATCHING_ENEMIES: {
            return _resolve_all_matching_enemies(combat_state, result, spell);
        }
        case SpellTargetType::Type::ALL_ENEMIES_AND_SELF: {
            return _resolve_all_enemies_and_self(combat_state, result, caster);
        }
        case SpellTargetType::Type::PLAYER_IMPLICIT: {
            return _resolve_player_implicit(combat_state, result);
        }
        default: {
            result->errors.append("unsupported_target_type"_s);
            return result;
        }
    }
}

Ref<SpellTargetResult> CombatSpellTargetingService::_resolve_self(Ref<SpellTargetResult> result, Ref<CombatActorState> caster) {
    result->valid = true;
    result->selected_actor_ids = array_of<String>({caster->actor_instance_id});
    result->selected_position = caster->position;
    return result;
}

// `maximum_range` kommt aus dem Zauberkatalog und ist fuer alle
// Richtungszauber ausser dem TODESBLITZ -1 („bis Rand oder Hindernis").
// Der TODESBLITZ reicht genau ein Feld -- twna Z. 115 `IFZZ=5THENZ=0`,
// Abweichung Nr. 259.
Ref<SpellTargetResult> CombatSpellTargetingService::_resolve_direction_first_enemy(
    Ref<CombatState> combat_state, Ref<SpellTargetResult> result, Ref<CombatActorState> caster, Vector2i direction, Int maximum_range) {
    if (direction == Vector2i::ZERO) {
        result->blocked_reason = "no_direction"_s;
        return result;
    }
    Ref<LineOfSightResult> los = CombatLineOfSightService::check(combat_state, caster, direction, false, maximum_range);
    result->in_range = los->in_range;
    result->line_of_sight_clear = los->clear;
    result->blocked_position = los->blocking_position;
    if (!los->clear) {
        result->blocked_reason = !los->in_range ? "out_of_range"_s : "no_line_of_sight"_s;
        // Auch der Fehlschuss fliegt: bis zum Hindernis oder zum letzten
        // Feld vor dem Rand (Z. 116/117, Nr. 435).
        result->path = _cells_inside(combat_state, los);
        if (!result->path.is_empty()) {
            result->selected_position = result->path.pop_back();
        }
        return result;
    }
    result->valid = true;
    result->selected_actor_ids = array_of<String>({los->blocking_actor_id});
    result->selected_position = los->target_position;
    result->path = _path_without_target(los);
    return result;
}

// Die Zwischenfelder der Bahn: alles, was `check()` geprueft hat, ohne das
// Zielfeld selbst -- dort uebernimmt die Markersequenz (Abweichung Nr. 260).
TypedArray<Vector2i> CombatSpellTargetingService::_path_without_target(Ref<LineOfSightResult> los) {
    TypedArray<Vector2i> cells;
    for (Vector2i cell : los->checked_cells) {
        if (cell == los->target_position) {
            continue;
        }
        cells.append(cell);
    }
    return cells;
}

TypedArray<Vector2i> CombatSpellTargetingService::_cells_inside(Ref<CombatState> combat_state, Ref<LineOfSightResult> los) {
    TypedArray<Vector2i> cells;
    for (Vector2i cell : los->checked_cells) {
        if (combat_state->map_data->is_inside(cell)) {
            cells.append(cell);
        }
    }
    return cells;
}

// FLAMMENSPUR (Nr. 435): Z. 120 `IFZZ=4GOTO116` und Z. 143/147
// `IFZZ=4GOTO116` -- weder ein Treffer noch ein Hindernis haelt sie auf, sie
// endet immer am Rand. `path` enthaelt deshalb ALLE Felder bis dorthin,
// auch die der getroffenen Gegner.
Ref<SpellTargetResult> CombatSpellTargetingService::_resolve_direction_all_in_line(
    Ref<CombatState> combat_state, Ref<SpellTargetResult> result, Ref<CombatActorState> caster, Vector2i direction) {
    if (direction == Vector2i::ZERO) {
        result->blocked_reason = "no_direction"_s;
        return result;
    }
    Ref<CombatActorState> scan_actor = make<CombatActorState>();
    scan_actor->position = caster->position;
    while (true) {
        Ref<LineOfSightResult> los = CombatLineOfSightService::check(combat_state, scan_actor, direction, true);
        result->path.append_array(_cells_inside(combat_state, los));
        if (!los->clear) {
            break;
        }
        result->selected_actor_ids.append(los->blocking_actor_id);
        result->selected_position = los->target_position;
        scan_actor->position = los->target_position;
    }
    result->valid = !result->selected_actor_ids.is_empty();
    if (!result->valid) {
        result->blocked_reason = "no_target_found"_s;
    }
    return result;
}

Ref<SpellTargetResult> CombatSpellTargetingService::_resolve_all_matching_enemies(
    Ref<CombatState> combat_state, Ref<SpellTargetResult> result, Ref<SpellData> spell) {
    TypedArray<String> matched;
    for (Ref<CombatActorState> enemy : combat_state->enemy_actors) {
        if (spell->affected_enemy_type_indices.has(enemy->original_enemy_id)) {
            matched.append(enemy->actor_instance_id);
        }
    }
    result->valid = true;
    result->selected_actor_ids = matched;
    if (matched.is_empty()) {
        result->blocked_reason = "no_target_found"_s;
    }
    return result;
}

Ref<SpellTargetResult> CombatSpellTargetingService::_resolve_all_enemies_and_self(
    Ref<CombatState> combat_state, Ref<SpellTargetResult> result, Ref<CombatActorState> caster) {
    TypedArray<String> targets;
    for (Ref<CombatActorState> enemy : combat_state->enemy_actors) {
        targets.append(enemy->actor_instance_id);
    }
    targets.append(caster->actor_instance_id);
    result->valid = true;
    result->selected_actor_ids = targets;
    return result;
}

Ref<SpellTargetResult> CombatSpellTargetingService::_resolve_player_implicit(Ref<CombatState> combat_state, Ref<SpellTargetResult> result) {
    if (combat_state->player_actor == nullptr) {
        result->blocked_reason = "no_target_found"_s;
        return result;
    }
    result->valid = true;
    result->selected_actor_ids = array_of<String>({combat_state->player_actor->actor_instance_id});
    result->selected_position = combat_state->player_actor->position;
    return result;
}

static const ClassBinder<CombatSpellTargetingService> binder_CombatSpellTargetingService(
    "CombatSpellTargetingService", "res://scripts/magic/combat_spell_targeting_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
