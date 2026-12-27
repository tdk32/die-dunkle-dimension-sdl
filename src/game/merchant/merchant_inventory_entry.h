// Uebersetzt aus scripts/merchant/merchant_inventory_entry.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ein Sortimentseintrag eines Haendlers (siehe
// docs/merchant_system_analysis.md Abschnitt 4/5,
// data/merchants/merchant_inventories.json). `category` ist einer von
// EquipmentService.SLOT_WEAPON/SLOT_ARMOR/SLOT_SHIELD, `catalog_index`
// der zugehoerige Index im jeweiligen EquipmentCatalog (siehe
// InventoryService fuer dasselbe Muster). Reine Datenklasse.
class MerchantInventoryEntry : public RefCounted {
    DDD_CLASS(MerchantInventoryEntry, RefCounted)
public:
    String category;
    Int catalog_index = -1;
    // Original-Buchstabe (CHR$(J+65) bzw. CHR$(J+46), siehe Analyse Abschnitt
    // 4) -- rein informativ/originalgetreu, keine Interaktionslogik.
    String letter;
    // Abweichung Nr. 269: der Name, unter dem der HAENDLERKATALOG die Ware
    // fuehrt (`ddd.twnd.prg` Z. 50000-50003). Das ist nicht derselbe wie im
    // Inventar (`ddd.twna.prg` Z. 594/595) -- zwei Namen sind hier
    // ausgeschrieben, dort abgekuerzt:
    //
    //     Inventar (15 Zeichen)   Katalog (16 Zeichen)
    //     BASTARDSCHW.            BASTARDSCHWERT
    //     SCHUPPENPANZ.           SCHUPPENPANZER
    //
    // Der Grund ist die Spaltenbreite: die Katalogzeile ist
    // `"<Buchstabe> <Name>"` und darf 16 Zeichen belegen (die Fensterbreite),
    // die Inventurspalte nur 15 (`twna` Z. 567 loescht 15 Zeichen ab Spalte
    // 24). Das Original fuehrt deshalb zwei Tabellen, und der Port muss das
    // auch -- bis zum 2026-09-06 zeigte der Katalog die Inventurabkuerzung.
    String catalog_name;
    // Basispreis bei Referenz-Charisma 12 (Analyse Abschnitt 5) --
    // MerchantPriceService berechnet daraus den tatsaechlichen Kauf-/
    // Verkaufspreis, dieser Wert wird nie direkt angezeigt.
    Int base_price = 0;
    bool unlimited_stock = true;
    String source_reference;
    String confidence;

    static Ref<MerchantInventoryEntry> from_dict(Dictionary entry);
    String get_display_name();
};

}  // namespace ddd
