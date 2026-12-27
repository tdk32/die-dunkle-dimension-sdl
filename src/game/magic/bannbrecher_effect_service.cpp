#include "game/magic/bannbrecher_effect_service.h"

#include "game/cities/city_map_data.h"
#include "game/quests/map_mutation_service.h"

namespace ddd {

Dictionary BannbrecherEffectService::preview_magic_order_map(Ref<CityMapData> map_data, String location_id, Vector2i player_position) {
    Dictionary result = dict(
        {{"applicable"_s, false},
         {"changed_tiles"_s, 0},
         {"offset_start"_s, -1},
         {"offset_end"_s, -1},
         {"offsets"_s, TypedArray<Int>()},
         {"blocked_reason"_s, ""_s}});
    if (map_data == nullptr) {
        result.set("blocked_reason"_s, "map_missing"_s);
        return result;
    }
    TypedArray<Int> offsets;
    if (location_id == LOCATION_WHITE_CIRCLE) {
        result.set("offset_start"_s, WHITE_CIRCLE_OFFSET_START);
        result.set("offset_end"_s, WHITE_CIRCLE_OFFSET_END);
        offsets = _range_offsets(WHITE_CIRCLE_OFFSET_START, WHITE_CIRCLE_OFFSET_END);
    } else if (location_id == LOCATION_BLACK_TOWER) {
        result.set("offset_start"_s, BLACK_TOWER_OFFSET_START);
        result.set("offset_end"_s, BLACK_TOWER_OFFSET_END);
        offsets = _range_offsets(BLACK_TOWER_OFFSET_START, BLACK_TOWER_OFFSET_END);
    } else if (location_id == LOCATION_SKULL_KEEP) {
        if (player_position.x < 0 || player_position.y < 0) {
            result.set("blocked_reason"_s, "player_position_missing"_s);
            return result;
        }
        offsets = skull_keep_offsets(map_data, player_position);
        result.set("offsets"_s, offsets);
    } else {
        result.set("blocked_reason"_s, "unknown_location"_s);
        return result;
    }
    result.set("applicable"_s, true);
    result.set("changed_tiles"_s, _count_matching_source_tiles(map_data, offsets));
    return result;
}

Dictionary BannbrecherEffectService::apply_to_magic_order_map(
    Ref<CityMapData> map_data, String location_id, Ref<MapMutationService> mutation_service, Vector2i player_position) {
    Dictionary result = preview_magic_order_map(map_data, location_id, player_position);
    if (!truthy(result.get("applicable"_s, false)) || !to_string(result.get("blocked_reason"_s, ""_s)).is_empty()) {
        return result;
    }
    TypedArray<Int> offsets;
    if (location_id == LOCATION_WHITE_CIRCLE) {
        offsets = _range_offsets(WHITE_CIRCLE_OFFSET_START, WHITE_CIRCLE_OFFSET_END);
    } else if (location_id == LOCATION_BLACK_TOWER) {
        offsets = _range_offsets(BLACK_TOWER_OFFSET_START, BLACK_TOWER_OFFSET_END);
    } else if (location_id == LOCATION_SKULL_KEEP) {
        offsets = skull_keep_offsets(map_data, player_position);
    } else {
        return result;
    }
    Ref<MapMutationService> active_mutation_service = mutation_service != nullptr ? mutation_service : make<MapMutationService>();
    Dictionary mutation = dict(
        {{"mutation_id"_s, "bannbrecher_%s"_s % location_id},
         {"offsets"_s, offsets},
         {"expected_old_tile"_s, SOURCE_TILE_ID},
         {"replacement_tile"_s, TARGET_TILE_ID}});
    Dictionary mutation_result = active_mutation_service->apply_mutation(map_data, mutation);
    result.set("changed_tiles"_s, to_int(mutation_result.get("changed_tiles"_s, 0)));
    result.set("blocked_reason"_s, to_string(mutation_result.get("blocked_reason"_s, ""_s)));
    return result;
}

// Die 121 Feldoffsets der Schaedelfeste-Variante, in Originalreihenfolge
// (Zeile fuer Zeile von oben nach unten, je Zeile von links nach rechts).
// Die Spaltenrechnung ist bewusst NICHT auf die Zeile begrenzt: das
// Original rechnet auf flachen Adressen, ein Block am Kartenrand laeuft
// deshalb in die Nachbarzeile ueber. Offsets ausserhalb der Karte fallen
// weg -- das Original wuerde dort in fremdes RAM schreiben, was der Port
// nicht nachbauen kann und nicht nachbauen soll.
TypedArray<Int> BannbrecherEffectService::skull_keep_offsets(Ref<CityMapData> map_data, Vector2i player_position) {
    TypedArray<Int> offsets;
    if (map_data == nullptr) {
        return offsets;
    }
    Int width = map_data->width;
    Int tile_count = width * map_data->height;
    Int base = SKULL_KEEP_BASE_OFFSET + width * player_position.y + player_position.x;
    for (Int row = 0; row < SKULL_KEEP_ROW_COUNT; ++row) {
        Int row_start = base + width * (row + 1);
        for (Int column = -SKULL_KEEP_COLUMN_REACH, column_end = SKULL_KEEP_COLUMN_REACH + 1; column < column_end; ++column) {
            Int offset = row_start + column;
            if (offset < 0 || offset >= tile_count) {
                continue;
            }
            offsets.append(offset);
        }
    }
    return offsets;
}

TypedArray<Int> BannbrecherEffectService::_range_offsets(Int range_start, Int range_end) {
    TypedArray<Int> offsets;
    for (Int offset = range_start, offset_end = range_end + 1; offset < offset_end; ++offset) {
        offsets.append(offset);
    }
    return offsets;
}

Int BannbrecherEffectService::_count_matching_source_tiles(Ref<CityMapData> map_data, TypedArray<Int> offsets) {
    Int count = 0;
    for (Int offset : offsets) {
        Vector2i pos = Vector2i(imod(offset, map_data->width), idiv(offset, map_data->width));
        if (map_data->is_inside(pos) && map_data->tiles[pos.y][pos.x] == SOURCE_TILE_ID) {
            count += 1;
        }
    }
    return count;
}

static const ClassBinder<BannbrecherEffectService> binder_BannbrecherEffectService(
    "BannbrecherEffectService", "res://scripts/magic/bannbrecher_effect_service.gd",
    [](ClassInfo& c) { c.constant("LOCATION_SKULL_KEEP", [] { return Variant(BannbrecherEffectService::LOCATION_SKULL_KEEP); }); });

}  // namespace ddd
