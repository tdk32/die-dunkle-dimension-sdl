// Uebersetzt aus scripts/kings/king_conversation.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class GameStateData;
class KeywordInteractionService;
class KingConversationState;
class KingData;
class KingLevelUpRequest;
class LocationDialogueStep;

// Fuehrt das Gespraech mit Casiodorus Rex (H=12, ddd.twnc.prg Z. 289/297,
// 810/830/849/869/890, 1110-1130, 1200-1223, 2000-2030).
//
// Rueckgabewert jeder Eingabemethode ist eine Folge von
// `LocationDialogueStep` -- die 1:1-Abbildung der Original-Ausgabefolge.
// Alle Texte stehen deshalb als **Original-PRINT-Zeilen** (max. 16
// Zeichen), nicht als Fliesstext. Siehe
// docs/city_dialogue_text_window_plan.md.
//
// Besonderheit gegenueber allen anderen Stadt-NPCs: Z. 297 springt fuer
// `H=12` sofort nach 1200 -- der Koenig begruesst, prueft die
// Drachenklauen-Belohnung und den Stufenaufstieg **ungefragt**, noch bevor
// die Schluesselwortabfrage kommt.
//
// Die Texte von `TOCH`/`ABKO`/`MUBR` stammen aus `data/quests/` und laufen
// ueber KeywordInteractionService; sie werden hier als Redezeilen
// durchgereicht (siehe docs/city_dialogue_text_window_plan.md Abschnitt 5,
// Schritt 7).
class KingConversation : public RefCounted {
    DDD_CLASS(KingConversation, RefCounted)
public:
    inline static const String FAREWELL_KEYWORD = "WIED"_s;
    // Wortergaenzungen (Z. 413/414/420/421/1110/1111/1113/1115/2000).
    static const Dictionary& ECHOES();
    inline static const String DEFAULT_ECHO = " "_s;
    inline static const String NO_ANSWER_LINE = "KEINE ANTWORT!"_s;
    // Z. 280 + 289 + 297.
    static const TypedArray<String>& GREETING_LINES();
    // Z. 800 + 810.
    static const TypedArray<String>& SPEAKER_HEADER_LINES();
    // Z. 897-898.
    static const TypedArray<String>& CLOSING_LINES();
    // Z. 1200-1204. Z. 1201/1202 haengen die Anrede an dieselbe Zeile an.
    static const TypedArray<String>& WELCOME_LINES();
    inline static const String WELCOME_LINE_FEMALE = "MEINE KRIEGERIN."_s;
    // Z. 1220-1221 / 1222-1223.
    // `twnc` Z. 1221. Die G64 schreibt "DAS UNS BE-" -- die
    // Referenzauflage hat dort ein Relativpronomen mit zwei S, und das ist
    // schlicht ein Rechtschreibfehler (Projektregel 2026-08-23: bei Zweifel
    // gilt die G64, siehe AGENTS.md).
    static const TypedArray<String>& MAX_LEVEL_LINES();
    static const TypedArray<String>& NOT_ENOUGH_EXPERIENCE_LINES();
    // Z. 1210: `PRINTR$(SU);` und `PRINT"MEINER ARMEE.%"` stehen auf zwei
    // Zeilen -- ProgressionService liefert sie als eine.
    inline static const String ARMY_SUFFIX = " MEINER ARMEE."_s;
    inline static const String ARMY_LINE = "MEINER ARMEE."_s;
    // Z. 820 + 830.
    inline static const String NAME_INTRO_LINE = "ICH BIN "_s;
    // Z. 849-850.
    static const TypedArray<String>& HEALTH_LINES();
    // Z. 869.
    static const TypedArray<String>& PROFESSION_LINES();
    // Z. 890.
    static const TypedArray<String>& FAREWELL_LINES();
    // Z. 1110 / 1111-1112.
    static const TypedArray<String>& REIGN_LINES();
    static const TypedArray<String>& LAND_LINES();
    // Z. 2001-2002 / 2004-2006 / 2008-2012.
    static const TypedArray<String>& MUBRAK_QUESTION_LINES();
    static const TypedArray<String>& MUBRAK_DECLINE_LINES();
    static const TypedArray<String>& MUBRAK_ASK_COORDINATES_LINES();
    // Z. 2012: die gelbe Eingabemaske, in die der Spieler vier Buchstaben
    // setzt.
    // `&` ist im Zeichensatz des Spiels das Gradzeichen; die Schrift des Ports
    // fuehrt es nur als `°` und zeigte sonst ein Fragezeichen (Nr. 472).
    inline static const String MUBRAK_COORDINATE_MASK = "( ° '/ ° ')"_s;
    // Z. 440-441.
    static const TypedArray<String>& DEFAULT_LINES();
    // Der Klang- und Blitzeffekt des Stufenaufstiegs (`twnc` Z. 1211 -> 1034).
    inline static const String EFFECT_LEVEL_UP = "king_level_up"_s;
    // Z. 2900-2910: vier Buchstaben A-P, ohne Ruecktaste-Sonderbehandlung.
    // Z. 2910/2920 -- die Koordinateneingabe (Abweichung Nr. 150):
    //
    //     2900 PRINT"{C7}{9D}";
    //     2910 GETU$:IFU$<"A"ORU$>"P"GOTO2910
    //     2920 PRINTU$"{1D}";:N$=N$+U$:RETURN
    //
    // Drei Eigenschaften, die der Port bis zum 2026-08-21 alle drei verfehlte:
    //
    // 1. **Der Buchstabe erscheint.** Z. 2920 druckt ihn in die Maske
    //    `( & '/ & ')` und rueckt mit `{1D}` (CRSR RIGHT) weiter. Der Port
    //    sammelte still in `coordinate_buffer` -- der Spieler tippte vier
    //    Buchstaben blind.
    // 2. **Nur `A` bis `P`.** Z. 2910 springt bei allem anderen auf sich
    //    selbst zurueck: die Taste wird verworfen, der Zaehler laeuft nicht
    //    weiter. Das Kartengitter hat 16 Spalten und 16 Reihen, mehr als `P`
    //    gibt es nicht. Der Port nahm jeden Buchstaben von A bis Z.
    // 3. **Keine Ruecktaste.** Z. 2910 kennt keinen `CHR$(20)`-Zweig, anders
    //    als die Schluesselworteingabe in Z. 912. Wer sich vertippt, hat sich
    //    vertippt.
    inline static const String COORDINATE_LAST_LETTER = "P"_s;
    // Die vier Luecken in MUBRAK_COORDINATE_MASK. Z. 2012 geht zehn Stellen
    // zurueck, Z. 2920 rueckt nach jedem Buchstaben eine weiter, Z. 2014 nach
    // dem zweiten noch eine.
    static const TypedArray<Int>& COORDINATE_COLUMNS();

    bool is_active = false;
    String input_buffer;
    Ref<KingConversationState> state;
    Ref<KingData> _king;
    Ref<CharacterData> _character;
    Ref<KingLevelUpRequest> _request;
    Ref<RandomNumberGenerator> _rng;
    Ref<GameStateData> _game_state;
    Ref<KeywordInteractionService> _keyword_service;

    KingConversation();
    void _init(
        Ref<KingData> king = nullptr, Ref<CharacterData> character = nullptr, Ref<RandomNumberGenerator> rng = nullptr,
        Ref<GameStateData> game_state = nullptr);
    TypedArray<Ref<LocationDialogueStep>> start();
    TypedArray<Ref<LocationDialogueStep>> handle_letter(String letter);
    void handle_backspace();
    TypedArray<Ref<LocationDialogueStep>> handle_enter();
    bool can_say_farewell();
    TypedArray<Ref<LocationDialogueStep>> abort_farewell();
    TypedArray<Ref<LocationDialogueStep>> abort();
    TypedArray<Ref<LocationDialogueStep>> handle_yes_no(bool answer);
    TypedArray<Ref<LocationDialogueStep>> _level_up_steps();
    Array _split_rank_line(Array messages);
    TypedArray<Ref<LocationDialogueStep>> _process_keyword(String keyword);
    TypedArray<Ref<LocationDialogueStep>> _keyword_service_steps();
    TypedArray<Ref<LocationDialogueStep>> _begin_mubrak_keyword();
    TypedArray<Ref<LocationDialogueStep>> _handle_coordinate_letter(String letter);
    Ref<LocationDialogueStep> _coordinate_mask_step(bool new_line);
    TypedArray<Ref<LocationDialogueStep>> _submit_mubrak_coordinates();
    Ref<RefCounted> _build_keyword_request(String keyword, String followup);
    Array _flavor_lines(String keyword);
    TypedArray<Ref<LocationDialogueStep>> _farewell_steps();
    TypedArray<Ref<LocationDialogueStep>> _speech_steps(
        Array lines, bool closes_quote = true, TypedArray<Int> page_breaks = TypedArray<Int>());
    TypedArray<Ref<LocationDialogueStep>> _answer_steps(
        Array lines, bool closes_quote = true, TypedArray<Int> page_breaks = TypedArray<Int>());
    TypedArray<Ref<LocationDialogueStep>> _with_page_breaks(TypedArray<Ref<LocationDialogueStep>> quoted, TypedArray<Int> page_breaks);
    TypedArray<Ref<LocationDialogueStep>> _reward_steps(TypedArray<String> lines);
    TypedArray<Ref<LocationDialogueStep>> _quoted_lines(Array lines, bool opens_quote, bool closes_quote);
    TypedArray<Ref<LocationDialogueStep>> _closing_steps();
    String _fallback_location_id();
    String _fallback_npc_id();
    TypedArray<String> _fallback_lines(String keyword);
    String _fallback_echo(String keyword);
};

}  // namespace ddd
