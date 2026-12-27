// Uebersetzt aus scripts/old_sailors/old_sailor_conversation.gd
#pragma once

#include "engine/engine.h"
#include "game/old_sailors/sextant_purchase_service.h"

namespace ddd {

class CharacterData;
class GameFlagState;
class GameStateData;
class LocationDialogueStep;
class OldSailorData;

// Dialogsteuerung des Alten Seebaeren in Thorwal (H=6, Tile 16 auf
// `y=20, x<9`; Original ddd.twne.prg Z. 264/285/411/806/825 fuer den
// gemeinsamen Rahmen und Z. 1100-1132 fuer Bier und Sextant). Kennt die
// Originaltexte und ruft ausschliesslich SextantPurchaseService auf --
// veraendert CharacterData und GameFlagState nie selbst.
//
// Rueckgabewert jeder Eingabemethode ist eine Folge von
// `LocationDialogueStep` -- die 1:1-Abbildung der Original-Ausgabefolge.
// Alle Texte stehen deshalb als **Original-PRINT-Zeilen** (max. 16
// Zeichen), nicht als Fliesstext.
//
// Warum eine eigene Klasse statt eines Eintrags in dialogue_rules.json:
// der Ablauf hat ZWEI Kaufvorgaenge in einer Kette, ein invertiertes Gate
// und einen bedingten Abbruch zwischen beiden Kaeufen -- das generische
// Schema kennt nur `confirm_gates -> (quiz|cost) -> Ergebnis`. Siehe
// docs/old_sailor_sextant_purchase_analysis.md Abschnitt 7.
//
// Ablauf, ausgehend vom gemeinsamen Schluesselwort-Prompt:
//
//     SEEM -> Vorstellung, Seitenumbruch (GOSUB960)
//             "WILLST DU AUCH ZUR SEE FAHREN?"          (Gate 1)
//       N -> "EIN SCHIFF IST DAS BESTE ZU HAUSE."       -> GOTO400
//       J -> "FINDEST DU DICH DENN AUF SEE ZURECHT?"    (Gate 2, INVERTIERT)
//         J -> "DANN IST ES JA GUT."                    -> GOTO400
//         N -> "GIBST DU MIR 'N BIER AUS?"              (Gate 3)
//           N -> "GEIZHALS!"                            -> GOTO400
//           J -> GOSUB9000 ueber 2 Gold                 (Gate 4)
//             -> "DANKE, DAS TUT GUT."
//                Sextant schon da? -> Ende (das Bier ist trotzdem bezahlt)
//                sonst "... HAST DU INTERESSE?"         (Gate 5)
//                  N -> "DANN NICHT."                   -> GOTO400
//                  J -> GOSUB9000 ueber 420-CHR*10      (Gate 6)
//                    -> "DANKE SEHR. HIER HAST DU IHN." + Flag 49347
class OldSailorConversation : public RefCounted {
    DDD_CLASS(OldSailorConversation, RefCounted)
public:
    // `KEYWORD_INPUT`            -- gemeinsame "DEIN BEGEHR?"-Abfrage.
    // `SEA_TRAVEL_CONFIRM`       -- Z. 1113 "AUCH ZUR SEE FAHREN?".
    // `NAVIGATION_CONFIRM`       -- Z. 1118 "ZURECHT?" -- hier beendet "J".
    // `BEER_CONFIRM`             -- Z. 1121 "'N BIER AUS?".
    // `BEER_PAYMENT_CONFIRM`     -- Z. 9001 fuer die 2 Gold.
    // `SEXTANT_INTEREST_CONFIRM` -- Z. 1130 "DU INTERESSE?".
    // `SEXTANT_PAYMENT_CONFIRM`  -- Z. 9001 fuer 420-CHR*10.
    struct Mode {
        static constexpr Int KEYWORD_INPUT = 0;
        static constexpr Int SEA_TRAVEL_CONFIRM = 1;
        static constexpr Int NAVIGATION_CONFIRM = 2;
        static constexpr Int BEER_CONFIRM = 3;
        static constexpr Int BEER_PAYMENT_CONFIRM = 4;
        static constexpr Int SEXTANT_INTEREST_CONFIRM = 5;
        static constexpr Int SEXTANT_PAYMENT_CONFIRM = 6;
        static constexpr Int CLOSED = 7;
    };
    inline static const String KEYWORD = "SEEM"_s;
    inline static const String FAREWELL_KEYWORD = "WIED"_s;
    // Wortergaenzungen (Z. 403/410/413/420/421/1100).
    static const Dictionary& ECHOES();
    inline static const String DEFAULT_ECHO = " "_s;
    inline static const String NO_ANSWER_LINE = "KEINE ANTWORT!"_s;
    // Z. 280 + 285 + 297.
    static const TypedArray<String>& GREETING_LINES();
    // Z. 800 + 806 + 819.
    static const TypedArray<String>& SPEAKER_HEADER_LINES();
    // Z. 897-898: H=6 liegt unter 14, also "ER".
    static const TypedArray<String>& CLOSING_LINES();
    // Z. 820 + 825. Das Leerzeichen hinter "ICH BIN" gehoert zur Originalzeile
    // (`twne` Z. 820 `PRINT"ICH BIN ";`) und steht noch VOR dem `SYS5681` der
    // Z. 825 -- die erste Fensterzeile endet also darauf (Abweichung Nr. 180).
    static const TypedArray<String>& NAME_LINES();
    // Z. 866.
    static const TypedArray<String>& PROFESSION_LINES();
    // Z. 845.
    static const TypedArray<String>& HEALTH_LINES();
    // Z. 884.
    static const TypedArray<String>& FAREWELL_LINES();
    // Z. 1016 -- gilt fuer jeden NPC, nicht nur den Seebaeren.
    static const TypedArray<String>& GOLD_LINES();
    // Z. 440-441.
    static const TypedArray<String>& DEFAULT_LINES();
    // Z. 1100-1111.
    static const TypedArray<String>& MSG_INTRO();
    // Z. 1112-1113.
    static const TypedArray<String>& MSG_ASK_SEA_TRAVEL();
    // Z. 1114-1115. Das Original schliesst hier als einziger Ausgang das
    // Anfuehrungszeichen NICHT -- siehe Analyse Abschnitt 5, bewusst uebernommen.
    static const TypedArray<String>& MSG_DECLINE_SEA_TRAVEL();
    // Z. 1117-1118. Das Leerzeichen hinter "ZURECHT?" steht so im Original.
    static const TypedArray<String>& MSG_ASK_NAVIGATION();
    // Z. 1118-1119: die Antwort auf "J" -- hier endet der Zweig.
    static const TypedArray<String>& MSG_KNOWS_THE_SEA();
    // Z. 1120-1121.
    static const TypedArray<String>& MSG_ASK_BEER();
    // Z. 1122.
    static const TypedArray<String>& MSG_DECLINE_BEER();
    // Z. 1123: die zweite Zeile laeuft im Original ohne Zeilenumbruch in
    // Z. 1125 weiter -- deshalb zwei Fassungen derselben Zeile.
    static const TypedArray<String>& MSG_THANKS_FOR_BEER();
    static const TypedArray<String>& MSG_THANKS_FOR_BEER_CONTINUED();
    // Z. 1125-1130.
    static const TypedArray<String>& MSG_SEXTANT_OFFER();
    // Z. 1130.
    static const TypedArray<String>& MSG_DECLINE_SEXTANT();
    // Z. 1131-1132.
    static const TypedArray<String>& MSG_SEXTANT_HANDOVER();
    // Die gemeinsame Bezahlroutine, Z. 9000-9003.
    inline static const String MSG_COST_PROMPT_HEAD = "DAS KOSTET DICH"_s;
    static const TypedArray<String>& MSG_COST_PROMPT_TAIL();
    static const TypedArray<String>& MSG_COST_DECLINE();
    static const TypedArray<String>& MSG_NOT_ENOUGH_GOLD();

    Int mode = Mode::KEYWORD_INPUT;
    String input_buffer;
    Ref<OldSailorData> old_sailor;
    Ref<SextantPurchaseService::Result> last_result;
    // Charakter und Flags kommen von aussen, damit die Konversation in Tests
    // ohne Szene nutzbar bleibt (Muster wie HerbalistConversation).
    Ref<CharacterData> character_override;
    Ref<GameFlagState> flag_state_override;
    Ref<RandomNumberGenerator> _rng;

    OldSailorConversation();
    TypedArray<Ref<LocationDialogueStep>> start(Ref<OldSailorData> p_old_sailor);
    bool is_active();
    TypedArray<Ref<LocationDialogueStep>> handle_letter(String letter);
    void handle_backspace();
    TypedArray<Ref<LocationDialogueStep>> handle_enter();
    bool can_say_farewell();
    TypedArray<Ref<LocationDialogueStep>> abort_farewell();
    TypedArray<Ref<LocationDialogueStep>> abort();
    TypedArray<Ref<LocationDialogueStep>> handle_yes_no(bool is_yes);
    Int sextant_price();
    TypedArray<Ref<LocationDialogueStep>> _process_keyword(String keyword);
    TypedArray<Ref<LocationDialogueStep>> _open_sextant_branch();
    TypedArray<Ref<LocationDialogueStep>> _answer_sea_travel(bool is_yes);
    TypedArray<Ref<LocationDialogueStep>> _answer_navigation(bool is_yes);
    TypedArray<Ref<LocationDialogueStep>> _answer_beer(bool is_yes);
    TypedArray<Ref<LocationDialogueStep>> _answer_beer_payment(bool is_yes);
    TypedArray<Ref<LocationDialogueStep>> _answer_sextant_interest(bool is_yes);
    TypedArray<Ref<LocationDialogueStep>> _answer_sextant_payment(bool is_yes);
    Array _cost_prompt_lines(Int price);
    TypedArray<Ref<LocationDialogueStep>> _finish_with(Array lines);
    TypedArray<Ref<LocationDialogueStep>> _ask_steps(Array lines);
    Array _flavor_lines(String keyword);
    TypedArray<Ref<LocationDialogueStep>> _farewell_steps();
    TypedArray<Ref<LocationDialogueStep>> _speech_steps(Array lines, bool closes_quote = true);
    TypedArray<Ref<LocationDialogueStep>> _after_payment_blank();
    TypedArray<Ref<LocationDialogueStep>> _continuation_lines(Array lines, bool leading_blank, bool closes_quote);
    TypedArray<Ref<LocationDialogueStep>> _quoted_lines(Array lines, bool opens_quote, bool closes_quote);
    TypedArray<Ref<LocationDialogueStep>> _prompt_steps();
    Ref<CharacterData> _character();
    Ref<GameFlagState> _flag_state();
    Ref<GameStateData> _game_state();
};

}  // namespace ddd
