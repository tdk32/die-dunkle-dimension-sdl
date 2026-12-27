// Uebersetzt aus scripts/cities/city_map_loader.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CityMapData;

class CityMapLoader : public RefCounted {
    DDD_CLASS(CityMapLoader, RefCounted)
public:
    inline static const String CITY_ROOT = "res://data/cities"_s;

    String last_error;

    Ref<CityMapData> load_city(String city_id);
    Ref<CityMapData> load_path(String path);
    bool validate_city_data(Dictionary data);
    bool _validate_grid(Variant raw_grid, Int width, Int height, String label, String city_id);
    Ref<CityMapData> _build(Dictionary root);
    TypedArray<PackedInt32Array> _build_int_grid(Array raw_grid, Int width, Int height);
    TypedArray<Dictionary> _dict_array(Variant raw);
};

}  // namespace ddd
