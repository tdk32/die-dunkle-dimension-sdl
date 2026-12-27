// Uebersetzt aus tests/test_spell_learning_conversation.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/magic/spell_learning_conversation.h"
#include "game/magic_orders/spell_teacher_catalog.h"
#include "game/quests/npc_keyword_conversation.h"
#include "game/quests/npc_keyword_conversation_state.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Prueft den Zauberlernzweig (siehe
// docs/magic_orders_and_spell_learning_analysis.md Abschnitt 9) an dem Weg,
// den das Spiel nimmt: das Themenwort eines Lehrers (Z. 405-412) ist ein
// Zweig des gemeinsamen Schluesselwortverteilers, deshalb fuehrt
// NpcKeywordConversation das Gespraech und reicht die J/N-Tasten weiter.
//
// Deckt Dialogstart, Schluesselwoerter, Zauberbeschreibung, Klugheits-/
// Goldablehnung, exakte Grenzwerte, bereits bekannten Zauber, Rueckkehr
// zum Verteiler, Gespraechsende und Doppelschutz fuer Lehrer beider Orden
// ab -- und dass die Texte an den ORIGINAL-PRINT-Grenzen stehen, nicht als
// Fliesstext (Abweichung Nr. 114).
class TestSpellLearningConversation : public McpTestSuite {
    DDD_CLASS(TestSpellLearningConversation, McpTestSuite)
public:
    String suite_name() override;
    Ref<GameStateData> _state(Int gold = 1000, Int intelligence = 20);
    Ref<NpcKeywordConversation> _talk_to(String location_id, String npc_id, Ref<GameStateData> state);
    TypedArray<String> _texts(TypedArray<Ref<LocationDialogueStep>> steps);
    String _joined(TypedArray<Ref<LocationDialogueStep>> steps);
    TypedArray<String> _plain(TypedArray<Ref<LocationDialogueStep>> steps);
    TypedArray<Ref<LocationDialogueStep>> _type(Ref<NpcKeywordConversation> conversation, String keyword);
    Int _learning_state(Ref<NpcKeywordConversation> conversation);
    void test_start_at_teacher_returns_greeting_and_keeps_active();
    void test_spell_master_is_greeted_as_master_and_has_no_learning_branch();
    void test_black_tower_greeting_mentions_black_wizard();
    void test_correct_keyword_shows_topic_and_asks_for_interest();
    void test_every_learning_line_fits_the_message_window();
    void test_wrong_keyword_returns_default_response_and_stays_in_keyword_input();
    void test_another_teachers_keyword_is_rejected();
    void test_empty_input_enter_triggers_farewell();
    void test_wied_keyword_triggers_farewell();
    void test_declining_interest_returns_to_keyword_input();
    void test_insufficient_intelligence_is_denied_before_price_is_shown();
    void test_sufficient_intelligence_shows_price_prompt();
    void test_declining_price_returns_to_keyword_input_without_charge();
    void test_insufficient_gold_is_denied();
    void test_answers_are_followed_by_the_blank_lines_of_the_original();
    Int _blanks_before(TypedArray<Ref<LocationDialogueStep>> steps, String text);
    void test_successful_purchase_grants_spell_and_charges_gold();
    void test_only_two_spells_add_a_note_behind_the_astral_cost();
    void test_black_tower_successful_purchase();
    void test_exact_gold_and_exact_intelligence_boundaries_succeed();
    void test_a_known_spell_is_taught_again();
    void test_repeated_yes_after_purchase_does_not_double_charge();
    void test_after_a_purchase_the_distributor_answers_again();
    void test_repeated_enter_after_farewell_has_no_effect();
    void test_the_two_yes_no_questions_keep_the_original_trailing_space();
    void test_the_black_tower_carries_the_same_two_spaces();
    void test_lines_without_an_original_space_stay_bare();
};

String TestSpellLearningConversation::suite_name() {
    return "spell_learning_conversation"_s;
}

Ref<GameStateData> TestSpellLearningConversation::_state(Int gold, Int intelligence) {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    state->character->level = 5;
    state->character->intelligence = intelligence;
    state->character->charisma = 10;
    state->character->gold = gold;
    state->character->astral_energy = 50;
    state->character->astral_energy_max = 50;
    return state;
}

// Baut das Gespraech genauso auf wie
// MagicOrderController._begin_npc_keyword_conversation().
Ref<NpcKeywordConversation> TestSpellLearningConversation::_talk_to(String location_id, String npc_id, Ref<GameStateData> state) {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    Ref<CityMapData> map_data = loader->load_path("res://data/magic_orders/%s.json"_s % location_id);
    assert_true(map_data != nullptr, loader->last_error);
    Dictionary npc;
    for (Dictionary spawn : map_data->get_npc_spawns()) {
        if (to_string(spawn.get("npc_id"_s, ""_s)) == npc_id) {
            npc = spawn;
            break;
        }
    }
    assert_false(npc.is_empty(), "NPC %s fehlt in %s"_s % array({npc_id, location_id}));
    TypedArray<String> speaker_header;
    for (Variant line : each<Variant>(npc.get("speaker_header"_s, Array()))) {
        speaker_header.append(to_string(line));
    }
    TypedArray<String> greeting_lines;
    for (Variant line : each<Variant>(npc.get("greeting_lines"_s, Array()))) {
        greeting_lines.append(to_string(line));
    }
    Ref<NpcKeywordConversation> conversation = make<NpcKeywordConversation>(
        npc_id, location_id, to_string(npc.get("display_name"_s, ""_s)), state->character, state, speaker_header, false, greeting_lines);
    // Ohne festen Wurf waere jeder Test ein Muenzwurf (Z. 297).
    conversation->self_introduction_chance = 0.0;
    Ref<SpellTeacherData> teacher = SpellTeacherCatalog::get_teacher_for_npc(location_id, npc_id);
    if (teacher != nullptr) {
        conversation->attach_spell_teacher(teacher);
    }
    return conversation;
}

TypedArray<String> TestSpellLearningConversation::_texts(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            out.append(step->text);
        }
    }
    return out;
}

String TestSpellLearningConversation::_joined(TypedArray<Ref<LocationDialogueStep>> steps) {
    return " "_s.join(PackedStringArray(_texts(steps)));
}

// Wie _texts(), aber ohne das Original-Anfuehrungszeichen (`%` im
// Ortszeichensatz) am Blockanfang und -ende -- fuer Vergleiche, die die
// ZEILENGRENZE pruefen, nicht die Interpunktion des Rahmens.
TypedArray<String> TestSpellLearningConversation::_plain(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (String line : _texts(steps)) {
        out.append(line.replace(LocationDialogueStep::QUOTE_GLYPH, ""_s));
    }
    return out;
}

TypedArray<Ref<LocationDialogueStep>> TestSpellLearningConversation::_type(Ref<NpcKeywordConversation> conversation, String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (Int index = 0, index_end = keyword.length(); index < index_end; ++index) {
        steps = conversation->handle_letter(keyword.substr(index, 1));
    }
    return steps;
}

Int TestSpellLearningConversation::_learning_state(Ref<NpcKeywordConversation> conversation) {
    return conversation->spell_conversation->state;
}

// --- Dialogstart ---

void TestSpellLearningConversation::test_start_at_teacher_returns_greeting_and_keeps_active() {
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_ralph"_s, _state());
    TypedArray<String> lines = _texts(conversation->start());
    assert_true(conversation->is_active);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
    // Z. 280/282: drei Zeilen, nicht ein Satz.
    assert_eq(lines.slice(0, 3), array_of<String>({"DU SPRICHST"_s, "EINEN WEISSEN"_s, "ZAUBERER AN."_s}));
}

// Z. 281: der Meister wird anders angesprochen als die Adepten -- und er
// bekommt KEINEN Lernzweig (Z. 1010: er lehrt selbst keinen Zauber).
void TestSpellLearningConversation::test_spell_master_is_greeted_as_master_and_has_no_learning_branch() {
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_garthim"_s, _state());
    TypedArray<String> lines = _texts(conversation->start());
    assert_eq(lines.slice(0, 4), array_of<String>({"DU SPRICHST"_s, "DEN WEISSEN"_s, "ZAUBERMEISTER"_s, "AN."_s}));
    assert_true(conversation->spell_conversation == nullptr);
    assert_true(conversation->is_active);
}

void TestSpellLearningConversation::test_black_tower_greeting_mentions_black_wizard() {
    Ref<NpcKeywordConversation> conversation = _talk_to("black_tower"_s, "black_tower_ortwin"_s, _state());
    TypedArray<String> lines = _texts(conversation->start());
    assert_eq(lines.slice(0, 3), array_of<String>({"DU SPRICHST"_s, "EINEN SCHWARZEN"_s, "ZAUBERER AN."_s}));
}

// --- Schluesselwort ---

void TestSpellLearningConversation::test_correct_keyword_shows_topic_and_asks_for_interest() {
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_ralph"_s, _state());
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, "LICH"_s);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::SPELL_LEARNING);
    assert_eq(_learning_state(conversation), SpellLearningConversation::State::AWAITING_INTEREST);
    TypedArray<String> lines = _plain(steps);
    // Z. 2000-2003: acht Zeilen zu je hoechstens 16 Zeichen -- KEIN Fliesstext.
    assert_contains(lines, "DIES IST EIN"_s);
    assert_contains(lines, "RECHT EINFACHER"_s);
    // Z. 2003 heisst im Original "FACKEL WENN ES", ohne Komma.
    assert_contains(lines, "FACKEL WENN ES"_s);
    assert_contains(lines, "MÖCHTEST DU IHN"_s);
}

// Bewegliches Pruefmass zum Test darueber: keine Zeile darf breiter sein
// als das Meldungsfenster. Genau daran ist der alte Fliesstext gescheitert.
void TestSpellLearningConversation::test_every_learning_line_fits_the_message_window() {
    for (TypedArray<String> location : array_of<TypedArray<String>>(
             {array_of<String>({"white_circle"_s, "white_circle_ralph"_s, "LICH"_s}),
              array_of<String>({"black_tower"_s, "black_tower_ortwin"_s, "DONN"_s})})) {
        Ref<NpcKeywordConversation> conversation = _talk_to(location[0], location[1], _state());
        conversation->start();
        TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, location[2]);
        steps.append_array(conversation->handle_spell_learning_yes_no(true));
        steps.append_array(conversation->handle_spell_learning_yes_no(true));
        TypedArray<String> lines = _texts(steps);
        assert_true(lines.size() > 20, "%s: nur %d Zeilen"_s % array({location[1], lines.size()}));
        for (String line : lines) {
            assert_true(
                line.length() <= IngameScreen::MESSAGE_LOG_LINE_WIDTH,
                "%s: '%s' ist %d Zeichen"_s % array({location[1], line, line.length()}));
        }
    }
}

void TestSpellLearningConversation::test_wrong_keyword_returns_default_response_and_stays_in_keyword_input() {
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_ralph"_s, _state());
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, "XYZQ"_s);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
    assert_true(_joined(steps).contains("DAZU KANN"_s));
}

// Z. 405-412 binden jedes Themenwort an EINE Rollennummer.
void TestSpellLearningConversation::test_another_teachers_keyword_is_rejected() {
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_ralph"_s, _state());
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, "ENTG"_s);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
    assert_true(_joined(steps).contains("DAZU KANN"_s));
}

void TestSpellLearningConversation::test_empty_input_enter_triggers_farewell() {
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_ralph"_s, _state());
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_enter();
    assert_false(conversation->is_active);
    // Z. 880/881, an den Original-Grenzen.
    assert_contains(_plain(steps), "ICH MUSS JETZT"_s);
    assert_contains(_plain(steps), "MEDITIEREN. GEH"_s);
}

void TestSpellLearningConversation::test_wied_keyword_triggers_farewell() {
    Ref<NpcKeywordConversation> conversation = _talk_to("black_tower"_s, "black_tower_ortwin"_s, _state());
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, "WIED"_s);
    assert_false(conversation->is_active);
    assert_contains(_plain(steps), "ER WENDET SICH"_s);
}

// --- Interessefrage ---

void TestSpellLearningConversation::test_declining_interest_returns_to_keyword_input() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_ralph"_s, state);
    conversation->start();
    _type(conversation, "LICH"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_spell_learning_yes_no(false);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
    // Z. 2005/2006.
    assert_contains(_plain(steps), "JEDER GUTE"_s);
    assert_contains(_plain(steps), "ZAUBERER MUSS"_s);
    assert_eq(state->character->gold, 1000);
}

void TestSpellLearningConversation::test_insufficient_intelligence_is_denied_before_price_is_shown() {
    // Ralph verlangt Klugheit 8 (DATA 50000).
    Ref<GameStateData> state = _state(1000, 7);
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_ralph"_s, state);
    conversation->start();
    _type(conversation, "LICH"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_spell_learning_yes_no(true);
    assert_contains(_plain(steps), "DU BIST LEIDER"_s);
    assert_contains(_plain(steps), "NICHT KLUG"_s);
    assert_false(_joined(steps).contains("GIB MIR"_s));
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
    assert_eq(state->character->gold, 1000);
}

void TestSpellLearningConversation::test_sufficient_intelligence_shows_price_prompt() {
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_ralph"_s, _state());
    conversation->start();
    _type(conversation, "LICH"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_spell_learning_yes_no(true);
    assert_eq(_learning_state(conversation), SpellLearningConversation::State::AWAITING_PRICE);
    // Z. 2020: der Preis steht MIT der Zahl in der ersten Zeile. Das
    // Leerzeichen dahinter ist der Nachlaufplatz, den BASIC hinter jede
    // gedruckte Zahl setzt (`PRINT"GIB MIR"Z;`) -- unsichtbar, weil
    // `SYS5681` die Zeile danach umbricht, aber Teil des Originaltextes.
    assert_contains(_plain(steps), "GIB MIR 50 "_s);
    assert_contains(_plain(steps), "GOLDSTÜCKE, DANN"_s);
}

void TestSpellLearningConversation::test_declining_price_returns_to_keyword_input_without_charge() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_ralph"_s, state);
    conversation->start();
    _type(conversation, "LICH"_s);
    conversation->handle_spell_learning_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_spell_learning_yes_no(false);
    // Z. 2022 springt auf Z. 2005 -- derselbe Absagetext.
    assert_contains(_plain(steps), "JEDER GUTE"_s);
    assert_eq(state->character->gold, 1000);
    assert_false(state->character->known_spell_ids.has(1));
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
}

void TestSpellLearningConversation::test_insufficient_gold_is_denied() {
    Ref<GameStateData> state = _state(10);
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_ralph"_s, state);
    conversation->start();
    _type(conversation, "LICH"_s);
    conversation->handle_spell_learning_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_spell_learning_yes_no(true);
    assert_contains(_plain(steps), "DU HAST NICHT"_s);
    assert_contains(_plain(steps), "GENUG GOLD!"_s);
    assert_eq(state->character->gold, 10);
    assert_false(state->character->known_spell_ids.has(1));
}

// Nr. 368: Z. 999 setzt nach jeder J/N-Antwort eine Leerzeile, Z. 2030 vor
// dem Dank eine zweite.
void TestSpellLearningConversation::test_answers_are_followed_by_the_blank_lines_of_the_original() {
    Ref<NpcKeywordConversation> declined = _talk_to("white_circle"_s, "white_circle_ralph"_s, _state());
    declined->start();
    _type(declined, "LICH"_s);
    assert_eq(_blanks_before(declined->handle_spell_learning_yes_no(false), "JEDER GUTE"_s), 1);
    Ref<NpcKeywordConversation> bought = _talk_to("white_circle"_s, "white_circle_ralph"_s, _state());
    bought->start();
    _type(bought, "LICH"_s);
    assert_eq(_blanks_before(bought->handle_spell_learning_yes_no(true), "GIB MIR 50 "_s), 1);
    assert_eq(_blanks_before(bought->handle_spell_learning_yes_no(true), "DANKE, ALSO DER"_s), 2);
}

Int TestSpellLearningConversation::_blanks_before(TypedArray<Ref<LocationDialogueStep>> steps, String text) {
    Int count = 0;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->text == text) {
            return count;
        }
        count = step->kind == LocationDialogueStep::Kind::BLANK ? count + 1 : 0;
    }
    return -1;
}

// --- Erfolgreicher Kauf ---

void TestSpellLearningConversation::test_successful_purchase_grants_spell_and_charges_gold() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_ralph"_s, state);
    conversation->start();
    _type(conversation, "LICH"_s);
    conversation->handle_spell_learning_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_spell_learning_yes_no(true);
    assert_eq(state->character->gold, 950);
    assert_true(state->character->known_spell_ids.has(1));
    TypedArray<String> lines = _plain(steps);
    // Z. 2030 + Rezept + Z. 2050, alles an den Original-Grenzen.
    assert_contains(lines, "DANKE, ALSO DER"_s);
    assert_contains(lines, "DU BENÖTIGST NUR"_s);
    assert_contains(lines, "DIE BESCHWÖRUNG"_s);
    // Z. 2050 `PRINT"KOSTET DICH"KP(H-2);` -- wieder der Nachlaufplatz.
    assert_contains(lines, "KOSTET DICH 2 "_s);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
}

// Z. 2060/2070: nur ENTGIFTUNG und WUNDERHEILUNG haben einen Zusatz hinter
// den Astralpunkten. Bewegliches Pruefmass -- ohne den Gegenfall bewiese
// der Test nur, dass irgendein Text kommt.
void TestSpellLearningConversation::test_only_two_spells_add_a_note_behind_the_astral_cost() {
    Ref<GameStateData> state = _state(5000);
    Ref<NpcKeywordConversation> poison = _talk_to("white_circle"_s, "white_circle_jaanth"_s, state);
    poison->start();
    _type(poison, "ENTG"_s);
    poison->handle_spell_learning_yes_no(true);
    TypedArray<String> poison_lines = _plain(poison->handle_spell_learning_yes_no(true));
    assert_contains(poison_lines, "UND 2 WEITERE"_s);
    assert_contains(poison_lines, "FÜR JEDEN GRAD"_s);
    Ref<NpcKeywordConversation> shield = _talk_to("white_circle"_s, "white_circle_schmendrik"_s, state);
    shield->start();
    _type(shield, "SCHU"_s);
    shield->handle_spell_learning_yes_no(true);
    TypedArray<String> shield_lines = _plain(shield->handle_spell_learning_yes_no(true));
    assert_false(" "_s.join(PackedStringArray(shield_lines)).contains("UND 2 WEITERE"_s));
    assert_false(" "_s.join(PackedStringArray(shield_lines)).contains("UND DIE HÖHE DER"_s));
}

void TestSpellLearningConversation::test_black_tower_successful_purchase() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _talk_to("black_tower"_s, "black_tower_ortwin"_s, state);
    conversation->start();
    _type(conversation, "DONN"_s);
    conversation->handle_spell_learning_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_spell_learning_yes_no(true);
    assert_eq(state->character->gold, 900);
    assert_true(state->character->known_spell_ids.has(9));
    assert_contains(_plain(steps), "HEULT EIN BLAUER"_s);
}

void TestSpellLearningConversation::test_exact_gold_and_exact_intelligence_boundaries_succeed() {
    Ref<GameStateData> state = _state(50, 8);
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_ralph"_s, state);
    conversation->start();
    _type(conversation, "LICH"_s);
    conversation->handle_spell_learning_yes_no(true);
    conversation->handle_spell_learning_yes_no(true);
    assert_eq(state->character->gold, 0);
    assert_true(state->character->known_spell_ids.has(1));
}

// Nr. 442: der Lehrer erklaert einen bekannten Zauber gegen Gold noch einmal
// -- der einzige Weg, das Rezept ein zweites Mal zu hoeren.
void TestSpellLearningConversation::test_a_known_spell_is_taught_again() {
    Ref<GameStateData> state = _state();
    state->character->known_spell_ids = array_of<Int>({1});
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_ralph"_s, state);
    conversation->start();
    _type(conversation, "LICH"_s);
    conversation->handle_spell_learning_yes_no(true);
    assert_contains(_plain(conversation->handle_spell_learning_yes_no(true)), "SPRUCH GEHT SO:"_s);
    assert_eq(state->character->gold, 950);
}

void TestSpellLearningConversation::test_repeated_yes_after_purchase_does_not_double_charge() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_ralph"_s, state);
    conversation->start();
    _type(conversation, "LICH"_s);
    conversation->handle_spell_learning_yes_no(true);
    conversation->handle_spell_learning_yes_no(true);
    assert_eq(state->character->gold, 950);
    TypedArray<Ref<LocationDialogueStep>> again = conversation->handle_spell_learning_yes_no(true);
    assert_true(again.is_empty(), "ausserhalb SPELL_LEARNING wirkungslos"_s);
    assert_eq(state->character->gold, 950);
    assert_eq(state->character->known_spell_ids.count(1), 1);
}

// GOTO400: nach dem Kauf beantwortet der Lehrer wieder JEDES Wort.
void TestSpellLearningConversation::test_after_a_purchase_the_distributor_answers_again() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_ralph"_s, state);
    conversation->start();
    _type(conversation, "LICH"_s);
    conversation->handle_spell_learning_yes_no(true);
    conversation->handle_spell_learning_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, "NAME"_s);
    [&] {
        const bool part1 = _joined(steps).contains("RALPH"_s);
        const String part2 = "%s"_s % array({_texts(steps)});
        return assert_true(part1, part2);
    }();
}

void TestSpellLearningConversation::test_repeated_enter_after_farewell_has_no_effect() {
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_ralph"_s, _state());
    conversation->start();
    conversation->handle_enter();
    assert_false(conversation->is_active);
    assert_true(conversation->handle_enter().is_empty());
}

// --- Abweichung Nr. 214.3: das Nachlaufleerzeichen vor der J/N-Antwort ---
//
// `twnk`/`twnl` Z. 2004 `PRINT"ERLERNEN? ";:GOSUB970` und Z. 2021
// `PRINT"DICH, JA? ";:GOSUB970`: das Leerzeichen steht VOR dem
// Eingabecursor und ist damit sichtbar -- der getippte Buchstabe
// erscheint eine Stelle weiter rechts als ohne. Beide Fragen sind die
// einzigen der Magierorden, die es tragen.
//
// Auf dem Schirm stehen deshalb ZWEI Leerzeichen: das aus dem PRINT und
// das aus Z. 970 `PRINT" {05}{C7}{9D}";`, das der Port in
// `begin_inline_input()` selbst anhaengt. Ein einzelnes waere die
// Schreibweise von Z. 980 (`"VERKAUFEN? {05}{C7}{9D}"` ohne GOSUB970) --
// genau der Unterschied, den Nr. 214.3 erhebt.
//
// Geprueft wird hier der SCHRITT, nicht der Schirm: er traegt das eine
// Leerzeichen aus dem PRINT-Literal, das zweite kommt erst beim Rendern
// dazu. `SpellLearningConversation._ask_steps()` hat bis 2026-09-02 ein
// eigenes angehaengt -- als Ersatz fuer das, was in den Daten fehlte.
// Diese Kompensation ist entfernt, sonst waeren es jetzt drei.

void TestSpellLearningConversation::test_the_two_yes_no_questions_keep_the_original_trailing_space() {
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_ralph"_s, _state());
    conversation->start();
    TypedArray<String> interest = _plain(_type(conversation, "LICH"_s));
    assert_contains(interest, "ERLERNEN? "_s);
    TypedArray<String> price = _plain(conversation->handle_spell_learning_yes_no(true));
    assert_contains(price, "DICH, JA? "_s);
}

// Beide Orden lesen dieselbe Tabelle, aber je einen eigenen Eintrag --
// ohne den zweiten Orden bewiese der Test nur die halbe Datei.
void TestSpellLearningConversation::test_the_black_tower_carries_the_same_two_spaces() {
    Ref<NpcKeywordConversation> conversation = _talk_to("black_tower"_s, "black_tower_fuchar"_s, _state());
    conversation->start();
    TypedArray<String> interest = _plain(_type(conversation, "FEUE"_s));
    assert_contains(interest, "ERLERNEN? "_s);
    TypedArray<String> price = _plain(conversation->handle_spell_learning_yes_no(true));
    assert_contains(price, "DICH, JA? "_s);
}

// Bewegliches Pruefmass: wo das Original KEIN Leerzeichen druckt, darf der
// Port auch keines haben. Ohne diesen Gegenfall waere jede Zeile mit
// angehaengtem Leerzeichen gruen.
void TestSpellLearningConversation::test_lines_without_an_original_space_stay_bare() {
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_ralph"_s, _state());
    conversation->start();
    TypedArray<String> lines = _plain(_type(conversation, "LICH"_s));
    lines.append_array(_plain(conversation->handle_spell_learning_yes_no(true)));
    lines.append_array(_plain(conversation->handle_spell_learning_yes_no(true)));
    Array expected_with_space = array({"ERLERNEN? "_s, "DICH, JA? "_s});
    for (String line : lines) {
        if (line.is_empty() || expected_with_space.has(line)) {
            continue;
        }
        // Die Zahlenzeilen tragen den BASIC-Nachlaufplatz hinter der Zahl
        // (Z. 2020/2050) -- der ist am Zeilenende unsichtbar, aber echt.
        if (line.begins_with("GIB MIR "_s) || line.begins_with("KOSTET DICH "_s)) {
            continue;
        }
        assert_false(line.ends_with(" "_s), "unerwartetes Leerzeichen: '%s'"_s % line);
    }
}

static const ClassBinder<TestSpellLearningConversation> binder_TestSpellLearningConversation(
    "TestSpellLearningConversation", "res://tests/test_spell_learning_conversation.gd", [](ClassInfo& c) {
        c.test(
            "test_start_at_teacher_returns_greeting_and_keeps_active",
            &TestSpellLearningConversation::test_start_at_teacher_returns_greeting_and_keeps_active);
        c.test(
            "test_spell_master_is_greeted_as_master_and_has_no_learning_branch",
            &TestSpellLearningConversation::test_spell_master_is_greeted_as_master_and_has_no_learning_branch);
        c.test(
            "test_black_tower_greeting_mentions_black_wizard",
            &TestSpellLearningConversation::test_black_tower_greeting_mentions_black_wizard);
        c.test(
            "test_correct_keyword_shows_topic_and_asks_for_interest",
            &TestSpellLearningConversation::test_correct_keyword_shows_topic_and_asks_for_interest);
        c.test(
            "test_every_learning_line_fits_the_message_window",
            &TestSpellLearningConversation::test_every_learning_line_fits_the_message_window);
        c.test(
            "test_wrong_keyword_returns_default_response_and_stays_in_keyword_input",
            &TestSpellLearningConversation::test_wrong_keyword_returns_default_response_and_stays_in_keyword_input);
        c.test("test_another_teachers_keyword_is_rejected", &TestSpellLearningConversation::test_another_teachers_keyword_is_rejected);
        c.test("test_empty_input_enter_triggers_farewell", &TestSpellLearningConversation::test_empty_input_enter_triggers_farewell);
        c.test("test_wied_keyword_triggers_farewell", &TestSpellLearningConversation::test_wied_keyword_triggers_farewell);
        c.test(
            "test_declining_interest_returns_to_keyword_input",
            &TestSpellLearningConversation::test_declining_interest_returns_to_keyword_input);
        c.test(
            "test_insufficient_intelligence_is_denied_before_price_is_shown",
            &TestSpellLearningConversation::test_insufficient_intelligence_is_denied_before_price_is_shown);
        c.test(
            "test_sufficient_intelligence_shows_price_prompt",
            &TestSpellLearningConversation::test_sufficient_intelligence_shows_price_prompt);
        c.test(
            "test_declining_price_returns_to_keyword_input_without_charge",
            &TestSpellLearningConversation::test_declining_price_returns_to_keyword_input_without_charge);
        c.test("test_insufficient_gold_is_denied", &TestSpellLearningConversation::test_insufficient_gold_is_denied);
        c.test(
            "test_answers_are_followed_by_the_blank_lines_of_the_original",
            &TestSpellLearningConversation::test_answers_are_followed_by_the_blank_lines_of_the_original);
        c.test(
            "test_successful_purchase_grants_spell_and_charges_gold",
            &TestSpellLearningConversation::test_successful_purchase_grants_spell_and_charges_gold);
        c.test(
            "test_only_two_spells_add_a_note_behind_the_astral_cost",
            &TestSpellLearningConversation::test_only_two_spells_add_a_note_behind_the_astral_cost);
        c.test("test_black_tower_successful_purchase", &TestSpellLearningConversation::test_black_tower_successful_purchase);
        c.test(
            "test_exact_gold_and_exact_intelligence_boundaries_succeed",
            &TestSpellLearningConversation::test_exact_gold_and_exact_intelligence_boundaries_succeed);
        c.test("test_a_known_spell_is_taught_again", &TestSpellLearningConversation::test_a_known_spell_is_taught_again);
        c.test(
            "test_repeated_yes_after_purchase_does_not_double_charge",
            &TestSpellLearningConversation::test_repeated_yes_after_purchase_does_not_double_charge);
        c.test(
            "test_after_a_purchase_the_distributor_answers_again",
            &TestSpellLearningConversation::test_after_a_purchase_the_distributor_answers_again);
        c.test(
            "test_repeated_enter_after_farewell_has_no_effect",
            &TestSpellLearningConversation::test_repeated_enter_after_farewell_has_no_effect);
        c.test(
            "test_the_two_yes_no_questions_keep_the_original_trailing_space",
            &TestSpellLearningConversation::test_the_two_yes_no_questions_keep_the_original_trailing_space);
        c.test(
            "test_the_black_tower_carries_the_same_two_spaces",
            &TestSpellLearningConversation::test_the_black_tower_carries_the_same_two_spaces);
        c.test(
            "test_lines_without_an_original_space_stay_bare",
            &TestSpellLearningConversation::test_lines_without_an_original_space_stay_bare);
    });

}  // namespace ddd
