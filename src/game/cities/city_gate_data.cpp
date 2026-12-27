#include "game/cities/city_gate_data.h"

namespace ddd {

Ref<CityGateData> CityGateData::from_dictionary(Dictionary entry) {
    Ref<CityGateData> data = make<CityGateData>();
    data->gate_id = to_string(entry.get("gate_id"_s, ""_s));
    data->city_id = to_string(entry.get("city_id"_s, ""_s));
    data->keyword = to_string(entry.get("keyword"_s, "STAD"_s));
    data->keyword_echo = to_string(entry.get("keyword_echo"_s, "T"_s));
    data->guard_role = to_string(entry.get("guard_role"_s, "guard"_s));
    data->price = to_int(entry.get("price"_s, 50));
    data->gate_tile_value = to_int(entry.get("gate_tile_value"_s, 21));
    data->floor_tile_value = to_int(entry.get("floor_tile_value"_s, 8));
    for (Variant raw : each<Variant>(entry.get("guard_moves"_s, Array()))) {
        Dictionary move = raw.to<Dictionary>();
        data->guard_moves.append(dict(
            {{"from"_s, _position(move.get("from"_s, Dictionary()))},
             {"to"_s, _position(move.get("to"_s, Dictionary()))},
             {"npc_id"_s, to_string(move.get("npc_id"_s, ""_s))}}));
    }
    data->open_check_position = _position(entry.get("open_check_position"_s, Dictionary()));
    data->source_reference = to_string(entry.get("source_reference"_s, ""_s));
    data->confidence = to_string(entry.get("confidence"_s, ""_s));
    return data;
}

Vector2i CityGateData::_position(Variant raw) {
    Dictionary entry = raw.to<Dictionary>();
    if (false) {
        return Vector2i::ZERO;
    }
    return Vector2i(to_int(entry.get("x"_s, 0)), to_int(entry.get("y"_s, 0)));
}

static const ClassBinder<CityGateData> binder_CityGateData("CityGateData", "res://scripts/cities/city_gate_data.gd", [](ClassInfo& c) {
    c.field("gate_id", &CityGateData::gate_id);
    c.field("city_id", &CityGateData::city_id);
    c.field("keyword", &CityGateData::keyword);
    c.field("keyword_echo", &CityGateData::keyword_echo);
    c.field("guard_role", &CityGateData::guard_role);
    c.field("price", &CityGateData::price);
    c.field("gate_tile_value", &CityGateData::gate_tile_value);
    c.field("floor_tile_value", &CityGateData::floor_tile_value);
    c.field("guard_moves", &CityGateData::guard_moves);
    c.field("open_check_position", &CityGateData::open_check_position);
    c.field("source_reference", &CityGateData::source_reference);
    c.field("confidence", &CityGateData::confidence);
});

}  // namespace ddd
