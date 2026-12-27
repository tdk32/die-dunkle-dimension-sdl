// Uebersetzt aus scripts/items/inventory_overview_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class GameFlagState;
class InventoryOverviewPage;
class QuestItemState;

// Baut die originalgetreue, schreibgeschuetzte Seitenfolge der Inventur
// (Taste "I"). Anders als InventoryMenu (interaktives Anlegen/Ablegen,
// Tasten W/R) liefert diese Klasse ausschliesslich Anzeigedaten -- keine
// Auswahl, keine Aktion, keine CharacterData-Aenderung.
//
// Quellen (beide byteweise aus dem PRG gelesen, siehe
// docs/inventory_overview_pages_analysis.md):
//
// - `ddd.twna.prg` Z. 540-580, aufgerufen aus Z. 26 (Weltkarte) und
//   Z. 84 (Taktikkampf) -- Variante VARIANT_WORLD.
// - `ddd.twnm.prg`/`ddd.twnp.prg` Z. 14000-14182 und 14900-14956,
//   aufgerufen aus Z. 142/1140/5628 -- Variante VARIANT_DUNGEON.
//
// Es sind **elf** Seiten, nicht sechs und nicht zehn: die Satzseite mit
// der getragenen Ausruestung plus zehn Listenseiten. Die Reihenfolge und
// alle Indexbereiche stehen in data/items/inventory_overview_pages.json
// (siehe InventoryOverviewPageCatalog) -- hier steht nur, WIE eine Seite
// aus dem Charakterzustand gefuellt wird.
//
// KORRIGIERT 2026-08-12: bis dahin baute diese Klasse sechs Seiten und
// ordnete die drei magischen Waffen nach Grip in EINHANDWAFFEN/
// FERNWAFFEN ein. Beides war falsch. `MAGISCHE WAFFEN` ist eine eigene
// Seite (twna Z. 543), und die vier Seiten WEISSE MAGIE/SCHWARZE MAGIE/
// INGREDIENZEN/SONSTIGES fehlten ganz -- sie standen in
// docs/inventory_system_analysis.md Abschnitt 6 als bewusste
// Vereinfachung, obwohl ihre Datenquellen im Port laengst vorlagen.
class InventoryOverviewService : public RefCounted {
    DDD_CLASS(InventoryOverviewService, RefCounted)
public:
    inline static const String TITLE = "INVENTUR"_s;
    static const String& VARIANT_WORLD();
    static const String& VARIANT_DUNGEON();
    // Z. 577/14950: "DU BENUTZT " + ABER/DEN, dann KEIN/KLEIN/GROSS, und die
    // gemeinsame Endung "EN SCHILD." aus Z. 580/14956.
    static constexpr Int _SHIELD_SMALL_INDEX = 0;
    // Original-Endungsregeln fuer den unbestimmten Artikel "EIN..." vor dem
    // Ruestungsnamen (Z. 570-572, direkt aus dem grammatischen Geschlecht
    // jedes Ruestungsnamens abgeleitet -- Waffenrock/Schuppenpanzer maskulin,
    // Lederruestung/Ritterruestung/Mag.Ruestung feminin, Kettenhemd neutral).
    static const TypedArray<Int>& _ARMOR_SUFFIX_MASCULINE();
    static const TypedArray<Int>& _ARMOR_SUFFIX_FEMININE();
    // Original-Endungsregeln fuer "DEIN..." vor dem Waffennamen (Z. 574-576,
    // ebenso aus dem grammatischen Geschlecht jedes Waffennamens abgeleitet).
    static const TypedArray<Int>& _WEAPON_SUFFIX_NEUTER();
    static const TypedArray<Int>& _WEAPON_SUFFIX_MASCULINE();
    // Z. 574 "ALS WAFFE HAST" gegen twnm/twnp Z. 14928 "ALS WAFFE HÄLST"
    // (byteweise: `H[LST`, also mit Ä). Beides Originaltext, die Dungeonfassung
    // enthaelt zusaetzlich einen Schreibfehler (richtig waere "HÄLTST").
    static const Dictionary& _READY_WEAPON_HEADLINE();
    // Ingredienzenmengen sind zweistellig: Z. 548/14130
    // `RIGHT$("0"+MID$(STR$(PEEK(49336+J)),2),2)` -- links mit einer Null
    // auffuellen UND von rechts beschneiden, genau wie die Zahlenfelder des
    // Statuskastens (siehe DddPlayerStatusPanel._digits()).
    static constexpr Int _INGREDIENT_DIGITS = 2;

    static TypedArray<Ref<InventoryOverviewPage>> build_pages(
        Ref<CharacterData> character, Ref<GameFlagState> flag_state = nullptr, Ref<QuestItemState> quest_items = nullptr,
        String variant = VARIANT_WORLD());
    static Ref<InventoryOverviewPage> _build_page(
        Dictionary definition, Ref<CharacterData> character, Ref<GameFlagState> flag_state, Ref<QuestItemState> quest_items,
        String variant);
    static TypedArray<String> _equipment_range_lines(Dictionary definition, Ref<CharacterData> character);
    static String _equipment_name(String catalog, Int index);
    static bool _owns_equipment(String catalog, Int index, Ref<CharacterData> character);
    static TypedArray<String> _spell_range_lines(Dictionary definition, Ref<CharacterData> character);
    static TypedArray<String> _ingredient_lines(Ref<CharacterData> character);
    static TypedArray<String> _misc_lines(Dictionary definition, Ref<GameFlagState> flag_state, Ref<QuestItemState> quest_items);
    static Int _misc_amount(Dictionary entry, Ref<GameFlagState> flag_state, Ref<QuestItemState> quest_items);
    static TypedArray<String> _worn_summary_lines(Ref<CharacterData> character, String variant);
    static TypedArray<String> _worn_armor_lines(Ref<CharacterData> character);
    static TypedArray<String> _ready_weapon_lines(Ref<CharacterData> character, String variant);
    static TypedArray<String> _used_shield_lines(Ref<CharacterData> character);
    static String _digits(Int value, Int width);
};

}  // namespace ddd
