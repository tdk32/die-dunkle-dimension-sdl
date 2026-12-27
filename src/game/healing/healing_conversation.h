// Uebersetzt aus scripts/healing/healing_conversation.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class HealerData;
class HealingConversationState;
class LocationDialogueStep;
class TreatmentRuleData;

// Fuehrt eine einzelne Heilgespraechssitzung mit einem der acht belegten
// Original-Heiler (siehe docs/healing_system_analysis.md). Reine
// Dialogsteuerung ohne Formeln und ohne direkte CharacterData-Aenderung
// ausserhalb von HealingService.apply_treatment(); HealerData/
// TreatmentRuleData bleiben rein strukturell.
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
// Originalablauf (gesichert, ddd.twnd.prg Z. 400-408, 1030-1039,
// 9000-9004; die acht Ortstreiber wurden einzeln gegengeprueft):
// - Drei Schluesselwoerter: "HEIL" (reines Infomenue, keine Wirkung),
//   "ENTG" (Entgiften) und "REGE" (Regenerieren), beide auch direkt
//   erreichbar.
// - Beide Behandlungen zeigen immer den berechneten Preis und verlangen
//   eine J/N-Bestaetigung -- unabhaengig davon, ob die Behandlung
//   ueberhaupt noetig ist (Abschnitt 7.1: KEINE Pruefung "bereits voll"/
//   "kein Gift", das ist originalgetreu und darf nicht "verbessert" werden).
// - Nach jeder abgeschlossenen Aktion kehrt der Dialog zur
//   Schluesselworteingabe zurueck; Mehrfachbehandlung ist moeglich.
class HealingConversation : public RefCounted {
    DDD_CLASS(HealingConversation, RefCounted)
public:
    inline static const String FAREWELL_KEYWORD = "WIED"_s;
    inline static const String VITALITY_KEYWORD = "REGE"_s;
    inline static const String POISON_KEYWORD = "ENTG"_s;
    inline static const String MENU_KEYWORD = "HEIL"_s;
    // Wortergaenzungen, die das Original hinter das getippte Wort schreibt
    // (Z. 413/414/420/421/1030/1032/1038).
    static const Dictionary& ECHOES();
    inline static const String DEFAULT_ECHO = " "_s;
    // Z. 804/819 -- die Kopfzeile ist zweizeilig, weil das Textfenster nur
    // 16 Zeichen breit ist.
    static const TypedArray<String>& SPEAKER_HEADER_LINES();
    // Z. 283/297: die Anrede steht dreizeilig, weil Z. 283 mit `\n` endet und
    // ein zusaetzliches SYS5681 folgt.
    static const TypedArray<String>& GREETING_LINES();
    inline static const String NO_ANSWER_LINE = "KEINE ANTWORT!"_s;
    // Z. 1030-1031.
    static const TypedArray<String>& MENU_LINES();
    // Z. 9000-9001. `{cost}` wird ersetzt; BASIC setzt bei `PRINT"ABER"Z"GOLD-"`
    // je ein Leerzeichen vor und hinter die Zahl.
    static const TypedArray<String>& PRICE_LINES();
    // Z. 9002 / 9003 / 1037.
    static const TypedArray<String>& DECLINE_LINES();
    static const TypedArray<String>& NO_GOLD_LINES();
    static const TypedArray<String>& SUCCESS_LINES();
    // Effektkennung fuer Klang und Bildschirmblitz der Behandlung. Der Controller
    // setzt sie um -- diese Klasse kennt kein Audio.
    // Die Behandlung klingt in beiden Faellen gleich (`twnd` Z. 1034/1035),
    // blitzt aber verschieden: Z. 1035 rechnet `K=Z-K`, und `Z` kommt aus der
    // aufrufenden Zeile -- 5 beim Entgiften (Z. 1033), 18 beim Regenerieren
    // (Z. 1039). Deshalb zwei Kennungen fuer eine Klangstelle; die Farbenpaare
    // stehen in CityController.HEALER_FLASH_VARIABLES (Abweichung Nr. 148).
    inline static const String EFFECT_TREATMENT = "treatment"_s;
    inline static const String EFFECT_TREATMENT_POISON = "treatment_poison"_s;
    inline static const String EFFECT_TREATMENT_VITALITY = "treatment_vitality"_s;
    // Z. 440-441 / 843 / 882 / 897-898.
    static const TypedArray<String>& DEFAULT_LINES();
    static const TypedArray<String>& HEALTH_LINES();
    static const TypedArray<String>& FAREWELL_LINES();
    static const TypedArray<String>& CLOSING_LINES();
    // Z. 863/865/867/869 -- drei belegte Fassungen, alle acht Ortstreiber
    // einzeln gegengeprueft.
    static const Dictionary& PROFESSION_LINES_BY_HEALER();
    static const TypedArray<String>& PROFESSION_LINES_DEFAULT();
    // Z. 820/823: "ICH BIN " bleibt auf der ersten Zeile stehen, der Name folgt
    // auf der naechsten.
    inline static const String NAME_INTRO_LINE = "ICH BIN "_s;

    bool is_active = false;
    String input_buffer;
    Ref<HealingConversationState> state;
    Ref<HealerData> _healer;
    Ref<CharacterData> _character;
    Ref<RandomNumberGenerator> _rng;
    Ref<TreatmentRuleData> _pending_rule;

    HealingConversation();
    void _init(Ref<HealerData> healer, Ref<CharacterData> character, Ref<RandomNumberGenerator> rng = nullptr);
    TypedArray<Ref<LocationDialogueStep>> start();
    TypedArray<Ref<LocationDialogueStep>> handle_letter(String letter);
    void handle_backspace();
    TypedArray<Ref<LocationDialogueStep>> handle_enter();
    bool can_say_farewell();
    TypedArray<Ref<LocationDialogueStep>> abort_farewell();
    TypedArray<Ref<LocationDialogueStep>> abort();
    TypedArray<Ref<LocationDialogueStep>> handle_yes_no(bool answer);
    TypedArray<Ref<LocationDialogueStep>> _process_keyword(String keyword);
    TypedArray<Ref<LocationDialogueStep>> _handle_rule_selected(Ref<TreatmentRuleData> rule);
    TypedArray<Ref<LocationDialogueStep>> _apply_rule(Ref<TreatmentRuleData> rule);
    Array _flavor_lines(String keyword);
    TypedArray<Ref<LocationDialogueStep>> _farewell_steps();
    TypedArray<Ref<LocationDialogueStep>> _speech_steps(Array lines, bool closes_quote = true);
    TypedArray<Ref<LocationDialogueStep>> _answer_steps(Array lines);
    TypedArray<Ref<LocationDialogueStep>> _quoted_lines(Array lines, bool opens_quote, bool closes_quote);
    TypedArray<Ref<LocationDialogueStep>> _closing_steps();
    String _fallback_location_id();
    String _fallback_npc_id();
    TypedArray<String> _fallback_lines(String keyword);
    String _fallback_echo(String keyword);
};

}  // namespace ddd
