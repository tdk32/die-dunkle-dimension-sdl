// Uebersetzt aus scripts/items/inventory_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class InventoryEntryViewData;
class WeaponData;

// Verwaltet die Anzeige- und Besitzabfragen fuer das originalnahe
// Inventarmenue (siehe docs/inventory_system_analysis.md,
// docs/inventory_model_implementation.md). Baut ausschliesslich
// InventoryEntryViewData aus CharacterData + EquipmentCatalog zusammen --
// keine UI, keine Kampfberechnung, kein direktes Schreiben ausgeruesteter
// Werte (das bleibt EquipmentService vorbehalten).
//
// Original-Anzeigegruppen (Analyse Abschnitt 4/5) unterscheiden zusaetzlich
// "MAGISCHE WAFFEN" (Index 16-18) als eigene Kategorie neben "FERNWAFFEN"
// (11-15). Diese Implementierung nutzt stattdessen die bereits bestehende,
// datengetriebene WeaponData.grip-Klassifikation (kein neuer hartkodierter
// Indexbereich, siehe AGENTS.md "keine Zahlenwerte aus Tabellen fest im
// Programmcode") und zeigt Index 16-18 je nach Grip unter FERNWAFFEN bzw.
// EINHANDWAFFEN -- dokumentierte, bewusste Vereinfachung.
class InventoryService : public RefCounted {
    DDD_CLASS(InventoryService, RefCounted)
public:
    inline static const String CATEGORY_ONE_HANDED = "EINHANDWAFFEN"_s;
    inline static const String CATEGORY_TWO_HANDED = "ZWEIHANDWAFFEN"_s;
    inline static const String CATEGORY_RANGED = "FERNWAFFEN"_s;
    inline static const String CATEGORY_ARMOR = "RÜSTUNGEN"_s;
    inline static const String CATEGORY_SHIELDS = "SCHILDE"_s;
    inline static const String ACTION_HINT_EQUIP = "ANLEGEN"_s;
    inline static const String ACTION_HINT_UNEQUIP = "ABLEGEN"_s;

    static TypedArray<Ref<InventoryEntryViewData>> build_entries(Ref<CharacterData> character);
    static TypedArray<Ref<InventoryEntryViewData>> _build_weapon_entries(Ref<CharacterData> character);
    static String _weapon_category(Ref<WeaponData> weapon);
    static TypedArray<Ref<InventoryEntryViewData>> _build_armor_entries(Ref<CharacterData> character);
    static TypedArray<Ref<InventoryEntryViewData>> _build_shield_entries(Ref<CharacterData> character);
    static bool check_capacity(Ref<CharacterData> _character);
    static String slot_for_category(String category);
    static bool owns_weapon(Ref<CharacterData> character, Int weapon_id);
    static bool owns_armor(Ref<CharacterData> character, Int armor_id);
    static bool owns_shield(Ref<CharacterData> character, Int shield_id);
    static bool grant_item(Ref<CharacterData> character, String catalog, Int item_id);
    static bool revoke_item(Ref<CharacterData> character, String catalog, Int item_id);
    static void clear_all(Ref<CharacterData> character);
};

}  // namespace ddd
