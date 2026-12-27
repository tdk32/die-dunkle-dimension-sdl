// Uebersetzt aus scripts/quests/npc_keyword_conversation.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class GameFlagState;
class GameStateData;
class KeywordInteractionResult;
class KeywordInteractionService;
class LocationDialogueStep;
class MerchantConversation;
class MerchantData;
class NpcKeywordConversationState;
class SpellLearningConversation;
class SpellTeacherData;

// Generische Vierbuchstaben-Keyword-Konversation fuer NPCs ohne eigene
// Dienstleister-Klasse (Haendler/Koenig/Trainer/Heiler/Gastwirt bleiben
// davon unberuehrt). Wird ueber KeywordCatalog/KeywordInteractionService
// gespeist -- neue Keywords entstehen ausschliesslich durch neue Eintraege
// in data/quests/dialogue_rules.json, nie durch Code hier.
//
// Zwei interaktive Sonderfaelle, die ueber den generischen Fall
// hinausgehen und je ein eigenes Rueckfragefeld in der Regel brauchen:
// - "cost": Originalmuster GOSUB9000 (Preis nennen, J/N, bei "N" oder zu
//   wenig Gold keine Zustandsaenderung). Aktuell: Waffenschmied Mubrak,
//   Keyword BLAS (Blasrohr).
// - "quiz": Originalmuster ddd.twnh.prg Z. 1135-1180 (Ruestungsmacher
//   Damraskan, Keyword HELD) -- J/N-Einstieg, danach drei feste Fragen mit
//   je einer zweistelligen Zifferneingabe ohne Backspace (GETU$-Direkt-
//   annahme, originalgetreu keine Korrekturmoeglichkeit). Bei falscher
//   Antwort endet das Gespraech sofort (GOTO897), keine Teilbelohnung.
// - "ends_conversation": Originalmuster ddd.twng.prg Z. 1222 (Stallbursche
//   Ackbah, Keyword PFERD) und ddd.twnf.prg Z. 1222 (Gaht, EINHORN) -- der
//   ERFOLGSpfad springt auf GOTO897 statt GOTO400. Dazu gehoert
//   `move_player_to`: der Kauf versetzt den Kaeufer an den Stallausgang.
//
// Rueckgabewert jeder Eingabemethode ist eine Folge von
// `LocationDialogueStep`; die Texte stehen in data/quests/ als
// Original-PRINT-Zeilen, Seitenumbrueche als `<feld>_page_break_after`.
// Siehe docs/city_dialogue_text_window_plan.md.
//
// Die gelbe Sprecherkopfzeile (GOSUB800 "DER <ROLLE>" / "SAGT:") kommt aus
// den Stadtdaten: `speaker_header` nennt die Rollenzeilen aus Z. 801-817
// des jeweiligen Treibers, `speaker_is_female` entscheidet ueber "SIE"
// statt "ER" im Abschied (Z. 897 `IFH>13THENPRINT"{LEFT}{LEFT}SIE"`).
//
// Die vier generischen Schluesselwoerter `GOLD`/`NAME`/`BERU`/`GESU`
// (Z. 403/413/414/421) und die Abschiedsfloskel (Z. 880-896) kommen NICHT
// aus dialogue_rules.json, sondern aus GenericNpcReplyCatalog: sie stehen
// wortgleich in allen acht Treibern, haben aber je Rollennummer `H` eine
// eigene Antwort. Deshalb eine eigene Rollentabelle statt 700 Regeln.
class NpcKeywordConversation : public RefCounted {
    DDD_CLASS(NpcKeywordConversation, RefCounted)
public:
    inline static const String FAREWELL_KEYWORD = "WIED"_s;
    // Z. 1134/1136 `IFU$<"0"ORU$>"9"`: die Stueckzahlabfrage nimmt nur Ziffern.
    inline static const String DIGIT_KEYS = "0123456789"_s;
    // Z. 420: aus dem getippten WIED wird WIEDERSEHEN.
    inline static const String FAREWELL_ECHO = "ERSEHEN."_s;
    // Z. 298 `IFH=13ORRND(TI)<.5GOTO400`.
    static constexpr double SELF_INTRODUCTION_CHANCE = 0.5;

    bool is_active = false;
    String input_buffer;
    Ref<NpcKeywordConversationState> state;
    // Z. 298: die Muenze der ungefragten Vorstellung. Beides oeffentlich, damit
    // Tests den Wurf festnageln koennen (0.0 = nie, 1.0 = immer, weil
    // `randf()` aus [0,1) zieht), statt ihn zu erwuerfeln.
    Ref<RandomNumberGenerator> rng;
    double self_introduction_chance = SELF_INTRODUCTION_CHANCE;
    String _npc_id;
    String _location_id;
    String _display_name;
    TypedArray<String> _speaker_header;
    // Z. 280-297, siehe _greeting_lines(). Leer = alter Rueckfall.
    TypedArray<String> _greeting;
    bool _is_female = false;
    Ref<CharacterData> _character;
    Ref<GameStateData> _game_state;
    Ref<KeywordInteractionService> _keyword_service;
    // Z. 404/405: der Handelszweig. Nur gesetzt, wenn der NPC eine
    // `merchant_id` in den Stadtdaten hat -- dann beantwortet er `RUES` bzw.
    // `WAFF` mit dem Kauf-/Verkaufsablauf und alle uebrigen Woerter wie jeder
    // andere NPC. Oeffentlich, weil der Stadtcontroller die Tasten des
    // Handelszweigs direkt hierhin durchreicht.
    Ref<MerchantConversation> merchant_conversation;
    // Z. 405-412 der beiden Ordenstreiber: der Zauberlernzweig. Nur gesetzt,
    // wenn der NPC ein Zauberlehrer ist -- dann beantwortet er sein Themenwort
    // mit dem Lehrablauf und alle uebrigen Woerter wie jeder andere NPC.
    Ref<SpellLearningConversation> spell_conversation;
    // Z. 820-896: die rollenabhaengigen Antworten auf GOLD/NAME/BERU/GESU und
    // die Abschiedsfloskel. Leer fuer die vier beweglichen Statisten je Stadt,
    // die im Original gar keine Rollennummer bekommen (Z. 279).
    Dictionary _generic_replies;

    NpcKeywordConversation();
    void _init(
        String npc_id = ""_s, String location_id = ""_s, String display_name = ""_s, Ref<CharacterData> character = nullptr,
        Ref<GameStateData> game_state = nullptr, TypedArray<String> speaker_header = TypedArray<String>(), bool is_female = false,
        TypedArray<String> greeting_lines = TypedArray<String>());
    void attach_merchant(Ref<MerchantData> merchant);
    void attach_spell_teacher(Ref<SpellTeacherData> teacher);
    TypedArray<String> _speech_header_lines();
    TypedArray<Ref<LocationDialogueStep>> start();
    TypedArray<Ref<LocationDialogueStep>> _greeting_override_steps();
    TypedArray<String> _greeting_lines();
    TypedArray<Ref<LocationDialogueStep>> handle_letter(String letter);
    TypedArray<Ref<LocationDialogueStep>> handle_digit(String digit);
    TypedArray<Ref<LocationDialogueStep>> _submit_quantity(Int quantity);
    void handle_backspace();
    TypedArray<Ref<LocationDialogueStep>> handle_enter();
    bool can_say_farewell();
    TypedArray<Ref<LocationDialogueStep>> abort_farewell();
    TypedArray<Ref<LocationDialogueStep>> abort();
    TypedArray<Ref<LocationDialogueStep>> handle_yes_no(bool answer);
    TypedArray<Ref<LocationDialogueStep>> _process_keyword(String keyword);
    TypedArray<Ref<LocationDialogueStep>> _merchant_trade_steps(String keyword);
    TypedArray<Ref<LocationDialogueStep>> _spell_learning_steps(String keyword);
    TypedArray<Ref<LocationDialogueStep>> handle_spell_learning_yes_no(bool answer);
    TypedArray<Ref<LocationDialogueStep>> handle_merchant_buy_or_sell(bool is_buy);
    TypedArray<Ref<LocationDialogueStep>> handle_merchant_item_letter(String letter);
    TypedArray<Ref<LocationDialogueStep>> handle_merchant_yes_no(bool answer);
    TypedArray<Ref<LocationDialogueStep>> _merchant_result(Callable action);
    TypedArray<Ref<LocationDialogueStep>> _generic_reply_steps(String keyword);
    TypedArray<String> _generic_lines(String keyword);
    TypedArray<Ref<LocationDialogueStep>> _farewell_reply_steps();
    Ref<GameFlagState> _flag_state();
    TypedArray<Ref<LocationDialogueStep>> _route_confirmation_or_finish(Ref<KeywordInteractionResult> result);
    TypedArray<Ref<LocationDialogueStep>> _handle_pre_confirm(bool answer);
    TypedArray<Ref<LocationDialogueStep>> _handle_cost_confirm(bool answer);
    TypedArray<Ref<LocationDialogueStep>> _finish_steps(Ref<KeywordInteractionResult> result);
    TypedArray<Ref<LocationDialogueStep>> _blank_steps(Int count);
    void _record_player_move(Ref<KeywordInteractionResult> result);
    TypedArray<Ref<LocationDialogueStep>> _handle_quiz_confirm(bool answer);
    TypedArray<Ref<LocationDialogueStep>> _current_quiz_prompt();
    TypedArray<Ref<LocationDialogueStep>> _submit_quiz_answer(Int answer);
    TypedArray<Ref<LocationDialogueStep>> _finish_quiz_success();
    void _grant_rule_equipment(Dictionary rule);
    Ref<RefCounted> _build_request(String keyword);
    void _emit_character_updated_if_success(Ref<KeywordInteractionResult> result);
    TypedArray<String> _string_array(Variant value);
    TypedArray<Ref<LocationDialogueStep>> _reply_steps(
        TypedArray<String> lines, TypedArray<Int> page_breaks, Dictionary emphasis = Dictionary(),
        Dictionary page_break_blank_lines = Dictionary(), Dictionary tail_colours = Dictionary());
    TypedArray<Ref<LocationDialogueStep>> _asking_steps(
        TypedArray<String> lines, TypedArray<Int> page_breaks, Dictionary page_break_blank_lines = Dictionary(),
        Dictionary tail_colours = Dictionary());
    TypedArray<Ref<LocationDialogueStep>> _line_steps(
        TypedArray<String> lines, TypedArray<Int> page_breaks, bool closes_quote, Dictionary emphasis = Dictionary(),
        Dictionary delays = Dictionary(), Dictionary page_break_blank_lines = Dictionary(), Dictionary tail_colours = Dictionary());
    TypedArray<Ref<LocationDialogueStep>> _closing_narration_steps();
    TypedArray<Int> _breaks(Dictionary source, String field);
    Dictionary _blank_lines(Dictionary source, String field);
    TypedArray<Int> _no_breaks();
};

}  // namespace ddd
