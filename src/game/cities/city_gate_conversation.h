// Uebersetzt aus scripts/cities/city_gate_conversation.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class CityGateData;
class CityMapData;
class GameStateData;
class GoldResult;
class LocationDialogueStep;

// Das Gespräch mit einer Wache in Mubrak (`H=1`, Tile 21). Original
// `ddd.twnj.prg` Z. 260/280/297-298/400-421/497-499/800-801/819-820/839-840/
// 860/880/897-898/1000-1011 und die gemeinsame Bezahlroutine Z. 9000-9004.
//
// Kern ist der Stadtzoll: ohne 50 Gold kommt man gar nicht erst in die
// Stadt, weil der Startpunkt `(16|36)` in einem abgetrennten Vorplatz liegt
// und die beiden Torfelder von Wachen besetzt sind. Siehe
// `docs/mubrak_city_toll_analysis.md`.
//
// Warum eine eigene Klasse statt eines Eintrags in dialogue_rules.json --
// drei Dinge kann das generische Schema (NpcKeywordConversation) nicht:
//
// | Anforderung | generisches Schema |
// |---|---|
// | Ablehnung **beendet** das Gespräch (Z. 1004 `GOTO897`) | `decline_messages` kehren zum Prompt zurück |
// | Vorabprüfung auf den **Kartenzustand** (Z. 1002) | kennt nur Flags und Questschritte |
// | Effekt verschiebt **NPCs** und ändert Tiles (Z. 1010) | `grant_item`/`set_flag`, keine NPC-Bewegung |
//
// Aufbau wie OldSailorConversation: Rückgabewert jeder Eingabemethode ist
// eine Folge von `LocationDialogueStep`, alle Texte stehen als
// **Original-PRINT-Zeilen** (höchstens 16 Zeichen), nicht als Fließtext.
//
// Ablauf, ausgehend vom Schlüsselwort-Prompt:
//
//     STAD -> "DAS HIER IST MUBRAK, DIE UNABHÄNGIGE STADT."
//             Tor schon offen? -> zurück zum Prompt (Z. 1002)
//             "WILLST DU HINEIN?"                        (Gate 1)
//       N -> "DANN BLEIBST DU EBEN DRAUSSEN"  -> Gespräch ENDET
//       J -> "...MUSS ABER STEUERN ZAHLEN... SIEHST DU DAS EIN?" (Gate 2)
//         N -> derselbe Ausgang wie Gate 1 (Z. 1008 `GOTO1004`)
//         J -> GOSUB9000 über 50 Gold                    (Gate 3)
//           N -> "NA, DANN NICHT."          -> zurück zum Prompt
//           zu wenig Gold -> "DU HAST NICHT GENUG GOLD!" -> Prompt
//           J -> "DANKE, DEIN WEG IST FREI" + Tor auf, Gespräch ENDET
class CityGateConversation : public RefCounted {
    DDD_CLASS(CityGateConversation, RefCounted)
public:
    // `ENTER_CONFIRM`   -- Z. 1003 "WILLST DU HINEIN?".
    // `TAX_CONFIRM`     -- Z. 1008 "SIEHST DU DAS EIN?".
    // `PAYMENT_CONFIRM` -- Z. 9001 für die 50 Gold.
    struct Mode {
        static constexpr Int KEYWORD_INPUT = 0;
        static constexpr Int ENTER_CONFIRM = 1;
        static constexpr Int TAX_CONFIRM = 2;
        static constexpr Int PAYMENT_CONFIRM = 3;
        static constexpr Int CLOSED = 4;
    };
    inline static const String FAREWELL_KEYWORD = "WIED"_s;
    // Wortergänzungen (Z. 420/421/413/860/1000/1001/1016).
    static const Dictionary& ECHOES();
    inline static const String DEFAULT_ECHO = " "_s;
    // Z. 280 + 297 (`{9F}` cyan).
    static const TypedArray<String>& GREETING_LINES();
    // Z. 800 + 801 + 819.
    static const TypedArray<String>& SPEAKER_HEADER_LINES();
    // Z. 897-898: `H=1` liegt unter 13, also "ER".
    static const TypedArray<String>& CLOSING_LINES();
    // Z. 820 + 839 -- zugleich die Antwort auf BERU (Z. 860 `IFH=1GOTO820`).
    static const TypedArray<String>& NAME_LINES();
    // Z. 840.
    static const TypedArray<String>& HEALTH_LINES();
    // Z. 1000.
    static const TypedArray<String>& DUTY_LINES();
    // Z. 880.
    static const TypedArray<String>& FAREWELL_LINES();
    // Z. 1016 -- gilt für jeden NPC, nicht nur die Wache.
    static const TypedArray<String>& GOLD_LINES();
    // Z. 497-498.
    static const TypedArray<String>& DEFAULT_LINES();
    // Z. 1001-1002. Die letzte Zeile bleibt im Original ohne Zeilenumbruch
    // stehen (`PRINT"STADT.";`) -- ist das Tor schon offen, endet die Rede hier
    // mitten im Satz und ohne schließendes Anführungszeichen.
    static const TypedArray<String>& MSG_CITY_INTRO();
    // Z. 1002-1003: dieselbe Schlusszeile, diesmal mit der angehängten Frage.
    // `PRINT" WILLST DU"` schreibt in dieselbe Zeile weiter -- zusammen exakt
    // die 16 Zeichen der Fensterbreite.
    static const TypedArray<String>& MSG_ASK_ENTER();
    // Z. 1004.
    static const TypedArray<String>& MSG_STAY_OUTSIDE();
    // Z. 1005-1008.
    static const TypedArray<String>& MSG_ASK_TAX();
    // Z. 1009.
    static const TypedArray<String>& MSG_WAY_IS_FREE();
    // Effektkennung fuer den Zollklang (`twnj` Z. 1011). Der Controller setzt sie
    // in ein Klangereignis um -- die Gespraechsklasse selbst kennt kein Audio.
    inline static const String EFFECT_TOLL_PAID = "toll_paid"_s;
    // Die gemeinsame Bezahlroutine, Z. 9000-9003.
    inline static const String MSG_COST_PROMPT_HEAD = "DAS KOSTET DICH"_s;
    static const TypedArray<String>& MSG_COST_PROMPT_TAIL();
    static const TypedArray<String>& MSG_COST_DECLINE();
    static const TypedArray<String>& MSG_NOT_ENOUGH_GOLD();

    Int mode = Mode::KEYWORD_INPUT;
    String input_buffer;
    Ref<CityGateData> gate;
    // True, sobald bezahlt wurde und der Controller Z. 1010 ausführen soll.
    // Der Controller holt das mit `consume_gate_grant()` ab.
    bool gate_opened = false;
    Ref<GoldResult> last_gold_result;
    // Charakter und Karte von außen, damit die Klasse in Tests ohne Szene
    // nutzbar bleibt (Muster wie OldSailorConversation).
    Ref<CharacterData> character_override;
    Ref<CityMapData> map_data;
    Ref<RandomNumberGenerator> _rng;

    CityGateConversation();
    TypedArray<Ref<LocationDialogueStep>> start(Ref<CityGateData> p_gate);
    bool is_active();
    TypedArray<Ref<LocationDialogueStep>> handle_letter(String letter);
    void handle_backspace();
    TypedArray<Ref<LocationDialogueStep>> handle_enter();
    bool can_say_farewell();
    TypedArray<Ref<LocationDialogueStep>> abort_farewell();
    TypedArray<Ref<LocationDialogueStep>> abort();
    TypedArray<Ref<LocationDialogueStep>> handle_yes_no(bool is_yes);
    bool consume_gate_grant();
    Int toll_price();
    TypedArray<Ref<LocationDialogueStep>> _process_keyword(String keyword);
    TypedArray<Ref<LocationDialogueStep>> _open_toll_branch();
    TypedArray<Ref<LocationDialogueStep>> _answer_enter(bool is_yes);
    TypedArray<Ref<LocationDialogueStep>> _answer_tax(bool is_yes);
    TypedArray<Ref<LocationDialogueStep>> _answer_payment(bool is_yes);
    TypedArray<Ref<LocationDialogueStep>> _refuse_entry_steps();
    TypedArray<Ref<LocationDialogueStep>> _cost_prompt_steps();
    TypedArray<Ref<LocationDialogueStep>> _finish_with(Array lines, bool leading_blank = false);
    Array _flavor_lines(String keyword);
    TypedArray<Ref<LocationDialogueStep>> _farewell_steps();
    TypedArray<Ref<LocationDialogueStep>> _closing_steps();
    TypedArray<Ref<LocationDialogueStep>> _narration_steps();
    TypedArray<Ref<LocationDialogueStep>> _speech_steps(Array lines, bool closes_quote = true);
    TypedArray<Ref<LocationDialogueStep>> _continuation_lines(Array lines, bool leading_blank, bool closes_quote);
    TypedArray<Ref<LocationDialogueStep>> _ask_steps(Array lines, bool leading_blank = false);
    TypedArray<Ref<LocationDialogueStep>> _quoted_lines(Array lines, bool opens_quote, bool closes_quote);
    TypedArray<Ref<LocationDialogueStep>> _prompt_steps();
    Ref<CharacterData> _character();
    Ref<GameStateData> _game_state();
};

}  // namespace ddd
