// Uebersetzt aus scripts/magic_orders/magic_order_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class MagicOrderData;

// Quelle der Magierorden-Stammdaten (Tempel des Weissen Zirkels / Turm des
// Schwarzen Zirkels), siehe docs/magic_orders_and_spell_learning_analysis.md.
// Reine Ladeklasse -- laedt data/magic_orders/*.json frisch bei jedem
// Aufruf (kein Caching, analog zu HealerCatalog/TrainerCatalog), veraendert
// nie CharacterData oder GameState und enthaelt keine UI-Logik. Liefert nur
// Metadaten (Zugang, Lehrerzuordnung, Rueckkehrziel) -- die eigentliche
// begehbare Karte (Tiles/Kollision/NPC-Positionen) liefert weiterhin
// CityMapLoader/CityMapData (siehe MagicOrderController).
class MagicOrderCatalog : public RefCounted {
    DDD_CLASS(MagicOrderCatalog, RefCounted)
public:
    inline static const String MANIFEST_PATH = "res://data/magic_orders/magic_order_manifest.json"_s;
    inline static const String LOCATION_ROOT = "res://data/magic_orders"_s;

    static Variant _load_json(String path);
    static TypedArray<Ref<MagicOrderData>> get_all_magic_orders(String manifest_path = MANIFEST_PATH, String location_root = LOCATION_ROOT);
    static Ref<MagicOrderData> get_magic_order(String id, String manifest_path = MANIFEST_PATH, String location_root = LOCATION_ROOT);
    static Ref<MagicOrderData> get_magic_order_for_area(
        Int area_id, String manifest_path = MANIFEST_PATH, String location_root = LOCATION_ROOT);
    static Ref<MagicOrderData> get_magic_order_for_teacher(
        String npc_id, String manifest_path = MANIFEST_PATH, String location_root = LOCATION_ROOT);
    static String _scene_file_name(String location_id);
    static TypedArray<String> validate_data(String manifest_path = MANIFEST_PATH, String location_root = LOCATION_ROOT);
};

}  // namespace ddd
