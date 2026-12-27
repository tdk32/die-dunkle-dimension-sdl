// Uebersetzt aus tests/test_cbm_float.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/cbm_float.h"
#include "game/innkeepers/innkeeper_catalog.h"
#include "game/innkeepers/innkeeper_service.h"
#include "game/merchant/merchant_data.h"
#include "game/merchant/merchant_inventory_entry.h"
#include "game/merchant/merchant_price_result.h"
#include "game/merchant/merchant_price_service.h"

namespace ddd {

// Prueft CbmFloat und die beiden Preisregeln gegen Werte, die das Original
// selbst ausgerechnet hat (Abweichung Nr. 360).
class TestCbmFloat : public McpTestSuite {
    DDD_CLASS(TestCbmFloat, McpTestSuite)
public:
    inline static const String MEASUREMENTS = "res://tests/fixtures/original_price_measurements.json"_s;

    Dictionary _measured;

    String suite_name() override;
    void setup() override;
    Ref<CharacterData> _character(Int charisma);
    TypedArray<String> _price_mismatches(String table_name, Int divisor, bool is_buy);
    void test_buy_prices_match_the_original();
    void test_sell_prices_match_the_original();
    void test_innkeeper_discounts_match_the_original();
    void test_ali_charges_ten_gold_at_charisma_eight();
    void test_int_rounds_down_like_basic();
};

String TestCbmFloat::suite_name() {
    return "cbm_float"_s;
}

void TestCbmFloat::setup() {
    _measured = JSON::parse_string(FileAccess::get_file_as_string(MEASUREMENTS)).to<Dictionary>();
}

Ref<CharacterData> TestCbmFloat::_character(Int charisma) {
    Ref<CharacterData> character = make<CharacterData>();
    character->charisma = charisma;
    return character;
}

// Alle abweichenden Felder einer Tabelle, als lesbare Liste.
TypedArray<String> TestCbmFloat::_price_mismatches(String table_name, Int divisor, bool is_buy) {
    TypedArray<String> mismatches;
    Ref<MerchantData> merchant = make<MerchantData>();
    merchant->charisma_divisor = divisor;
    merchant->buy_enabled = true;
    merchant->sell_enabled = true;
    Array table = _measured[table_name].to<Array>();
    for (Int charisma = 0, charisma_end = table.size(); charisma < charisma_end; ++charisma) {
        Array row = table[charisma].to<Array>();
        for (Int item = 0, item_end = row.size(); item < item_end; ++item) {
            Ref<MerchantInventoryEntry> entry = make<MerchantInventoryEntry>();
            entry->base_price = to_int(_measured["base_prices"_s][item]);
            Ref<MerchantPriceResult> result = is_buy ? MerchantPriceService::calculate_buy_price(merchant, entry, _character(charisma))
                                                     : MerchantPriceService::calculate_sell_price(merchant, entry, _character(charisma));
            if (result->final_price != to_int(row[item])) {
                mismatches.append("CH %d Ware %d: %d statt %d"_s % array({charisma, item, result->final_price, to_int(row[item])}));
            }
        }
    }
    return mismatches;
}

void TestCbmFloat::test_buy_prices_match_the_original() {
    assert_eq(_price_mismatches("buy_divisor_15"_s, 15, true), TypedArray<String>());
    assert_eq(_price_mismatches("buy_divisor_25"_s, 25, true), TypedArray<String>());
}

void TestCbmFloat::test_sell_prices_match_the_original() {
    assert_eq(_price_mismatches("sell_divisor_15"_s, 25, false), TypedArray<String>());
}

void TestCbmFloat::test_innkeeper_discounts_match_the_original() {
    Dictionary discounts = _measured["innkeeper_discount"_s].to<Dictionary>();
    for (String divisor : each<String>(discounts.keys())) {
        Array row = discounts[divisor].to<Array>();
        for (Int charisma = 0, charisma_end = row.size(); charisma < charisma_end; ++charisma) {
            Ref<CbmFloat> discount = CbmFloat::from_int(charisma)->divided_by(CbmFloat::from_decimal(to_float(divisor)));
            assert_eq(discount->to_int(), to_int(row[charisma]), "INT(%d/%s)"_s % array({charisma, divisor}));
        }
    }
}

// Der Fall, an dem es auffiel: Ali in Ackbah verlangt bei CHARME 8 zehn
// Goldstuecke, weil `INT(8/1.6)` im Original 4 ergibt.
void TestCbmFloat::test_ali_charges_ten_gold_at_charisma_eight() {
    Ref<InnkeeperRuleData> rule = InnkeeperCatalog::get_rule("food_ackbah_ali"_s);
    assert_ne(rule, Variant());
    if (rule == nullptr) {
        return;
    }
    assert_eq(InnkeeperService::_calculate_cost(rule, _character(8)), 10);
}

void TestCbmFloat::test_int_rounds_down_like_basic() {
    Ref<CbmFloat> half = CbmFloat::from_int(1)->divided_by(CbmFloat::from_int(2));
    assert_eq(half->to_int(), 0);
    assert_eq(CbmFloat::from_int(0)->minus(half)->to_int(), -1);
    assert_eq(CbmFloat::from_int(-7)->to_int(), -7);
    assert_eq(CbmFloat::from_int(3)->minus(CbmFloat::from_int(3))->to_int(), 0);
}

static const ClassBinder<TestCbmFloat> binder_TestCbmFloat("TestCbmFloat", "res://tests/test_cbm_float.gd", [](ClassInfo& c) {
    c.test("test_buy_prices_match_the_original", &TestCbmFloat::test_buy_prices_match_the_original);
    c.test("test_sell_prices_match_the_original", &TestCbmFloat::test_sell_prices_match_the_original);
    c.test("test_innkeeper_discounts_match_the_original", &TestCbmFloat::test_innkeeper_discounts_match_the_original);
    c.test("test_ali_charges_ten_gold_at_charisma_eight", &TestCbmFloat::test_ali_charges_ten_gold_at_charisma_eight);
    c.test("test_int_rounds_down_like_basic", &TestCbmFloat::test_int_rounds_down_like_basic);
});

}  // namespace ddd
