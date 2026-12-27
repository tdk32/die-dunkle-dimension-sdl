// Uebersetzt aus scripts/merchant/merchant_transaction_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnis einer Haendlertransaktion (siehe MerchantTransactionService,
// docs/merchant_system_analysis.md Abschnitt 3/7). Reine Datenklasse.
//
// Original-Meldungstexte (Analyse Abschnitt 3/7, 1:1 zitierfaehig):
// "HAST DU NICHT." (Verkauf ohne Besitz), "HAST DU DOCH." (Kauf trotz
// Besitz), "ABGEMACHT!" (Erfolg), "NA, DANN NICHT." (Abbruch durch
// Spieler), "DU HAST NICHT GENUG GOLD!" (zu wenig Gold beim Kauf).
class MerchantTransactionResult : public RefCounted {
    DDD_CLASS(MerchantTransactionResult, RefCounted)
public:
    bool success = false;
    String merchant_id;
    Int transaction_type = 0;
    String category;
    Int catalog_index = -1;
    Int unit_price = 0;
    Int gold_before = 0;
    Int gold_after = 0;
    bool insufficient_gold = false;
    bool item_not_owned = false;
    bool item_already_owned = false;
    bool unknown_merchant = false;
    bool unsupported_item = false;
    TypedArray<String> messages;
    TypedArray<String> errors;

    MerchantTransactionResult();
};

}  // namespace ddd
