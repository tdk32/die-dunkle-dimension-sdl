// Uebersetzt aus scripts/herbalist/herbalist_conversation.gd
#pragma once

#include "engine/engine.h"
#include "game/herbalist/herbalist_service.h"

namespace ddd {

class CharacterData;
class HerbalistData;
class LocationDialogueStep;

// Dialogsteuerung der Kraeuterfrau (H=14, Tile 34; Original Z. 291/812/832/
// 852/871/892 fuer den gemeinsamen Rahmen und Z. 2100-2125 fuer den
// Ingredienzienhandel). Kennt die Originaltexte und ruft ausschliesslich
// HerbalistService auf -- veraendert CharacterData nie selbst.
//
// Rueckgabewert jeder Eingabemethode ist eine Folge von
// `LocationDialogueStep` -- die 1:1-Abbildung der Original-Ausgabefolge.
// Alle Texte stehen deshalb als **Original-PRINT-Zeilen** (max. 16
// Zeichen), nicht als Fliesstext. Siehe
// docs/city_dialogue_text_window_plan.md.
//
// Ablauf, ausgehend vom gemeinsamen Schluesselwort-Prompt:
//
//     KRAE -> "AH, BIST DU MAGIEKUNDIG?"   GOSUB970   (Gate 1)
//       N -> "WOZU BRAUCHST ... INGREDIENZEN?" -> GOTO400
//       J -> Warenliste A-D                            (Gate 2, Buchstabe)
//              -> "KOSTET 1 GOLDSTÜCK, OK?"  GOSUB970  (Gate 3)
//                   N          -> Z. 9002 "NA, DANN NICHT."   -> GOTO400
//                   zu wenig G -> Z. 9003 "DU HAST NICHT ..."  -> GOTO400
//                   J          -> Kauf, dann "NOCH EINE?" und GOTO2120,
//                                 also zurueck auf Gate 3 (derselbe Kauf),
//                                 NICHT zur Warenliste.
//
// Dazu der zweite, ganz eigene Handel der Mubraker Kraeuterfrau: das
// Schluesselwort `DOMI` (Z. 441 `IFH=14ANDN$="DOMI"GOTO1072`, Block
// Z. 1072-1080). Er laeuft NICHT ueber die Warenliste A-D, sondern verkauft
// eine einzige Reagenz -- den Pilz "GIFT DER NACHT" (Zutatenindex 6,
// Original 49342) -- fuer 10 Gold in Vierer-Portionen:
//
//     DOMI -> "MÖCHTEST DU ETWAS DAVON?"    GOSUB970   (Gate 1)
//       N -> "WIE DU WILLST." -> GOTO400
//       J -> "EIN PILZ REICHT FÜR VIER ZAUBERSPRÜCHE AUS."
//              -> GOSUB9000 "WILLST DU BEZAHLEN?"      (Gate 2)
//                   N          -> Z. 9002 "NA, DANN NICHT."  -> GOTO400
//                   zu wenig G -> Z. 9003 "DU HAST NICHT ..." -> GOTO400
//                   J          -> +4 Portionen (Deckel 99), dann
//                                 "NOCH MEHR?" und GOTO1076, also zurueck
//                                 auf Gate 1 -- eine echte Kaufschleife,
//                                 die den ganzen Block samt Preisfrage
//                                 jedes Mal neu durchlaeuft.
//
// Mubrak ist die **einzige** Quelle fuer diese Zutat; ohne sie sind
// GIFT U. GALLE und MAG. BOMBE nicht zauberbar (IngredientCatalog).
class HerbalistConversation : public RefCounted {
    DDD_CLASS(HerbalistConversation, RefCounted)
public:
    // `KEYWORD_INPUT`   -- gemeinsame "DEIN BEGEHR?"-Abfrage.
    // `MAGIC_CONFIRM`   -- Z. 2100 "AH, BIST DU MAGIEKUNDIG?".
    // `CHOOSE_ITEM`     -- Z. 2105 "WAS WILLST DU?", erwartet A-D.
    // `PURCHASE_CONFIRM`-- Z. 2110 "STÜCK, OK?" und Z. 2125 "NOCH EINE?".
    // `DOMICK_OFFER`    -- Z. 1075 "ETWAS DAVON?" und Z. 1080 "NOCH MEHR?".
    // `DOMICK_PAY`      -- Z. 9001 "DU BEZAHLEN?" des DOMICK-Kaufs.
    struct Mode {
        static constexpr Int KEYWORD_INPUT = 0;
        static constexpr Int MAGIC_CONFIRM = 1;
        static constexpr Int CHOOSE_ITEM = 2;
        static constexpr Int PURCHASE_CONFIRM = 3;
        static constexpr Int DOMICK_OFFER = 4;
        static constexpr Int DOMICK_PAY = 5;
        static constexpr Int CLOSED = 6;
    };
    inline static const String KEYWORD = "KRAE"_s;
    inline static const String POISON_KEYWORD = "GIFT"_s;
    inline static const String DOMICK_KEYWORD = "DOMI"_s;
    inline static const String FAREWELL_KEYWORD = "WIED"_s;
    // Nur die Mubraker Kraeuterfrau kennt `GIFT` (Z. 439) und `DOMI` (Z. 441).
    inline static const String DOMICK_CITY_ID = "mubrak"_s;
    // Wortergaenzungen (Z. 413/414/420/421/2100/1070/1072).
    static const Dictionary& ECHOES();
    inline static const String DEFAULT_ECHO = " "_s;
    inline static const String NO_ANSWER_LINE = "KEINE ANTWORT!"_s;
    // Z. 280 + 291 + 297.
    static const TypedArray<String>& GREETING_LINES();
    // Z. 800 (H>13 -> "DIE ") + Z. 812.
    static const TypedArray<String>& SPEAKER_HEADER_LINES();
    // Z. 897-898: bei H>13 steht dort "SIE" statt "ER".
    static const TypedArray<String>& CLOSING_LINES();
    // Z. 820 + 832.
    inline static const String NAME_INTRO_LINE = "ICH BIN "_s;
    // Z. 871.
    static const TypedArray<String>& PROFESSION_LINES();
    // Z. 892.
    static const TypedArray<String>& FAREWELL_LINES();
    // Z. 852 -- pro Stadt verschieden.
    static const Dictionary& HEALTH_LINES_BY_CITY();
    // Z. 2100.
    static const TypedArray<String>& MSG_ASK_MAGIC_USER();
    // Z. 2101 -- Muspel und Mubrak schieben ein "DU" ein.
    static const TypedArray<String>& MSG_NOT_MAGIC_USER();
    static const Dictionary& MSG_NOT_MAGIC_USER_BY_CITY();
    // Z. 2103/2105.
    inline static const String MSG_OFFER_HEADER = "ICH HABE:"_s;
    inline static const String MSG_OFFER_PROMPT = "WAS WILLST DU? "_s;
    // Z. 2110.
    static const TypedArray<String>& MSG_PRICE();
    // Z. 2107 springt fuer jede Taste ausserhalb A-D nach Z. 2025 -- in die
    // Kaufabsage des Haendlerblocks, wortgleich mit MerchantConversation.
    // UNKNOWN_BUY_LINES. Z. 2025 quittiert die Taste mit einem Leerzeichen.
    static const TypedArray<String>& MSG_UNKNOWN_ITEM();
    inline static const String UNKNOWN_ITEM_ECHO = " "_s;
    // Z. 9002/9003.
    static const TypedArray<String>& MSG_DECLINE();
    static const TypedArray<String>& MSG_NOT_ENOUGH_GOLD();
    // Z. 2122-2125.
    inline static const String MSG_THANKS = "BITTE SEHR!"_s;
    inline static const String MSG_YOU_NOW_HAVE = "DU HAST NUN"_s;
    inline static const String MSG_REPEAT = "NOCH EINE?"_s;
    // Z. 1072-1075.
    static const TypedArray<String>& MSG_DOMICK_OFFER();
    // Z. 1076.
    static const TypedArray<String>& MSG_DOMICK_DECLINE();
    // Z. 1077-1078.
    static const TypedArray<String>& MSG_DOMICK_PORTION_HINT();
    // Z. 9000-9001, mit dem Preis aus Z. 1078 (`Z=10`).
    static const TypedArray<String>& MSG_DOMICK_PRICE();
    // Z. 1079-1080.
    inline static const String MSG_DOMICK_YOU_NOW_HAVE = "GUT, DU HAST"_s;
    static const TypedArray<String>& MSG_DOMICK_REPEAT();
    // Z. 1078 `Z=10` und `J=PEEK(49342)+4`.
    static constexpr Int DOMICK_PRICE_GOLD = 10;
    static constexpr Int DOMICK_PORTIONS_PER_PURCHASE = 4;
    // Z. 1070-1071 + 1090 (nur Mubrak): reiner Dialog, das Original schliesst
    // das Anfuehrungszeichen nie.
    static const TypedArray<TypedArray<String>>& POISON_HINT_PAGES();
    // Z. 1070/1071 `FORI=1TO2E3:NEXT` hinter "PSST!" und hinter "LEISER!":
    // dieselbe Kunstpause wie bei der Alraune (`twni` Z. 3050/3051), im
    // Programmmodus gemessen 126,2 Jiffies (Abweichung Nr. 233). Bis
    // Abweichung Nr. 328 fehlten beide Pausen.
    static constexpr double POISON_HINT_PAUSE_SECONDS = 126.2 / 60.0;
    // Z. 440-441.
    static const TypedArray<String>& DEFAULT_LINES();
    // Die zugelassenen Auswahlbuchstaben der Warenliste (Z. 2107).
    inline static const String ITEM_KEYS = "ABCD"_s;

    Int mode = Mode::KEYWORD_INPUT;
    String input_buffer;
    Ref<HerbalistData> herbalist;
    Ref<HerbalistService::Result> last_result;
    // Der Charakter kommt ueber den GameState -- die Konversation haelt selbst
    // keine Referenz, damit sie in Tests ohne Szene nutzbar bleibt.
    Ref<CharacterData> character_override;
    String _pending_letter;
    Ref<RandomNumberGenerator> _rng;
    // `HerbalistData` traegt keine `npc_id` -- die Zuordnung steht in den
    // Stadtdaten. `CityController` setzt sie beim Start; ohne Setzung greift
    // die belegte Namenskonvention aller sechs Staedte
    // (`data/cities/*.json`: `<stadt>_herbalist_01`).
    String npc_id_override;

    HerbalistConversation();
    TypedArray<Ref<LocationDialogueStep>> start(Ref<HerbalistData> p_herbalist);
    bool is_active();
    TypedArray<Ref<LocationDialogueStep>> handle_letter(String letter);
    void handle_backspace();
    TypedArray<Ref<LocationDialogueStep>> handle_enter();
    bool can_say_farewell();
    TypedArray<Ref<LocationDialogueStep>> abort_farewell();
    TypedArray<Ref<LocationDialogueStep>> abort();
    TypedArray<Ref<LocationDialogueStep>> handle_yes_no(bool is_yes);
    TypedArray<Ref<LocationDialogueStep>> handle_item_letter(String letter);
    TypedArray<Ref<LocationDialogueStep>> offer_steps();
    TypedArray<String> offer_lines();
    TypedArray<Ref<LocationDialogueStep>> _process_keyword(String keyword);
    TypedArray<Ref<LocationDialogueStep>> _answer_magic(bool is_yes);
    TypedArray<Ref<LocationDialogueStep>> _answer_purchase(bool is_yes);
    bool _is_domick_seller();
    TypedArray<Ref<LocationDialogueStep>> _answer_domick_offer(bool is_yes);
    TypedArray<Ref<LocationDialogueStep>> _answer_domick_pay(bool is_yes);
    TypedArray<Ref<LocationDialogueStep>> _poison_hint_steps();
    String _own_echo(String keyword);
    Dictionary _slot_for(String letter);
    Ref<CharacterData> _character();
    Array _flavor_lines(String keyword);
    TypedArray<Ref<LocationDialogueStep>> _farewell_steps();
    TypedArray<Ref<LocationDialogueStep>> _speech_steps(Array lines, bool closes_quote = true);
    TypedArray<Ref<LocationDialogueStep>> _answer_steps(Array lines, bool closes_quote = true);
    TypedArray<Ref<LocationDialogueStep>> _plain_lines(Array lines);
    TypedArray<Ref<LocationDialogueStep>> _quoted_lines(Array lines, bool opens_quote, bool closes_quote);
    TypedArray<Ref<LocationDialogueStep>> _closing_steps();
    String _fallback_location_id();
    String _fallback_npc_id();
    TypedArray<String> _fallback_lines(String keyword);
    String _fallback_echo(String keyword);
};

}  // namespace ddd
