#include "game/dungeon3d/dungeon_runtime_state.h"

#include "game/dungeon3d/dungeon_stamp_renderer.h"

namespace ddd {

DungeonRuntimeState::DungeonRuntimeState() {
    door_arch_state = DungeonStampRenderer::ARCH_NONE;
}

// Alles, was ein Neuaufbau des Sichtfensters zuruecknimmt: der
// Passierschein (`T`), seine Herkunft (`JJ`) und die beiden
// Zeichenzustaende des Torbogens.
//
// Im Original stehen diese Zuruecksetzungen in den Bewegungs- und
// Drehzeilen selbst (`twnm` Z. 122/124/126 `T=.`, Z. 220), und die
// Zeichnung verschwindet dort, weil `GOSUB300` das ganze Fenster neu
// aufbaut. Der Port hatte die drei Stellen bis 2026-09-12 dreimal
// ausgeschrieben -- ein vierter Zustand (Nr. 300) waere an einer davon
// vergessen worden.
void DungeonRuntimeState::clear_door_state() {
    door_pass_flag = false;
    door_pass_from_claw = false;
    door_arch_state = DungeonStampRenderer::ARCH_NONE;
}

bool DungeonRuntimeState::has_light() {
    if (light_source == LightSource::NONE) {
        return false;
    }
    if (light_source == LightSource::LAMP) {
        return true;
    }
    return light_remaining > 0;
}

// Verbraucht einen Fackel-Schritt (nur bei TORCH, LAMP ist unbegrenzt).
// Rueckgabe: true, wenn das Licht durch GENAU diesen Schritt erloschen ist.
bool DungeonRuntimeState::consume_light_step() {
    if (light_source != LightSource::TORCH) {
        return false;
    }
    if (light_remaining <= 0) {
        return false;
    }
    light_remaining -= 1;
    return light_remaining <= 0;
}

Int DungeonRuntimeState::facing_from_string(String value) {
    const String subject = value.to_upper();
    if (subject == "NORTH"_s) {
        return Facing::NORTH;
    } else if (subject == "EAST"_s) {
        return Facing::EAST;
    } else if (subject == "SOUTH"_s) {
        return Facing::SOUTH;
    } else if (subject == "WEST"_s) {
        return Facing::WEST;
    }
    return Facing::NORTH;
}

String DungeonRuntimeState::facing_to_string(Int value) {
    switch (value) {
        case Facing::NORTH: {
            return "NORTH"_s;
        }
        case Facing::EAST: {
            return "EAST"_s;
        }
        case Facing::SOUTH: {
            return "SOUTH"_s;
        }
        case Facing::WEST: {
            return "WEST"_s;
        }
    }
    return "NORTH"_s;
}

// Original-Richtungs-Offsets (docs/original_3d_dungeon_map_format.md
// Abschnitt 4): Norden verringert die Zeile.
Int DungeonRuntimeState::row_offset(Int value) {
    switch (value) {
        case Facing::NORTH: {
            return -1;
        }
        case Facing::SOUTH: {
            return 1;
        }
    }
    return 0;
}

Int DungeonRuntimeState::col_offset(Int value) {
    switch (value) {
        case Facing::EAST: {
            return 1;
        }
        case Facing::WEST: {
            return -1;
        }
    }
    return 0;
}

// 3D-Vorwaertsvektor fuer eine Blickrichtung -- gemeinsam genutzt von
// dungeon_geometry_builder.gd und dungeon_camera_motion_controller.gd,
// damit Rasterkonvention und 3D-Darstellung nie auseinanderlaufen. Zeile
// (Norden) bildet auf -Z ab, Spalte (Osten) auf +X (Godot-Standardkamera
// blickt bereits entlang -Z, wodurch Facing.NORTH ohne Zusatzdrehung passt).
Vector3 DungeonRuntimeState::forward_vector(Int value) {
    switch (value) {
        case Facing::NORTH: {
            return Vector3(0.0, 0.0, -1.0);
        }
        case Facing::EAST: {
            return Vector3(1.0, 0.0, 0.0);
        }
        case Facing::SOUTH: {
            return Vector3(0.0, 0.0, 1.0);
        }
        case Facing::WEST: {
            return Vector3(-1.0, 0.0, 0.0);
        }
    }
    return Vector3(0.0, 0.0, -1.0);
}

Int DungeonRuntimeState::turn_right(Int value) {
    return (value + 1) % 4;
}

Int DungeonRuntimeState::turn_left(Int value) {
    return (value + 3) % 4;
}

Int DungeonRuntimeState::turn_about(Int value) {
    return (value + 2) % 4;
}

// **`door_arch_state` steht hier
// bewusst NICHT** (Nr. 300): sie sind Bildzustand mit der Lebensdauer
// eines Sichtfensters, nicht Spielzustand. Wer aus dem Dungeon
// heraus- und wieder hineinkommt (Kampf, Ebenenwechsel, Laden), bekommt
// im Original ein frisch aufgebautes Fenster ohne Torbogen -- und genau
// das ergibt der Vorgabewert `false`.
//
// **Nicht gemessen ist der Dungeonkampf ohne Szenenwechsel**: dort bleibt
// die Zustandsinstanz am Leben, und ob das Original nach dem Kampf
// `GOSUB300` laeuft (Bogen weg) oder das Kampfbild einfach stehen laesst,
// ist offen.
Dictionary DungeonRuntimeState::to_dictionary() {
    return dict(
        {{"dungeon_id"_s, dungeon_id},
         {"level_index"_s, level_index},
         {"row"_s, row},
         {"col"_s, col},
         {"facing"_s, facing_to_string(facing)},
         {"light_source"_s, light_source},
         {"light_remaining"_s, light_remaining},
         {"door_pass_flag"_s, door_pass_flag},
         {"door_pass_from_claw"_s, door_pass_from_claw},
         {"is_active"_s, is_active}});
}

Ref<DungeonRuntimeState> DungeonRuntimeState::from_dictionary(Dictionary data) {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    if (false || data.is_empty()) {
        return state;
    }
    state->dungeon_id = to_string(data.get("dungeon_id"_s, ""_s));
    state->level_index = to_int(data.get("level_index"_s, 0));
    state->row = to_int(data.get("row"_s, 0));
    state->col = to_int(data.get("col"_s, 0));
    state->facing = facing_from_string(to_string(data.get("facing"_s, "NORTH"_s)));
    state->light_source = to_int(data.get("light_source"_s, LightSource::NONE));
    state->light_remaining = to_int(data.get("light_remaining"_s, 0));
    state->door_pass_flag = truthy(data.get("door_pass_flag"_s, false));
    state->door_pass_from_claw = truthy(data.get("door_pass_from_claw"_s, false));
    state->is_active = truthy(data.get("is_active"_s, false));
    return state;
}

static const ClassBinder<DungeonRuntimeState> binder_DungeonRuntimeState(
    "DungeonRuntimeState", "res://scripts/dungeon3d/dungeon_runtime_state.gd", [](ClassInfo& c) {
        c.field("dungeon_id", &DungeonRuntimeState::dungeon_id);
        c.field("level_index", &DungeonRuntimeState::level_index);
        c.field("row", &DungeonRuntimeState::row);
        c.field("col", &DungeonRuntimeState::col);
        c.field("facing", &DungeonRuntimeState::facing);
        c.field("light_source", &DungeonRuntimeState::light_source);
        c.field("light_remaining", &DungeonRuntimeState::light_remaining);
        c.field("door_pass_flag", &DungeonRuntimeState::door_pass_flag);
        c.field("door_pass_from_claw", &DungeonRuntimeState::door_pass_from_claw);
        c.field("is_active", &DungeonRuntimeState::is_active);
    });

}  // namespace ddd
