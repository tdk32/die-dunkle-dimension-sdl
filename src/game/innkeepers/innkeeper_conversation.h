// Uebersetzt aus scripts/innkeepers/innkeeper_conversation.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class GameStateData;
class InnkeeperConversationState;
class InnkeeperData;
class InnkeeperRequest;
class InnkeeperRuleData;
class LocationDialogueStep;

// Fuehrt eine einzelne Wirtsgespraechssitzung. Reine Dialogsteuerung; Gold
// und Nahrung aendert ausschliesslich InnkeeperService.
//
// Rueckgabewert jeder Eingabemethode ist eine Folge von
// `LocationDialogueStep` -- die 1:1-Abbildung der Original-Ausgabefolge aus
// `SYS5681`, farbigem `PRINT`, `GOSUB960`-Wartepunkten und
// `GOSUB970`-Abfragen. Alle Texte stehen deshalb als **Original-PRINT-
// Zeilen** (max. 16 Zeichen, die erste Redezeile 15 wegen des
// Anfuehrungszeichens), nicht als Fliesstext: der Umbruch des Textfensters
// ist rein zeichenbasiert und wuerde sonst mitten in Woertern trennen.
// Siehe docs/city_dialogue_text_window_plan.md.
//
// Zwei getrennte Rollen (siehe docs/innkeeper_system_analysis.md):
// - `H=5`, Tile 111, in allen acht Orten: der essenverkaufende WIRT/KOCH,
//   Schluesselwort `ESSE` (Z. 409 -> 1040-1045).
// - `H=7`, Tile 16, nur in Worthal (Dolph) und Damraskan (Selver): ein
//   Gastwirt mit reinem Dialog, Schluesselwort `WIRT` (Z. 412 -> 1140-1142
//   bzw. Z. 422 -> 1200-1210), ohne jede Zustandsaenderung.
//
// Der Essenskauf hat **zwei** J/N-Gates hintereinander, nicht eines:
//
//     Z. 1043  "<n> RATIONEN?"      GOSUB970   -> OFFER_CONFIRM
//                N -> Absagetext, GOTO400
//                J -> Z. 1044 GOSUB9000
//     Z. 9001  "WILLST DU BEZAHLEN?" GOSUB970  -> PAYMENT_CONFIRM
//                N          -> "NA, DANN NICHT.", GOTO400
//                zu wenig G -> "DU HAST NICHT GENUG GOLD!", GOTO400
//                J          -> Gold ab, Nahrung dazu (max. 250),
//                              Z. 1045 "NOCH EINS?"/"NOCH MEHR?"
//                              und GOTO1043 -- zurueck auf Gate 1.
//
// Nur der Erfolgspfad bleibt also in der Schleife; beide Ablehnungen und
// der Goldmangel verlassen sie per `GOTO400` zum Schluesselwort-Prompt.
class InnkeeperConversation : public RefCounted {
    DDD_CLASS(InnkeeperConversation, RefCounted)
public:
    inline static const String FAREWELL_KEYWORD = "WIED"_s;
    inline static const String FOOD_KEYWORD = "ESSE"_s;
    inline static const String INN_KEYWORD = "WIRT"_s;
    // Wortergaenzungen, die das Original hinter das getippte Wort schreibt
    // (Z. 413/414/420/421/1040).
    static const Dictionary& ECHOES();
    inline static const String DEFAULT_ECHO = " "_s;
    inline static const String NO_ANSWER_LINE = "KEINE ANTWORT!"_s;
    // Z. 280-297. Das Schloss ist der einzige Ort, dessen Z. 284 mit `;` statt
    // `{HOME}` endet -- dort steht "EINEN KOCH AN." auf einer Zeile.
    static const Dictionary& GREETING_LINES_BY_INNKEEPER();
    // Z. 820/824/826. Regel: "ICH BIN " bleibt auf der ersten Zeile, der Name
    // folgt auf der naechsten -- ausser in Ackbah, wo Z. 824 kein `SYS5681`
    // davorsetzt und deshalb "ICH BIN ALI" auf eine Zeile passt.
    inline static const String NAME_INTRO_LINE = "ICH BIN "_s;
    static const Dictionary& NAME_LINES_BY_INNKEEPER();
    // Z. 840-846.
    static const Dictionary& HEALTH_LINES_BY_INNKEEPER();
    // Z. 862-870. Worthal ist der einzige Ort mit einer vierzeiligen Antwort:
    // Z. 864 liefert die ersten beiden, Z. 870 die restlichen zwei Zeilen.
    static const Dictionary& PROFESSION_LINES_BY_INNKEEPER();
    // Z. 880-885.
    static const Dictionary& FAREWELL_LINES_BY_INNKEEPER();
    // Z. 1040-1042: der Angebotstext bis einschliesslich der Mengenfrage. Die
    // letzte Zeile endet mit `;` und ohne `%`, weil die J/N-Antwort direkt
    // dahinter erscheint.
    static const Dictionary& OFFER_LINES_BY_INNKEEPER();
    // Z. 1043: Absage auf die Mengenfrage.
    static const Dictionary& DECLINE_LINES_BY_INNKEEPER();
    // Z. 1045: die Wiederholungsfrage nach einem Kauf, `GOTO1043` zurueck auf
    // Gate 1.
    static const Dictionary& REPEAT_LINE_BY_INNKEEPER();
    // Nr. 312: die Leerzeilen vor der Wiederholungsfrage. Nach dem `J` endet
    // `GOSUB970` in Z. 999 (`SYS5681:SYS5681`) -- das ist die eine Leerzeile,
    // die `_answer_steps()` ohnehin setzt. Dazu kommen in den sieben Staedten
    // ZWEI weitere `SYS5681` ohne Ausgabe (Z. 1044 `GOSUB9000:SYS5681:` und
    // Z. 1045 `GOSUB10000:SYS5681:PRINT"NOCH EINS?"`), im Schloss nur EINES
    // (`twnc` Z. 1044 hat keins). Am G64-Original in Trisdic gemessen:
    // `DU BEZAHLEN? J` / leer / leer / leer / `NOCH EINS?`.
    static const Dictionary& EXTRA_BLANKS_BEFORE_REPEAT_BY_INNKEEPER();
    static constexpr Int EXTRA_BLANKS_BEFORE_REPEAT_DEFAULT = 2;
    // Der `WIRT`-Dialog der beiden H=7-Gastwirte, als Seiten getrennt: jede
    // Seitengrenze ist ein `GOSUB960` (Z. 1201/1208), also ein Wartepunkt mit
    // beliebiger Taste.
    static const Dictionary& INN_DIALOG_PAGES_BY_INNKEEPER();
    // Z. 9000-9003. `{cost}` wird ersetzt; BASIC setzt bei `PRINT"ABER"Z"GOLD-"`
    // je ein Leerzeichen vor und hinter die Zahl.
    static const TypedArray<String>& PRICE_LINES();
    static const TypedArray<String>& PAYMENT_DECLINE_LINES();
    static const TypedArray<String>& NO_GOLD_LINES();
    // Z. 440-441 / 897-898.
    static const TypedArray<String>& DEFAULT_LINES();
    static const TypedArray<String>& CLOSING_LINES();

    bool is_active = false;
    String input_buffer;
    Ref<InnkeeperConversationState> state;
    Ref<InnkeeperData> _innkeeper;
    Ref<CharacterData> _character;
    Ref<GameStateData> _game_state;
    Ref<RandomNumberGenerator> _rng;
    Ref<InnkeeperRuleData> _pending_rule;

    InnkeeperConversation();
    void _init(
        Ref<InnkeeperData> innkeeper, Ref<CharacterData> character, Ref<GameStateData> game_state = nullptr,
        Ref<RandomNumberGenerator> rng = nullptr);
    TypedArray<Ref<LocationDialogueStep>> start();
    TypedArray<Ref<LocationDialogueStep>> handle_letter(String letter);
    void handle_backspace();
    TypedArray<Ref<LocationDialogueStep>> handle_enter();
    bool can_say_farewell();
    TypedArray<Ref<LocationDialogueStep>> abort_farewell();
    TypedArray<Ref<LocationDialogueStep>> abort();
    TypedArray<Ref<LocationDialogueStep>> handle_yes_no(bool answer);
    TypedArray<Ref<LocationDialogueStep>> _answer_offer(bool answer);
    TypedArray<Ref<LocationDialogueStep>> _answer_payment(bool answer);
    TypedArray<Ref<LocationDialogueStep>> _process_keyword(String keyword);
    String _own_echo(String keyword);
    TypedArray<Ref<LocationDialogueStep>> _offer_steps(Ref<InnkeeperRuleData> rule);
    TypedArray<Ref<LocationDialogueStep>> _inn_dialog_steps();
    Ref<InnkeeperRequest> _build_request(Ref<InnkeeperRuleData> rule);
    Array _greeting_lines();
    TypedArray<String> _speaker_header_lines();
    Array _flavor_lines(String keyword);
    Array _offer_lines();
    Array _decline_lines();
    String _repeat_line();
    TypedArray<Ref<LocationDialogueStep>> _farewell_steps();
    TypedArray<Ref<LocationDialogueStep>> _speech_steps(Array lines, bool closes_quote = true);
    TypedArray<Ref<LocationDialogueStep>> _answer_steps(Array lines, bool closes_quote = true);
    TypedArray<Ref<LocationDialogueStep>> _quoted_lines(Array lines, bool opens_quote, bool closes_quote);
    TypedArray<Ref<LocationDialogueStep>> _closing_steps();
    String _fallback_location_id();
    String _fallback_npc_id();
    TypedArray<String> _fallback_lines(String keyword);
    String _fallback_echo(String keyword);
};

}  // namespace ddd
