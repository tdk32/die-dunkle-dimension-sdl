#include "game/cities/city_gate_service.h"

#include "game/cities/city_gate_data.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_npc_runtime_state.h"

namespace ddd {

// Z. 1002: `IFPEEK(7385)<>21GOTO400` -- steht auf dem geprueften Feld keine
// Wache mehr, ist der Weg bereits frei und die Wache sagt nur ihren Spruch.
bool CityGateService::is_open(Ref<CityGateData> gate, Ref<CityMapData> map_data) {
    if (gate == nullptr || map_data == nullptr) {
        return false;
    }
    if (!map_data->is_inside(gate->open_check_position)) {
        return false;
    }
    return map_data->get_tile(gate->open_check_position) != gate->gate_tile_value;
}

// Z. 1010: die vier POKEs. Die beiden Torfelder werden Boden, die beiden
// Nachbarfelder Wachenfelder -- und die NPCs ziehen mit, sonst blockieren
// sie im Port weiter ueber `get_npc_at()`.
Ref<CityGateService::Result> CityGateService::open(
    Ref<CityGateData> gate, Ref<CityMapData> map_data, TypedArray<Ref<CityNPCRuntimeState>> npc_states) {
    Ref<CityGateService::Result> result = make<CityGateService::Result>();
    if (gate == nullptr) {
        result->blocked_reason = "gate_missing"_s;
        return result;
    }
    if (map_data == nullptr) {
        result->blocked_reason = "map_missing"_s;
        return result;
    }
    if (is_open(gate, map_data)) {
        result->blocked_reason = "already_open"_s;
        return result;
    }
    for (Dictionary move : gate->guard_moves) {
        Vector2i from = move.get("from"_s, Vector2i::ZERO).to<Vector2i>();
        Vector2i to = move.get("to"_s, Vector2i::ZERO).to<Vector2i>();
        if (!map_data->is_inside(from) || !map_data->is_inside(to)) {
            result->blocked_reason = "position_outside_map"_s;
            return result;
        }
        map_data->replace_tile(from, gate->floor_tile_value);
        map_data->replace_tile(to, gate->gate_tile_value);
        result->changed_tiles += 2;
        if (_move_npc(npc_states, to_string(move.get("npc_id"_s, ""_s)), from, to)) {
            result->moved_npcs += 1;
        }
    }
    result->applied = true;
    return result;
}

// Die NPC-ID gewinnt; steht sie nicht in der Liste, wird ersatzweise der
// NPC auf dem Torfeld verschoben. So bleibt die Freigabe auch dann
// richtig, wenn die Wachen im Datensatz einmal anders heissen.
bool CityGateService::_move_npc(TypedArray<Ref<CityNPCRuntimeState>> npc_states, String npc_id, Vector2i from, Vector2i to) {
    for (Ref<CityNPCRuntimeState> state : npc_states) {
        if (state->npc_id != npc_id) {
            continue;
        }
        _apply_npc_move(state, to);
        return true;
    }
    for (Ref<CityNPCRuntimeState> state : npc_states) {
        if (state->current_position != from) {
            continue;
        }
        _apply_npc_move(state, to);
        return true;
    }
    return false;
}

void CityGateService::_apply_npc_move(Ref<CityNPCRuntimeState> state, Vector2i to) {
    state->previous_position = state->current_position;
    state->current_position = to;
    // Auch der Startpunkt wandert mit: die Wachen stehen still (Z. 8 zieht
    // nur die vier beweglichen Figuren aus DATA 50100), und ein
    // `reset_to_start()` mitten im Stadtbesuch wuerde den Weg sonst wieder
    // zumachen.
    state->start_position = to;
}

static const ClassBinder<CityGateService> binder_CityGateService(
    "CityGateService", "res://scripts/cities/city_gate_service.gd", [](ClassInfo& c) {
        c.method("is_open", &CityGateService::is_open);
        c.method("open", &CityGateService::open, [] { return array({TypedArray<Ref<CityNPCRuntimeState>>()}); });
    });

static const ClassBinder<CityGateService::Result> binder_CityGateService_Result("CityGateService::Result", "", [](ClassInfo& c) {
    c.field("applied", &CityGateService::Result::applied);
    c.field("changed_tiles", &CityGateService::Result::changed_tiles);
    c.field("blocked_reason", &CityGateService::Result::blocked_reason);
});

}  // namespace ddd
