// Uebersetzt aus scripts/locations/cerfax_dialogue_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Datenmodell fuer Cerfax' Schluesselwort-Dialogsystem. Originalquelle:
// ddd.twnb.prg Zeilen 400-534 und 620-628 (siehe
// docs/druid_cottage_dialogue_analysis.md und
// docs/location_entry_analysis.md Abschnitt 9.9). Reine Datenklasse ohne
// Gespraechsablauflogik -- die gehoert in CerfaxConversation.
//
// Alle Antworttexte liegen als **Seiten aus Original-PRINT-Zeilen** vor
// (`Array` von `PackedStringArray`): eine Seite entspricht dem Text zwischen
// zwei `GOSUB960`-Wartepunkten des Originals, eine Zeile einem einzelnen
// `PRINT` im 16 Zeichen breiten Textfenster. Diese Vorbrechung stammt aus
// dem Original selbst (inklusive dessen handgesetzter Trennstriche wie
// "NATURVER-/BUNDEN") und darf nicht durch einen eigenen Umbruch ersetzt
// werden -- der Zeilenumbruch des Textfensters ist rein zeichenbasiert und
// wuerde mitten in Woertern trennen.
// Ein Dialogthema: 4-Buchstaben-Schluesselwort -> Antwortseiten, optional
// mit einer Ja/Nein-Verzweigung.
// Ergaenzung, die das Original hinter das getippte Schluesselwort
// schreibt ("DRUI" + "DE"), siehe ddd.twnb.prg Z. 413-427.
// Alle Zeilen einer Antwort als Fliesstext -- nur fuer Tests und
// Fehlermeldungen gedacht, nie fuer die Darstellung.
class CerfaxDialogueData : public RefCounted {
    DDD_CLASS(CerfaxDialogueData, RefCounted)
public:
    class Topic : public RefCounted {
        DDD_CLASS(CerfaxDialogueData::Topic, RefCounted)
    public:
        String keyword;
        String echo;
        TypedArray<PackedStringArray> pages;
        bool has_yes_no = false;
        TypedArray<PackedStringArray> yes_pages;
        TypedArray<PackedStringArray> no_pages;
        bool triggers_heal = false;
        bool no_triggers_heal = false;
        bool ends_conversation = false;

        String joined_text();
    };

    PackedStringArray greeting_lines;
    String default_echo;
    TypedArray<PackedStringArray> default_pages;
    String quick_answer_keyword;
    double quick_answer_chance = 0.0;
    String insult_echo;
    TypedArray<PackedStringArray> insult_pages;
    TypedArray<String> insult_keywords;
    String insult_suffix_match;
    // Original ddd.twnb.prg Z. 270: Ansprache ins Leere (kein NPC-Tile).
    String no_answer_message;
    // Original ddd.twnb.prg Z. 410 (`IFRND(TI)<.05THENPRINT" ":GOTO451`): nach
    // jedem eingegebenen Schluesselwort bricht der Druide das Gespraech mit 5 %
    // Wahrscheinlichkeit einfach ab -- das getippte Wort wird verworfen und die
    // Abschiedsantwort (dasselbe Ziel wie "WIED") ausgegeben. Dieselbe Zeile
    // steht wortgleich in allen Stadt-/Schlosstreibern (dort Z. 400).
    double abort_chance = 0.0;
    String abort_echo;
    // Original ddd.twnb.prg Z. 401/1000-1006: Cerfax erhoeht die maximalen
    // Astralpunkte auf `Stufe * per_level - offset`, sobald dieser Wert ueber dem
    // aktuellen Maximum liegt. `{level}` in den Zeilen wird durch die Stufe
    // ersetzt.
    Int magic_receptivity_per_level = 0;
    Int magic_receptivity_offset = 0;
    TypedArray<PackedStringArray> magic_receptivity_pages;
    // Original ddd.twnb.prg Z. 280-294: die Katzen sind ebenfalls ansprechbar und
    // antworten mit einem von vier zufaelligen Lauten.
    PackedStringArray cat_greeting_lines;
    String cat_speaker_header;
    PackedStringArray cat_sounds;
    Dictionary _topics;

    Int magic_receptivity_for_level(Int level);
    void add_topic(Ref<CerfaxDialogueData::Topic> topic);
    Ref<CerfaxDialogueData::Topic> get_topic(String keyword);
    bool has_topic(String keyword);
    Int topic_count();
    bool is_insult(String keyword);
};

}  // namespace ddd
