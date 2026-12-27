// Uebersetzt aus scripts/fire_castle/fire_castle_conversation.gd
#pragma once

#include "engine/engine.h"
#include "game/fire_castle/fire_castle_dialogue_data.h"

namespace ddd {

class FireCastleDialogueData;
class GameStateData;
class LocationDialogueStep;

// Fuehrt eine einzelne Gespraechssitzung in Burg Fulgar (ddd.twno.prg
// Z. 297, 400-449, 800-999, 1000-1128, 2000-2434).
//
// Rueckgabewert jeder Eingabemethode ist eine Folge von
// `LocationDialogueStep`s -- die 1:1-Abbildung der Original-Ausgabefolge
// aus `SYS5681`, farbigem `PRINT`, `GOSUB960`-Wartepunkten und
// `GOSUB970`-Abfragen. Diese Klasse kennt selbst keine Farben, Pixel oder
// Tasten; sie beschreibt nur, WAS in welcher Reihenfolge und Rolle
// ausgegeben wird (Darstellung: FireCastleController).
//
// Zwei Gespraechsarten, so getrennt wie im Original:
// - **Diener** (Wache, F'GOR, N'LAR): 4-Buchstaben-Schluesselwortsystem mit
//   50 %-Selbstvorstellung zu Beginn (Z. 298) und 5 % Abbruchchance je
//   Eingabe (Z. 400).
// - **FULGAR** (Z. 297 `IFH=5GOTO2000`): erreicht die Schluesselwortabfrage
//   NIE. Sein Auftritt ist eine lineare, verzweigte Szene, die immer im
//   Abschied endet.
class FireCastleConversation : public RefCounted {
    DDD_CLASS(FireCastleConversation, RefCounted)
public:
    // Original Z. 910: leere Eingabe + Enter entspricht dem Schluesselwort
    // "WIED".
    inline static const String EMPTY_INPUT_KEYWORD = "WIED"_s;
    // Original-Anfuehrungszeichen. Das Original druckt PETSCII '%'; dessen
    // Bitmap ist in ddd.chro.prg identisch mit der des Anfuehrungszeichens
    // (byteweise geprueft), weshalb hier das gewoehnliche `"` denselben Glyphen
    // liefert -- dieselbe Entscheidung wie in CerfaxConversation.
    static const String& QUOTE_GLYPH();
    // Z. 2238: `Z=-500:GOSUB9004` -- exakt 500 Goldstuecke, nie mehr.
    static constexpr Int GOLD_REWARD = 500;
    // Uebergang zwischen zwei FULGAR-Szenen. Das Original kennt genau drei:
    // direkt an die Begruessung anschliessend (Z. 2004 -> 2010, ohne Trenner),
    // nach einer J/N-Antwort (`GOSUB999`, eine Leerzeile) und ueber einen
    // Seitenumbruch (`GOSUB960` am Anfang von Z. 2100/2208).
    struct SceneTransition {
        static constexpr Int NONE = 0;
        static constexpr Int AFTER_ANSWER = 1;
        static constexpr Int PAGE_BREAK = 2;
    };

    // Wird ausgeloest, wenn eine Szene den Charakterzustand veraendert hat
    // (Feuerring oder Gold) -- der Controller emittiert daraufhin
    // `character_updated`.
    Signal character_state_changed{this, "character_state_changed"_s};

    bool is_active = false;
    bool is_awaiting_yes_no = false;
    String input_buffer;
    String role;
    // Nur fuer Tests/Debug: die zuletzt betretene FULGAR-Szene.
    String current_scene_id;
    Ref<FireCastleDialogueData> _dialogue;
    Ref<GameStateData> _game_state;
    Dictionary _conditions;
    Ref<RandomNumberGenerator> _rng;
    Ref<FireCastleDialogueData::Topic> _pending_topic;
    Ref<FireCastleDialogueData::Scene> _pending_scene;

    void _init(
        Ref<FireCastleDialogueData> dialogue, String npc_role, Ref<GameStateData> game_state, Dictionary conditions = Dictionary(),
        Ref<RandomNumberGenerator> rng = nullptr);
    TypedArray<Ref<LocationDialogueStep>> start();
    TypedArray<Ref<LocationDialogueStep>> handle_letter(String letter);
    void handle_backspace();
    TypedArray<Ref<LocationDialogueStep>> handle_enter();
    TypedArray<Ref<LocationDialogueStep>> handle_yes_no(bool answer);
    TypedArray<Ref<LocationDialogueStep>> _process_keyword(String keyword);
    TypedArray<Ref<LocationDialogueStep>> _start_fulgar();
    TypedArray<PackedStringArray> _fulgar_greeting_pages();
    String _fulgar_entry_scene_id();
    TypedArray<Ref<LocationDialogueStep>> _enter_scene(String scene_id, Int transition);
    void _apply_effects(Ref<FireCastleDialogueData::Scene> scene);
    TypedArray<Ref<LocationDialogueStep>> _speaker_header_steps();
    TypedArray<Ref<LocationDialogueStep>> _speech_steps(TypedArray<PackedStringArray> pages);
    TypedArray<Ref<LocationDialogueStep>> _answer_steps(TypedArray<PackedStringArray> pages);
    TypedArray<Ref<LocationDialogueStep>> _page_steps(
        TypedArray<PackedStringArray> pages, String first_line_prefix, bool leading_wait, Int line_role,
        Dictionary page_break_blank_lines = Dictionary());
    TypedArray<Ref<LocationDialogueStep>> _closing_steps();
};

}  // namespace ddd
