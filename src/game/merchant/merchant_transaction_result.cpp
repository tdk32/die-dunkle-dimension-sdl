#include "game/merchant/merchant_transaction_result.h"

#include "game/merchant/merchant_transaction_request.h"

namespace ddd {

MerchantTransactionResult::MerchantTransactionResult() {
    transaction_type = MerchantTransactionRequest::Type::BUY;
}

static const ClassBinder<MerchantTransactionResult> binder_MerchantTransactionResult(
    "MerchantTransactionResult", "res://scripts/merchant/merchant_transaction_result.gd", [](ClassInfo& c) {
        c.field("success", &MerchantTransactionResult::success);
        c.field("merchant_id", &MerchantTransactionResult::merchant_id);
        c.field("category", &MerchantTransactionResult::category);
        c.field("catalog_index", &MerchantTransactionResult::catalog_index);
        c.field("gold_before", &MerchantTransactionResult::gold_before);
        c.field("gold_after", &MerchantTransactionResult::gold_after);
        c.field("insufficient_gold", &MerchantTransactionResult::insufficient_gold);
        c.field("messages", &MerchantTransactionResult::messages);
    });

}  // namespace ddd
