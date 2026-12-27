#include "game/merchant/merchant_transaction_request.h"

namespace ddd {

static const ClassBinder<MerchantTransactionRequest> binder_MerchantTransactionRequest(
    "MerchantTransactionRequest", "res://scripts/merchant/merchant_transaction_request.gd", [](ClassInfo& c) {
        c.field("merchant_id", &MerchantTransactionRequest::merchant_id);
        c.field("category", &MerchantTransactionRequest::category);
        c.field("catalog_index", &MerchantTransactionRequest::catalog_index);
    });

}  // namespace ddd
