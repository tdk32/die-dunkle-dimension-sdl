#include "game/world/world_monster_state.h"

#include "game/world/world_monster_slot.h"

namespace ddd {

void WorldMonsterState::_init() {
    reset();
}

// Zustand fuer einen neuen Charakterlauf: leere Slots plus die feste
// Startseeschlange. Das Original belegt genau den ersten benutzten Slot
// (`POKE49168` … `POKE49198`), deshalb hier Index 0.
Ref<WorldMonsterState> WorldMonsterState::for_new_game() {
    Ref<WorldMonsterState> state = make<WorldMonsterState>();
    Ref<WorldMonsterSlot> slot = state->slots[0];
    slot->enemy_index = START_SEA_SERPENT_ENEMY_INDEX;
    slot->movement_type = START_SEA_SERPENT_MOVEMENT_TYPE;
    slot->offset = START_SEA_SERPENT_OFFSET;
    return state;
}

void WorldMonsterState::reset() {
    slots.clear();
    for (Int _index = 0; _index < WorldMonsterSlot::SLOT_COUNT; ++_index) {
        slots.append(make<WorldMonsterSlot>());
    }
}

TypedArray<Ref<WorldMonsterSlot>> WorldMonsterState::active_slots() {
    TypedArray<Ref<WorldMonsterSlot>> result;
    for (Ref<WorldMonsterSlot> slot : slots) {
        if (slot->is_active()) {
            result.append(slot);
        }
    }
    return result;
}

Int WorldMonsterState::active_count() {
    return active_slots().size();
}

// Erster freier Slot -- das Original sucht von Index 10 abwaerts
// (`l1352`: `ldx #$0A` … `dex`), deshalb hier dieselbe Richtung, damit
// Slot-Belegung und Reihenfolge dem Original entsprechen.
Ref<WorldMonsterSlot> WorldMonsterState::find_free_slot() {
    for (Int index = slots.size() - 1; index > -1; --index) {
        if (!slots[index]->is_active()) {
            return slots[index];
        }
    }
    return nullptr;
}

bool WorldMonsterState::has_slot_at(Vector2i offset, Ref<WorldMonsterSlot> except_slot) {
    for (Ref<WorldMonsterSlot> slot : slots) {
        if (slot == except_slot || !slot->is_active()) {
            continue;
        }
        if (slot->offset == offset) {
            return true;
        }
    }
    return false;
}

void WorldMonsterState::clear_all() {
    for (Ref<WorldMonsterSlot> slot : slots) {
        slot->clear();
    }
}

Dictionary WorldMonsterState::to_dict() {
    Array entries;
    for (Ref<WorldMonsterSlot> slot : slots) {
        entries.append(slot->to_dict());
    }
    return dict({{"slots"_s, entries}});
}

Ref<WorldMonsterState> WorldMonsterState::from_dict(Dictionary data) {
    Ref<WorldMonsterState> state = make<WorldMonsterState>();
    Array entries = data.get("slots"_s, Array()).to<Array>();
    for (Int index = 0, index_end = mini(entries.size(), state->slots.size()); index < index_end; ++index) {
        Dictionary entry = entries[index].to<Dictionary>();
        state->slots.set(index, WorldMonsterSlot::from_dict(entry));
    }
    return state;
}

static const ClassBinder<WorldMonsterState> binder_WorldMonsterState(
    "WorldMonsterState", "res://scripts/world/world_monster_state.gd", [](ClassInfo& c) {
        c.field("slots", &WorldMonsterState::slots);
        c.method("reset", &WorldMonsterState::reset);
    });

}  // namespace ddd
