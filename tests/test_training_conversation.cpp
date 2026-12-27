// Uebersetzt aus tests/test_training_conversation.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/dialogue/status_panel_hold.h"
#include "game/training/trainer_catalog.h"
#include "game/training/training_conversation.h"
#include "game/training/training_conversation_state.h"

namespace ddd {

// Prueft TrainingConversation (siehe docs/training_system_analysis.md).
// Deckt Dialogstart, Schluesselwoerter, Auswahl, Bestaetigung, Erfolg,
// Ablehnung, Maximalwert, JIOVANs Doppelbestaetigung und Mehrfachtraining
// fuer alle fuenf Trainer ab.
//
// Seit der Umstellung auf das originalgetreue Textfenster liefert die
// Gespraechsklasse LocationDialogueStep statt Fliesstext -- die Texte
// stehen als Original-PRINT-Zeilen da und werden hier deshalb mit einem
// Leerzeichen verbunden geprueft, nicht mit Zeilenumbruch.
class TestTrainingConversation : public McpTestSuite {
    DDD_CLASS(TestTrainingConversation, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character();
    Ref<TrainingConversation> _conversation(String trainer_id, Ref<CharacterData> character);
    TypedArray<String> _type(Ref<TrainingConversation> conversation, String keyword);
    TypedArray<String> _texts(TypedArray<Ref<LocationDialogueStep>> steps);
    Array _kinds(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_start_returns_approach_line_and_keeps_active();
    void test_arnold_greeting_merges_the_last_line();
    void test_start_without_trainer_returns_no_answer_and_closes();
    void test_unknown_keyword_returns_default_response();
    void test_wied_ends_conversation();
    void test_empty_enter_also_ends_conversation();
    void test_flavor_keyword_does_not_train();
    void test_arnolds_flavor_answers_all_close_the_quote();
    void test_closing_speech_never_overflows_the_window();
    Ref<TrainingConversation> _started(String trainer_id);
    void test_arnold_schwarzenegger_easter_egg();
    void test_same_keyword_has_different_echoes_per_trainer();
    void test_ator_trai_offers_attack_or_parry_choice();
    void test_ator_atta_applies_immediately_without_confirmation();
    void test_ator_para_reachable_directly_without_trai();
    void test_ator_can_switch_between_attack_and_parry_in_same_session();
    void test_ator_trai_without_combat_points_shows_missing_points();
    void test_ator_parry_caps_at_18();
    void test_arnold_offer_enters_confirm_mode();
    void test_arnold_decline_does_not_train();
    void test_arnold_confirm_trains_strength();
    void test_questor_offer_has_a_page_break();
    void test_questor_direct_keyword_asks_and_trains_dexterity();
    void test_ueselguer_char_trains_charisma();
    void test_general_trainer_missing_points_blocks_before_confirm();
    void test_jiovan_qualifier_yes_ends_without_training();
    void test_jiovan_qualifier_no_then_offer_yes_trains();
    void test_jiovan_narration_lines_are_yellow();
    void test_jiovan_lets_the_player_think();
    void test_jiovan_success_leaves_two_blank_lines_before_the_header();
    void test_jiovan_qualifier_no_then_offer_no_declines_with_na_schoen();
    void test_repeated_yes_no_after_confirm_does_nothing();
    void test_letters_ignored_while_confirm_pending();
    void test_interaction_locked_after_start();
    void test_repeated_training_across_visits_stops_exactly_at_cap();
    void test_speaker_header_uses_the_original_role_name();
};

String TestTrainingConversation::suite_name() {
    return "training_conversation"_s;
}

Ref<CharacterData> TestTrainingConversation::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 5;
    character->attack = 10;
    character->defense = 10;
    character->strength = 10;
    character->dexterity = 10;
    character->intelligence = 10;
    character->charisma = 10;
    character->pending_combat_training_points = 2;
    character->pending_attribute_training_points = 3;
    return character;
}

Ref<TrainingConversation> TestTrainingConversation::_conversation(String trainer_id, Ref<CharacterData> character) {
    return make<TrainingConversation>(TrainerCatalog::get_trainer(trainer_id), character);
}

TypedArray<String> TestTrainingConversation::_type(Ref<TrainingConversation> conversation, String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : keyword) {
        steps = conversation->handle_letter(letter);
    }
    return _texts(steps);
}

TypedArray<String> TestTrainingConversation::_texts(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            out.append(step->text);
        }
    }
    return out;
}

Array TestTrainingConversation::_kinds(TypedArray<Ref<LocationDialogueStep>> steps) {
    Array out;
    for (Ref<LocationDialogueStep> step : steps) {
        out.append(step->kind);
    }
    return out;
}

// --- Dialogstart ---

void TestTrainingConversation::test_start_returns_approach_line_and_keeps_active() {
    Ref<TrainingConversation> conversation = _conversation("ator"_s, _character());
    TypedArray<String> lines = _texts(conversation->start());
    assert_true(conversation->is_active);
    assert_eq(conversation->state->mode, TrainingConversationState::Mode::KEYWORD_INPUT);
    assert_eq(lines.slice(0, 3), array_of<String>({"DU SPRICHST"_s, "EINEN KÄMPFER"_s, "AN."_s}));
}

// Z. 287 setzt "PROTZ " mit `;` fort -- die Anrede endet einzeilig mit "AN.".
void TestTrainingConversation::test_arnold_greeting_merges_the_last_line() {
    Ref<TrainingConversation> conversation = _conversation("arnold"_s, _character());
    assert_eq(_texts(conversation->start()).slice(0, 3), array_of<String>({"DU SPRICHST"_s, "EINEN MUSKEL-"_s, "PROTZ AN."_s}));
}

void TestTrainingConversation::test_start_without_trainer_returns_no_answer_and_closes() {
    Ref<TrainingConversation> conversation = make<TrainingConversation>(nullptr, _character());
    TypedArray<String> lines = _texts(conversation->start());
    assert_false(conversation->is_active);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("KEINE ANTWORT"_s));
}

// --- Schluesselwoerter: unbekannt, Abbruch ---

void TestTrainingConversation::test_unknown_keyword_returns_default_response() {
    Ref<TrainingConversation> conversation = _conversation("arnold"_s, _character());
    conversation->start();
    TypedArray<String> lines = _type(conversation, "XXXX"_s);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("ICH DIR NICHTS"_s));
    assert_true(conversation->is_active);
}

void TestTrainingConversation::test_wied_ends_conversation() {
    Ref<TrainingConversation> conversation = _conversation("arnold"_s, _character());
    conversation->start();
    TypedArray<String> lines = _type(conversation, "WIED"_s);
    assert_false(conversation->is_active);
    assert_eq(conversation->state->mode, TrainingConversationState::Mode::CLOSED);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("ER WENDET SICH"_s));
}

void TestTrainingConversation::test_empty_enter_also_ends_conversation() {
    Ref<TrainingConversation> conversation = _conversation("arnold"_s, _character());
    conversation->start();
    TypedArray<String> lines = _texts(conversation->handle_enter());
    assert_false(conversation->is_active);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("ER WENDET SICH"_s));
}

void TestTrainingConversation::test_flavor_keyword_does_not_train() {
    Ref<CharacterData> character = _character();
    Ref<TrainingConversation> conversation = _conversation("arnold"_s, character);
    conversation->start();
    _type(conversation, "BODY"_s);
    assert_eq(character->strength, 10, "reine Lore-Antwort darf nicht trainieren"_s);
    assert_true(conversation->is_active);
}

// `twne` Z. 1151 endet mit `;` und ohne `%` -- ARNOLDs Vorstellungsrede
// laesst das Anfuehrungszeichen im Original offen. Der Port glaettet das
// (Abweichung Nr. 59/146, Entscheidung vom 2026-08-14).
//
// Bis zum 2026-09-03 war ARNOLD hier die Ausnahme, waehrend jede andere
// Lore-Antwort schloss -- und keine einzige Zusicherung deckte das ab.
// Der Test vergleicht deshalb ARNOLDs BODY-Rede mit seiner EIGENEN
// SCHW-Rede (Z. 1145, die im Original mit `%` schliesst): zwei Ausgaenge
// desselben NPC, dieselbe Behandlung. Ein bewegliches Pruefmass -- wer die
// Entscheidung dreht, muss beide Seiten drehen (Nr. 214.8.4).
void TestTrainingConversation::test_arnolds_flavor_answers_all_close_the_quote() {
    TypedArray<String> body = _type(_started("arnold"_s), "BODY"_s);
    TypedArray<String> schw = _type(_started("arnold"_s), "SCHW"_s);
    for (Array name : array_of<Array>({array({"BODY"_s, body}), array({"SCHW"_s, schw})})) {
        TypedArray<String> lines = name[1].to<TypedArray<String>>();
        assert_true(lines.size() > 0, "%s liefert keine Rede"_s % name[0]);
        // Nr. 363: das Schlusszeichen faellt weg, wo die Zeile schon alle
        // 16 Stellen belegt -- sonst stuende es allein in der naechsten.
        String last = lines[lines.size() - 1];
        assert_true(
            last.ends_with(LocationDialogueStep::QUOTE_GLYPH) || last.length() == LocationDialogueStep::WINDOW_WIDTH,
            "%s: der Port schliesst nach Nr. 59, soweit Platz ist: %s"_s % array({name[0], last}));
    }
}

void TestTrainingConversation::test_closing_speech_never_overflows_the_window() {
    assert_eq(LocationDialogueStep::closing_speech("UND LÖSUNGSTIPS."_s), "UND LÖSUNGSTIPS."_s);
    assert_eq(LocationDialogueStep::closing_speech("ZU HAUSE."_s), "ZU HAUSE.\""_s);
    assert_eq(LocationDialogueStep::closing_speech("ZU HAUSE"_s), "ZU HAUSE.\""_s);
    assert_eq(LocationDialogueStep::closing_speech("ABCDEFGHIJKLMNO"_s), "ABCDEFGHIJKLMNO."_s);
}

Ref<TrainingConversation> TestTrainingConversation::_started(String trainer_id) {
    Ref<TrainingConversation> conversation = _conversation(trainer_id, _character());
    conversation->start();
    return conversation;
}

// Z. 1144-1145: ARNOLD hat einen dritten, rein scherzhaften
// Schluesselwortpfad -- "SCHW" wird zu "SCHWARZENEGGER" ergaenzt.
void TestTrainingConversation::test_arnold_schwarzenegger_easter_egg() {
    Ref<TrainingConversation> conversation = _conversation("arnold"_s, _character());
    conversation->start();
    TypedArray<String> lines = _type(conversation, "SCHW"_s);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("NAMENSGLEICHHEIT"_s));
}

// Dasselbe Wort wird je Trainer anders ergaenzt (Z. 1070 vs. Z. 1144).
void TestTrainingConversation::test_same_keyword_has_different_echoes_per_trainer() {
    Ref<TrainingConversation> ator = _conversation("ator"_s, _character());
    ator->start();
    TypedArray<Ref<LocationDialogueStep>> ator_steps;
    for (String letter : "SCHW"_s) {
        ator_steps = ator->handle_letter(letter);
    }
    assert_eq(ator_steps[0]->text, "ERTMEISTER?"_s);
    Ref<TrainingConversation> arnold = _conversation("arnold"_s, _character());
    arnold->start();
    TypedArray<Ref<LocationDialogueStep>> arnold_steps;
    for (String letter : "SCHW"_s) {
        arnold_steps = arnold->handle_letter(letter);
    }
    assert_eq(arnold_steps[0]->text, "ARZENEGGER"_s);
}

// --- ATOR: keine J/N-Bestaetigung, Auswahl selbst ist Bestaetigung ---

void TestTrainingConversation::test_ator_trai_offers_attack_or_parry_choice() {
    Ref<TrainingConversation> conversation = _conversation("ator"_s, _character());
    conversation->start();
    TypedArray<String> lines = _type(conversation, "TRAI"_s);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("DEINEN ANGRIFF"_s));
    assert_true(" "_s.join(PackedStringArray(lines)).contains("DIGUNG VERBES-"_s));
    assert_eq(conversation->state->mode, TrainingConversationState::Mode::KEYWORD_INPUT, "keine Bestaetigungsstufe bei ATOR"_s);
}

void TestTrainingConversation::test_ator_atta_applies_immediately_without_confirmation() {
    Ref<CharacterData> character = _character();
    Ref<TrainingConversation> conversation = _conversation("ator"_s, character);
    conversation->start();
    _type(conversation, "TRAI"_s);
    TypedArray<String> lines = _type(conversation, "ANGR"_s);
    assert_eq(character->attack, 11);
    assert_eq(character->pending_combat_training_points, 1);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("KÄMPFEN!"_s));
}

void TestTrainingConversation::test_ator_para_reachable_directly_without_trai() {
    Ref<CharacterData> character = _character();
    Ref<TrainingConversation> conversation = _conversation("ator"_s, character);
    conversation->start();
    _type(conversation, "VERT"_s);
    assert_eq(character->defense, 11);
    assert_eq(character->pending_combat_training_points, 1);
}

void TestTrainingConversation::test_ator_can_switch_between_attack_and_parry_in_same_session() {
    Ref<CharacterData> character = _character();
    Ref<TrainingConversation> conversation = _conversation("ator"_s, character);
    conversation->start();
    _type(conversation, "ANGR"_s);
    _type(conversation, "VERT"_s);
    assert_eq(character->attack, 11);
    assert_eq(character->defense, 11);
    assert_eq(character->pending_combat_training_points, 0);
}

void TestTrainingConversation::test_ator_trai_without_combat_points_shows_missing_points() {
    Ref<CharacterData> character = _character();
    character->pending_combat_training_points = 0;
    Ref<TrainingConversation> conversation = _conversation("ator"_s, character);
    conversation->start();
    TypedArray<String> lines = _type(conversation, "TRAI"_s);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("ERFAHRENER"_s));
    assert_eq(character->attack, 10);
}

// UMGESTELLT 2026-08-23: die Referenzauflage deckelt die Parade bei 17
// (`twnc` Z. 1082 `IFJ=17GOTO1078`) und ist damit asymmetrisch zur
// Attacke (Z. 1077 `IFJ<18`). Die G64 schreibt dort `IFJ=18` und hebt
// die Asymmetrie auf; seit der Projektregel "bei Zweifel gilt die G64"
// (AGENTS.md) folgt der Port ihr. Der Handbuchwert 18 passt dazu.
void TestTrainingConversation::test_ator_parry_caps_at_18() {
    Ref<CharacterData> character = _character();
    character->defense = 18;
    character->pending_combat_training_points = 5;
    Ref<TrainingConversation> conversation = _conversation("ator"_s, character);
    conversation->start();
    TypedArray<String> lines = _type(conversation, "VERT"_s);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("NICHTS MEHR"_s));
    assert_eq(character->defense, 18);
    assert_eq(character->pending_combat_training_points, 5, "kein Punktverbrauch am Cap"_s);
}

// --- ARNOLD/QUESTOR/UESELGUER: J/N-Bestaetigung ---

void TestTrainingConversation::test_arnold_offer_enters_confirm_mode() {
    Ref<TrainingConversation> conversation = _conversation("arnold"_s, _character());
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : "TRAI"_s) {
        steps = conversation->handle_letter(letter);
    }
    assert_eq(conversation->state->mode, TrainingConversationState::Mode::TRAINING_CONFIRM);
    assert_true(" "_s.join(PackedStringArray(_texts(steps))).contains("WILLST DU STÄR-"_s));
    assert_true(_kinds(steps).has(LocationDialogueStep::Kind::ASK));
}

void TestTrainingConversation::test_arnold_decline_does_not_train() {
    Ref<CharacterData> character = _character();
    Ref<TrainingConversation> conversation = _conversation("arnold"_s, character);
    conversation->start();
    _type(conversation, "TRAI"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(false));
    assert_eq(character->strength, 10);
    assert_eq(character->pending_attribute_training_points, 3);
    assert_eq(conversation->state->mode, TrainingConversationState::Mode::KEYWORD_INPUT);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("RÜSTUNGEN."_s));
}

void TestTrainingConversation::test_arnold_confirm_trains_strength() {
    Ref<CharacterData> character = _character();
    Ref<TrainingConversation> conversation = _conversation("arnold"_s, character);
    conversation->start();
    _type(conversation, "TRAI"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
    assert_eq(character->strength, 11);
    assert_eq(character->pending_attribute_training_points, 2);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("GUT, LASS UNS TRAINIEREN."_s));
}

// Z. 1104: QUESTOR bricht seine Rede mit GOSUB960 um.
void TestTrainingConversation::test_questor_offer_has_a_page_break() {
    Ref<TrainingConversation> conversation = _conversation("questor"_s, _character());
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : "DIEB"_s) {
        steps = conversation->handle_letter(letter);
    }
    assert_true(_kinds(steps).has(LocationDialogueStep::Kind::WAIT));
    String joined = " "_s.join(PackedStringArray(_texts(steps)));
    assert_true(joined.contains("JA, WIR ELFEN"_s));
    assert_true(joined.contains("GESCHICKTER"_s));
}

void TestTrainingConversation::test_questor_direct_keyword_asks_and_trains_dexterity() {
    Ref<CharacterData> character = _character();
    Ref<TrainingConversation> conversation = _conversation("questor"_s, character);
    conversation->start();
    _type(conversation, "DIEB"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
    assert_eq(character->dexterity, 11);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("SO, NUN BIST DU GESCHICKTER."_s));
}

void TestTrainingConversation::test_ueselguer_char_trains_charisma() {
    Ref<CharacterData> character = _character();
    Ref<TrainingConversation> conversation = _conversation("ueselguer"_s, character);
    conversation->start();
    _type(conversation, "CHAR"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
    assert_eq(character->charisma, 11);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("GELERNT."_s));
}

void TestTrainingConversation::test_general_trainer_missing_points_blocks_before_confirm() {
    Ref<CharacterData> character = _character();
    character->pending_attribute_training_points = 0;
    Ref<TrainingConversation> conversation = _conversation("arnold"_s, character);
    conversation->start();
    _type(conversation, "TRAI"_s);
    assert_eq(
        conversation->state->mode, TrainingConversationState::Mode::TRAINING_CONFIRM,
        "Original fragt trotz 0 Punkten zuerst, Ablehnung erfolgt beim Anwenden"_s);
    conversation->handle_yes_no(true);
    assert_eq(character->strength, 10);
}

// --- JIOVAN: doppelte Bestaetigung ---

void TestTrainingConversation::test_jiovan_qualifier_yes_ends_without_training() {
    Ref<CharacterData> character = _character();
    Ref<TrainingConversation> conversation = _conversation("jiovan"_s, character);
    conversation->start();
    _type(conversation, "KLUG"_s);
    assert_eq(conversation->state->mode, TrainingConversationState::Mode::QUALIFIER_CONFIRM);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
    assert_eq(character->intelligence, 10, "Fangfrage mit J beendet ohne Training"_s);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("NIEMAND IST DAS."_s));
    assert_eq(conversation->state->mode, TrainingConversationState::Mode::KEYWORD_INPUT);
}

void TestTrainingConversation::test_jiovan_qualifier_no_then_offer_yes_trains() {
    Ref<CharacterData> character = _character();
    Ref<TrainingConversation> conversation = _conversation("jiovan"_s, character);
    conversation->start();
    _type(conversation, "KLUG"_s);
    TypedArray<String> offer_lines = _texts(conversation->handle_yes_no(false));
    assert_true(" "_s.join(PackedStringArray(offer_lines)).contains("SOLL ICH DICH KLUGHEIT LEHREN?"_s));
    assert_eq(conversation->state->mode, TrainingConversationState::Mode::TRAINING_CONFIRM);
    TypedArray<Ref<LocationDialogueStep>> result_steps = conversation->handle_yes_no(true);
    assert_eq(character->intelligence, 11);
    String joined = " "_s.join(PackedStringArray(_texts(result_steps)));
    assert_true(joined.contains("NA SCHÖN."_s));
    assert_true(joined.contains("ERLEUCHTUNG!"_s));
}

// Z. 1320-1321: "IHR DENKT..."/"ERLEUCHTUNG!" stehen in Gelb, nicht in der
// hellgruenen Rede.
void TestTrainingConversation::test_jiovan_narration_lines_are_yellow() {
    Ref<TrainingConversation> conversation = _conversation("jiovan"_s, _character());
    conversation->start();
    _type(conversation, "KLUG"_s);
    conversation->handle_yes_no(false);
    Array narration_roles;
    for (Ref<LocationDialogueStep> step : conversation->handle_yes_no(true)) {
        if (step->kind == LocationDialogueStep::Kind::LINE && (step->text == "IHR DENKT..."_s || step->text == "ERLEUCHTUNG!"_s)) {
            narration_roles.append(step->role);
        }
    }
    assert_eq(narration_roles, array({LocationDialogueStep::Role::NARRATOR, LocationDialogueStep::Role::NARRATOR}));
}

// Abweichung Nr. 543: hinter beiden Zeilen laeuft eine leere Schleife, und
// erst danach (Z. 1321 `GOSUB10000`) steht die neue Klugheit im Kasten.
void TestTrainingConversation::test_jiovan_lets_the_player_think() {
    Ref<TrainingConversation> conversation = _conversation("jiovan"_s, _character());
    conversation->start();
    _type(conversation, "KLUG"_s);
    conversation->handle_yes_no(false);
    Array order;
    for (Ref<LocationDialogueStep> step : conversation->handle_yes_no(true)) {
        if (step->role == LocationDialogueStep::Role::NARRATOR && step->kind == LocationDialogueStep::Kind::LINE) {
            order.append(step->text);
        } else if (step->kind == LocationDialogueStep::Kind::DELAY) {
            order.append(step->delay_seconds());
        } else if (step->kind == LocationDialogueStep::Kind::EFFECT) {
            order.append(step->text);
        }
    }
    TypedArray<double> pauses = TrainingConversation::JIOVAN_NARRATION_PAUSES();
    assert_eq(order.size(), 5);
    assert_eq(array({order[0], order[2], order[4]}), array({"IHR DENKT..."_s, "ERLEUCHTUNG!"_s, StatusPanelHold::SHOW_VALUES}));
    assert_true(is_equal_approx(order[1].to<double>(), pauses[0]) && is_equal_approx(order[3].to<double>(), pauses[1]));
    assert_true(pauses[0] > 2.0 && pauses[1] > 1.0);
}

// Abweichung Nr. 326, am Original gemessen: zwischen "ERLEUCHTUNG!" und
// der neuen Kopfzeile "DER ALTE" stehen ZWEI Leerzeilen (Z. 1322 `SYS5681`
// plus Z. 999 `SYS5681:SYS5681`).
void TestTrainingConversation::test_jiovan_success_leaves_two_blank_lines_before_the_header() {
    Ref<TrainingConversation> conversation = _conversation("jiovan"_s, _character());
    conversation->start();
    _type(conversation, "KLUG"_s);
    conversation->handle_yes_no(false);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    Int start = -1;
    for (Int index = 0, index_end = steps.size(); index < index_end; ++index) {
        if (steps[index]->kind == LocationDialogueStep::Kind::LINE && steps[index]->text == "ERLEUCHTUNG!"_s) {
            start = index;
        }
    }
    assert_true(start >= 0, "ERLEUCHTUNG! fehlt"_s);
    Int blanks = 0;
    Int index = start + 1;
    while (index < steps.size() && steps[index]->kind != LocationDialogueStep::Kind::LINE) {
        if (steps[index]->kind == LocationDialogueStep::Kind::BLANK) {
            blanks += 1;
        }
        index += 1;
    }
    assert_eq(blanks, 2, "zwei Leerzeilen vor der Kopfzeile"_s);
    assert_eq(steps[index]->role, LocationDialogueStep::Role::HEADER);
}

// Z. 1313: "NA SCHÖN." wird auf BEIDE Antworten ausgegeben.
void TestTrainingConversation::test_jiovan_qualifier_no_then_offer_no_declines_with_na_schoen() {
    Ref<CharacterData> character = _character();
    Ref<TrainingConversation> conversation = _conversation("jiovan"_s, character);
    conversation->start();
    _type(conversation, "KLUG"_s);
    conversation->handle_yes_no(false);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(false));
    assert_eq(character->intelligence, 10);
    assert_eq(character->pending_attribute_training_points, 3);
    assert_eq(lines, array_of<String>({"NA SCHÖN."_s}));
}

// --- Doppelschutz: mehrfache Bestaetigung wendet nur einmal an ---

void TestTrainingConversation::test_repeated_yes_no_after_confirm_does_nothing() {
    Ref<CharacterData> character = _character();
    Ref<TrainingConversation> conversation = _conversation("arnold"_s, character);
    conversation->start();
    _type(conversation, "TRAI"_s);
    conversation->handle_yes_no(true);
    Int strength_after_first = character->strength;
    Int points_after_first = character->pending_attribute_training_points;
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    assert_true(steps.is_empty());
    assert_eq(character->strength, strength_after_first);
    assert_eq(character->pending_attribute_training_points, points_after_first);
}

// --- Dialogsperre ---

void TestTrainingConversation::test_letters_ignored_while_confirm_pending() {
    Ref<TrainingConversation> conversation = _conversation("arnold"_s, _character());
    conversation->start();
    _type(conversation, "TRAI"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_letter("A"_s);
    assert_true(steps.is_empty(), "waehrend der Bestaetigung darf keine Schluesselworteingabe verarbeitet werden"_s);
}

void TestTrainingConversation::test_interaction_locked_after_start() {
    Ref<TrainingConversation> conversation = _conversation("arnold"_s, _character());
    conversation->start();
    assert_true(conversation->state->interaction_locked);
}

// --- Mehrfachtraining bis zum Cap ---

void TestTrainingConversation::test_repeated_training_across_visits_stops_exactly_at_cap() {
    Ref<CharacterData> character = _character();
    character->strength = 16;
    character->pending_attribute_training_points = 5;
    Ref<TrainingConversation> conversation = _conversation("arnold"_s, character);
    conversation->start();
    _type(conversation, "TRAI"_s);
    conversation->handle_yes_no(true);
    _type(conversation, "TRAI"_s);
    conversation->handle_yes_no(true);
    assert_eq(character->strength, 18);
    _type(conversation, "TRAI"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
    assert_eq(character->strength, 18);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("STARK WIE ICH."_s));
    assert_eq(character->pending_attribute_training_points, 3, "kein Punktverbrauch beim dritten, blockierten Versuch"_s);
}

// --- Sprecherkopfzeile aus Z. 806-812, nicht aus dem title-Feld ---

void TestTrainingConversation::test_speaker_header_uses_the_original_role_name() {
    Ref<TrainingConversation> jiovan = _conversation("jiovan"_s, _character());
    jiovan->start();
    assert_true(_type(jiovan, "BERU"_s).has("DER ALTE"_s));
    Ref<TrainingConversation> questor = _conversation("questor"_s, _character());
    questor->start();
    assert_true(_type(questor, "BERU"_s).has("DER ELF"_s));
}

static const ClassBinder<TestTrainingConversation> binder_TestTrainingConversation(
    "TestTrainingConversation", "res://tests/test_training_conversation.gd", [](ClassInfo& c) {
        c.test(
            "test_start_returns_approach_line_and_keeps_active",
            &TestTrainingConversation::test_start_returns_approach_line_and_keeps_active);
        c.test("test_arnold_greeting_merges_the_last_line", &TestTrainingConversation::test_arnold_greeting_merges_the_last_line);
        c.test(
            "test_start_without_trainer_returns_no_answer_and_closes",
            &TestTrainingConversation::test_start_without_trainer_returns_no_answer_and_closes);
        c.test("test_unknown_keyword_returns_default_response", &TestTrainingConversation::test_unknown_keyword_returns_default_response);
        c.test("test_wied_ends_conversation", &TestTrainingConversation::test_wied_ends_conversation);
        c.test("test_empty_enter_also_ends_conversation", &TestTrainingConversation::test_empty_enter_also_ends_conversation);
        c.test("test_flavor_keyword_does_not_train", &TestTrainingConversation::test_flavor_keyword_does_not_train);
        c.test(
            "test_arnolds_flavor_answers_all_close_the_quote", &TestTrainingConversation::test_arnolds_flavor_answers_all_close_the_quote);
        c.test("test_closing_speech_never_overflows_the_window", &TestTrainingConversation::test_closing_speech_never_overflows_the_window);
        c.test("test_arnold_schwarzenegger_easter_egg", &TestTrainingConversation::test_arnold_schwarzenegger_easter_egg);
        c.test(
            "test_same_keyword_has_different_echoes_per_trainer",
            &TestTrainingConversation::test_same_keyword_has_different_echoes_per_trainer);
        c.test("test_ator_trai_offers_attack_or_parry_choice", &TestTrainingConversation::test_ator_trai_offers_attack_or_parry_choice);
        c.test(
            "test_ator_atta_applies_immediately_without_confirmation",
            &TestTrainingConversation::test_ator_atta_applies_immediately_without_confirmation);
        c.test("test_ator_para_reachable_directly_without_trai", &TestTrainingConversation::test_ator_para_reachable_directly_without_trai);
        c.test(
            "test_ator_can_switch_between_attack_and_parry_in_same_session",
            &TestTrainingConversation::test_ator_can_switch_between_attack_and_parry_in_same_session);
        c.test(
            "test_ator_trai_without_combat_points_shows_missing_points",
            &TestTrainingConversation::test_ator_trai_without_combat_points_shows_missing_points);
        c.test("test_ator_parry_caps_at_18", &TestTrainingConversation::test_ator_parry_caps_at_18);
        c.test("test_arnold_offer_enters_confirm_mode", &TestTrainingConversation::test_arnold_offer_enters_confirm_mode);
        c.test("test_arnold_decline_does_not_train", &TestTrainingConversation::test_arnold_decline_does_not_train);
        c.test("test_arnold_confirm_trains_strength", &TestTrainingConversation::test_arnold_confirm_trains_strength);
        c.test("test_questor_offer_has_a_page_break", &TestTrainingConversation::test_questor_offer_has_a_page_break);
        c.test(
            "test_questor_direct_keyword_asks_and_trains_dexterity",
            &TestTrainingConversation::test_questor_direct_keyword_asks_and_trains_dexterity);
        c.test("test_ueselguer_char_trains_charisma", &TestTrainingConversation::test_ueselguer_char_trains_charisma);
        c.test(
            "test_general_trainer_missing_points_blocks_before_confirm",
            &TestTrainingConversation::test_general_trainer_missing_points_blocks_before_confirm);
        c.test(
            "test_jiovan_qualifier_yes_ends_without_training", &TestTrainingConversation::test_jiovan_qualifier_yes_ends_without_training);
        c.test("test_jiovan_qualifier_no_then_offer_yes_trains", &TestTrainingConversation::test_jiovan_qualifier_no_then_offer_yes_trains);
        c.test("test_jiovan_narration_lines_are_yellow", &TestTrainingConversation::test_jiovan_narration_lines_are_yellow);
        c.test("test_jiovan_lets_the_player_think", &TestTrainingConversation::test_jiovan_lets_the_player_think);
        c.test(
            "test_jiovan_success_leaves_two_blank_lines_before_the_header",
            &TestTrainingConversation::test_jiovan_success_leaves_two_blank_lines_before_the_header);
        c.test(
            "test_jiovan_qualifier_no_then_offer_no_declines_with_na_schoen",
            &TestTrainingConversation::test_jiovan_qualifier_no_then_offer_no_declines_with_na_schoen);
        c.test(
            "test_repeated_yes_no_after_confirm_does_nothing", &TestTrainingConversation::test_repeated_yes_no_after_confirm_does_nothing);
        c.test("test_letters_ignored_while_confirm_pending", &TestTrainingConversation::test_letters_ignored_while_confirm_pending);
        c.test("test_interaction_locked_after_start", &TestTrainingConversation::test_interaction_locked_after_start);
        c.test(
            "test_repeated_training_across_visits_stops_exactly_at_cap",
            &TestTrainingConversation::test_repeated_training_across_visits_stops_exactly_at_cap);
        c.test(
            "test_speaker_header_uses_the_original_role_name", &TestTrainingConversation::test_speaker_header_uses_the_original_role_name);
    });

}  // namespace ddd
