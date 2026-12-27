// Uebersetzt aus scripts/merchant/merchant_transaction_request.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Anfrage an MerchantTransactionService (siehe dort). Reine Datenklasse --
// der Aufrufer (UI/Controller) fuellt sie, der Service liest sie nur.
class MerchantTransactionRequest : public RefCounted {
    DDD_CLASS(MerchantTransactionRequest, RefCounted)
public:
    struct Type {
        static constexpr Int BUY = 0;
        static constexpr Int SELL = 1;
    };

    String merchant_id;
    Int transaction_type = Type::BUY;
    String category;
    Int catalog_index = -1;
    // Vom Aufrufer VOR der Anfrage angezeigter Preis (aus
    // MerchantPriceService) -- dient nur als Diagnose-/Nachvollziehbarkeits-
    // feld im Ergebnis, der Service berechnet den tatsaechlichen Preis immer
    // selbst neu (keine ungeprueften Fremdwerte uebernehmen).
    Int expected_unit_price = -1;
};

}  // namespace ddd
