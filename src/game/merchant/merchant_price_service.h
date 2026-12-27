// Uebersetzt aus scripts/merchant/merchant_price_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CbmFloat;
class CharacterData;
class MerchantData;
class MerchantInventoryEntry;
class MerchantPriceResult;

// Originalgetreue Preisberechnung (siehe docs/merchant_system_analysis.md
// Abschnitt 5, ddd.twnd.prg Z. 2010/2029). Reine Berechnung -- keine
// Zustandsaenderung, kein Goldabzug, keine UI.
//
// Formel (aus dem Original-BASIC-Code uebernommen, nicht erfunden):
//   Kaufpreis     = INT(base * buy_multiplier  * (1 - (CH - charisma_reference)      / charisma_divisor))
//   Verkaufspreis = INT(base * sell_multiplier * (1 + (CH - sell_charisma_reference) / sell_charisma_divisor))
//
// **Kauf und Verkauf rechnen seit dem 2026-08-23 mit verschiedenen
// Bezugswerten.** Die Referenzauflage benutzt fuer beide `(CH-12)` und
// denselben haendlerspezifischen Divisor (15 in Trisdic/Thorwal, 25 in den
// fuenf uebrigen Staedten). Die G64 laesst den KAUF unveraendert und
// schreibt den VERKAUF in allen sieben Staedten auf `(CH-15)/15` um:
//
//     GD  twnj 2010  Z=INT(PEEK(50569+K)*4*(1+(CH-12)/25))   Verkauf
//     G64 twnj 2010  Z=INT(PEEK(50569+K)*4*(1+(CH-15)/15))
//     GD  twnj 2029  Z=INT(PEEK(50569+K)*8*(1-(CH-12)/25))   Kauf
//     G64 twnj 2029  Z=INT(PEEK(50569+K)*8*(1-(CH-12)/25))   unveraendert
//
// Nachgezaehlt in allen sieben Stadttreibern beider Auflagen. Die
// Vergleichstabelle in docs/original_edition_comparison.md 8.4 nennt nur
// `twne` und nur den Bezugswert -- der **Divisor** wechselt in fuenf
// Staedten mit, von 25 auf 15. Projektregel 2026-08-23: bei Zweifel gilt
// die G64 (AGENTS.md).
//
// Gerechnet wird mit CbmFloat, also mit der Genauigkeit des C64-BASIC: an
// den Ganzzahlgrenzen weicht doppelte Genauigkeit sonst um ein Goldstueck
// vom Original ab (Abweichung Nr. 360).
//
// `charisma_divisor` ist haendler-/stadtspezifisch (MerchantData.charisma_divisor)
// und gilt weiterhin fuer den Kauf; der Verkauf hat mit
// `sell_charisma_divisor` seinen eigenen, einheitlichen Wert.
class MerchantPriceService : public RefCounted {
    DDD_CLASS(MerchantPriceService, RefCounted)
public:
    inline static const String PRICE_TABLES_PATH = "res://data/merchants/price_tables.json"_s;

    static Dictionary _load_price_formula(String path);
    static Ref<MerchantPriceResult> calculate_buy_price(
        Ref<MerchantData> merchant, Ref<MerchantInventoryEntry> entry, Ref<CharacterData> character, String path = PRICE_TABLES_PATH);
    static Ref<MerchantPriceResult> calculate_sell_price(
        Ref<MerchantData> merchant, Ref<MerchantInventoryEntry> entry, Ref<CharacterData> character, String path = PRICE_TABLES_PATH);
    static Ref<CbmFloat> _charisma_modifier(Ref<CharacterData> character, Int reference, Int divisor);
    static Int _price(Ref<MerchantInventoryEntry> entry, Int multiplier, Ref<CbmFloat> factor);
    static Ref<MerchantPriceResult> _base_result(Ref<MerchantData> merchant, Ref<MerchantInventoryEntry> entry, Int transaction_type);
};

}  // namespace ddd
