// Uebersetzt aus scripts/locations/cerfax_conversation.gd
#pragma once

#include "engine/engine.h"
#include "game/locations/cerfax_dialogue_data.h"

namespace ddd {

class CerfaxDialogueData;
class GameStateData;
class LocationDialogueStep;

class CerfaxConversation : public RefCounted {
    DDD_CLASS(CerfaxConversation, RefCounted)
public:
    // Die Bildschirmeffekte der Druidenhuette laufen als `Kind.EFFECT` ueber
    // den gemeinsamen Renderer; `text` nennt den Effekt, den der Controller
    // ausfuehrt (Z. 510-516 Heilungsblitz, Z. 1004-1006 Magie-Empfaenglichkeit).
    inline static const String EFFECT_HEAL = "heal"_s;
    inline static const String EFFECT_MAGIC = "magic"_s;
    // Original: leere Eingabe + Enter entspricht dem Schluesselwort "WIED"
    // (ddd.twnb.prg Zeile 910).
    inline static const String EMPTY_INPUT_KEYWORD = "WIED"_s;
    // Platzhalter fuer die Stufe in den Magie-Empfaenglichkeits-Zeilen.
    inline static const String LEVEL_PLACEHOLDER = "{level}"_s;
    // Kopfzeile jeder Antwort (ddd.twnb.prg Zeile 950).
    inline static const String SPEAKER_HEADER = "DER DRUIDE SAGT:"_s;
    // Original-Anfuehrungszeichen. Das Original druckt PETSCII '%'
    // (Zeichensatzindex 37); dessen Bitmap ist in ddd.chrb.prg identisch mit
    // Index 34 ('"'), weshalb hier das gewoehnliche Anfuehrungszeichen
    // denselben Glyphen liefert (siehe docs/druid_cottage_dialogue_analysis.md).
    inline static const String QUOTE_GLYPH = "\""_s;

    // Fuehrt eine einzelne Gespraechssitzung mit Cerfax nach dem originalen
    // 4-Buchstaben-Schluesselwortsystem (ddd.twnb.prg Zeilen 400-534 und
    // 620-628, siehe docs/druid_cottage_dialogue_analysis.md).
    //
    // Rueckgabewert jeder Eingabemethode ist eine Folge von
    // `LocationDialogueStep`s -- die 1:1-Abbildung der Original-Ausgabefolge aus
    // `SYS5681`/farbigem `PRINT`/`GOSUB960`-Wartepunkten. Diese Klasse kennt
    // selbst keine Farben, Pixel oder Tasten; sie beschreibt nur, WAS in welcher
    // Reihenfolge und Rolle ausgegeben wird (Darstellung: DruidCottageController).
    //
    // Der Fuenf-Prozent-Gespraechsabbruch (`ddd.twnb.prg` Z. 410,
    // `IFRND(TI)<.05THENPRINT" {HOME}":GOTO451`) ist gebaut -- siehe
    // _process_keyword() weiter unten. Der Wert steht als `abort_chance` in
    // data/locations/cerfax_dialogue.json, damit Tests ihn abschalten koennen.
    //
    // KORRIGIERT 2026-08-21 (Abweichung Nr. 123): hier stand "ist hier nicht
    // umgesetzt" -- ein Negativbefund, dem der Code 150 Zeilen weiter unten in
    // DERSELBEN Datei widerspricht.

    Signal heal_triggered{this, "heal_triggered"_s};
    // Wird ausgeloest, sobald Cerfax das Astralmaximum angehoben hat
    // (ddd.twnb.prg Z. 1000-1006); Parameter ist das neue Maximum.
    Signal magic_receptivity_raised{this, "magic_receptivity_raised"_s};  // new_maximum

    bool is_active = false;
    bool is_awaiting_yes_no = false;
    String input_buffer;
    Ref<CerfaxDialogueData> _dialogue;
    Ref<GameStateData> _game_state;
    Ref<CerfaxDialogueData::Topic> _pending_topic;
    Ref<RandomNumberGenerator> _rng;

    void _init(Ref<CerfaxDialogueData> dialogue, Ref<GameStateData> game_state, Ref<RandomNumberGenerator> rng = nullptr);
    TypedArray<Ref<LocationDialogueStep>> start();
    TypedArray<Ref<LocationDialogueStep>> handle_letter(String letter);
    void handle_backspace();
    TypedArray<Ref<LocationDialogueStep>> handle_enter();
    TypedArray<Ref<LocationDialogueStep>> handle_yes_no(bool answer);
    TypedArray<Ref<LocationDialogueStep>> _process_keyword(String keyword);
    TypedArray<Ref<LocationDialogueStep>> _magic_receptivity_steps();
    static TypedArray<Ref<LocationDialogueStep>> build_cat_steps(Ref<CerfaxDialogueData> dialogue, Ref<RandomNumberGenerator> rng);
    TypedArray<Ref<LocationDialogueStep>> _speech_steps(TypedArray<PackedStringArray> pages);
    TypedArray<Ref<LocationDialogueStep>> _answer_steps(TypedArray<PackedStringArray> pages);
    TypedArray<Ref<LocationDialogueStep>> _page_steps(TypedArray<PackedStringArray> pages, String first_line_prefix);
    TypedArray<Ref<LocationDialogueStep>> _closing_steps(bool with_heal_effect);
};

}  // namespace ddd
