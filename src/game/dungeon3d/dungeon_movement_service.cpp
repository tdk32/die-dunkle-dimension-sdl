#include "game/dungeon3d/dungeon_movement_service.h"

#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_move_result.h"
#include "game/dungeon3d/dungeon_runtime_state.h"

namespace ddd {

const TypedArray<String>& DungeonMovementService::MSG_LOCKED_LINES() {
    static const TypedArray<String> value = array_of<String>({"DIE TÜR LÄSST"_s, "SICH NICHT"_s, "ÖFFNEN."_s});
    return value;
}

// Original Zeile 210-220: Zielzelle berechnen, Wand/verschlossene Tuer/
// Sonderzelle blockieren (sofern kein Passierschein aktiv ist), sonst
// Bewegung ausfuehren und den Passierschein verbrauchen (Zeile 220: T=0).
Ref<DungeonMoveResult> DungeonMovementService::try_move_forward(Ref<DungeonLevelData> level, Ref<DungeonRuntimeState> state) {
    if (level == nullptr || state == nullptr) {
        return DungeonMoveResult::make(DungeonMoveResult::BLOCKED_WALL, MSG_WALL);
    }
    Int target_row = state->row + DungeonRuntimeState::row_offset(state->facing);
    Int target_col = state->col + DungeonRuntimeState::col_offset(state->facing);
    Int target_tile = level->get_tile_code(target_row, target_col);
    if (target_tile == DungeonCellData::WALL || (target_tile == DungeonCellData::DOOR && !state->door_pass_flag)) {
        return DungeonMoveResult::make(DungeonMoveResult::BLOCKED_WALL, MSG_WALL);
    }
    if (target_tile == DungeonCellData::LOCKED && !state->door_pass_flag) {
        return DungeonMoveResult::make(DungeonMoveResult::BLOCKED_LOCKED, MSG_LOCKED_LINES());
    }
    state->row = target_row;
    state->col = target_col;
    state->clear_door_state();
    return DungeonMoveResult::make(DungeonMoveResult::MOVED);
}

// Original Zeile 122/124/126: Drehung setzt immer T=0 (der Passierschein
// gilt ausschliesslich fuer den unmittelbar naechsten Schritt geradeaus).
Ref<DungeonMoveResult> DungeonMovementService::turn(Ref<DungeonRuntimeState> state, Int new_facing) {
    if (state == nullptr) {
        return DungeonMoveResult::make(DungeonMoveResult::TURNED);
    }
    state->facing = new_facing;
    state->clear_door_state();
    return DungeonMoveResult::make(DungeonMoveResult::TURNED);
}

// Original Zeile 121/5700 ("SCHATZLAGER DES RIESENLINDWURMS", siehe
// docs/crystal_shard_bonus_room_original_analysis.md Abschnitt 2.3, Punkt
// 8): Auf der Tile-5-Sonderzelle ersetzt die "Kehrtwende"-Taste NICHT die
// normale 180-Grad-Drehung, sondern bedeutet "Raum verlassen" -- ein
// Schritt rueckwaerts OHNE Richtungsaenderung (`P=P-A(A)`, `A` bleibt
// unveraendert). Aufrufer (DungeonTurnProcessor) muss vorher pruefen, ob
// die aktuelle Zelle LOCKED ist; sonst gilt die normale Kehrtwende.
// Die G64 haengt in Z. 5700 ein `A=1` an: nach dem Schritt zurueck schaut
// der Spieler nach OSTEN, nicht mehr auf die Tuer. `A(1)=1` ist der
// Ostversatz (Z. 10 `A(.)=-12:A(1)=1:A(2)=12:A(3)=-1`). Die
// Referenzauflage laesst die Blickrichtung stehen. Abweichung Nr. 173.
Ref<DungeonMoveResult> DungeonMovementService::leave_special_room(Ref<DungeonRuntimeState> state) {
    if (state == nullptr) {
        return DungeonMoveResult::make(DungeonMoveResult::MOVED);
    }
    state->row -= DungeonRuntimeState::row_offset(state->facing);
    state->col -= DungeonRuntimeState::col_offset(state->facing);
    state->facing = DungeonRuntimeState::Facing::EAST;
    state->clear_door_state();
    return DungeonMoveResult::make(DungeonMoveResult::MOVED);
}

static const ClassBinder<DungeonMovementService> binder_DungeonMovementService(
    "DungeonMovementService", "res://scripts/dungeon3d/dungeon_movement_service.gd", [](ClassInfo& c) {
        c.constant("MSG_WALL", [] { return Variant(DungeonMovementService::MSG_WALL); });
        c.constant("MSG_LOCKED_LINES", [] { return Variant(DungeonMovementService::MSG_LOCKED_LINES()); });
    });

}  // namespace ddd
