// Uebersetzt aus scripts/fire_castle/fire_castle_dialogue_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Datenmodell der Gespraeche in Burg Fulgar (ddd.twno.prg Z. 280-297,
// 400-449, 800-999, 1000-1128, 2000-2434). Reine Datenklasse ohne
// Ablauflogik -- die gehoert in FireCastleConversation.
//
// Zwei getrennte Teile, weil das Original sie getrennt behandelt:
// - `topics`: das 4-Buchstaben-Schluesselwortsystem der drei ansprechbaren
//   Diener (Wache, Burgverwalter F'GOR, Stallknecht N'LAR).
// - `fulgar_scenes`: FULGAR selbst erreicht die Schluesselwortabfrage NIE
//   (Z. 297 `IFH=5GOTO2000`); sein Auftritt ist eine lineare, verzweigte
//   Szene, die immer im Abschied endet.
//
// Alle Texte liegen als **Seiten aus Original-PRINT-Zeilen** vor: eine Seite
// entspricht dem Text zwischen zwei `GOSUB960`-Wartepunkten, eine Zeile einem
// einzelnen `PRINT` im 16 Zeichen breiten Textfenster. Diese Vorbrechung
// stammt aus dem Original selbst und darf nicht durch einen eigenen Umbruch
// ersetzt werden -- der Umbruch des Textfensters ist rein zeichenbasiert.
class FireCastleDialogueData : public RefCounted {
    DDD_CLASS(FireCastleDialogueData, RefCounted)
public:
    inline static const String ROLE_GUARD = "guard"_s;
    inline static const String ROLE_CASTELLAN = "castellan"_s;
    inline static const String ROLE_STABLE_HAND = "stable_hand"_s;
    inline static const String ROLE_FIRE_DEMON = "fire_demon"_s;
    // Bedingungen aus Z. 405 (`PEEK(49359)=.`) und Z. 408 (`PEEK(7153)=18`).
    inline static const String REQUIRES_KROLOC_ALIVE = "kroloc_alive"_s;
    inline static const String REQUIRES_FIRE_LIZARD = "fire_lizard_present"_s;
    // Zustandsaenderungen aus Z. 2222 (`POKE49348,1`) und Z. 2238
    // (`Z=-500:GOSUB9004`).
    inline static const String EFFECT_GRANT_FIRE_RING = "grant_fire_ring"_s;
    inline static const String EFFECT_GRANT_500_GOLD = "grant_500_gold"_s;
    // Weltflagge des Feuerrings (`$C0C4` = 49348). Liegt hier statt im
    // Controller, damit FireCastleConversation nicht von der Darstellungsschicht
    // abhaengt.
    inline static const String FIRE_RING_FLAG = "original_49348_feuerring_obtained"_s;

    class Topic : public RefCounted {
        DDD_CLASS(FireCastleDialogueData::Topic, RefCounted)
    public:
        String id;
        String keyword;
        String echo;
        PackedStringArray roles;
        String requires_;
        TypedArray<PackedStringArray> pages;
        bool has_yes_no = false;
        TypedArray<PackedStringArray> yes_pages;
        TypedArray<PackedStringArray> no_pages;
        bool ends_conversation = false;

        bool matches_role(String role);
    };

    class Scene : public RefCounted {
        DDD_CLASS(FireCastleDialogueData::Scene, RefCounted)
    public:
        String id;
        bool header = false;
        bool narrator = false;
        TypedArray<PackedStringArray> pages;
        Dictionary page_break_blank_lines;
        PackedStringArray effects;
        bool has_yes_no = false;
        String yes_scene;
        String no_scene;
        String next_scene;
        bool ends_conversation = false;
    };

    // Ein Schluesselwortthema eines Dieners.
    // Ergaenzung, die das Original hinter das getippte Wort schreibt
    // ("WAEC" + "HTER").
    // Ein Abschnitt von FULGARs Auftritt.
    // `true` = das Original ruft hier erneut GOSUB800 auf, es folgt also eine
    // frische Sprecherkopfzeile mit oeffnendem Anfuehrungszeichen (Z. 2212).
    // `true` = Erzaehlertext in Gelb statt Rede in Hellgruen (Z. 2208).
    // Abweichung Nr. 270: hinter einem Seitenumbruch steht im Original NUR
    // dann eine Leerzeile, wenn die fortsetzende Zeile mit einem eigenen
    // `SYS5681` anfaengt. Der Schluessel ist der Index der Seite, VOR der
    // der Umbruch steht (also `page_index` in `_page_steps()`), der Wert die
    // Zahl der Leerzeilen. Fehlt ein Eintrag, steht keine.
    //
    // Von den 28 Umbruechen in `twno` trifft es genau zwei: Z. 2042 (eine)
    // und Z. 2212 (zwei, ueber `GOSUB800` -> `GOSUB999`, im Code bei
    // `scene.header`).
    // Folgeszene ohne Frage -- im Original immer ueber einen Seitenumbruch
    // (`GOSUB960`) erreicht.

    String speaker_prefix;
    String speaker_suffix;
    Dictionary speaker_names;
    double self_intro_chance = 0.0;
    String self_intro_keyword;
    double abort_chance = 0.0;
    String abort_echo;
    String farewell_keyword;
    PackedStringArray farewell_lines;
    String default_echo;
    TypedArray<PackedStringArray> default_pages;
    String insult_echo;
    PackedStringArray insult_keywords;
    String insult_suffix_match;
    TypedArray<PackedStringArray> insult_pages;
    TypedArray<Ref<FireCastleDialogueData::Topic>> topics;
    String fulgar_name_placeholder;
    TypedArray<PackedStringArray> fulgar_greeting_pages;
    Dictionary fulgar_entry;
    Dictionary fulgar_scenes;

    PackedStringArray speaker_header_lines(String role);
    Ref<FireCastleDialogueData::Topic> find_topic(String keyword, String role, Dictionary conditions);
    Ref<FireCastleDialogueData::Topic> get_topic_by_id(String topic_id);
    Ref<FireCastleDialogueData::Scene> get_scene(String scene_id);
    bool is_insult(String keyword);
};

}  // namespace ddd
