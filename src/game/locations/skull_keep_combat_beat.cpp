#include "game/locations/skull_keep_combat_beat.h"

#include "game/locations/skull_keep_combat_service.h"
#include "game/locations/skull_keep_guardian.h"

namespace ddd {

Ref<SkullKeepCombatBeat> SkullKeepCombatBeat::pause(TypedArray<Ref<SkullKeepGuardian>> guardians, double duration) {
    Ref<SkullKeepCombatBeat> beat = make<SkullKeepCombatBeat>();
    beat->seconds = duration;
    for (Ref<SkullKeepGuardian> guardian : guardians) {
        if (guardian->is_alive() && SkullKeepCombatService::is_visible(guardian)) {
            beat->visible_offsets.append(guardian->offset);
        }
    }
    return beat;
}

Ref<SkullKeepCombatBeat> SkullKeepCombatBeat::marker(
    TypedArray<Ref<SkullKeepGuardian>> guardians, Vector2i at, Int tile_id, Int color, String sound_id, double duration) {
    Ref<SkullKeepCombatBeat> beat = pause(guardians, duration);
    beat->offset = at;
    beat->tile = tile_id;
    beat->color_index = color;
    beat->sound = sound_id;
    return beat;
}

Ref<SkullKeepCombatBeat> SkullKeepCombatBeat::say(TypedArray<String> text) {
    lines.append_array(text);
    return Ref<SkullKeepCombatBeat>(this);
}

TypedArray<String> SkullKeepCombatBeat::all_lines(TypedArray<Ref<SkullKeepCombatBeat>> beats) {
    TypedArray<String> result;
    for (Ref<SkullKeepCombatBeat> beat : beats) {
        result.append_array(beat->lines);
    }
    return result;
}

TypedArray<String> SkullKeepCombatBeat::all_sounds(TypedArray<Ref<SkullKeepCombatBeat>> beats) {
    TypedArray<String> result;
    for (Ref<SkullKeepCombatBeat> beat : beats) {
        if (!beat->sound.is_empty()) {
            result.append(beat->sound);
        }
    }
    return result;
}

static const ClassBinder<SkullKeepCombatBeat> binder_SkullKeepCombatBeat(
    "SkullKeepCombatBeat", "res://scripts/locations/skull_keep_combat_beat.gd", [](ClassInfo& c) {
        c.field("tile", &SkullKeepCombatBeat::tile);
        c.field("color_index", &SkullKeepCombatBeat::color_index);
        c.field("offset", &SkullKeepCombatBeat::offset);
        c.field("lines", &SkullKeepCombatBeat::lines);
        c.field("seconds", &SkullKeepCombatBeat::seconds);
        c.field("vitality", &SkullKeepCombatBeat::vitality);
        c.method("marker", &SkullKeepCombatBeat::marker);
    });

}  // namespace ddd
