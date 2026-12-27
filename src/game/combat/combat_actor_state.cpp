#include "game/combat/combat_actor_state.h"

#include "game/world/world_enemy_data.h"

namespace ddd {

CombatActorState::CombatActorState() {
    movement_type = WorldEnemyData::MovementType::WALK;
}

bool CombatActorState::is_alive() {
    return current_vitality > 0;
}

static const ClassBinder<CombatActorState> binder_CombatActorState(
    "CombatActorState", "res://scripts/combat/combat_actor_state.gd", [](ClassInfo& c) {
        c.field("original_enemy_id", &CombatActorState::original_enemy_id);
        c.field("graphic_id", &CombatActorState::graphic_id);
        c.field("position", &CombatActorState::position);
        c.field("facing", &CombatActorState::facing);
        c.field("movement_type", &CombatActorState::movement_type);
        c.field("metadata", &CombatActorState::metadata);
        c.field("vitality_max", &CombatActorState::vitality_max);
        c.field("spell_ids", &CombatActorState::spell_ids);
        c.field("magic_ai_type", &CombatActorState::magic_ai_type);
    });

}  // namespace ddd
