// Uebersetzt aus scripts/locations/skull_keep_crystal_conversation.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class LocationDialogueStep;

// Die Kristall-Raetselsequenz der Schaedelfeste -- der eigentliche
// Spielabschluss (ddd.twnq.prg Z. 2000-2454, siehe
// docs/skull_keep_analysis.md Abschnitt 5).
//
// Rueckgabewert jeder Eingabemethode ist eine Folge von
// `LocationDialogueStep`, wie bei allen anderen Ortsgespraechen. Neu ist
// der Schritt-Typ `TEXT_INPUT`: das Original fragt hier kein
// Vierbuchstaben-Schluesselwort ab, sondern laesst den Spieler frei
// schreiben (bis 12 Zeichen, A-UE, DEL korrigiert, RETURN bestaetigt).
//
// Ablauf:
//
//     B + "KRIS"/"SPLI"  (Z. 2000-2050)
//       -> Splitter im Besitz?        Z. 2100
//       -> grobe Naehe 14<X<19, Y<7   Z. 2110
//       -> exaktes Feld (18|4)        Z. 2120
//       -> "WAS RUFST DU, WÄHREND DU DEN KRISTALL HEILST?"  Z. 2138-2140
//            "HINFORT" -> Sieg           (Z. 2321 -> 5000)
//            "TROFNIH" -> Spielende      (Z. 2320 -> 2400)
//            sonst     -> folgenlos      (Z. 2322-2339), beliebig wiederholbar
//
// Es gibt keinen Versuchszaehler: ein falsches Wort kostet nichts.
class SkullKeepCrystalConversation : public RefCounted {
    DDD_CLASS(SkullKeepCrystalConversation, RefCounted)
public:
    // Z. 2040/2050.
    static const Dictionary& ITEM_KEYWORDS();
    // Abweichung Nr. 283 -- die Farbe gehoert an den ABSCHNITT, nicht an eine
    // Sprecherrolle. `twnq` faehrt im Kristallblock SECHS Farben, und vier
    // davon stehen in vier aufeinanderfolgenden Meldungen desselben Erzaehlers
    // (Z. 2102/2112/2122/2130). Jede Zeilenliste traegt deshalb das
    // Steuerbyte ihrer Originalzeile daneben; `LocationDialogueStep`
    // uebersetzt es (siehe dessen `color_index`).
    //
    // Wo hier kein Byte steht, steht auch im Original keins -- die Farbe gilt
    // bis zur naechsten, die Folgezeilen erben sie
    // ([[reference_a_petscii_colour_lasts_until_the_next_one]]).

    // Z. 2060 `PRINT"{96}DAS HAT HIER"`.
    static const TypedArray<String>& NO_SENSE_LINES();
    static constexpr Int NO_SENSE_COLOR = 0x96;
    // Der Splitter aus data/quests/quest_items.json (Original-Flag 49351).
    inline static const String SHARD_ITEM_ID = "crystal_shard"_s;
    // Z. 2110/2120: erst die grobe Naehe, dann das exakte Feld.
    static constexpr Int NEAR_X_MIN = 15;
    static constexpr Int NEAR_X_MAX = 18;
    static constexpr Int NEAR_Y_MAX = 6;
    static constexpr Vector2i CRYSTAL_POSITION = Vector2i(18, 4);
    // Z. 2102 `{9C}` violett / 2112-2114 `{96}` hellrot / 2122-2124 `{9A}`
    // hellblau. **Drei Absagen desselben Erzaehlers in drei Farben** -- der
    // Beleg dafuer, dass eine Rolle hier nicht das richtige Werkzeug ist. Bis
    // zum 2026-09-08 waren alle drei hellrot (`Role.ALERT`).
    static const TypedArray<String>& NO_SHARD_LINES();
    static constexpr Int NO_SHARD_COLOR = 0x9C;
    static const TypedArray<String>& TOO_FAR_LINES();
    static constexpr Int TOO_FAR_COLOR = 0x96;
    static const TypedArray<String>& WRONG_CELL_LINES();
    static constexpr Int WRONG_CELL_COLOR = 0x9A;
    // Z. 2130 `{9F}` cyan -- und Z. 2132-2140 tragen kein Byte mehr, erben es
    // also mitsamt der Frage. Der Port hatte hier Hellgruen (`Role.SPEECH`);
    // das ist die eine Stelle, die Nr. 283 gemessen hatte.
    static const TypedArray<String>& RAISE_SHARD_LINES();
    static const TypedArray<String>& QUESTION_LINES();
    static constexpr Int RAISE_SHARD_COLOR = 0x9F;
    // Z. 2300-2316: die Antwort wird zwischen zwei Textbloecken wiederholt.
    // `{9F}` cyan ab Z. 2300, unterbrochen nur vom gelben Ausruf (Z. 2314
    // `PRINT"{9E}%"A$"!%"`), danach setzt dieselbe Zeile mit `{9F}` fort.
    static const TypedArray<String>& SHOUT_INTRO_LINES();
    static const TypedArray<String>& SHOUT_LOOK_LINES();
    static const TypedArray<String>& SHOUT_DROP_LINES();
    static constexpr Int SHOUT_COLOR = 0x9F;
    // Z. 2314: der eigene Ruf, gelb.
    static constexpr Int SHOUT_ECHO_COLOR = 0x9E;
    // Z. 2322-2339: falsches Wort, keine Wirkung. `{99}` hellgruen ab Z. 2322,
    // die Fortsetzung ab Z. 2332 erbt sie.
    static const TypedArray<String>& FAILURE_LINES();
    static constexpr Int FAILURE_COLOR = 0x99;
    static const TypedArray<String>& FAILURE_TAIL_LINES();
    // Z. 2320-2321.
    inline static const String VICTORY_WORD = "HINFORT"_s;
    inline static const String DOOM_WORD = "TROFNIH"_s;
    // Die zwei Klaenge des Raetsels, als `Kind.EFFECT` angemeldet -- die Klasse
    // kennt selbst kein Audio, der Controller setzt die Kennung um.
    //
    // Beide stehen MITTEN im Text und nicht an seinem Ende:
    //
    //   2322 PRINT"DER SPLITTER" / "SCHLÄGT MIT"
    //   2324 SYS6041:...:POKES+4,17:SYS5681:PRINT"EINEM SINGENDEN"
    //
    // Der Funke klingt also zwischen der zweiten und der dritten Zeile. Der
    // Fluch (Z. 2401-2404) klingt umgekehrt ganz am Anfang, direkt hinter
    // `HP=0` (Z. 2400) und lange vor "WAS HAST DU GETAN?" (Z. 2428).
    inline static const String EFFECT_WRONG_WORD = "crystal_wrong_word"_s;
    inline static const String EFFECT_CURSE_KILLS = "crystal_curse_kills"_s;
    // Nach welcher Zeile von FAILURE_LINES der Funke klingt (Z. 2322 druckt die
    // ersten beiden, Z. 2324 gatet und druckt dann die dritte).
    static constexpr Int WRONG_WORD_EFFECT_AFTER_LINE = 2;
    // Z. 2428-2453: der Name des Boesen setzt die ganze Macht frei. `{9E}`
    // gelb ab Z. 2428; die zwei Fortsetzungen hinter den Wartepunkten
    // (Z. 2440/2446) tragen kein eigenes Byte und erben sie.
    static constexpr Int DOOM_COLOR = 0x9E;
    static const TypedArray<String>& DOOM_LINES();
    static const TypedArray<String>& DOOM_TAIL_LINES();
    static const TypedArray<String>& DOOM_DEATH_LINES();
    // Die beiden Teile der Z.-2000-Zeile: weisses Aktionswort, gelbe
    // Aufforderung. Das Leerzeichen hinter `BENUTZE` steht im Original.
    inline static const String USE_HEADER = "BENUTZE "_s;
    inline static const String USE_PROMPT = "- WAS?"_s;
    // Z. 2020/2030: vier Buchstaben, dann wird ausgewertet.
    static constexpr Int USE_WORD_LENGTH = 4;
    // `AWAITING_ITEM` -- Z. 2000, die Vierbuchstabenabfrage von Taste B.
    // `AWAITING_SHOUT` -- Z. 2200, die freie Texteingabe.
    struct Mode {
        static constexpr Int AWAITING_ITEM = 0;
        static constexpr Int AWAITING_SHOUT = 1;
        static constexpr Int CLOSED = 2;
    };
    // Wie das Gespraech geendet hat -- der Controller entscheidet daraus, ob
    // der Abspann oder der Spieltod folgt.
    struct Outcome {
        static constexpr Int NONE = 0;
        static constexpr Int VICTORY = 1;
        static constexpr Int DOOM = 2;
    };
    // **Abweichung Nr. 332: Z. 990 hat kein `RETURN`** und faellt in Z. 999
    // (`SYS5681:SYS5681:RETURN`) durch -- nach der Taste schiebt das Fenster
    // zweimal, am Original gemessen (Haltepunkt auf den Cursor, Treffer in
    // Z. 999). Nr. 277 hatte Z. 990 als abgeschlossene Routine gelesen.
    //
    // Druckt das Original gleich danach (`GOSUB990:PRINT`), schreibt es in die
    // zweite dieser Zeilen: EINE Leerzeile. Geht es mit `SYS5681` weiter --
    // zurueck in die Bewegungsschleife (Z. 105), in den Abspann (Z. 5010) oder
    // in den Tod (Z. 13002) --, bleiben beide stehen.
    static constexpr Int WAIT_POINT_SCROLLS = 2;

    bool is_active = false;
    Int mode = Mode::AWAITING_ITEM;
    String input_buffer;
    String shout_buffer;
    Int outcome = Outcome::NONE;
    Vector2i _player_position = Vector2i::ZERO;
    bool _has_shard = false;

    void _init(Vector2i player_position = Vector2i::ZERO, bool has_shard = false);
    TypedArray<Ref<LocationDialogueStep>> start();
    TypedArray<Ref<LocationDialogueStep>> handle_letter(String letter);
    TypedArray<Ref<LocationDialogueStep>> handle_shout_letter(String letter);
    void handle_shout_backspace();
    TypedArray<Ref<LocationDialogueStep>> handle_shout_enter();
    TypedArray<Ref<LocationDialogueStep>> _process_item_keyword(String keyword);
    Ref<LocationDialogueStep> _corner_wait_step();
    TypedArray<Ref<LocationDialogueStep>> _wait_point_steps(bool print_follows);
    TypedArray<Ref<LocationDialogueStep>> _resolve_shout(String word);
    TypedArray<Ref<LocationDialogueStep>> _coloured_block(Array lines, Int petscii_code);
    TypedArray<Ref<LocationDialogueStep>> _end_steps();
};

}  // namespace ddd
