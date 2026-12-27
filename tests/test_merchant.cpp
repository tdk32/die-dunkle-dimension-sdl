// Uebersetzt aus tests/test_merchant.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/items/equipment_catalog.h"
#include "game/items/equipment_service.h"
#include "game/items/inventory_service.h"
#include "game/merchant/merchant_catalog.h"
#include "game/merchant/merchant_data.h"
#include "game/merchant/merchant_inventory_entry.h"
#include "game/merchant/merchant_price_result.h"
#include "game/merchant/merchant_price_service.h"
#include "game/merchant/merchant_transaction_request.h"
#include "game/merchant/merchant_transaction_result.h"
#include "game/merchant/merchant_transaction_service.h"
#include "game/merchant/shop_entry_view_data.h"

namespace ddd {

// Prueft das Haendler-/Wirtschaftssystem (Merchant-Stufe 2, siehe
// docs/merchant_system_analysis.md). MerchantCatalog (Daten),
// MerchantPriceService (Preisformel), MerchantTransactionService (Kauf/
// Verkauf) sowie die InventoryService-Ergaenzung revoke_item().
class TestMerchant : public McpTestSuite {
    DDD_CLASS(TestMerchant, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character(Int charisma = 12, Int gold = 1000);
    Ref<MerchantTransactionRequest> _buy_request(String merchant_id, String category, Int catalog_index);
    Ref<MerchantTransactionRequest> _sell_request(String merchant_id, String category, Int catalog_index);
    void test_catalog_loads_two_merchants_per_city();
    void test_get_merchant_by_id_returns_correct_data();
    void test_get_merchant_unknown_id_returns_null();
    void test_get_merchants_for_location_returns_both_npcs_of_that_city();
    void test_armorer_inventory_matches_original_letter_range();
    void test_weaponsmith_inventory_excludes_blowgun_and_magic_weapons();
    void test_can_buy_and_sell_reflect_inventory();
    void test_validate_data_reports_no_errors();
    void test_buy_price_at_reference_charisma_equals_base_times_eight();
    void test_sell_price_at_the_sell_reference_charisma_equals_base_times_four();
    void test_price_formula_matches_original_at_extreme_charisma();
    void test_higher_charisma_lowers_buy_price_and_raises_sell_price();
    void test_price_service_reports_blocked_reason_when_buy_disabled();
    void test_buy_success_grants_item_and_deducts_gold();
    void test_buy_blocked_when_already_owned();
    void test_buy_blocked_when_insufficient_gold_grants_no_item();
    void test_buy_unsupported_item_reports_error_without_side_effects();
    void test_buy_from_unknown_merchant_reports_error();
    void test_sell_success_revokes_item_and_credits_gold();
    void test_sell_blocked_when_not_owned();
    void test_sell_respects_gold_cap();
    void test_selling_pays_once_like_the_g64_edition();
    void test_the_gold_cap_holds_for_the_whole_sale();
    void test_selling_equipped_weapon_resets_to_unarmed();
    void test_selling_equipped_shield_resets_to_no_shield();
    void test_revoke_item_removes_ownership();
    void test_revoke_item_returns_false_when_not_owned();
    void test_shop_entry_for_buy_reflects_ownership_and_affordability();
    void test_shop_entry_for_sell_is_only_selectable_when_owned();
};

String TestMerchant::suite_name() {
    return "merchant"_s;
}

Ref<CharacterData> TestMerchant::_character(Int charisma, Int gold) {
    Ref<CharacterData> character = make<CharacterData>();
    character->charisma = charisma;
    character->gold = gold;
    return character;
}

Ref<MerchantTransactionRequest> TestMerchant::_buy_request(String merchant_id, String category, Int catalog_index) {
    Ref<MerchantTransactionRequest> request = make<MerchantTransactionRequest>();
    request->merchant_id = merchant_id;
    request->transaction_type = MerchantTransactionRequest::Type::BUY;
    request->category = category;
    request->catalog_index = catalog_index;
    return request;
}

Ref<MerchantTransactionRequest> TestMerchant::_sell_request(String merchant_id, String category, Int catalog_index) {
    Ref<MerchantTransactionRequest> request = _buy_request(merchant_id, category, catalog_index);
    request->transaction_type = MerchantTransactionRequest::Type::SELL;
    return request;
}

// --- MerchantCatalog ---

// Alle sieben Staedte haben Z. 404/405 und damit beide Haendlerrollen
// (Abweichung Nr. 112) -- vierzehn Eintraege, nicht zwei.
void TestMerchant::test_catalog_loads_two_merchants_per_city() {
    TypedArray<Ref<MerchantData>> merchants = MerchantCatalog::get_all_merchants();
    assert_eq(merchants.size(), 14);
    TypedArray<String> ids;
    for (Ref<MerchantData> merchant : merchants) {
        ids.append(merchant->id);
    }
    assert_true(ids.has("trisdic_armorer"_s));
    assert_true(ids.has("trisdic_weaponsmith"_s));
    assert_true(ids.has("mubrak_armorer_01"_s));
    assert_true(ids.has("worthal_weaponsmith_01"_s));
}

void TestMerchant::test_get_merchant_by_id_returns_correct_data() {
    Ref<MerchantData> gundolf = MerchantCatalog::get_merchant("trisdic_armorer"_s);
    assert_eq(gundolf->display_name, "GUNDOLF"_s);
    assert_eq(gundolf->location_id, "trisdic"_s);
    // x=79, nicht das Original-BASIC-Literal x=82 -- siehe
    // docs/world_coordinate_offset_investigation.md.
    assert_eq(gundolf->world_position, Vector2i(79, 49));
    assert_true(gundolf->buy_enabled);
    assert_true(gundolf->sell_enabled);
    assert_eq(gundolf->charisma_divisor, 15);
}

void TestMerchant::test_get_merchant_unknown_id_returns_null() {
    assert_eq(MerchantCatalog::get_merchant("does_not_exist"_s), Variant());
}

void TestMerchant::test_get_merchants_for_location_returns_both_npcs_of_that_city() {
    for (String city : array_of<String>({"trisdic"_s, "worthal"_s, "gaht"_s, "ackbah"_s, "damraskan"_s, "muspel"_s, "mubrak"_s})) {
        assert_eq(MerchantCatalog::get_merchants_for_location(city).size(), 2, city);
    }
    // Bewegliches Pruefmass: das Schloss (twnc) hat Z. 404/405 nicht --
    // dort darf kein Haendler stehen.
    assert_eq(MerchantCatalog::get_merchants_for_location("castle"_s).size(), 0);
}

// Original schliesst magische Items bewusst aus (siehe Analyse Abschnitt
// 4.2/4.3) -- Katalogindex 6 (MAG. RUESTUNG) darf bei Gundolf nicht
// vorkommen, ebenso Blasrohr(13)/Magiewaffen(16-18) nicht bei Casparius.
void TestMerchant::test_armorer_inventory_matches_original_letter_range() {
    TypedArray<Ref<MerchantInventoryEntry>> entries = MerchantCatalog::get_inventory("trisdic_armorer"_s);
    assert_eq(entries.size(), 7);
    TypedArray<Int> indices;
    for (Ref<MerchantInventoryEntry> entry : entries) {
        if (entry->category == EquipmentService::SLOT_ARMOR) {
            indices.append(entry->catalog_index);
        }
    }
    assert_false(indices.has(6), "Magische Ruestung darf nicht angeboten werden"_s);
    assert_true(indices.has(1) && indices.has(5));
}

void TestMerchant::test_weaponsmith_inventory_excludes_blowgun_and_magic_weapons() {
    TypedArray<Ref<MerchantInventoryEntry>> entries = MerchantCatalog::get_inventory("trisdic_weaponsmith"_s);
    TypedArray<Int> indices;
    for (Ref<MerchantInventoryEntry> entry : entries) {
        indices.append(entry->catalog_index);
    }
    assert_false(indices.has(13), "Blasrohr darf nicht angeboten werden"_s);
    assert_false(indices.has(16) || indices.has(17) || indices.has(18), "Magische Waffen duerfen nicht angeboten werden"_s);
    assert_true(indices.has(1) && indices.has(15));
}

void TestMerchant::test_can_buy_and_sell_reflect_inventory() {
    assert_true(MerchantCatalog::can_buy_item("trisdic_weaponsmith"_s, EquipmentService::SLOT_WEAPON, 1));
    assert_true(MerchantCatalog::can_sell_item("trisdic_weaponsmith"_s, EquipmentService::SLOT_WEAPON, 1));
    assert_false(MerchantCatalog::can_buy_item("trisdic_weaponsmith"_s, EquipmentService::SLOT_WEAPON, 13));
    assert_false(MerchantCatalog::can_buy_item("trisdic_armorer"_s, EquipmentService::SLOT_WEAPON, 1));
}

void TestMerchant::test_validate_data_reports_no_errors() {
    assert_true(MerchantCatalog::validate_data().is_empty());
}

// --- MerchantPriceService ---

void TestMerchant::test_buy_price_at_reference_charisma_equals_base_times_eight() {
    Ref<MerchantData> merchant = MerchantCatalog::get_merchant("trisdic_weaponsmith"_s);
    Ref<MerchantInventoryEntry> entry =
        MerchantCatalog::get_entry("trisdic_weaponsmith"_s, EquipmentService::SLOT_WEAPON, 5);  // SCHWERT, base 13
    Ref<MerchantPriceResult> price = MerchantPriceService::calculate_buy_price(merchant, entry, _character(12));
    assert_true(price->valid);
    assert_eq(price->final_price, Int(13) * 8);
}

// UMGESTELLT 2026-08-23: der VERKAUF rechnet seit der G64 mit einem
// eigenen Bezugswert und einem eigenen Divisor.
//
//     GD  twnd 2010  Z=INT(PEEK(50569+K)*4*(1+(CH-12)/15))
//     G64 twnd 2010  Z=INT(PEEK(50569+K)*4*(1+(CH-15)/15))
//
// In den fuenf Staedten ausser Trisdic und Thorwal wechselt dabei auch
// der Divisor von 25 auf 15. Der KAUF (Z. 2029) bleibt unangetastet.
// Siehe AGENTS.md und Abweichung Nr. 168.
void TestMerchant::test_sell_price_at_the_sell_reference_charisma_equals_base_times_four() {
    Ref<MerchantData> merchant = MerchantCatalog::get_merchant("trisdic_weaponsmith"_s);
    Ref<MerchantInventoryEntry> entry = MerchantCatalog::get_entry("trisdic_weaponsmith"_s, EquipmentService::SLOT_WEAPON, 5);
    // Der Modifikator wird bei CH = 15 null, nicht mehr bei 12.
    Ref<MerchantPriceResult> price = MerchantPriceService::calculate_sell_price(merchant, entry, _character(15));
    assert_eq(price->final_price, Int(13) * 4);
    // Gegenprobe: bei CH = 12 liegt er jetzt DARUNTER -- in der
    // Referenzauflage waren beide gleich.
    Ref<MerchantPriceResult> below = MerchantPriceService::calculate_sell_price(merchant, entry, _character(12));
    assert_true(below->final_price < Int(13) * 4, "CH 12 liegt unter dem Bezugswert"_s);
}

// Originalformel (Analyse Abschnitt 5): wird der Charisma-Modifikator exakt
// 1.0, faellt der Kaufpreis auf 0 und der Verkaufspreis verdoppelt sich auf
// den Basis-Kaufpreis. Das passiert seit dem 2026-08-23 bei ZWEI
// verschiedenen Charismawerten -- Kauf bei CH 27 (`(27-12)/15`), Verkauf
// bei CH 30 (`(30-15)/15`).
void TestMerchant::test_price_formula_matches_original_at_extreme_charisma() {
    Ref<MerchantData> merchant = MerchantCatalog::get_merchant("trisdic_weaponsmith"_s);
    Ref<MerchantInventoryEntry> entry = MerchantCatalog::get_entry("trisdic_weaponsmith"_s, EquipmentService::SLOT_WEAPON, 5);  // base 13
    Ref<MerchantPriceResult> buy = MerchantPriceService::calculate_buy_price(merchant, entry, _character(27));
    assert_eq(buy->final_price, 0);
    Ref<MerchantPriceResult> sell = MerchantPriceService::calculate_sell_price(merchant, entry, _character(30));
    assert_eq(sell->final_price, Int(13) * 8);
}

void TestMerchant::test_higher_charisma_lowers_buy_price_and_raises_sell_price() {
    Ref<MerchantData> merchant = MerchantCatalog::get_merchant("trisdic_weaponsmith"_s);
    Ref<MerchantInventoryEntry> entry = MerchantCatalog::get_entry("trisdic_weaponsmith"_s, EquipmentService::SLOT_WEAPON, 5);
    Int buy_low_cha = MerchantPriceService::calculate_buy_price(merchant, entry, _character(12))->final_price;
    Int buy_high_cha = MerchantPriceService::calculate_buy_price(merchant, entry, _character(20))->final_price;
    assert_true(buy_high_cha < buy_low_cha);
    Int sell_low_cha = MerchantPriceService::calculate_sell_price(merchant, entry, _character(12))->final_price;
    Int sell_high_cha = MerchantPriceService::calculate_sell_price(merchant, entry, _character(20))->final_price;
    assert_true(sell_high_cha > sell_low_cha);
}

void TestMerchant::test_price_service_reports_blocked_reason_when_buy_disabled() {
    Ref<MerchantData> merchant = make<MerchantData>();
    merchant->buy_enabled = false;
    Ref<MerchantInventoryEntry> entry = make<MerchantInventoryEntry>();
    entry->base_price = 10;
    Ref<MerchantPriceResult> price = MerchantPriceService::calculate_buy_price(merchant, entry, _character());
    assert_false(price->valid);
    assert_eq(price->blocked_reason, "buy_disabled"_s);
}

// --- MerchantTransactionService: Kauf ---

void TestMerchant::test_buy_success_grants_item_and_deducts_gold() {
    Ref<CharacterData> character = _character(12, 1000);
    Ref<MerchantTransactionRequest> request =
        _buy_request("trisdic_weaponsmith"_s, EquipmentService::SLOT_WEAPON, 5);  // SCHWERT, base 13 -> 104
    Ref<MerchantTransactionResult> result = MerchantTransactionService::buy(character, request);
    assert_true(result->success);
    assert_eq(result->unit_price, 104);
    assert_eq(character->gold, 1000 - 104);
    assert_true(character->owned_weapon_ids.has(5));
    assert_contains(result->messages, "ABGEMACHT!"_s);
}

void TestMerchant::test_buy_blocked_when_already_owned() {
    Ref<CharacterData> character = _character(12, 1000);
    character->owned_weapon_ids = array_of<Int>({5});
    Ref<MerchantTransactionRequest> request = _buy_request("trisdic_weaponsmith"_s, EquipmentService::SLOT_WEAPON, 5);
    Ref<MerchantTransactionResult> result = MerchantTransactionService::buy(character, request);
    assert_false(result->success);
    assert_true(result->item_already_owned);
    assert_eq(character->gold, 1000, "kein Goldabzug, wenn bereits im Besitz"_s);
    assert_contains(result->messages, "HAST DU DOCH."_s);
}

void TestMerchant::test_buy_blocked_when_insufficient_gold_grants_no_item() {
    Ref<CharacterData> character = _character(12, 10);
    Ref<MerchantTransactionRequest> request = _buy_request("trisdic_weaponsmith"_s, EquipmentService::SLOT_WEAPON, 5);  // kostet 104
    Ref<MerchantTransactionResult> result = MerchantTransactionService::buy(character, request);
    assert_false(result->success);
    assert_true(result->insufficient_gold);
    assert_eq(character->gold, 10, "keine Teilaenderung bei Fehler"_s);
    assert_false(character->owned_weapon_ids.has(5), "kein Item ohne ausreichendes Gold"_s);
    // Der Dienst meldet einen Schluessel, keinen Satz (Abweichung Nr. 133).
    // Den Wortlaut prueft test_merchant_conversation, wo er hingehoert --
    // zweizeilig an der PRINT-Grenze von `twnc` Z. 9003.
    assert_contains(result->messages, MerchantTransactionService::MESSAGE_INSUFFICIENT_GOLD);
}

void TestMerchant::test_buy_unsupported_item_reports_error_without_side_effects() {
    Ref<CharacterData> character = _character(12, 1000);
    Ref<MerchantTransactionRequest> request =
        _buy_request("trisdic_weaponsmith"_s, EquipmentService::SLOT_WEAPON, 13);  // Blasrohr, nicht im Sortiment
    Ref<MerchantTransactionResult> result = MerchantTransactionService::buy(character, request);
    assert_false(result->success);
    assert_true(result->unsupported_item);
    assert_eq(character->gold, 1000);
}

void TestMerchant::test_buy_from_unknown_merchant_reports_error() {
    Ref<CharacterData> character = _character();
    Ref<MerchantTransactionRequest> request = _buy_request("does_not_exist"_s, EquipmentService::SLOT_WEAPON, 5);
    Ref<MerchantTransactionResult> result = MerchantTransactionService::buy(character, request);
    assert_false(result->success);
    assert_true(result->unknown_merchant);
}

// --- MerchantTransactionService: Verkauf ---

void TestMerchant::test_sell_success_revokes_item_and_credits_gold() {
    Ref<CharacterData> character = _character(12, 100);
    character->owned_weapon_ids = array_of<Int>({
        5  // SCHWERT, base 13 -> Verkaufspreis 52
    });
    Ref<MerchantTransactionRequest> request = _sell_request("trisdic_weaponsmith"_s, EquipmentService::SLOT_WEAPON, 5);
    Ref<MerchantTransactionResult> result = MerchantTransactionService::sell(character, request);
    assert_true(result->success);
    // Bei CH 12 liegt der Verkaufspreis seit der G64-Formel unter dem
    // vierfachen Basiswert (`(12-15)/15` ist negativ).
    assert_eq(result->unit_price, 41);
    assert_eq(character->gold, 141);
    assert_false(character->owned_weapon_ids.has(5));
    assert_contains(result->messages, "ABGEMACHT!"_s);
}

void TestMerchant::test_sell_blocked_when_not_owned() {
    Ref<CharacterData> character = _character(12, 100);
    Ref<MerchantTransactionRequest> request = _sell_request("trisdic_weaponsmith"_s, EquipmentService::SLOT_WEAPON, 5);
    Ref<MerchantTransactionResult> result = MerchantTransactionService::sell(character, request);
    assert_false(result->success);
    assert_true(result->item_not_owned);
    assert_eq(character->gold, 100);
    assert_contains(result->messages, "HAST DU NICHT."_s);
}

// Original-Golddeckel (docs/merchant_system_analysis.md Abschnitt 3/7:
// "IFGP>5E4THENGP=5E4"), identisch zur Kampf-Loot-Deckelung.
void TestMerchant::test_sell_respects_gold_cap() {
    Ref<CharacterData> character = _character(12, 49990);
    character->owned_weapon_ids = array_of<Int>({
        5  // Verkaufspreis 52 bei CH=12
    });
    Ref<MerchantTransactionRequest> request = _sell_request("trisdic_weaponsmith"_s, EquipmentService::SLOT_WEAPON, 5);
    Ref<MerchantTransactionResult> result = MerchantTransactionService::sell(character, request);
    assert_true(result->success);
    assert_eq(character->gold, 50000);
    assert_false(character->owned_weapon_ids.has(5), "Item bleibt verkauft, auch wenn Golddeckel greift"_s);
}

// Der Verkaufserloes wird EINMAL gutgeschrieben -- und das ist keine
// Glättung, sondern die spätere Auflage.
//
// Unsere Referenzauflage rechnet ihn zweimal an (Abweichung Nr. 146):
//
//     GD   2012 ...POKE49248+K,0:GP=GP+Z:IFGP>5E4THENGP=5E4
//          2013 Z=-Z:GOSUB9004     -> 9004 rechnet GP=GP-Z, mit negativem
//                                     Z also noch einmal +Z
//
// Die G64 entfernt die erste Addition ersatzlos und begrenzt stattdessen
// `Z` auf den Rest bis 50 000:
//
//     G64  2012 ...POKE49248+K,0:IFGP+Z>5E4THENZ=5E4-GP
//          2013 Z=-Z:GOSUB9004     -> eine einzige Addition
//
// Geprüft am 2026-08-23 in `twnd`, `twne` und `twnj` der G64. Der Port
// folgt dieser Fassung: eine Gutschrift, Deckel auf der Summe.
void TestMerchant::test_selling_pays_once_like_the_g64_edition() {
    Ref<CharacterData> character = _character(12, 100);
    character->owned_weapon_ids = array_of<Int>({
        5  // SCHWERT, Verkaufspreis 52 bei CH=12
    });
    Ref<MerchantTransactionRequest> request = _sell_request("trisdic_weaponsmith"_s, EquipmentService::SLOT_WEAPON, 5);
    Ref<MerchantTransactionResult> result = MerchantTransactionService::sell(character, request);
    assert_eq(character->gold, 100 + result->unit_price, "einmal, nicht zweimal -- die G64 hat die Verdopplung entfernt"_s);
    // Bewegliches Pruefmass: der Preis darf sich ändern, die Rechnung nicht.
    assert_ne(character->gold, 100 + 2 * result->unit_price, "der Fehler der Referenzauflage darf nicht zurueckkommen"_s);
}

// Und der Deckel greift auf die SUMME, nicht erst hinterher. In der
// Referenzauflage überspringt die zweite Addition ihn und kann 50 000
// überschreiten; die G64-Zeile begrenzt `Z` vorher.
void TestMerchant::test_the_gold_cap_holds_for_the_whole_sale() {
    Ref<CharacterData> character = _character(20, 49990);
    character->owned_weapon_ids = array_of<Int>({5});
    Ref<MerchantTransactionRequest> request = _sell_request("trisdic_weaponsmith"_s, EquipmentService::SLOT_WEAPON, 5);
    Ref<MerchantTransactionResult> result = MerchantTransactionService::sell(character, request);
    assert_true(result->unit_price > 10, "sonst prüft der Test den Deckel gar nicht"_s);
    assert_eq(character->gold, 50000, "kein Wert oberhalb des Deckels"_s);
}

// Original prueft beim Verkauf nur Besitz, nicht Ausruestungsstatus --
// diese Implementierung haelt CharacterData trotzdem konsistent (siehe
// InventoryService.revoke_item()-Klassendoku) statt ein ausgeruestetes,
// aber nicht mehr besessenes Item zurueckzulassen.
void TestMerchant::test_selling_equipped_weapon_resets_to_unarmed() {
    Ref<CharacterData> character = _character(12, 100);
    character->owned_weapon_ids = array_of<Int>({5});
    character->equipped_weapon_id = 5;
    Ref<MerchantTransactionRequest> request = _sell_request("trisdic_weaponsmith"_s, EquipmentService::SLOT_WEAPON, 5);
    MerchantTransactionService::sell(character, request);
    assert_eq(character->equipped_weapon_id, EquipmentCatalog::UNARMED_WEAPON_INDEX);
}

void TestMerchant::test_selling_equipped_shield_resets_to_no_shield() {
    Ref<CharacterData> character = _character(12, 100);
    character->owned_shield_ids = array_of<Int>({0});
    character->equipped_shield_id = 0;
    Ref<MerchantTransactionRequest> request = _sell_request("trisdic_armorer"_s, EquipmentService::SLOT_SHIELD, 0);
    Ref<MerchantTransactionResult> result = MerchantTransactionService::sell(character, request);
    assert_true(result->success);
    assert_eq(character->equipped_shield_id, EquipmentCatalog::NO_SHIELD_INDEX);
}

// --- InventoryService.revoke_item() (Gegenstueck zu grant_item()) ---

void TestMerchant::test_revoke_item_removes_ownership() {
    Ref<CharacterData> character = _character();
    character->owned_armor_ids = array_of<Int>({2});
    assert_true(InventoryService::revoke_item(character, EquipmentService::SLOT_ARMOR, 2));
    assert_false(character->owned_armor_ids.has(2));
}

void TestMerchant::test_revoke_item_returns_false_when_not_owned() {
    Ref<CharacterData> character = _character();
    assert_false(InventoryService::revoke_item(character, EquipmentService::SLOT_ARMOR, 2));
}

// --- ShopEntryViewData ---

void TestMerchant::test_shop_entry_for_buy_reflects_ownership_and_affordability() {
    Ref<CharacterData> character = _character(12, 5);
    Ref<MerchantData> merchant = MerchantCatalog::get_merchant("trisdic_weaponsmith"_s);
    Ref<MerchantInventoryEntry> entry = MerchantCatalog::get_entry("trisdic_weaponsmith"_s, EquipmentService::SLOT_WEAPON, 5);
    Ref<MerchantPriceResult> price = MerchantPriceService::calculate_buy_price(merchant, entry, character);
    Ref<ShopEntryViewData> view = ShopEntryViewData::for_buy(entry, price, character);
    assert_eq(view->display_name, "SCHWERT"_s);
    assert_eq(view->unit_price, 104);
    assert_false(view->owned);
    assert_false(view->affordable, "5 Gold reicht nicht fuer 104"_s);
    assert_true(view->selectable);
}

void TestMerchant::test_shop_entry_for_sell_is_only_selectable_when_owned() {
    Ref<CharacterData> character = _character(12, 100);
    character->owned_weapon_ids = array_of<Int>({5});
    Ref<MerchantData> merchant = MerchantCatalog::get_merchant("trisdic_weaponsmith"_s);
    Ref<MerchantInventoryEntry> entry = MerchantCatalog::get_entry("trisdic_weaponsmith"_s, EquipmentService::SLOT_WEAPON, 5);
    Ref<MerchantPriceResult> price = MerchantPriceService::calculate_sell_price(merchant, entry, character);
    Ref<ShopEntryViewData> view = ShopEntryViewData::for_sell(entry, price, character);
    assert_true(view->owned);
    assert_true(view->selectable);
    Ref<MerchantInventoryEntry> other_entry = MerchantCatalog::get_entry("trisdic_weaponsmith"_s, EquipmentService::SLOT_WEAPON, 4);
    Ref<MerchantPriceResult> other_price = MerchantPriceService::calculate_sell_price(merchant, other_entry, character);
    Ref<ShopEntryViewData> other_view = ShopEntryViewData::for_sell(other_entry, other_price, character);
    assert_false(other_view->owned);
    assert_false(other_view->selectable);
}

static const ClassBinder<TestMerchant> binder_TestMerchant("TestMerchant", "res://tests/test_merchant.gd", [](ClassInfo& c) {
    c.test("test_catalog_loads_two_merchants_per_city", &TestMerchant::test_catalog_loads_two_merchants_per_city);
    c.test("test_get_merchant_by_id_returns_correct_data", &TestMerchant::test_get_merchant_by_id_returns_correct_data);
    c.test("test_get_merchant_unknown_id_returns_null", &TestMerchant::test_get_merchant_unknown_id_returns_null);
    c.test(
        "test_get_merchants_for_location_returns_both_npcs_of_that_city",
        &TestMerchant::test_get_merchants_for_location_returns_both_npcs_of_that_city);
    c.test("test_armorer_inventory_matches_original_letter_range", &TestMerchant::test_armorer_inventory_matches_original_letter_range);
    c.test(
        "test_weaponsmith_inventory_excludes_blowgun_and_magic_weapons",
        &TestMerchant::test_weaponsmith_inventory_excludes_blowgun_and_magic_weapons);
    c.test("test_can_buy_and_sell_reflect_inventory", &TestMerchant::test_can_buy_and_sell_reflect_inventory);
    c.test("test_validate_data_reports_no_errors", &TestMerchant::test_validate_data_reports_no_errors);
    c.test(
        "test_buy_price_at_reference_charisma_equals_base_times_eight",
        &TestMerchant::test_buy_price_at_reference_charisma_equals_base_times_eight);
    c.test(
        "test_sell_price_at_the_sell_reference_charisma_equals_base_times_four",
        &TestMerchant::test_sell_price_at_the_sell_reference_charisma_equals_base_times_four);
    c.test(
        "test_price_formula_matches_original_at_extreme_charisma", &TestMerchant::test_price_formula_matches_original_at_extreme_charisma);
    c.test(
        "test_higher_charisma_lowers_buy_price_and_raises_sell_price",
        &TestMerchant::test_higher_charisma_lowers_buy_price_and_raises_sell_price);
    c.test(
        "test_price_service_reports_blocked_reason_when_buy_disabled",
        &TestMerchant::test_price_service_reports_blocked_reason_when_buy_disabled);
    c.test("test_buy_success_grants_item_and_deducts_gold", &TestMerchant::test_buy_success_grants_item_and_deducts_gold);
    c.test("test_buy_blocked_when_already_owned", &TestMerchant::test_buy_blocked_when_already_owned);
    c.test("test_buy_blocked_when_insufficient_gold_grants_no_item", &TestMerchant::test_buy_blocked_when_insufficient_gold_grants_no_item);
    c.test(
        "test_buy_unsupported_item_reports_error_without_side_effects",
        &TestMerchant::test_buy_unsupported_item_reports_error_without_side_effects);
    c.test("test_buy_from_unknown_merchant_reports_error", &TestMerchant::test_buy_from_unknown_merchant_reports_error);
    c.test("test_sell_success_revokes_item_and_credits_gold", &TestMerchant::test_sell_success_revokes_item_and_credits_gold);
    c.test("test_sell_blocked_when_not_owned", &TestMerchant::test_sell_blocked_when_not_owned);
    c.test("test_sell_respects_gold_cap", &TestMerchant::test_sell_respects_gold_cap);
    c.test("test_selling_pays_once_like_the_g64_edition", &TestMerchant::test_selling_pays_once_like_the_g64_edition);
    c.test("test_the_gold_cap_holds_for_the_whole_sale", &TestMerchant::test_the_gold_cap_holds_for_the_whole_sale);
    c.test("test_selling_equipped_weapon_resets_to_unarmed", &TestMerchant::test_selling_equipped_weapon_resets_to_unarmed);
    c.test("test_selling_equipped_shield_resets_to_no_shield", &TestMerchant::test_selling_equipped_shield_resets_to_no_shield);
    c.test("test_revoke_item_removes_ownership", &TestMerchant::test_revoke_item_removes_ownership);
    c.test("test_revoke_item_returns_false_when_not_owned", &TestMerchant::test_revoke_item_returns_false_when_not_owned);
    c.test(
        "test_shop_entry_for_buy_reflects_ownership_and_affordability",
        &TestMerchant::test_shop_entry_for_buy_reflects_ownership_and_affordability);
    c.test("test_shop_entry_for_sell_is_only_selectable_when_owned", &TestMerchant::test_shop_entry_for_sell_is_only_selectable_when_owned);
});

}  // namespace ddd
