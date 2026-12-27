// Uebersetzt aus scripts/merchant/merchant_price_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnis einer Preisberechnung (siehe MerchantPriceService,
// docs/merchant_system_analysis.md Abschnitt 5). Reine Datenklasse -- keine
// Zustandsaenderung, kein direkter Bezug zu CharacterData/GameState.
class MerchantPriceResult : public RefCounted {
    DDD_CLASS(MerchantPriceResult, RefCounted)
public:
    struct TransactionType {
        static constexpr Int BUY = 0;
        static constexpr Int SELL = 1;
    };

    String merchant_id;
    String category;
    Int catalog_index = -1;
    Int transaction_type = TransactionType::BUY;
    Int base_price = 0;
    // Charisma-Differenz zum Referenzwert (Analyse Abschnitt 5, `CH-12`) --
    // als Modifikatorwert gefuehrt, damit Aufrufer die Herleitung nachvollziehen
    // koennen, ohne die Formel selbst erneut auszuwerten.
    double charisma_modifier = 0.0;
    Int final_price = 0;
    bool valid = false;
    String blocked_reason;
    TypedArray<String> errors;
};

}  // namespace ddd
