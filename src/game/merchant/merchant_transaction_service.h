// Uebersetzt aus scripts/merchant/merchant_transaction_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class MerchantTransactionRequest;
class MerchantTransactionResult;

// Fuehrt Kauf-/Verkaufstransaktionen mit einem Haendler durch (siehe
// docs/merchant_system_analysis.md Abschnitt 3/6/7). Nutzt MerchantCatalog
// (Sortiment/Preisregeln), MerchantPriceService (Preisberechnung),
// GoldService (Goldaenderung) und InventoryService (Besitzaenderung) --
// keine Parallellogik, keine UI.
//
// Original-Reihenfolge (Analyse Abschnitt 3, direkt aus dem Code
// abgeleitet): jede Pruefung erfolgt VOR jeder Zustandsaenderung, kein
// Zwischenzustand moeglich. Kauf: kein Goldabzug, wenn die Itemuebernahme
// scheitert. Verkauf: kein Itemverlust, wenn die Goldgutschrift scheitert
// (bei GoldService.add_gold() praktisch ausgeschlossen, siehe dort).
class MerchantTransactionService : public RefCounted {
    DDD_CLASS(MerchantTransactionService, RefCounted)
public:
    inline static const String MESSAGE_NOT_OWNED = "HAST DU NICHT."_s;
    inline static const String MESSAGE_ALREADY_OWNED = "HAST DU DOCH."_s;
    inline static const String MESSAGE_DEAL = "ABGEMACHT!"_s;
    // **Vergleichsschluessel, kein Anzeigetext.** Was der Spieler liest, steht
    // in MerchantConversation.NO_GOLD_LINES -- dort an den PRINT-Grenzen von
    // `twnc` Z. 9003 zweigeteilt (`DU HAST NICHT` / `GENUG GOLD!`, die Zeile
    // steht wortgleich in elf Treibern, in `twnk`/`twnl` sogar zweimal). Bis
    // zum 2026-08-21 trug der Schluessel den Satz am Stueck und sah damit aus
    // wie eine zweite, laengst abgedriftete Textquelle (Abweichung Nr. 133).
    inline static const String MESSAGE_INSUFFICIENT_GOLD = "insufficient_gold"_s;

    static Ref<MerchantTransactionResult> buy(Ref<CharacterData> character, Ref<MerchantTransactionRequest> request);
    static Ref<MerchantTransactionResult> sell(Ref<CharacterData> character, Ref<MerchantTransactionRequest> request);
    static bool _is_owned(Ref<CharacterData> character, String category, Int catalog_index);
    static Ref<MerchantTransactionResult> _base_result(Ref<MerchantTransactionRequest> request);
};

}  // namespace ddd
