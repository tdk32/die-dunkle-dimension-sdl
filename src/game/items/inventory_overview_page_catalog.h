// Uebersetzt aus scripts/items/inventory_overview_page_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Laedt die Seitenfolge der Original-Inventur aus
// data/items/inventory_overview_pages.json. Reine Ladeklasse ohne
// Zustand -- die Seiten selbst baut InventoryOverviewService.
//
// Warum eine eigene Datei und keine Konstanten im Service: die
// Indexbereiche (Waffen 0-6/7-10/11-15/16-18) sind Tabellenwerte des
// Originals, und die gehoeren laut AGENTS.md nicht in den Programmcode.
// Die Datei haelt zusaetzlich die Herkunft jeder Seite (Treiber + Zeile)
// fest, damit ein spaeterer Abgleich nicht wieder am PRG anfangen muss.
class InventoryOverviewPageCatalog : public RefCounted {
    DDD_CLASS(InventoryOverviewPageCatalog, RefCounted)
public:
    inline static const String DEFAULT_PATH = "res://data/items/inventory_overview_pages.json"_s;
    // Seitenarten. `worn_summary` ist die Satzseite (GOSUB569/14920), die
    // uebrigen sind Listenseiten mit Ueberschrift.
    inline static const String KIND_WORN_SUMMARY = "worn_summary"_s;
    inline static const String KIND_EQUIPMENT_RANGE = "equipment_range"_s;
    inline static const String KIND_SPELL_RANGE = "spell_range"_s;
    inline static const String KIND_INGREDIENT_LIST = "ingredient_list"_s;
    inline static const String KIND_MISC_LIST = "misc_list"_s;
    inline static const String CATALOG_WEAPON = "weapon"_s;
    inline static const String CATALOG_ARMOR = "armor"_s;
    inline static const String CATALOG_SHIELD = "shield"_s;
    // Zwei Fassungen desselben Unterprogramms: `twna` Z. 540-580 (Weltkarte
    // und Taktikkampf) und `twnm`/`twnp` Z. 14000-14182 (Ego-3D-Dungeon).
    // Sie unterscheiden sich in zwei sichtbaren Texten, siehe
    // docs/inventory_overview_pages_analysis.md Abschnitt 3.
    inline static const String VARIANT_WORLD = "world"_s;
    inline static const String VARIANT_DUNGEON = "dungeon"_s;

    static Dictionary& _cache();

    static Array get_pages(String path = DEFAULT_PATH);
    static String page_title(Dictionary page, String variant);
    static String page_kind(Dictionary page);
    static Array misc_entries(Dictionary page);
    static void clear_cache();
    static Variant _load_json(String path);
};

}  // namespace ddd
