// Uebersetzt aus scripts/herbalist/herbalist_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class HerbalistData;

// Laedt data/herbalists/herbalists.json. Reine Ladeklasse ohne Zustand
// (Projektmuster, siehe MerchantCatalog/HealerCatalog).
class HerbalistCatalog : public RefCounted {
    DDD_CLASS(HerbalistCatalog, RefCounted)
public:
    inline static const String DATA_FILE_PATH = "res://data/herbalists/herbalists.json"_s;
    // Slot D ist ortsabhaengig und steht deshalb NICHT in der gemeinsamen
    // Slot-Tabelle, sondern je Kraeuterfrau in `fourth_ingredient_id`.
    static constexpr Int FOURTH_SLOT_INDEX = 3;

    static Dictionary load_data(String data_file_path = DATA_FILE_PATH);
    static TypedArray<Ref<HerbalistData>> build(String data_file_path = DATA_FILE_PATH);
    static Ref<HerbalistData> get_by_id(String herbalist_id, String data_file_path = DATA_FILE_PATH);
    static Ref<HerbalistData> get_for_city(String city_id, String data_file_path = DATA_FILE_PATH);
    static Int price_gold(String data_file_path = DATA_FILE_PATH);
    static Int maximum_quantity(String data_file_path = DATA_FILE_PATH);
    static TypedArray<Dictionary> offer_slots(Ref<HerbalistData> herbalist, String data_file_path = DATA_FILE_PATH);
};

}  // namespace ddd
