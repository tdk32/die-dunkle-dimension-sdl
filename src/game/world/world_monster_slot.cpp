#include "game/world/world_monster_slot.h"

namespace ddd {

bool WorldMonsterSlot::is_active() {
    return enemy_index >= 0;
}

void WorldMonsterSlot::clear() {
    enemy_index = -1;
    movement_type = 0;
    offset = Vector2i::ZERO;
}

// Kachel-ID, mit der das Original den Gegner in den Kartenpuffer schreibt
// (`l16A1`: `txa : adc #$20`) und beim Kampfstart per `K=PEEK(892)-32`
// zurueckliest.
Int WorldMonsterSlot::tile_id() {
    return enemy_index + TILE_ID_OFFSET;
}

Dictionary WorldMonsterSlot::to_dict() {
    return dict({{"enemy_index"_s, enemy_index}, {"movement_type"_s, movement_type}, {"offset_x"_s, offset.x}, {"offset_y"_s, offset.y}});
}

Ref<WorldMonsterSlot> WorldMonsterSlot::from_dict(Dictionary data) {
    Ref<WorldMonsterSlot> slot = make<WorldMonsterSlot>();
    slot->enemy_index = to_int(data.get("enemy_index"_s, -1));
    slot->movement_type = to_int(data.get("movement_type"_s, 0));
    slot->offset = Vector2i(to_int(data.get("offset_x"_s, 0)), to_int(data.get("offset_y"_s, 0)));
    return slot;
}

static const ClassBinder<WorldMonsterSlot> binder_WorldMonsterSlot(
    "WorldMonsterSlot", "res://scripts/world/world_monster_slot.gd", [](ClassInfo& c) {
        c.field("enemy_index", &WorldMonsterSlot::enemy_index);
        c.field("movement_type", &WorldMonsterSlot::movement_type);
        c.field("offset", &WorldMonsterSlot::offset);
        c.method("is_active", &WorldMonsterSlot::is_active);
        c.method("tile_id", &WorldMonsterSlot::tile_id);
    });

}  // namespace ddd
