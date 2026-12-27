// Uebersetzt aus scripts/cities/city_gate_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CityGateData;

// Laedt data/cities/city_gates.json. Reine Ladeklasse ohne Zustand
// (Projektmuster, siehe OldSailorCatalog/HealerCatalog).
class CityGateCatalog : public RefCounted {
    DDD_CLASS(CityGateCatalog, RefCounted)
public:
    inline static const String DATA_FILE_PATH = "res://data/cities/city_gates.json"_s;

    static Dictionary load_data(String data_file_path = DATA_FILE_PATH);
    static TypedArray<Ref<CityGateData>> build(String data_file_path = DATA_FILE_PATH);
    static Ref<CityGateData> get_for_city(String city_id, String data_file_path = DATA_FILE_PATH);
};

}  // namespace ddd
