// Uebersetzt aus scripts/old_sailors/old_sailor_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class OldSailorData;

// Laedt data/old_sailors/old_sailors.json. Reine Ladeklasse ohne Zustand
// (Projektmuster, siehe HerbalistCatalog/HealerCatalog).
class OldSailorCatalog : public RefCounted {
    DDD_CLASS(OldSailorCatalog, RefCounted)
public:
    inline static const String DATA_FILE_PATH = "res://data/old_sailors/old_sailors.json"_s;

    static Dictionary load_data(String data_file_path = DATA_FILE_PATH);
    static TypedArray<Ref<OldSailorData>> build(String data_file_path = DATA_FILE_PATH);
    static Ref<OldSailorData> get_by_id(String old_sailor_id, String data_file_path = DATA_FILE_PATH);
    static Ref<OldSailorData> get_for_npc(String city_id, String npc_id, String data_file_path = DATA_FILE_PATH);
    static Int beer_price_gold(String data_file_path = DATA_FILE_PATH);
    static Int sextant_price_base_gold(String data_file_path = DATA_FILE_PATH);
    static Int sextant_price_gold_per_charisma(String data_file_path = DATA_FILE_PATH);
    static String sextant_flag_id(String data_file_path = DATA_FILE_PATH);
};

}  // namespace ddd
