#include "game/merchant/merchant_price_result.h"

namespace ddd {

static const ClassBinder<MerchantPriceResult> binder_MerchantPriceResult(
    "MerchantPriceResult", "res://scripts/merchant/merchant_price_result.gd", [](ClassInfo& c) {
        c.field("merchant_id", &MerchantPriceResult::merchant_id);
        c.field("category", &MerchantPriceResult::category);
        c.field("catalog_index", &MerchantPriceResult::catalog_index);
        c.field("base_price", &MerchantPriceResult::base_price);
        c.field("blocked_reason", &MerchantPriceResult::blocked_reason);
    });

}  // namespace ddd
