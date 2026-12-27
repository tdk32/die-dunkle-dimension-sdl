// Uebersetzt aus tests/test_cerfax_conversation.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/locations/cerfax_conversation.h"
#include "game/locations/cerfax_dialogue_data.h"
#include "game/locations/cerfax_dialogue_loader.h"

namespace ddd {

// Prueft den Gespraechsablauf mit Cerfax gegen die Original-Ausgabefolge aus
// ddd.twnb.prg (siehe docs/druid_cottage_dialogue_analysis.md). Jede
// Eingabemethode liefert `LocationDialogueStep`s -- Textzeilen, Leerzeilen,
// Wartepunkte und Eingabeaufforderungen in exakt der Reihenfolge, in der das
// Original sie ausgibt.
class TestCerfaxConversation : public McpTestSuite {
    DDD_CLASS(TestCerfaxConversation, McpTestSuite)
public:
    inline static const String DIALOGUE_PATH = "res://data/locations/cerfax_dialogue.json"_s;

    String suite_name() override;
    Ref<CerfaxDialogueData> _load_dialogue(double abort_chance = 0.0);
    TypedArray<Ref<LocationDialogueStep>> _type(Ref<CerfaxConversation> conversation, String word);
    TypedArray<String> _lines(TypedArray<Ref<LocationDialogueStep>> steps);
    TypedArray<String> _effect_ids(TypedArray<Ref<LocationDialogueStep>> steps);
    TypedArray<Int> _kinds(TypedArray<Ref<LocationDialogueStep>> steps);
    String _first_append(TypedArray<Ref<LocationDialogueStep>> steps);
    Ref<CerfaxConversation> _new_conversation(Ref<CerfaxDialogueData> dialogue = nullptr);
    void test_keyword_can_be_aborted_by_chance();
    void test_magic_receptivity_is_raised_on_greeting();
    void test_magic_receptivity_is_skipped_when_maximum_already_reached();
    void test_cat_answers_with_one_of_the_original_sounds();
    Int _line_count(TypedArray<Ref<LocationDialogueStep>> steps, String text);
    void test_typing_name_returns_echo_and_confirmed_answer();
    void test_answer_uses_original_roles_and_leading_blank_line();
    void test_drui_answer_contains_original_page_break();
    void test_unknown_keyword_returns_default_response();
    void test_insult_keyword_returns_insult_response();
    void test_heil_keyword_heals_player_and_emits_signal();
    void test_gesu_no_answer_triggers_heal();
    void test_gesu_yes_answer_does_not_heal();
    void test_glei_yes_tells_backstory_no_heal();
    void test_kris_ends_with_question_before_yes_no();
    void test_wied_ends_conversation();
    void test_enter_with_empty_buffer_defaults_to_wied();
    void test_enter_with_partial_buffer_is_ignored();
    void test_backspace_removes_last_letter();
    void test_start_with_forced_quick_answer_returns_greeting_and_name();
    void test_start_without_quick_answer_returns_only_greeting();
};

String TestCerfaxConversation::suite_name() {
    return "cerfax_conversation"_s;
}

// Die 5%-Abbruchchance (ddd.twnb.prg Z. 410) wuerde jeden Schluesselwort-Test
// sporadisch scheitern lassen -- sie wird hier abgeschaltet und in
// test_keyword_can_be_aborted_by_chance() gezielt erzwungen.
Ref<CerfaxDialogueData> TestCerfaxConversation::_load_dialogue(double abort_chance) {
    Ref<CerfaxDialogueLoader> loader = make<CerfaxDialogueLoader>();
    Ref<CerfaxDialogueData> data = loader->load_from_file(DIALOGUE_PATH);
    assert_true(data != nullptr, loader->last_error);
    data->abort_chance = abort_chance;
    return data;
}

TypedArray<Ref<LocationDialogueStep>> TestCerfaxConversation::_type(Ref<CerfaxConversation> conversation, String word) {
    TypedArray<Ref<LocationDialogueStep>> result;
    for (Int i = 0, i_end = word.length(); i < i_end; ++i) {
        result = conversation->handle_letter(word[i]);
    }
    return result;
}

// Nur die tatsaechlich gedruckten Textzeilen, ohne Leerzeilen/Steuerschritte.
TypedArray<String> TestCerfaxConversation::_lines(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            out.append(step->text);
        }
    }
    return out;
}

// Die Effekt-IDs der EFFECT-Schritte (Heilungsblitz, Magie-Empfaenglichkeit).
TypedArray<String> TestCerfaxConversation::_effect_ids(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::EFFECT) {
            out.append(step->text);
        }
    }
    return out;
}

TypedArray<Int> TestCerfaxConversation::_kinds(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<Int> out;
    for (Ref<LocationDialogueStep> step : steps) {
        out.append(step->kind);
    }
    return out;
}

String TestCerfaxConversation::_first_append(TypedArray<Ref<LocationDialogueStep>> steps) {
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::APPEND) {
            return step->text;
        }
    }
    return ""_s;
}

Ref<CerfaxConversation> TestCerfaxConversation::_new_conversation(Ref<CerfaxDialogueData> dialogue) {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    Ref<CerfaxConversation> conversation = make<CerfaxConversation>(dialogue != nullptr ? dialogue : _load_dialogue(), state);
    conversation->is_active = true;
    return conversation;
}

// Original Z. 410: mit 5 % Wahrscheinlichkeit verwirft der Druide das
// eingegebene Wort und verabschiedet sich -- Ergaenzung ist ein Leerzeichen
// statt "ERSEHEN.", der Antworttext derselbe wie bei "WIED".
void TestCerfaxConversation::test_keyword_can_be_aborted_by_chance() {
    Ref<CerfaxConversation> conversation = _new_conversation(_load_dialogue(1.0));
    TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, "KRIS"_s);
    assert_eq(_first_append(steps), " "_s);
    assert_eq(_lines(steps), array({"DER DRUIDE SAGT:"_s, "\"MEINE GEBETE"_s, "BEGLEITEN DICH.\""_s}));
    assert_eq(steps[steps.size() - 1]->kind, LocationDialogueStep::Kind::END);
    assert_false(conversation->is_active);
}

// Original Z. 401/1000-1006: liegt Stufe*25-26 ueber dem Astralmaximum, hebt
// Cerfax es ungefragt an und fuellt die Astralpunkte auf.
void TestCerfaxConversation::test_magic_receptivity_is_raised_on_greeting() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->level = 4;
    state->character->astral_energy_max = 10;
    state->character->astral_energy = 2;
    Ref<CerfaxDialogueData> dialogue = _load_dialogue();
    dialogue->quick_answer_chance = 1.0;
    Ref<CerfaxConversation> conversation = make<CerfaxConversation>(dialogue, state);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->start();
    // 4 * 25 - 26 = 74
    assert_eq(state->character->astral_energy_max, 74);
    assert_eq(state->character->astral_energy, 74);
    TypedArray<String> lines = _lines(steps);
    assert_eq(lines[2], "DER DRUIDE SAGT:"_s);
    assert_eq(lines[3], "\"OH, ICH SEHE,"_s);
    assert_eq(lines[5], "STUFE 4. DARUM"_s);
    assert_eq(lines[lines.size() - 1], "MAGIE.\""_s);
    assert_true(_effect_ids(steps).has(CerfaxConversation::EFFECT_MAGIC));
    // Die Kurzantwort entfaellt, obwohl ihre Chance auf 1.0 steht (Z. 1006
    // springt direkt zur Schluesselwortabfrage).
    assert_eq(_line_count(steps, "CERFAX.\""_s), 0);
    assert_eq(steps[steps.size() - 1]->kind, LocationDialogueStep::Kind::PROMPT);
}

void TestCerfaxConversation::test_magic_receptivity_is_skipped_when_maximum_already_reached() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->level = 2;
    state->character->astral_energy_max = 999;
    Ref<CerfaxDialogueData> dialogue = _load_dialogue();
    dialogue->quick_answer_chance = 0.0;
    Ref<CerfaxConversation> conversation = make<CerfaxConversation>(dialogue, state);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->start();
    assert_eq(state->character->astral_energy_max, 999);
    assert_eq(_lines(steps), array({"DU SPRICHST DEN"_s, "DRUIDEN AN."_s}));
    assert_false(_effect_ids(steps).has(CerfaxConversation::EFFECT_MAGIC));
}

// Original Z. 280-294: die Katzen antworten mit einem von vier Lauten und
// ohne Schluesselwortabfrage.
void TestCerfaxConversation::test_cat_answers_with_one_of_the_original_sounds() {
    Ref<CerfaxDialogueData> dialogue = _load_dialogue();
    Dictionary seen;
    for (Int seed_value = 0; seed_value < 40; ++seed_value) {
        Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
        rng->set_seed(seed_value);
        TypedArray<Ref<LocationDialogueStep>> steps = CerfaxConversation::build_cat_steps(dialogue, rng);
        TypedArray<String> lines = _lines(steps);
        assert_eq(lines[0], "DU SPRICHST"_s);
        assert_eq(lines[1], "EINE KATZE AN."_s);
        assert_eq(lines[2], "DIE KATZE SAGT:"_s);
        assert_eq(steps[steps.size() - 1]->kind, LocationDialogueStep::Kind::END);
        seen.set(lines[3], true);
    }
    assert_eq(seen.size(), 4, "Es muessen alle vier Laute vorkommen: %s"_s % array({seen.keys()}));
    for (String expected : array_of<String>({"\"MIAU!\""_s, "\"MAUNZ!\""_s, "\"FAUCH!\""_s, "\"SCHNURR!\""_s})) {
        assert_true(seen.has(expected), "Laut fehlt: %s"_s % expected);
    }
}

Int TestCerfaxConversation::_line_count(TypedArray<Ref<LocationDialogueStep>> steps, String text) {
    Int count = 0;
    for (String line : _lines(steps)) {
        if (line == text) {
            count += 1;
        }
    }
    return count;
}

void TestCerfaxConversation::test_typing_name_returns_echo_and_confirmed_answer() {
    Ref<CerfaxConversation> conversation = _new_conversation();
    TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, "NAME"_s);
    assert_eq(_first_append(steps), "?"_s);
    assert_eq(_lines(steps), array({"DER DRUIDE SAGT:"_s, "\"ICH BIN"_s, "CERFAX.\""_s}));
    assert_eq(conversation->input_buffer, ""_s);
    assert_true(conversation->is_active);
}

// Original Z. 950/952: erst `GOSUB300` (die Katzen ziehen), dann Leerzeile,
// gelbe Kopfzeile und die Rede -- die Rollen steuern spaeter die Farbgebung
// im Textfenster.
void TestCerfaxConversation::test_answer_uses_original_roles_and_leading_blank_line() {
    Ref<CerfaxConversation> conversation = _new_conversation();
    TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, "NAME"_s);
    assert_eq(steps[0]->kind, LocationDialogueStep::Kind::APPEND);
    assert_eq(steps[1]->kind, LocationDialogueStep::Kind::NPC_TURN);
    assert_eq(steps[2]->kind, LocationDialogueStep::Kind::BLANK);
    assert_eq(steps[3]->role, LocationDialogueStep::Role::HEADER);
    assert_eq(steps[4]->role, LocationDialogueStep::Role::SPEECH);
    assert_eq(steps[steps.size() - 1]->kind, LocationDialogueStep::Kind::PROMPT);
}

// Original Z. 460-463: nach "ZAUBERER." wartet das Original auf einen
// Tastendruck, bevor der Rest der Antwort erscheint.
void TestCerfaxConversation::test_drui_answer_contains_original_page_break() {
    Ref<CerfaxConversation> conversation = _new_conversation();
    TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, "DRUI"_s);
    assert_eq(_first_append(steps), "DE"_s);
    TypedArray<Int> kinds = _kinds(steps);
    assert_true(kinds.has(LocationDialogueStep::Kind::WAIT), "Wartepunkt fehlt"_s);
    assert_eq(
        _lines(steps), array(
                           {"DER DRUIDE SAGT:"_s, "\"WIR DRUIDEN"_s, "SIND WEISE ALTE"_s, "MAGIER, ABER"_s, "MEHR NATURVER-"_s,
                            "BUNDEN ALS DIE"_s, "ZAUBERER."_s, "WIR SEHEN, WIR"_s, "HEILEN UND"_s, "WIR HELFEN."_s}));
}

void TestCerfaxConversation::test_unknown_keyword_returns_default_response() {
    Ref<CerfaxConversation> conversation = _new_conversation();
    TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, "ZZZZ"_s);
    assert_eq(_first_append(steps), " "_s);
    assert_eq(_lines(steps), array({"DER DRUIDE SAGT:"_s, "\"DAMIT KANN"_s, "ICH DIR NICHT"_s, "WEITERHELFEN.\""_s}));
}

void TestCerfaxConversation::test_insult_keyword_returns_insult_response() {
    Ref<CerfaxConversation> conversation = _new_conversation();
    TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, "FICK"_s);
    assert_eq(_lines(steps), array({"DER DRUIDE SAGT:"_s, "\"DU BIST EIN"_s, "ALTES FERKEL!\""_s}));
}

void TestCerfaxConversation::test_heil_keyword_heals_player_and_emits_signal() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->set_player_hp(1);
    state->set_player_poison_factor(3);
    Ref<CerfaxConversation> conversation = make<CerfaxConversation>(_load_dialogue(), state);
    conversation->is_active = true;
    // GDScript-Lambdas erfassen lokale Variablen als Kopie, nicht als
    // Referenz -- ein Array als Zaehler-Behaelter umgeht das.
    Array heal_signal_count = array({0});
    conversation->heal_triggered.connect(lambda(this, [=, this]() mutable -> void { heal_signal_count.set(0, heal_signal_count[0] + 1); }));
    TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, "HEIL"_s);
    assert_eq(state->get_player_hp(), state->get_player_max_hp());
    assert_eq(state->get_player_poison_factor(), 0);
    assert_eq(heal_signal_count[0], 1);
    // Original Z. 504-516: der Bildschirmeffekt laeuft NACH der Textausgabe.
    assert_true(_effect_ids(steps).has(CerfaxConversation::EFFECT_HEAL));
    assert_eq(_lines(steps), array({"DER DRUIDE SAGT:"_s, "\"LASS MICH DICH"_s, "HEILEN...\""_s}));
}

void TestCerfaxConversation::test_gesu_no_answer_triggers_heal() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->set_player_hp(1);
    Ref<CerfaxConversation> conversation = make<CerfaxConversation>(_load_dialogue(), state);
    conversation->is_active = true;
    TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, "GESU"_s);
    assert_true(conversation->is_awaiting_yes_no);
    assert_eq(steps[steps.size() - 1]->kind, LocationDialogueStep::Kind::ASK);
    TypedArray<Ref<LocationDialogueStep>> answer_steps = conversation->handle_yes_no(false);
    assert_eq(_first_append(answer_steps), "N"_s);
    assert_eq(_lines(answer_steps), array({"LASS MICH DICH"_s, "HEILEN...\""_s}));
    assert_eq(state->get_player_hp(), state->get_player_max_hp());
    assert_false(conversation->is_awaiting_yes_no);
}

void TestCerfaxConversation::test_gesu_yes_answer_does_not_heal() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->set_player_hp(1);
    Ref<CerfaxConversation> conversation = make<CerfaxConversation>(_load_dialogue(), state);
    conversation->is_active = true;
    _type(conversation, "GESU"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    assert_eq(_first_append(steps), "J"_s);
    assert_eq(_lines(steps), array({"DAS FREUT MICH"_s, "FÜR DICH.\""_s}));
    assert_eq(state->get_player_hp(), 1);
}

void TestCerfaxConversation::test_glei_yes_tells_backstory_no_heal() {
    Ref<CerfaxConversation> conversation = _new_conversation();
    _type(conversation, "GLEI"_s);
    assert_true(conversation->is_awaiting_yes_no);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    TypedArray<String> lines = _lines(steps);
    assert_eq(lines[0], "EINST WAR UNSERE"_s);
    // Original Z. 481/486: zwei Wartepunkte innerhalb der Vorgeschichte.
    Int wait_count = 0;
    for (Int kind : _kinds(steps)) {
        if (kind == LocationDialogueStep::Kind::WAIT) {
            wait_count += 1;
        }
    }
    assert_eq(wait_count, 2);
    assert_false(conversation->is_awaiting_yes_no);
}

void TestCerfaxConversation::test_kris_ends_with_question_before_yes_no() {
    Ref<CerfaxConversation> conversation = _new_conversation();
    TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, "KRIS"_s);
    assert_true(conversation->is_awaiting_yes_no);
    TypedArray<String> lines = _lines(steps);
    assert_eq(lines[lines.size() - 2], "HAST DU DEN"_s);
    assert_eq(lines[lines.size() - 1], "SPLITTER?"_s);
    assert_eq(steps[steps.size() - 1]->kind, LocationDialogueStep::Kind::ASK);
}

void TestCerfaxConversation::test_wied_ends_conversation() {
    Ref<CerfaxConversation> conversation = _new_conversation();
    TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, "WIED"_s);
    assert_eq(_first_append(steps), "ERSEHEN."_s);
    assert_eq(_lines(steps), array({"DER DRUIDE SAGT:"_s, "\"MEINE GEBETE"_s, "BEGLEITEN DICH.\""_s}));
    assert_eq(steps[steps.size() - 1]->kind, LocationDialogueStep::Kind::END);
    assert_false(conversation->is_active);
}

// Original Z. 910: Enter ohne Eingabe schreibt "WIED" selbst in die
// Eingabezeile und behandelt es als Schluesselwort.
void TestCerfaxConversation::test_enter_with_empty_buffer_defaults_to_wied() {
    Ref<CerfaxConversation> conversation = _new_conversation();
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_enter();
    assert_eq(steps[0]->kind, LocationDialogueStep::Kind::APPEND);
    assert_eq(steps[0]->text, "WIED"_s);
    assert_eq(steps[1]->text, "ERSEHEN."_s);
    assert_eq(_lines(steps), array({"DER DRUIDE SAGT:"_s, "\"MEINE GEBETE"_s, "BEGLEITEN DICH.\""_s}));
    assert_false(conversation->is_active);
}

void TestCerfaxConversation::test_enter_with_partial_buffer_is_ignored() {
    Ref<CerfaxConversation> conversation = _new_conversation();
    conversation->handle_letter("N"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_enter();
    assert_true(steps.is_empty());
    assert_true(conversation->is_active);
    assert_eq(conversation->input_buffer, "N"_s);
}

void TestCerfaxConversation::test_backspace_removes_last_letter() {
    Ref<CerfaxConversation> conversation = _new_conversation();
    conversation->handle_letter("N"_s);
    conversation->handle_letter("A"_s);
    conversation->handle_backspace();
    assert_eq(conversation->input_buffer, "N"_s);
}

void TestCerfaxConversation::test_start_with_forced_quick_answer_returns_greeting_and_name() {
    Ref<CerfaxDialogueData> dialogue = _load_dialogue();
    dialogue->quick_answer_chance = 1.0;
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->astral_energy_max = 999;
    Ref<CerfaxConversation> conversation = make<CerfaxConversation>(dialogue, state);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->start();
    assert_eq(_lines(steps), array({"DU SPRICHST DEN"_s, "DRUIDEN AN."_s, "DER DRUIDE SAGT:"_s, "\"ICH BIN"_s, "CERFAX.\""_s}));
    assert_eq(steps[0]->role, LocationDialogueStep::Role::GREETING);
    assert_eq(steps[steps.size() - 1]->kind, LocationDialogueStep::Kind::PROMPT);
    assert_true(conversation->is_active);
}

void TestCerfaxConversation::test_start_without_quick_answer_returns_only_greeting() {
    Ref<CerfaxDialogueData> dialogue = _load_dialogue();
    dialogue->quick_answer_chance = 0.0;
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->astral_energy_max = 999;
    Ref<CerfaxConversation> conversation = make<CerfaxConversation>(dialogue, state);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->start();
    assert_eq(_lines(steps), array({"DU SPRICHST DEN"_s, "DRUIDEN AN."_s}));
    assert_eq(steps[steps.size() - 1]->kind, LocationDialogueStep::Kind::PROMPT);
    assert_true(conversation->is_active);
}

static const ClassBinder<TestCerfaxConversation> binder_TestCerfaxConversation(
    "TestCerfaxConversation", "res://tests/test_cerfax_conversation.gd", [](ClassInfo& c) {
        c.test("test_keyword_can_be_aborted_by_chance", &TestCerfaxConversation::test_keyword_can_be_aborted_by_chance);
        c.test("test_magic_receptivity_is_raised_on_greeting", &TestCerfaxConversation::test_magic_receptivity_is_raised_on_greeting);
        c.test(
            "test_magic_receptivity_is_skipped_when_maximum_already_reached",
            &TestCerfaxConversation::test_magic_receptivity_is_skipped_when_maximum_already_reached);
        c.test(
            "test_cat_answers_with_one_of_the_original_sounds", &TestCerfaxConversation::test_cat_answers_with_one_of_the_original_sounds);
        c.test(
            "test_typing_name_returns_echo_and_confirmed_answer",
            &TestCerfaxConversation::test_typing_name_returns_echo_and_confirmed_answer);
        c.test(
            "test_answer_uses_original_roles_and_leading_blank_line",
            &TestCerfaxConversation::test_answer_uses_original_roles_and_leading_blank_line);
        c.test("test_drui_answer_contains_original_page_break", &TestCerfaxConversation::test_drui_answer_contains_original_page_break);
        c.test("test_unknown_keyword_returns_default_response", &TestCerfaxConversation::test_unknown_keyword_returns_default_response);
        c.test("test_insult_keyword_returns_insult_response", &TestCerfaxConversation::test_insult_keyword_returns_insult_response);
        c.test("test_heil_keyword_heals_player_and_emits_signal", &TestCerfaxConversation::test_heil_keyword_heals_player_and_emits_signal);
        c.test("test_gesu_no_answer_triggers_heal", &TestCerfaxConversation::test_gesu_no_answer_triggers_heal);
        c.test("test_gesu_yes_answer_does_not_heal", &TestCerfaxConversation::test_gesu_yes_answer_does_not_heal);
        c.test("test_glei_yes_tells_backstory_no_heal", &TestCerfaxConversation::test_glei_yes_tells_backstory_no_heal);
        c.test("test_kris_ends_with_question_before_yes_no", &TestCerfaxConversation::test_kris_ends_with_question_before_yes_no);
        c.test("test_wied_ends_conversation", &TestCerfaxConversation::test_wied_ends_conversation);
        c.test("test_enter_with_empty_buffer_defaults_to_wied", &TestCerfaxConversation::test_enter_with_empty_buffer_defaults_to_wied);
        c.test("test_enter_with_partial_buffer_is_ignored", &TestCerfaxConversation::test_enter_with_partial_buffer_is_ignored);
        c.test("test_backspace_removes_last_letter", &TestCerfaxConversation::test_backspace_removes_last_letter);
        c.test(
            "test_start_with_forced_quick_answer_returns_greeting_and_name",
            &TestCerfaxConversation::test_start_with_forced_quick_answer_returns_greeting_and_name);
        c.test(
            "test_start_without_quick_answer_returns_only_greeting",
            &TestCerfaxConversation::test_start_without_quick_answer_returns_only_greeting);
    });

}  // namespace ddd
