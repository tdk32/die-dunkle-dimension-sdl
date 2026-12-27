#include "game/quests/map_mutation_service.h"

#include "game/cities/city_map_data.h"
#include "game/quests/game_flag_state.h"

namespace ddd {

Dictionary MapMutationService::apply_mutation(Ref<CityMapData> map_data, Dictionary mutation, Ref<GameFlagState> flag_state) {
    Dictionary result = dict(
        {{"mutation_id"_s, to_string(mutation.get("mutation_id"_s, ""_s))},
         {"applicable"_s, false},
         {"changed_tiles"_s, 0},
         {"blocked_reason"_s, ""_s}});
    if (map_data == nullptr) {
        result.set("blocked_reason"_s, "map_missing"_s);
        return result;
    }
    String prerequisite_flag = to_string(mutation.get("prerequisite_flag_id"_s, ""_s));
    if (!prerequisite_flag.is_empty() && (flag_state == nullptr || !flag_state->has_flag(prerequisite_flag))) {
        result.set("blocked_reason"_s, "missing_flag:%s"_s % prerequisite_flag);
        return result;
    }
    String resulting_flag = to_string(mutation.get("resulting_flag_id"_s, ""_s));
    if (!resulting_flag.is_empty() && flag_state != nullptr && flag_state->has_flag(resulting_flag)) {
        result.set("applicable"_s, true);
        result.set("blocked_reason"_s, "already_applied"_s);
        return result;
    }
    result.set("applicable"_s, true);
    Int expected_old_tile = to_int(mutation.get("expected_old_tile"_s, -1));
    Int replacement_tile = to_int(mutation.get("replacement_tile"_s, -1));
    Int expected_change_count = to_int(mutation.get("expected_change_count"_s, -1));
    TypedArray<Vector2i> changed_positions;
    // Entweder ein zusammenhaengender Offsetbereich (`offset_start`/
    // `offset_end`, der Normalfall) ODER eine explizite Offsetliste
    // (`offsets`) fuer Mutationen, die nicht am Stueck liegen -- z. B. die
    // spielerrelative Bannbrecher-Wirkung in der Schaedelfeste, die 11
    // Zeilenausschnitte zu je 11 Feldern umschreibt.
    Array target_offsets = mutation.get("offsets"_s, Array()).to<Array>();
    if (target_offsets.is_empty()) {
        target_offsets = range(to_int(mutation.get("offset_start"_s, 0)), to_int(mutation.get("offset_end"_s, -1)) + 1);
    }
    for (Variant raw_offset : target_offsets) {
        Int offset = to_int(raw_offset);
        if (offset < 0) {
            continue;
        }
        Vector2i pos = Vector2i(imod(offset, map_data->width), idiv(offset, map_data->width));
        if (!map_data->is_inside(pos)) {
            continue;
        }
        if (expected_old_tile >= 0) {
            if (map_data->tiles[pos.y][pos.x] == expected_old_tile) {
                changed_positions.append(pos);
            }
        } else {
            changed_positions.append(pos);
        }
    }
    if (expected_change_count >= 0 && changed_positions.size() != expected_change_count) {
        result.set("blocked_reason"_s, "unexpected_old_tile_count:%d:%d"_s % array({changed_positions.size(), expected_change_count}));
        return result;
    }
    if (changed_positions.is_empty()) {
        result.set("blocked_reason"_s, "no_matching_tiles"_s);
        return result;
    }
    for (Vector2i pos : changed_positions) {
        map_data->replace_tile(pos, replacement_tile);
        result.set("changed_tiles"_s, to_int(result["changed_tiles"_s]) + 1);
    }
    if (resulting_flag != ""_s && flag_state != nullptr) {
        flag_state->set_flag(resulting_flag, true);
    }
    map_mutation_applied.emit(to_string(result["mutation_id"_s]), to_int(result["changed_tiles"_s]));
    return result;
}

static const ClassBinder<MapMutationService> binder_MapMutationService(
    "MapMutationService", "res://scripts/quests/map_mutation_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
