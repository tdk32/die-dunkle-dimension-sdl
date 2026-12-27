// Uebersetzt aus scripts/gambling/gambling_conversation.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class GamblingCardGameService;
class GamblingConversationState;
class GameStateData;
class LocationDialogueStep;

// Das Kartenspiel "TEUFEL" beim Croupier CALHAN in Mubrak
// (ddd.twnj.prg Z. 4010-5090, Analyse: docs/gambling_card_game_analysis.md).
//
// Die Klasse kennt die Originaltexte und den Ablauf; die Regeln stehen in
// GamblingCardGameService, der Spielstand in GamblingConversationState, und
// gezeichnet wird nichts hier -- der Tisch bekommt Anweisungen ueber
// `state.table_commands`, abgeholt vom Controller je `EFFECT_TABLE`-Schritt.
//
// **Warum eigene Tischbefehle und nicht einfach Meldungszeilen**: das
// Original schreibt den Spielbereich mit `PRINT LEFT$(D$,n)SPC(m)` an feste
// Bildschirmpositionen, nicht als scrollende Meldungen. Zwei Zeilen (22 und
// 23) werden dabei stellenweise ueberschrieben, und die Karten liegen als
// Zeichengrafik darueber. Siehe Analyse Abschnitt 4.
//
// **Abweichung, bewusst**: Z. 4120 zeigt "00" in Blau und ueberschreibt es
// mit weissen Ziffern. Das Meldungsfenster des Ports kennt je Zeile nur
// EINEN Farbwechsel; sobald die erste Ziffer steht, wird deshalb auch die
// verbleibende Null weiss statt blau. Alles andere ist farbgetreu.
class GamblingConversation : public RefCounted {
    DDD_CLASS(GamblingConversation, RefCounted)
public:
    // Effekt-IDs. Der Controller bildet die drei Klaenge auf die Ereignisse
    // `gambling_cards_shuffled` / `gambling_card_dealt` / `gambling_card_revealed`
    // ab -- die Gespraechsklasse kennt kein Audio (wie CityGateConversation).
    inline static const String EFFECT_TABLE = "gambling_table"_s;
    inline static const String EFFECT_SHUFFLE = "gambling_shuffle"_s;
    inline static const String EFFECT_CARD_DEALT = "gambling_card_dealt"_s;
    inline static const String EFFECT_CARD_REVEALED = "gambling_card_revealed"_s;
    // Z. 4520 `Z=-E:GOSUB9004` -- erst hier wird gutgeschrieben (Nr. 541).
    inline static const String EFFECT_PAYOUT = "gambling_payout"_s;
    // Gemessen am Original (VICE, nacktes BASIC, Grundlinie abgezogen):
    // Z. 5020 `POKE`s + `FORJ=0TO250:NEXT` = 18,9 Jiffies bei 60 Hz.
    //
    // **Im laufenden Treiber nachgemessen 2026-08-30** (Abweichung Nr. 238,
    // `twnp`, Programmmodus, Kontrollzeile 653 Jiffies), beide Teile getrennt
    // ueber je 20 Durchlaeufe:
    //
    //   SYS6041 + POKES+5,7 + POKES+1,99 + POKES+4,129   28 Jiffies / 20 = 1,40
    //   FORJ=0TO250:NEXT                                364 Jiffies / 20 = 18,20
    //
    // **Korrigierter Rahmenabzug 2026-09-04 (Abweichung Nr. 245).** Bis dahin
    // wurden je 0,32 Jiffies abgezogen -- der Wert von
    // `FORQ=1TO2000:FORI=0TO0:NEXT:NEXT`. Der enthaelt aber die INNERE Schleife
    // mit, und die gehoert zur Originalzeile. Nachgemessen ist das aeussere
    // `NEXT` allein (`FORQ=1TO2000:NEXT` = 126 Jiffies in `twnp`) und kostet
    // **0,063**; die uebrigen 0,26 waren zu viel abgezogen.
    //
    //   1,40 - 0,063 =  1,337 Jiffies
    //  18,20 - 0,063 = 18,137
    //   zusammen       19,474  -> 0,3246 s   (vorher 18,96 -> 0,3160 s)
    //
    // Beide Schleifen benutzen `NEXT` OHNE Variablenname und sind deshalb nicht
    // von der Variablentabellen-Position betroffen, die den SUCHEN-Wert um 63 %
    // verschoben hat (siehe CityController.SEARCH_DOT_MEASURED_JIFFIES_TOTAL).
    static constexpr double FACE_DOWN_SECONDS = 19.474 / 60.0;
    // Z. 5080 `FORI=.TO800:NEXT`, im laufenden `twnp` gemessen: 1013 Jiffies auf
    // 20 Laeufe = 50,65, abzueglich des aeusseren `NEXT` (0,063) **50,587** =
    // 0,8431 s. Bis 2026-09-04 stand hier 0,8388 -- mit dem zu grossen
    // Rahmenabzug (Abweichung Nr. 245).
    static constexpr double BUST_PAUSE_SECONDS = 50.587 / 60.0;
    // Z. 800/814/819 -- die gelbe Sprecherkopfzeile dieser Rolle.
    static const TypedArray<String>& SPEAKER_HEADER();
    // Z. 440: das Schluesselwort, das aus der Schluesselwortabfrage hierher
    // fuehrt -- und Z. 4010 das Echo dahinter, das daraus "SPIEL" macht.
    inline static const String KEYWORD = "SPIE"_s;
    inline static const String KEYWORD_ECHO = "L"_s;
    // Z. 4010-4011.
    static const TypedArray<String>& MSG_INTRO();
    // Z. 4012 -- steht NUR beim ersten Durchgang; Z. 4033 wiederholt ab Seite 1.
    static const TypedArray<String>& MSG_RULES_INTRO();
    // Z. 4013-4032, sechs Bloecke mit je einem `GOSUB960` dahinter.
    static const TypedArray<TypedArray<String>>& MSG_RULES_PAGES();
    // Z. 4033.
    static const TypedArray<String>& MSG_RULES_QUESTION();
    // Z. 4100.
    static const TypedArray<String>& MSG_PLAY_OFFER();
    // Z. 4120.
    inline static const String MSG_BET_PROMPT = "WIEVIEL WILLST"_s;
    inline static const String MSG_BET_INPUT = "DU SETZEN? "_s;
    // Z. 4120 `{1F}00`: der blaue Platzhalter, ueber den getippt wird.
    inline static const String BET_PLACEHOLDER = "00"_s;
    // Z. 1012-1013.
    static const TypedArray<String>& MSG_BET_TOO_SMALL();
    // Z. 4129.
    inline static const String MSG_BET_UNAFFORDABLE = "HAST DU NICHT!"_s;
    // Z. 4130/4150/4200/4300/4400/4500 -- feste Zeilen des Spielbereichs.
    inline static const String MSG_SHUFFLING = "ICH MISCHE..."_s;
    inline static const String MSG_DEALING = "GEBE...  "_s;
    inline static const String MSG_PLAYER_LABEL = "DU:"_s;
    inline static const String MSG_DEALER_LABEL = "ICH:        "_s;
    inline static const String MSG_HIT_OFFER = "NOCH EINE?"_s;
    inline static const String MSG_RESULT_LABEL = "DU HAST     "_s;
    // Z. 5070/5080 -- Zusaetze auf der Punktestandszeile.
    inline static const String MSG_SATAN = ", SATAN!"_s;
    inline static const String MSG_TEUFEL = "TEUFEL!"_s;
    inline static const String MSG_BUST = "  PFUI, TEUFEL!"_s;
    // Z. 4400/4410 und Z. 4500/4510.
    inline static const String MSG_LOST = "VERLOREN!"_s;
    inline static const String MSG_WON = "GEWONNEN!"_s;
    static const TypedArray<String>& MSG_LOST_GOLD();
    static const TypedArray<String>& MSG_WON_GOLD();
    // Z. 4420.
    inline static const String MSG_PLAY_AGAIN = "NOCH EINMAL?"_s;
    // Z. 896-898: der Abschied dieser Rolle.
    static const TypedArray<String>& MSG_FAREWELL();
    static const TypedArray<String>& MSG_TURNS_AWAY();
    // Spaltenangaben aus Z. 4150/4200/4300/5070, gerechnet ab Bildschirmspalte 24.
    static constexpr Int COLUMN_LINE_START = 0;
    static constexpr Int COLUMN_PLAYER_LABEL = 1;
    static constexpr Int COLUMN_DEALING = 4;
    // Wer gerade Karten bekommt -- Z. 5000 unterscheidet sie ueber `Z`.
    struct Side {
        static constexpr Int PLAYER = 0;
        static constexpr Int DEALER = 1;
    };

    Ref<GamblingConversationState> state;
    Ref<GamblingCardGameService> service;
    // Charakter von aussen, damit die Klasse in Tests ohne Szene laeuft
    // (Muster wie PeepShowConversation).
    Ref<CharacterData> character_override;

    GamblingConversation();
    bool is_active();
    TypedArray<Ref<LocationDialogueStep>> start();
    TypedArray<Ref<LocationDialogueStep>> handle_yes_no(bool is_yes);
    TypedArray<Ref<LocationDialogueStep>> handle_digit(String digit);
    TypedArray<Ref<LocationDialogueStep>> _rules_steps(bool with_intro);
    TypedArray<Ref<LocationDialogueStep>> _play_offer_steps(Int leading_blanks = 2);
    TypedArray<Ref<LocationDialogueStep>> _bet_prompt_steps();
    Ref<LocationDialogueStep> _bet_input_line();
    TypedArray<Ref<LocationDialogueStep>> _begin_round_steps();
    TypedArray<Ref<LocationDialogueStep>> _player_draws_steps();
    TypedArray<Ref<LocationDialogueStep>> _after_player_cards_steps();
    TypedArray<Ref<LocationDialogueStep>> _dealer_turn_steps();
    TypedArray<Ref<LocationDialogueStep>> _resolve_steps(Int outcome);
    void pay_out();
    TypedArray<Ref<LocationDialogueStep>> _deal_steps(Int side);
    TypedArray<Ref<LocationDialogueStep>> _score_steps(Int side);
    TypedArray<Ref<LocationDialogueStep>> _farewell_steps();
    TypedArray<Ref<LocationDialogueStep>> _speech_steps(Array lines);
    TypedArray<Ref<LocationDialogueStep>> _amount_lines(Array lines, Int amount, Int role);
    Ref<LocationDialogueStep> _ask();
    Ref<LocationDialogueStep> _player_line_step(Int column, String text, Int role, bool fresh);
    Ref<LocationDialogueStep> _status_line_step(Int column, String text, Int role, bool fresh);
    Ref<LocationDialogueStep> _line_step(Int line_index, String text, Int role, bool is_player_line);
    Ref<LocationDialogueStep> _table_step(Dictionary command);
    Ref<CharacterData> _character();
    Int _gold();
    Ref<GameStateData> _game_state();
};

}  // namespace ddd
