// Uebersetzt aus scripts/merchant/merchant_conversation.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class LocationDialogueStep;
class MerchantData;
class MerchantInventoryEntry;

// Der Handelszweig eines Stadtgespraechs (siehe
// docs/merchant_system_analysis.md Abschnitt 1-3, ddd.twnd.prg Z. 980-2057).
//
// **Kein eigenstaendiges Gespraech.** Im Original sind `RUES` (Z. 404) und
// `WAFF` (Z. 405) zwei Zweige DESSELBEN Schluesselwortverteilers, in dem
// auch `NAME`/`BERU`/`GESU`/`WIED` und die ortsgebundenen Questwoerter
// stehen -- der Ruestungsmacher in Madraskan beantwortet `MAGI`/`HELD`
// (Z. 417/418) genauso wie `RUES`. Deshalb fuehrt
// NpcKeywordConversation das Gespraech und ruft hier `begin_trade()`,
// sobald das Haendlerschluesselwort faellt; nach jedem Ausgang
// (GOTO400) steht `state == State.FINISHED` und der Verteiler
// uebernimmt wieder.
//
// Rueckgabewert jeder Eingabemethode ist eine Folge von
// `LocationDialogueStep` -- die 1:1-Abbildung der Original-Ausgabefolge.
// Alle Texte stehen deshalb als **Original-PRINT-Zeilen** (max. 16
// Zeichen), nicht als Fliesstext. Siehe
// docs/city_dialogue_text_window_plan.md.
//
// WICHTIG: Kauf/Verkauf werden ausschliesslich ueber
// MerchantTransactionService abgewickelt (keine Parallellogik). Diese
// Klasse berechnet Preise nur zur ANZEIGE (MerchantPriceService) und
// veraendert CharacterData/Gold/Besitz nie direkt.
//
// Originalablauf:
//
//     RUES/WAFF -> GOSUB980 "WILLST DU / KAUFEN ODER / VERKAUFEN?"  (K/V)
//       V -> Z. 2001 "UND WAS? (B-I)"  -- ohne Liste
//       K -> Z. 2020 "ICH BIETE AN:" + Liste + "WAS MÖCHTEST DU / KAUFEN?"
//            (der Waffenschmied bricht die laengere Liste zweimal mit
//            GOSUB960 um, Z. 2051)
//     -> Buchstabe -> Besitzpruefung -> Preis -> GOSUB970 (J/N)
//          N          -> Z. 9002 "NA, DANN NICHT."   -> GOTO400
//          zu wenig G -> Z. 9003 "DU HAST NICHT ..."  -> GOTO400
//          J          -> Z. 2012/2033 "ABGEMACHT!"    -> GOTO400
//
// Jeder Ausgang fuehrt zurueck zur Schluesselwortabfrage, nie zurueck in
// die Waren- oder K/V-Auswahl.
class MerchantConversation : public RefCounted {
    DDD_CLASS(MerchantConversation, RefCounted)
public:
    // `AWAITING_BUY_OR_SELL`       -- GOSUB980, erwartet K oder V.
    // `AWAITING_ITEM_LETTER`       -- Z. 2002/2023/2042/2054, erwartet einen
    //                                 Warenbuchstaben.
    // `AWAITING_PRICE_CONFIRMATION`-- GOSUB970 auf die Preisfrage.
    // `FINISHED`                   -- GOTO400: der Handel ist zu Ende, das
    //                                 Gespraech laeuft im Verteiler weiter.
    struct State {
        static constexpr Int AWAITING_BUY_OR_SELL = 0;
        static constexpr Int AWAITING_ITEM_LETTER = 1;
        static constexpr Int AWAITING_PRICE_CONFIRMATION = 2;
        static constexpr Int FINISHED = 3;
    };
    // Z. 980-982: die Taste, die "KAUFEN" auswaehlt.
    inline static const String BUY_KEY = "K"_s;
    inline static const String SELL_KEY = "V"_s;
    inline static const String ASK_BUY_OR_SELL = "KV"_s;
    // Wortergaenzung des Haendlerschluesselworts (Z. 2000 `PRINT"TUNG"`,
    // Z. 2040 `PRINT"EN"`).
    static const Dictionary& ECHOES_BY_KEYWORD();
    inline static const String DEFAULT_ECHO = " "_s;
    // Z. 800-803. Rueckfall fuer Aufrufer ohne eigene Kopfzeilen; im Spiel
    // liefert sie NpcKeywordConversation aus den Stadtdaten
    // (`speaker_header` je NPC).
    static const Dictionary& SPEAKER_HEADER_LINES_BY_KEYWORD();
    // Z. 980-982.
    static const TypedArray<String>& BUY_OR_SELL_LINES();
    // Z. 2020/2021.
    inline static const String OFFER_HEADER = "ICH BIETE AN:"_s;
    static const TypedArray<String>& OFFER_PROMPT_LINES();
    // Z. 2001/2041.
    inline static const String SELL_PROMPT_LINE = "UND WAS? (%s) "_s;
    // Z. 2004-2005 / 2025.
    static const TypedArray<String>& UNKNOWN_SELL_LINES();
    static const TypedArray<String>& UNKNOWN_BUY_LINES();
    // Z. 2004/2025 quittieren eine Taste ausserhalb der Warenspanne mit einem
    // Leerzeichen (`PRINT" {99}{13}"`), nicht mit dem getippten Zeichen.
    inline static const String UNKNOWN_ITEM_ECHO = " "_s;
    // Z. 2007 / 2027.
    inline static const String NOT_OWNED_LINE = "HAST DU NICHT."_s;
    inline static const String ALREADY_OWNED_LINE = "HAST DU DOCH."_s;
    // Z. 2008-2011: `PRINT"WIR -";` und `PRINTZ"GOLD-"` landen auf derselben
    // Zeile, BASIC setzt je ein Leerzeichen um die Zahl.
    static const TypedArray<String>& SELL_OFFER_LINES();
    // Z. 2028-2030.
    static const TypedArray<String>& BUY_OFFER_LINES();
    // Z. 9002/9003 und Z. 2012/2033.
    static const TypedArray<String>& DECLINE_LINES();
    static const TypedArray<String>& NO_GOLD_LINES();
    inline static const String DEAL_LINE = "ABGEMACHT!"_s;
    // Z. 440-441.
    static const TypedArray<String>& DEFAULT_LINES();
    // Z. 2051: der Waffenschmied bricht seine Liste nach dem 6. und dem 10.
    // Eintrag um (`IFI=6ORI=10THENGOSUB960`). Der Ruestungsmacher hat mit
    // sieben Waren keine Umbrueche.
    static const Dictionary& OFFER_PAGE_BREAKS_BY_KEYWORD();

    bool is_active = false;
    Int state = State::FINISHED;
    // Z. 800-803: die gelbe Sprecherkopfzeile. Setzt der Aufrufer sie nicht,
    // greift SPEAKER_HEADER_LINES_BY_KEYWORD.
    TypedArray<String> speaker_header_lines;
    Ref<MerchantData> _merchant;
    Ref<CharacterData> _character;
    bool _pending_is_buy = false;
    Ref<MerchantInventoryEntry> _pending_entry;
    Int _pending_price = 0;

    void _init(Ref<MerchantData> merchant, Ref<CharacterData> character);
    String merchant_keyword();
    TypedArray<Ref<LocationDialogueStep>> begin_trade();
    TypedArray<Ref<LocationDialogueStep>> handle_buy_or_sell(bool is_buy);
    TypedArray<Ref<LocationDialogueStep>> offer_steps();
    TypedArray<Ref<LocationDialogueStep>> handle_item_letter(String letter);
    TypedArray<Ref<LocationDialogueStep>> handle_yes_no(bool answer);
    Ref<MerchantInventoryEntry> _find_entry_by_letter(String letter);
    bool _owns(Ref<MerchantInventoryEntry> entry);
    String _item_keys();
    String _letter_range_text();
    String _echo_for(String keyword);
    Array _speaker_header_lines();
    void _finish_trade();
    TypedArray<Ref<LocationDialogueStep>> _speech_steps(Array lines, bool closes_quote = true);
    TypedArray<Ref<LocationDialogueStep>> _answer_steps(Array lines, bool closes_quote = true);
    TypedArray<Ref<LocationDialogueStep>> _quoted_lines(Array lines, bool opens_quote, bool closes_quote);
    TypedArray<Ref<LocationDialogueStep>> _closing_steps();
};

}  // namespace ddd
