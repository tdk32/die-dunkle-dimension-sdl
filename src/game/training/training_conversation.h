// Uebersetzt aus scripts/training/training_conversation.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class LocationDialogueStep;
class TrainerData;
class TrainingConversationState;
class TrainingRuleData;

// Fuehrt eine einzelne Trainingsgespraechssitzung mit einem der fuenf
// belegten Original-Trainer (siehe docs/training_system_analysis.md). Reine
// Dialogsteuerung ohne Formeln und ohne direkte CharacterData-Aenderung
// ausserhalb von TrainingService.apply_training(); TrainerData/
// TrainingRuleData bleiben rein strukturell.
//
// Rueckgabewert jeder Eingabemethode ist eine Folge von
// `LocationDialogueStep` -- die 1:1-Abbildung der Original-Ausgabefolge aus
// `SYS5681`, farbigem `PRINT`, `GOSUB960`-Wartepunkten und
// `GOSUB970`-Abfragen. Alle Texte stehen deshalb als **Original-PRINT-
// Zeilen** (max. 16 Zeichen, die erste Redezeile 15 wegen des
// Anfuehrungszeichens), nicht als Fliesstext. Siehe
// docs/city_dialogue_text_window_plan.md.
//
// Originalablauf (gesichert):
// - ATOR (Kampf, ddd.twnc.prg Z. 1070-1087): `TRAI` zeigt bei vorhandenen
//   Kampfpunkten die Wahl "ANGRIFF ODER VERTEIDIGUNG?" und kehrt zum Prompt
//   zurueck -- KEINE J/N-Abfrage. `ANGR`/`VERT` (auch direkt) wenden die
//   Steigerung sofort an.
// - ARNOLD/QUESTOR/UESELGUER: ein Schluesselwort loest eine J/N-Frage aus.
// - JIOVAN (ddd.twni.prg Z. 1310-1322): vorgeschaltete Fangfrage "BIST DU
//   KLUG GENUG?" -- bei "J" endet es mit "NIEMAND IST DAS." ohne Training,
//   erst bei "N" folgt die eigentliche Trainingsfrage. Deren Antwort wird
//   in BEIDEN Faellen mit "NA SCHÖN." quittiert (Z. 1313).
//
// **KORRIGIERT 2026-09-04 (Nr. 254).** Hier stand: „Die Bildschirmblitze
// der Erfolgspfade (`SYS6041`/`POKE53280`) sind wie beim Heiler nicht
// modelliert -- nur der Text." Das ist seit dem Bau der Klangereignisse
// falsch: EFFECT_TRAINING_PREFIX (siehe unten) traegt Klang UND
// Rahmenblitz, und `data/audio/sound_effect_events.json` fuehrt alle vier
// Schleifen (`training_attack_or_parry`, `training_strength`,
// `training_dexterity`, `training_charisma`) samt ihrer Zufallsspanne.
// Der Satz zweihundert Zeilen tiefer sagte das ganze Zeit -- nur dieser
// hier ist beim Bau nicht nachgezogen worden.
class TrainingConversation : public RefCounted {
    DDD_CLASS(TrainingConversation, RefCounted)
public:
    inline static const String FAREWELL_KEYWORD = "WIED"_s;
    // Wortergaenzungen des gemeinsamen Rahmens (Z. 413/414/420/421).
    static const Dictionary& SHARED_ECHOES();
    // Wortergaenzungen der trainerspezifischen Schluesselwoerter. Dasselbe Wort
    // kann je Trainer anders ergaenzt werden -- ATORs `SCHW` wird zu
    // "SCHWERTMEISTER?", ARNOLDs zu "SCHWARZENEGGER".
    static const Dictionary& ECHOES_BY_TRAINER();
    inline static const String DEFAULT_ECHO = " "_s;
    inline static const String NO_ANSWER_LINE = "KEINE ANTWORT!"_s;
    // Z. 280-297.
    static const Dictionary& GREETING_LINES_BY_TRAINER();
    // Z. 800 + 806-812. Der Rollenname der Kopfzeile ist NICHT das
    // `title`-Feld von TrainerData (das nennt den Beruf: "Schwertmeister",
    // "Bodybuilder", ...), sondern der Text der jeweiligen `80x`-Zeile.
    static const Dictionary& SPEAKER_ROLE_BY_TRAINER();
    // Z. 820 + 825-830: "ICH BIN " bleibt auf der ersten Zeile, der Name folgt
    // auf der naechsten.
    inline static const String NAME_INTRO_LINE = "ICH BIN "_s;
    // Z. 845-849.
    static const Dictionary& HEALTH_LINES_BY_TRAINER();
    // Z. 865-874.
    static const Dictionary& PROFESSION_LINES_BY_TRAINER();
    // Z. 884-896.
    static const Dictionary& FAREWELL_LINES_BY_TRAINER();
    // Reine Informationsschluesselwoerter ohne Wirkung (Z. 1070/1150/1144/
    // 1100/1300). Der Wert ist die Rede. Welche davon das Original ohne
    // schliessendes `%` laesst, steht in FLAVOR_KEEPS_QUOTE_OPEN.
    static const Dictionary& FLAVOR_LINES_BY_TRAINER();
    // Z. 1151 endet mit `;` und ohne `%` -- ARNOLDs Vorstellungsrede laesst das
    // Anfuehrungszeichen im Original offen. Der Port glaettet das seit dem
    // 2026-09-03 auch hier (leerer Eintrag statt `{"arnold": ["BODY"]}`): die
    // Entscheidung aus Abweichung Nr. 59 lautet "der Port schliesst immer", und
    // solange EINE Umsetzung sie bricht, liefern zwei Wege durch dasselbe
    // Original zwei verschiedene Bilder -- genau der Widerspruch, der beim
    // Seebaeren aufgefallen ist (Abweichung Nr. 214.8.4).
    //
    // Die Tabelle bleibt stehen, weil sie den Originalbefund traegt: wer die
    // Entscheidung umdreht, setzt hier `{"arnold": ["BODY"]}` und in
    // `OldSailorConversation._answer_sea_travel()` wieder `false`.
    static const Dictionary& FLAVOR_KEEPS_QUOTE_OPEN();
    // Z. 1075-1076 (nur ATOR): die Auswahlfrage ist KEINE J/N-Abfrage, sie
    // kehrt zum Schluesselwort-Prompt zurueck.
    // G64 Z. 1075/1076 (Abweichung Nr. 171). Das schliessende `%` steht
    // dort eine Zeile zu frueh -- hinter "DIGUNG VERBES-" statt hinter
    // "SERN?"; auf dem Bildschirm faellt das Anfuehrungszeichen damit
    // mitten ins Wort. Der Port setzt es ans Ende (zweite Ausnahme der
    // Projektregel: wo die G64 nachweislich falsch liegt, gilt sie nicht).
    static const TypedArray<String>& ATOR_CHOICE_LINES();
    // Die eigentliche Trainingsfrage. Bei QUESTOR steht davor noch der
    // Werbetext und ein `GOSUB960`-Seitenumbruch (Z. 1100-1104).
    static const Dictionary& OFFER_LINES_BY_TRAINER();
    // Z. 1100-1102: QUESTOR leitet seine Frage mit einem eigenen Absatz und
    // einem Seitenumbruch ein.
    static const TypedArray<String>& QUESTOR_INTRO_LINES();
    // Z. 1310/1311: JIOVANs vorgeschaltete Fangfrage und die Scherzantwort.
    static const TypedArray<String>& JIOVAN_QUALIFIER_LINES();
    static const TypedArray<String>& JIOVAN_QUALIFIER_YES_LINES();
    // Z. 1313: wird auf BEIDE Antworten der Trainingsfrage ausgegeben.
    static const TypedArray<String>& JIOVAN_ANSWER_ACK_LINES();
    // Z. 1108/1155-1157/1108.
    static const Dictionary& DECLINE_LINES_BY_TRAINER();
    // Z. 1078/1110/1158/1314.
    static const Dictionary& CAPPED_LINES_BY_TRAINER();
    // Z. 1073-1074/1112-1113/1159-1160/1316-1317. ARNOLD bricht die Zeilen
    // anders um als die uebrigen vier.
    static const TypedArray<String>& MISSING_POINTS_LINES();
    static const Dictionary& MISSING_POINTS_LINES_BY_TRAINER();
    // Z. 1079/1114+1117/1161/1320-1322. Wo das Original den Erfolg in zwei
    // Bloecke mit Bildschirmblitz dazwischen teilt, steht der zweite Block in
    // `SUCCESS_TAIL_LINES_BY_TRAINER`.
    static const Dictionary& SUCCESS_LINES_BY_TRAINER();
    static const Dictionary& SUCCESS_TAIL_LINES_BY_TRAINER();
    // Z. 1320-1321: JIOVANs Erfolg laeuft ueber zwei gelbe Zwischenzeilen ohne
    // Anfuehrungszeichen, danach kommt eine neue Sprecherkopfzeile (Z. 1322).
    static const TypedArray<String>& JIOVAN_SUCCESS_NARRATION();
    // `FORI=1TO2E3:NEXT` und `FORI=0TO1E3:NEXT` hinter den beiden Zeilen, am
    // Original gemessen (Abweichung Nr. 543): 126,2 Jiffys fuer 2000 Durchlaeufe.
    static const TypedArray<double>& JIOVAN_NARRATION_PAUSES();
    static const TypedArray<String>& JIOVAN_SUCCESS_LINES();
    // Z. 440-441 / 897-898.
    static const TypedArray<String>& DEFAULT_LINES();
    // Effektkennung fuer Klang und Rahmenblitz einer erfolgreichen Uebung.
    // Angehaengt wird der trainierte Wert, weil das Original je Trainer eine
    // andere Klangstelle hat -- der Controller setzt das in ein Ereignis um,
    // diese Klasse kennt kein Audio.
    inline static const String EFFECT_TRAINING_PREFIX = "training:"_s;
    static const TypedArray<String>& CLOSING_LINES();

    bool is_active = false;
    String input_buffer;
    Ref<TrainingConversationState> state;
    Ref<TrainerData> _trainer;
    Ref<CharacterData> _character;
    Ref<RandomNumberGenerator> _rng;
    Ref<TrainingRuleData> _pending_rule;

    TrainingConversation();
    void _init(Ref<TrainerData> trainer, Ref<CharacterData> character, Ref<RandomNumberGenerator> rng = nullptr);
    TypedArray<Ref<LocationDialogueStep>> start();
    TypedArray<Ref<LocationDialogueStep>> handle_letter(String letter);
    void handle_backspace();
    TypedArray<Ref<LocationDialogueStep>> handle_enter();
    bool can_say_farewell();
    TypedArray<Ref<LocationDialogueStep>> abort_farewell();
    TypedArray<Ref<LocationDialogueStep>> abort();
    TypedArray<Ref<LocationDialogueStep>> handle_yes_no(bool answer);
    TypedArray<Ref<LocationDialogueStep>> _answer_qualifier(bool answer);
    TypedArray<Ref<LocationDialogueStep>> _answer_training(bool answer);
    TypedArray<Ref<LocationDialogueStep>> _process_keyword(String keyword);
    TypedArray<Ref<LocationDialogueStep>> _handle_offer_keyword();
    TypedArray<Ref<LocationDialogueStep>> _handle_rule_selected(Ref<TrainingRuleData> rule);
    TypedArray<Ref<LocationDialogueStep>> _apply_rule(Ref<TrainingRuleData> rule, bool opens_quote = false);
    TypedArray<Ref<LocationDialogueStep>> _jiovan_success_steps();
    String _own_echo(String keyword);
    String _echo_for(String keyword);
    Array _greeting_lines();
    TypedArray<String> _speaker_header_lines();
    Array _missing_points_lines();
    Array _flavor_lines(String keyword);
    TypedArray<Ref<LocationDialogueStep>> _farewell_steps();
    TypedArray<Ref<LocationDialogueStep>> _speech_steps(Array lines, bool closes_quote = true);
    TypedArray<Ref<LocationDialogueStep>> _answer_steps(Array lines, bool closes_quote = true);
    TypedArray<Ref<LocationDialogueStep>> _quoted_lines(Array lines, bool opens_quote, bool closes_quote);
    TypedArray<Ref<LocationDialogueStep>> _closing_steps();
    String _fallback_location_id();
    String _fallback_npc_id();
    TypedArray<String> _fallback_lines(String keyword);
    String _fallback_echo(String keyword);
};

}  // namespace ddd
