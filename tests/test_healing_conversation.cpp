// Uebersetzt aus tests/test_healing_conversation.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/healing/healer_catalog.h"
#include "game/healing/healing_conversation.h"
#include "game/healing/healing_conversation_state.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Prueft HealingConversation (siehe docs/healing_system_analysis.md).
// Deckt Dialogstart, Schluesselwoerter, Preisbestaetigung, Erfolg,
// Ablehnung, Goldmangel, Mehrfachbehandlung und den gesicherten
// Negativbefund ab, dass auch bei voller Vitalitaet/ohne Gift bezahlt
// werden kann (Abschnitt 7.1).
class TestHealingConversation : public McpTestSuite {
    DDD_CLASS(TestHealingConversation, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character();
    Ref<HealingConversation> _conversation(String healer_id, Ref<CharacterData> character);
    TypedArray<String> _type(Ref<HealingConversation> conversation, String keyword);
    TypedArray<String> _texts(TypedArray<Ref<LocationDialogueStep>> steps);
    Array _kinds(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_start_returns_approach_line_and_keeps_active();
    void test_start_without_healer_returns_no_answer_and_closes();
    void test_unknown_keyword_returns_default_response();
    void test_wied_ends_conversation();
    void test_empty_enter_also_ends_conversation();
    void test_heil_menu_shows_options_without_effect_or_cost();
    void test_beru_flavor_default();
    void test_beru_flavor_castle_special();
    void test_beru_flavor_worthal_special();
    void test_rege_shows_price_and_enters_confirm();
    void test_entg_shows_price_and_enters_confirm();
    void test_confirm_yes_applies_vitality_treatment();
    void test_confirm_yes_applies_poison_treatment();
    void test_confirm_no_declines_without_changes();
    void test_not_enough_gold_shows_message_without_changes();
    void test_vitality_treatment_purchasable_at_full_vitality();
    void test_poison_treatment_purchasable_without_poison();
    void test_multiple_treatments_in_one_session();
    void test_letters_ignored_while_confirm_pending();
    void test_interaction_locked_after_start();
    void test_repeated_yes_no_after_confirm_does_nothing();
    void test_price_question_leaves_the_quote_open();
    void test_other_answers_close_the_quote();
    void test_typed_keyword_is_completed_on_screen();
    void test_no_line_exceeds_the_text_window_width();
    void test_two_blank_lines_before_nun_bist_du();
};

String TestHealingConversation::suite_name() {
    return "healing_conversation"_s;
}

Ref<CharacterData> TestHealingConversation::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 5;
    character->charisma = 10;
    character->gold = 100;
    character->vitality = 40;
    character->vitality_max = 100;
    character->poison_level = 5;
    return character;
}

Ref<HealingConversation> TestHealingConversation::_conversation(String healer_id, Ref<CharacterData> character) {
    return make<HealingConversation>(HealerCatalog::get_healer(healer_id), character);
}

// Die Gespraechsklasse liefert seit der Umstellung auf das originalgetreue
// Textfenster LocationDialogueStep statt Fliesstext (siehe
// docs/city_dialogue_text_window_plan.md). Fuer die inhaltlichen Pruefungen
// reichen die Textzeilen -- die Schrittarten pruefen eigene Tests unten.
TypedArray<String> TestHealingConversation::_type(Ref<HealingConversation> conversation, String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : keyword) {
        steps = conversation->handle_letter(letter);
    }
    return _texts(steps);
}

TypedArray<String> TestHealingConversation::_texts(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            out.append(step->text);
        }
    }
    return out;
}

Array TestHealingConversation::_kinds(TypedArray<Ref<LocationDialogueStep>> steps) {
    Array out;
    for (Ref<LocationDialogueStep> step : steps) {
        out.append(step->kind);
    }
    return out;
}

// --- Dialogstart ---

void TestHealingConversation::test_start_returns_approach_line_and_keeps_active() {
    Ref<HealingConversation> conversation = _conversation("hypochondrius"_s, _character());
    TypedArray<String> lines = _texts(conversation->start());
    assert_true(conversation->is_active);
    assert_eq(conversation->state->mode, HealingConversationState::Mode::KEYWORD_INPUT);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("HEILER"_s));
}

void TestHealingConversation::test_start_without_healer_returns_no_answer_and_closes() {
    Ref<HealingConversation> conversation = make<HealingConversation>(nullptr, _character());
    TypedArray<String> lines = _texts(conversation->start());
    assert_false(conversation->is_active);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("KEINE ANTWORT"_s));
}

// --- Schluesselwoerter: unbekannt, Abbruch, Infomenue ---

void TestHealingConversation::test_unknown_keyword_returns_default_response() {
    Ref<HealingConversation> conversation = _conversation("hypochondrius"_s, _character());
    conversation->start();
    TypedArray<String> lines = _type(conversation, "XXXX"_s);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("NICHTS SAGEN"_s));
    assert_true(conversation->is_active);
}

void TestHealingConversation::test_wied_ends_conversation() {
    Ref<HealingConversation> conversation = _conversation("hypochondrius"_s, _character());
    conversation->start();
    TypedArray<String> lines = _type(conversation, "WIED"_s);
    assert_false(conversation->is_active);
    assert_eq(conversation->state->mode, HealingConversationState::Mode::CLOSED);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("GESUND"_s));
    assert_true(" "_s.join(PackedStringArray(lines)).contains("ER WENDET SICH AB."_s));
}

void TestHealingConversation::test_empty_enter_also_ends_conversation() {
    Ref<HealingConversation> conversation = _conversation("hypochondrius"_s, _character());
    conversation->start();
    TypedArray<String> lines = _texts(conversation->handle_enter());
    assert_false(conversation->is_active);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("ER WENDET SICH AB."_s));
}

void TestHealingConversation::test_heil_menu_shows_options_without_effect_or_cost() {
    Ref<CharacterData> character = _character();
    Ref<HealingConversation> conversation = _conversation("hypochondrius"_s, character);
    conversation->start();
    TypedArray<String> lines = _type(conversation, "HEIL"_s);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("ENTGIFTEN"_s));
    assert_true(" "_s.join(PackedStringArray(lines)).contains("REGENERIEREN"_s));
    assert_eq(conversation->state->mode, HealingConversationState::Mode::KEYWORD_INPUT, "HEIL loest keine Bestaetigung aus"_s);
    assert_eq(character->gold, 100, "HEIL kostet nichts"_s);
    assert_eq(character->vitality, 40, "HEIL heilt nichts"_s);
}

void TestHealingConversation::test_beru_flavor_default() {
    Ref<HealingConversation> conversation = _conversation("simulantus"_s, _character());
    conversation->start();
    TypedArray<String> lines = _type(conversation, "BERU"_s);
    assert_eq(lines.slice(-2), array({"\"ICH BIN EIN"_s, "HEILER.\""_s}));
}

void TestHealingConversation::test_beru_flavor_castle_special() {
    Ref<HealingConversation> conversation = _conversation("hypochondrius"_s, _character());
    conversation->start();
    TypedArray<String> lines = _type(conversation, "BERU"_s);
    assert_eq(lines.slice(-2), array({"\"HEILEN IST MEIN"_s, "BERUF.\""_s}));
}

void TestHealingConversation::test_beru_flavor_worthal_special() {
    Ref<HealingConversation> conversation = _conversation("appendicus"_s, _character());
    conversation->start();
    TypedArray<String> lines = _type(conversation, "BERU"_s);
    assert_eq(lines.slice(-3), array({"\"ICH BIN DER"_s, "HEILER DIESER"_s, "STADT.\""_s}));
}

// --- ENTG/REGE: immer Preisfrage + J/N ---

void TestHealingConversation::test_rege_shows_price_and_enters_confirm() {
    Ref<HealingConversation> conversation = _conversation("hypochondrius"_s, _character());
    conversation->start();
    TypedArray<String> lines = _type(conversation, "REGE"_s);
    assert_eq(conversation->state->mode, HealingConversationState::Mode::CONFIRM);
    // 80 - 4*(10-5) = 60
    assert_true(" "_s.join(PackedStringArray(lines)).contains("60 GOLD"_s));
    assert_true(" "_s.join(PackedStringArray(lines)).contains("BEZAHLEN"_s));
}

void TestHealingConversation::test_entg_shows_price_and_enters_confirm() {
    Ref<HealingConversation> conversation = _conversation("hypochondrius"_s, _character());
    conversation->start();
    TypedArray<String> lines = _type(conversation, "ENTG"_s);
    assert_eq(conversation->state->mode, HealingConversationState::Mode::CONFIRM);
    // 4*5 - 10 = 10
    assert_true(" "_s.join(PackedStringArray(lines)).contains("10 GOLD"_s));
}

void TestHealingConversation::test_confirm_yes_applies_vitality_treatment() {
    Ref<CharacterData> character = _character();
    Ref<HealingConversation> conversation = _conversation("hypochondrius"_s, character);
    conversation->start();
    _type(conversation, "REGE"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
    assert_eq(character->vitality, character->vitality_max);
    assert_eq(character->gold, 40);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("GEHEILT"_s));
    assert_eq(conversation->state->mode, HealingConversationState::Mode::KEYWORD_INPUT);
}

void TestHealingConversation::test_confirm_yes_applies_poison_treatment() {
    Ref<CharacterData> character = _character();
    Ref<HealingConversation> conversation = _conversation("hypochondrius"_s, character);
    conversation->start();
    _type(conversation, "ENTG"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
    assert_eq(character->poison_level, 0);
    assert_eq(character->gold, 90);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("GEHEILT"_s));
}

void TestHealingConversation::test_confirm_no_declines_without_changes() {
    Ref<CharacterData> character = _character();
    Ref<HealingConversation> conversation = _conversation("hypochondrius"_s, character);
    conversation->start();
    _type(conversation, "REGE"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(false));
    assert_eq(character->vitality, 40);
    assert_eq(character->gold, 100);
    assert_eq(lines, array({"NA, DANN NICHT.\""_s}));
    assert_eq(conversation->state->mode, HealingConversationState::Mode::KEYWORD_INPUT);
}

void TestHealingConversation::test_not_enough_gold_shows_message_without_changes() {
    Ref<CharacterData> character = _character();
    character->gold = 5;
    Ref<HealingConversation> conversation = _conversation("hypochondrius"_s, character);
    conversation->start();
    _type(conversation, "ENTG"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
    assert_true(" "_s.join(PackedStringArray(lines)).contains("NICHT GENUG GOLD"_s));
    assert_eq(character->poison_level, 5);
    assert_eq(character->gold, 5);
}

// --- Gesicherter Negativbefund: Bezahlung auch ohne Bedarf ---

void TestHealingConversation::test_vitality_treatment_purchasable_at_full_vitality() {
    Ref<CharacterData> character = _character();
    character->vitality = character->vitality_max;
    Ref<HealingConversation> conversation = _conversation("hypochondrius"_s, character);
    conversation->start();
    _type(conversation, "REGE"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
    assert_true(" "_s.join(PackedStringArray(lines)).contains("GEHEILT"_s));
    assert_eq(character->gold, 40);
}

void TestHealingConversation::test_poison_treatment_purchasable_without_poison() {
    Ref<CharacterData> character = _character();
    character->poison_level = 0;
    Ref<HealingConversation> conversation = _conversation("hypochondrius"_s, character);
    conversation->start();
    _type(conversation, "ENTG"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
    assert_true(" "_s.join(PackedStringArray(lines)).contains("GEHEILT"_s));
    assert_eq(character->gold, 98, "Mindestpreis 2 wird trotzdem verlangt"_s);
}

// --- Mehrfachbehandlung ---

void TestHealingConversation::test_multiple_treatments_in_one_session() {
    Ref<CharacterData> character = _character();
    Ref<HealingConversation> conversation = _conversation("hypochondrius"_s, character);
    conversation->start();
    _type(conversation, "REGE"_s);
    conversation->handle_yes_no(true);
    _type(conversation, "ENTG"_s);
    conversation->handle_yes_no(true);
    assert_eq(character->vitality, character->vitality_max);
    assert_eq(character->poison_level, 0);
    assert_eq(character->gold, 30);
    assert_true(conversation->is_active, "Gespraech bleibt nach Mehrfachbehandlung offen"_s);
}

// --- Dialogsperre ---

void TestHealingConversation::test_letters_ignored_while_confirm_pending() {
    Ref<HealingConversation> conversation = _conversation("hypochondrius"_s, _character());
    conversation->start();
    _type(conversation, "REGE"_s);
    TypedArray<String> lines = _texts(conversation->handle_letter("A"_s));
    assert_eq(lines, Array(), "waehrend CONFIRM darf keine Schluesselworteingabe verarbeitet werden"_s);
}

void TestHealingConversation::test_interaction_locked_after_start() {
    Ref<HealingConversation> conversation = _conversation("hypochondrius"_s, _character());
    conversation->start();
    assert_true(conversation->state->interaction_locked);
}

void TestHealingConversation::test_repeated_yes_no_after_confirm_does_nothing() {
    Ref<CharacterData> character = _character();
    Ref<HealingConversation> conversation = _conversation("hypochondrius"_s, character);
    conversation->start();
    _type(conversation, "REGE"_s);
    conversation->handle_yes_no(true);
    Int gold_after_first = character->gold;
    TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
    assert_eq(lines, Array());
    assert_eq(character->gold, gold_after_first);
}

// --- Originalgetreue Textfensterdarstellung ---

// Z. 9001 endet mit `PRINT"DU BEZAHLEN?";` OHNE `%`: die Rede bleibt offen,
// weil die J/N-Antwort direkt dahinter erscheint. Ein frueher Fehler dieser
// Umstellung hatte hier ein schliessendes Anfuehrungszeichen gesetzt.
void TestHealingConversation::test_price_question_leaves_the_quote_open() {
    Ref<HealingConversation> conversation = _conversation("hypochondrius"_s, _character());
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : "REGE"_s) {
        steps = conversation->handle_letter(letter);
    }
    TypedArray<String> lines = _texts(steps);
    assert_eq(lines[lines.size() - 1], "DU BEZAHLEN?"_s);
    assert_eq(_kinds(steps)[_kinds(steps).size() - 1], LocationDialogueStep::Kind::ASK);
}

// Die uebrigen Antworten schliessen sehr wohl (`PRINT".%"` bzw. `...%`).
void TestHealingConversation::test_other_answers_close_the_quote() {
    Ref<HealingConversation> conversation = _conversation("hypochondrius"_s, _character());
    conversation->start();
    TypedArray<String> menu = _type(conversation, "HEIL"_s);
    assert_eq(menu[menu.size() - 1], "DU?\""_s);
    TypedArray<String> unknown = _type(conversation, "XXXX"_s);
    assert_eq(unknown[unknown.size() - 1], "SAGEN.\""_s);
}

// Das Original vervollstaendigt das getippte Wort auf dem Bildschirm
// (Z. 413/414/420/421/1030/1032/1038).
void TestHealingConversation::test_typed_keyword_is_completed_on_screen() {
    for (TypedArray<String> entry : array_of<TypedArray<String>>(
             {array_of<String>({"HEIL"_s, "EN"_s}), array_of<String>({"ENTG"_s, "IFTEN"_s}), array_of<String>({"REGE"_s, "NERIEREN"_s}),
              array_of<String>({"BERU"_s, "F?"_s}), array_of<String>({"NAME"_s, "?"_s})})) {
        Ref<HealingConversation> conversation = _conversation("hypochondrius"_s, _character());
        conversation->start();
        TypedArray<Ref<LocationDialogueStep>> steps;
        for (String letter : entry[0]) {
            steps = conversation->handle_letter(letter);
        }
        assert_eq(steps[0]->kind, LocationDialogueStep::Kind::APPEND);
        assert_eq(steps[0]->text, entry[1]);
    }
}

// Keine Zeile darf breiter als das 16 Zeichen breite Textfenster sein --
// der Umbruch dort ist rein zeichenbasiert.
void TestHealingConversation::test_no_line_exceeds_the_text_window_width() {
    Ref<CharacterData> character = _character();
    character->gold = 9999;
    Ref<HealingConversation> conversation = _conversation("appendicus"_s, character);
    TypedArray<String> collected;
    collected.append_array(_texts(conversation->start()));
    for (String keyword : array_of<String>({"HEIL"_s, "NAME"_s, "BERU"_s, "GESU"_s, "XXXX"_s, "REGE"_s})) {
        collected.append_array(_type(conversation, keyword));
    }
    collected.append_array(_texts(conversation->handle_yes_no(true)));
    collected.append_array(_type(conversation, "WIED"_s));
    assert_gt(collected.size(), 25);
    for (String line : collected) {
        assert_true(
            line.length() <= IngameScreen::MESSAGE_LOG_LINE_WIDTH, "Zeile '%s' ist %d Zeichen lang."_s % array({line, line.length()}));
    }
}

// Nr. 313, am G64-Original in Trisdic gemessen: nach `DU BEZAHLEN? J`
// stehen ZWEI Leerzeilen vor `NUN BIST DU` -- Z. 999 und das `SYS5681` am
// Ende von Z. 1036 (nach Klang und Blitz).
void TestHealingConversation::test_two_blank_lines_before_nun_bist_du() {
    Ref<CharacterData> character = _character();
    Ref<HealingConversation> conversation = _conversation("hypochondrius"_s, character);
    conversation->start();
    _type(conversation, "REGE"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    Int blanks = 0;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            assert_eq(step->text, "NUN BIST DU"_s, "erste Zeile nach den Leerzeilen"_s);
            break;
        }
        if (step->kind == LocationDialogueStep::Kind::BLANK) {
            blanks += 1;
        }
    }
    assert_eq(blanks, 2, "Leerzeilen vor NUN BIST DU"_s);
}

static const ClassBinder<TestHealingConversation> binder_TestHealingConversation(
    "TestHealingConversation", "res://tests/test_healing_conversation.gd", [](ClassInfo& c) {
        c.test(
            "test_start_returns_approach_line_and_keeps_active",
            &TestHealingConversation::test_start_returns_approach_line_and_keeps_active);
        c.test(
            "test_start_without_healer_returns_no_answer_and_closes",
            &TestHealingConversation::test_start_without_healer_returns_no_answer_and_closes);
        c.test("test_unknown_keyword_returns_default_response", &TestHealingConversation::test_unknown_keyword_returns_default_response);
        c.test("test_wied_ends_conversation", &TestHealingConversation::test_wied_ends_conversation);
        c.test("test_empty_enter_also_ends_conversation", &TestHealingConversation::test_empty_enter_also_ends_conversation);
        c.test(
            "test_heil_menu_shows_options_without_effect_or_cost",
            &TestHealingConversation::test_heil_menu_shows_options_without_effect_or_cost);
        c.test("test_beru_flavor_default", &TestHealingConversation::test_beru_flavor_default);
        c.test("test_beru_flavor_castle_special", &TestHealingConversation::test_beru_flavor_castle_special);
        c.test("test_beru_flavor_worthal_special", &TestHealingConversation::test_beru_flavor_worthal_special);
        c.test("test_rege_shows_price_and_enters_confirm", &TestHealingConversation::test_rege_shows_price_and_enters_confirm);
        c.test("test_entg_shows_price_and_enters_confirm", &TestHealingConversation::test_entg_shows_price_and_enters_confirm);
        c.test("test_confirm_yes_applies_vitality_treatment", &TestHealingConversation::test_confirm_yes_applies_vitality_treatment);
        c.test("test_confirm_yes_applies_poison_treatment", &TestHealingConversation::test_confirm_yes_applies_poison_treatment);
        c.test("test_confirm_no_declines_without_changes", &TestHealingConversation::test_confirm_no_declines_without_changes);
        c.test(
            "test_not_enough_gold_shows_message_without_changes",
            &TestHealingConversation::test_not_enough_gold_shows_message_without_changes);
        c.test(
            "test_vitality_treatment_purchasable_at_full_vitality",
            &TestHealingConversation::test_vitality_treatment_purchasable_at_full_vitality);
        c.test(
            "test_poison_treatment_purchasable_without_poison", &TestHealingConversation::test_poison_treatment_purchasable_without_poison);
        c.test("test_multiple_treatments_in_one_session", &TestHealingConversation::test_multiple_treatments_in_one_session);
        c.test("test_letters_ignored_while_confirm_pending", &TestHealingConversation::test_letters_ignored_while_confirm_pending);
        c.test("test_interaction_locked_after_start", &TestHealingConversation::test_interaction_locked_after_start);
        c.test(
            "test_repeated_yes_no_after_confirm_does_nothing", &TestHealingConversation::test_repeated_yes_no_after_confirm_does_nothing);
        c.test("test_price_question_leaves_the_quote_open", &TestHealingConversation::test_price_question_leaves_the_quote_open);
        c.test("test_other_answers_close_the_quote", &TestHealingConversation::test_other_answers_close_the_quote);
        c.test("test_typed_keyword_is_completed_on_screen", &TestHealingConversation::test_typed_keyword_is_completed_on_screen);
        c.test("test_no_line_exceeds_the_text_window_width", &TestHealingConversation::test_no_line_exceeds_the_text_window_width);
        c.test("test_two_blank_lines_before_nun_bist_du", &TestHealingConversation::test_two_blank_lines_before_nun_bist_du);
    });

}  // namespace ddd
