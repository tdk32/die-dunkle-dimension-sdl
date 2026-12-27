// Uebersetzt aus tests/test_fire_castle_conversation.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/fire_castle/fire_castle_conversation.h"
#include "game/fire_castle/fire_castle_dialogue_data.h"
#include "game/fire_castle/fire_castle_dialogue_loader.h"
#include "game/quests/game_flag_state.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Gespraeche in Burg Fulgar (ddd.twno.prg Z. 297, 400-449, 800-999,
// 1000-1128, 2000-2434). Siehe docs/fire_castle_analysis.md Abschnitt 3/11.
//
// Die Zufallsanteile des Originals (50 % Selbstvorstellung, 5 % Abbruch)
// werden ueber einen gesetzten RNG-Seed stillgelegt, damit die Tests
// deterministisch sind -- dasselbe Muster wie in den Stadt-Suiten.
class TestFireCastleConversation : public McpTestSuite {
    DDD_CLASS(TestFireCastleConversation, McpTestSuite)
public:
    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<FireCastleDialogueData> _dialogue();
    Ref<GameStateData> _game_state();
    void _cleanup();
    Ref<FireCastleConversation> _conversation(String role, Dictionary conditions = Dictionary(), Ref<GameStateData> game_state = nullptr);
    Array _texts(Array steps);
    Array _kinds(Array steps);
    Array _say(Ref<FireCastleConversation> conversation, String keyword);
    void test_dialogue_file_loads_with_all_topics_and_scenes();
    void test_speaker_header_is_two_lines_per_role();
    void test_fulgar_briefing_follows_the_g64_wording_and_page_break();
    void test_shared_pages_are_resolved_by_the_loader();
    void test_insult_filter_matches_the_original_words();
    void test_servant_conversation_starts_with_the_keyword_prompt();
    void test_self_intro_replaces_the_prompt_when_the_roll_hits();
    void test_waec_completes_the_typed_word_and_answers();
    void test_burg_asks_the_guard_question_across_a_page_break();
    void test_burg_no_sends_the_player_to_the_castellan();
    void test_burg_answers_differently_for_the_castellan();
    void test_feue_answers_the_stable_hand_about_his_lizards_from_the_start();
    void test_the_stable_hand_keeps_that_answer_after_krolocs_death();
    void test_the_guard_still_gets_the_long_lecture_while_kroloc_is_alive();
    void test_reit_only_answers_while_the_fire_lizard_is_there();
    void test_unknown_keyword_gets_the_default_answer();
    void test_insult_gets_the_ferkel_answer();
    void test_wied_ends_the_conversation_with_the_farewell();
    void test_enter_on_an_empty_buffer_sends_wied();
    void test_backspace_removes_one_letter();
    void test_abort_chance_discards_the_keyword_and_says_goodbye();
    void test_fulgar_greets_the_player_by_name();
    void test_fulgar_never_shows_the_keyword_prompt();
    void test_fulgar_quest_chain_runs_through_three_yes_no_gates();
    void test_both_tkul_branches_reach_the_quest_briefing();
    void test_declining_the_quest_ends_in_the_insult();
    void test_fulgar_grants_the_fire_ring_after_krolocs_death();
    void test_accepting_the_ring_grants_no_gold();
    void test_haggling_once_grants_exactly_500_gold();
    void test_haggling_twice_grants_nothing();
    void test_fulgar_welcomes_the_ring_bearer_at_home();
    void test_fulgar_lectures_about_the_borrowed_lizard();
    void test_every_fulgar_scene_has_a_valid_continuation();
    void test_no_dialogue_line_exceeds_the_text_window_width();
    Int _assert_pages_fit(TypedArray<PackedStringArray> pages, String label, bool first_line_gets_quote);
    void test_the_briefing_page_break_carries_one_blank_line();
    void test_the_ring_handover_page_break_carries_two_blank_lines();
    void test_an_ordinary_page_break_carries_no_blank_line();
    void test_fulgar_blank_lines_follow_the_listing();
};

String TestFireCastleConversation::suite_name() {
    return "fire_castle_conversation"_s;
}

Ref<FireCastleDialogueData> TestFireCastleConversation::_dialogue() {
    Ref<FireCastleDialogueLoader> loader = make<FireCastleDialogueLoader>();
    Ref<FireCastleDialogueData> data = loader->load_from_file();
    assert_true(data != nullptr, loader->last_error);
    return data;
}

Ref<GameStateData> TestFireCastleConversation::_game_state() {
    Ref<SceneTree> tree = cast<SceneTree>(Engine::get_main_loop());
    Ref<GameStateData> existing = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        existing->reset_for_tests();
        existing->begin_new_game();
        return existing;
    }
    _created_game_state = make<GameStateData>();
    _created_game_state->name = "GameState"_s;
    tree->root->add_child(_created_game_state);
    _created_game_state->begin_new_game();
    return _created_game_state;
}

void TestFireCastleConversation::_cleanup() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

// Kein Zufall: `self_intro_chance` und `abort_chance` werden auf 0 gesetzt,
// sodass jede Eingabe den regulaeren Weg nimmt.
Ref<FireCastleConversation> TestFireCastleConversation::_conversation(String role, Dictionary conditions, Ref<GameStateData> game_state) {
    Ref<FireCastleDialogueData> data = _dialogue();
    data->self_intro_chance = 0.0;
    data->abort_chance = 0.0;
    return make<FireCastleConversation>(data, role, game_state, conditions);
}

Array TestFireCastleConversation::_texts(Array steps) {
    Array out;
    for (Variant step : steps) {
        if (prop(step, "kind"_s) == LocationDialogueStep::Kind::LINE) {
            out.append(prop(step, "text"_s));
        }
    }
    return out;
}

Array TestFireCastleConversation::_kinds(Array steps) {
    Array out;
    for (Variant step : steps) {
        out.append(prop(step, "kind"_s));
    }
    return out;
}

Array TestFireCastleConversation::_say(Ref<FireCastleConversation> conversation, String keyword) {
    Array steps;
    for (Int index = 0, index_end = keyword.length(); index < index_end; ++index) {
        steps = conversation->handle_letter(keyword[index]);
    }
    return steps;
}

// --- Daten -------------------------------------------------------------------

void TestFireCastleConversation::test_dialogue_file_loads_with_all_topics_and_scenes() {
    Ref<FireCastleDialogueData> data = _dialogue();
    assert_eq(data->topics.size(), 19);
    assert_eq(data->fulgar_scenes.size(), 17);
    assert_eq(data->speaker_names.size(), 4);
    _cleanup();
}

// Z. 800/819: zwei Zeilen, weil "DER FEUERTEUFEL" das 16 Zeichen breite
// Fenster sonst sprengen wuerde.
void TestFireCastleConversation::test_speaker_header_is_two_lines_per_role() {
    Ref<FireCastleDialogueData> data = _dialogue();
    assert_eq(data->speaker_header_lines(FireCastleDialogueData::ROLE_GUARD), PackedStringArray::of({"DER WÄCHTER"_s, "SAGT:"_s}));
    assert_eq(data->speaker_header_lines(FireCastleDialogueData::ROLE_CASTELLAN), PackedStringArray::of({"DER FEUERTEUFEL"_s, "SAGT:"_s}));
    assert_eq(data->speaker_header_lines(FireCastleDialogueData::ROLE_FIRE_DEMON), PackedStringArray::of({"DER FEUERDÄMON"_s, "SAGT:"_s}));
    _cleanup();
}

// `same_pages_as` teilt den Text, ohne ihn in der Datei zu verdoppeln:
// FULG springt auf dieselbe Zeile wie FEUE (Z. 405), BERU des Waechters auf
// die Selbstvorstellung (Z. 860).
// Abweichung Nr. 215: FULGARs Auftragsansage folgt der G64.
//
// Die Referenzauflage laesst in Z. 2042 das Wort "FÜR" aus und quetscht
// alles auf EINE Seite:
//
//   2042 SYS5681:PRINT"EINEN AUFTRAG{13}":SYS5681:PRINT"DICH HABE. DAZU{13}
//   2044 SYS5681:PRINT"BRAUCHST DU ABER{13}":SYS5681:PRINT"DEN EICHENDOLCH.{13}
//
// Die G64 ergaenzt das Wort, setzt einen Seitenumbruch und formuliert um:
//
//   2042 SYS5681:PRINT"EINEN AUFTRAG{13}":SYS5681:PRINT"FÜR DICH HABE.{13}:GOSUB960
//   2043 SYS5681:PRINT"DAZU BENÖTIGST{13}
//   2044 SYS5681:PRINT"DU ABER DEN{13}":SYS5681:PRINT"EICHENDOLCH.{13}
//
// Gefunden hat das kein Zeilenabgleich, sondern ein maschineller Vergleich
// ALLER PRINT-Literale beider Auflagen gegen den Port: gegen die
// Referenzauflage war die Stelle unauffaellig, erst gegen die G64 fiel sie
// auf. Geprueft wird deshalb beides -- der neue Wortlaut UND dass der alte
// verschwunden ist; ein Test nur auf "FÜR DICH HABE." waere auch dann gruen,
// wenn die Zeile zusaetzlich zur alten Fassung stuende.
void TestFireCastleConversation::test_fulgar_briefing_follows_the_g64_wording_and_page_break() {
    Ref<FireCastleDialogueData> data = _dialogue();
    Ref<FireCastleDialogueData::Scene> scene = data->get_scene("tkul_met"_s);
    assert_true(scene != nullptr, "Szene tkul_met gibt es"_s);
    assert_eq(scene->pages.size(), 2, "Z. 2042 endet auf GOSUB960 -- zwei Seiten"_s);
    if (scene->pages.size() < 2) {
        // Ohne den Seitenumbruch stuenden die Zeilen unten ins Leere; die
        // Aussage steckt schon in der Zeile darueber.
        _cleanup();
        return;
    }
    assert_eq(
        scene->pages[0], PackedStringArray::of({"GUT, DANN WEISST"_s, "DU JA, DASS ICH"_s, "EINEN AUFTRAG"_s, "FÜR DICH HABE."_s}),
        "G64 Z. 2040-2042"_s);
    assert_eq(
        scene->pages[1],
        PackedStringArray::of({"DAZU BENÖTIGST"_s, "DU ABER DEN"_s, "EICHENDOLCH."_s, "HAT T'KUL IHN"_s, "DIR GEGEBEN?"_s}),
        "G64 Z. 2043-2045"_s);
    // Zeilenweise, NICHT auf dem zusammengefuegten Text: ueber die
    // Seitengrenze hinweg ergibt die richtige Fassung "FÜR DICH HABE."
    // + "DAZU BENÖTIGST" die Folge "DICH HABE. DAZU" -- ein Suchmuster auf
    // dem Gesamttext haette hier den eigenen Fix als Fehler gemeldet.
    TypedArray<String> lines;
    for (PackedStringArray page : scene->pages) {
        for (String line : page) {
            lines.append(line);
        }
    }
    assert_false(lines.has("DICH HABE. DAZU"_s), "Z. 2042 der Referenzauflage darf nicht zurueckkommen"_s);
    assert_false(lines.has("BRAUCHST DU ABER"_s), "Z. 2044 der Referenzauflage darf nicht zurueckkommen"_s);
    _cleanup();
}

void TestFireCastleConversation::test_shared_pages_are_resolved_by_the_loader() {
    Ref<FireCastleDialogueData> data = _dialogue();
    assert_eq(data->get_topic_by_id("fulg_lecture"_s)->pages, data->get_topic_by_id("feue_lecture"_s)->pages);
    assert_eq(data->get_topic_by_id("beru_guard"_s)->pages, data->get_topic_by_id("name_guard"_s)->pages);
    assert_gt(data->get_topic_by_id("fulg_lecture"_s)->pages.size(), 0);
    _cleanup();
}

// Z. 415: N$="FICK" ODER "PISS" ODER MID$(N$,2)="OTZ" ODER "ARSC" ODER "PORN".
void TestFireCastleConversation::test_insult_filter_matches_the_original_words() {
    Ref<FireCastleDialogueData> data = _dialogue();
    for (String word : array_of<String>({"FICK"_s, "PISS"_s, "ARSC"_s, "PORN"_s, "MOTZ"_s, "KOTZ"_s})) {
        assert_true(data->is_insult(word), word);
    }
    for (String word : array_of<String>({"BURG"_s, "GOLD"_s, "OTZE"_s})) {
        assert_false(data->is_insult(word), word);
    }
    _cleanup();
}

// --- Diener: Schluesselwortsystem ---------------------------------------------

// Z. 400/900: ohne Selbstvorstellung beginnt das Gespraech direkt mit der
// Schluesselwortabfrage.
void TestFireCastleConversation::test_servant_conversation_starts_with_the_keyword_prompt() {
    Ref<FireCastleConversation> conversation = _conversation(FireCastleDialogueData::ROLE_GUARD);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->start();
    // Z. 297 -> 400 -> 900 `GOSUB999`: vor "DEIN BEGEHR?" steht eine
    // Leerzeile, siehe docs/city_dialogue_greeting_blank_line_analysis.md.
    assert_eq(steps.size(), 2);
    assert_eq(steps[0]->kind, LocationDialogueStep::Kind::BLANK);
    assert_eq(steps[1]->kind, LocationDialogueStep::Kind::PROMPT);
    assert_true(conversation->is_active);
    _cleanup();
}

// Z. 298/820: mit 50 % Wahrscheinlichkeit stellt sich der Diener zuerst vor.
void TestFireCastleConversation::test_self_intro_replaces_the_prompt_when_the_roll_hits() {
    Ref<FireCastleDialogueData> data = _dialogue();
    data->self_intro_chance = 1.0;
    data->abort_chance = 0.0;
    Ref<FireCastleConversation> conversation =
        make<FireCastleConversation>(data, FireCastleDialogueData::ROLE_CASTELLAN, nullptr, Dictionary());
    Array texts = _texts(conversation->start());
    assert_contains(texts, "DER FEUERTEUFEL"_s);
    assert_contains(texts, "\"ICH BIN "_s);
    assert_contains(texts, "F'GOR.\""_s);
    _cleanup();
}

// Z. 1000: das getippte Wort wird auf dem Bildschirm vervollstaendigt.
void TestFireCastleConversation::test_waec_completes_the_typed_word_and_answers() {
    Ref<FireCastleConversation> conversation = _conversation(FireCastleDialogueData::ROLE_GUARD);
    conversation->start();
    Array steps = _say(conversation, "WAEC"_s);
    assert_eq(prop(steps[0], "kind"_s), LocationDialogueStep::Kind::APPEND);
    assert_eq(prop(steps[0], "text"_s), "HTER"_s);
    Array texts = _texts(steps);
    assert_contains(texts, "DER WÄCHTER"_s);
    assert_contains(texts, "SAGT:"_s);
    assert_contains(texts, "\"ICH BEWACHE DIE"_s);
    assert_contains(texts, "BURG.\""_s);
    assert_true(conversation->is_active);
    _cleanup();
}

// Z. 1001-1006: fuenf Zeilen, Seitenumbruch, dann eine J/N-Frage.
void TestFireCastleConversation::test_burg_asks_the_guard_question_across_a_page_break() {
    Ref<FireCastleConversation> conversation = _conversation(FireCastleDialogueData::ROLE_GUARD);
    conversation->start();
    Array steps = _say(conversation, "BURG"_s);
    assert_contains(_kinds(steps), LocationDialogueStep::Kind::WAIT);
    assert_contains(_texts(steps), "SEINEM DIENST?"_s);
    assert_eq(prop(steps[steps.size() - 1], "kind"_s), LocationDialogueStep::Kind::ASK);
    assert_true(conversation->is_awaiting_yes_no);
    TypedArray<Ref<LocationDialogueStep>> yes = conversation->handle_yes_no(true);
    assert_eq(yes[0]->text, "J"_s);
    assert_contains(_texts(yes), "DANN GEH RASCH"_s);
    assert_false(conversation->is_awaiting_yes_no);
    assert_true(conversation->is_active);
    _cleanup();
}

void TestFireCastleConversation::test_burg_no_sends_the_player_to_the_castellan() {
    Ref<FireCastleConversation> conversation = _conversation(FireCastleDialogueData::ROLE_GUARD);
    conversation->start();
    _say(conversation, "BURG"_s);
    TypedArray<Ref<LocationDialogueStep>> no = conversation->handle_yes_no(false);
    assert_eq(no[0]->text, "N"_s);
    assert_contains(_texts(no), "MELDE DICH BEIM"_s);
    assert_contains(_texts(no), "BURGVERWALTER.\""_s);
    _cleanup();
}

// Z. 402/404: dasselbe Wort, andere Rolle, anderer Text.
void TestFireCastleConversation::test_burg_answers_differently_for_the_castellan() {
    Ref<FireCastleConversation> conversation = _conversation(FireCastleDialogueData::ROLE_CASTELLAN);
    conversation->start();
    Array texts = _texts(_say(conversation, "BURG"_s));
    assert_contains(texts, "\"DIES IST DIE"_s);
    assert_contains(texts, "FULGAR.\""_s);
    assert_false(conversation->is_awaiting_yes_no);
    _cleanup();
}

// Abweichung Nr. 173: die G64 tauscht die zwei Verteilerzeilen.
//
//   GD   405 IFN$="FEUE"ORN$="FULG"THENIFPEEK(49359)=.GOTO1030
//        407 IFH=3ANDN$="FEUE"GOTO1110
//   G64  405 IFH=3ANDN$="FEUE"GOTO1110
//        407 IFN$="FEUE"ORN$="FULG"THENIFPEEK(49359)=.GOTO1030
//
// Der Stallknecht spricht damit von Anfang an ueber seine Feuerechsen. Bis
// zum 2026-08-23 hielt dieser Test das Gegenteil fest ("solange Kroloc
// lebt, bekommt auch der Stallknecht die lange Erklaerung") -- richtig
// beobachtet, aber nur an einer Auflage.
void TestFireCastleConversation::test_feue_answers_the_stable_hand_about_his_lizards_from_the_start() {
    Ref<FireCastleConversation> conversation = _conversation(FireCastleDialogueData::ROLE_STABLE_HAND, dict({{"kroloc_alive"_s, true}}));
    conversation->start();
    Array steps = _say(conversation, "FEUE"_s);
    assert_eq(prop(steps[0], "text"_s), "RECHSEN"_s, "G64 Z. 405 -> 1110"_s);
    Array texts = _texts(steps);
    assert_contains(texts, "\"WIR ZÜCHTEN SIE"_s);
    assert_contains(texts, "ALS REITTIERE.\""_s);
    _cleanup();
}

// Und nach Krolocs Tod bleibt es dieselbe Antwort -- die Bedingung aus
// Z. 407 (`PEEK(49359)=.`) haengt jetzt an der Zeile DAHINTER und erreicht
// den Stallknecht gar nicht mehr.
void TestFireCastleConversation::test_the_stable_hand_keeps_that_answer_after_krolocs_death() {
    Ref<FireCastleConversation> conversation = _conversation(FireCastleDialogueData::ROLE_STABLE_HAND, dict({{"kroloc_alive"_s, false}}));
    conversation->start();
    Array steps = _say(conversation, "FEUE"_s);
    assert_eq(prop(steps[0], "text"_s), "RECHSEN"_s);
    Array texts = _texts(steps);
    assert_contains(texts, "\"WIR ZÜCHTEN SIE"_s);
    _cleanup();
}

// Das bewegliche Pruefmass: die lange Erklaerung gibt es weiterhin -- nur
// eben bei Wache und Kastellan, denen keine eigene FEUE-Zeile vorausgeht.
// Ohne diesen Gegenfall waeren die zwei Tests darueber auch dann gruen,
// wenn der Vortragsblock ganz aus dem Port verschwunden waere.
void TestFireCastleConversation::test_the_guard_still_gets_the_long_lecture_while_kroloc_is_alive() {
    Ref<FireCastleConversation> conversation = _conversation(FireCastleDialogueData::ROLE_GUARD, dict({{"kroloc_alive"_s, true}}));
    conversation->start();
    Array steps = _say(conversation, "FEUE"_s);
    assert_eq(prop(steps[0], "text"_s), " "_s);
    Array texts = _texts(steps);
    assert_contains(texts, "\"FULGAR MAG"_s);
    assert_contains(texts, "TET DICH SCHON.\""_s);
    // Zehn Seiten heisst neun Wartepunkte.
    Int waits = 0;
    for (Variant kind : _kinds(steps)) {
        if (kind == LocationDialogueStep::Kind::WAIT) {
            waits += 1;
        }
    }
    assert_eq(waits, 9);
    _cleanup();
}

// Z. 408: `REIT` antwortet nur, solange die Echse im Stall steht.
void TestFireCastleConversation::test_reit_only_answers_while_the_fire_lizard_is_there() {
    Ref<FireCastleConversation> with_lizard =
        _conversation(FireCastleDialogueData::ROLE_STABLE_HAND, dict({{"kroloc_alive"_s, false}, {"fire_lizard_present"_s, true}}));
    with_lizard->start();
    Array texts = _texts(_say(with_lizard, "REIT"_s));
    assert_contains(texts, "ALBINO IN DER"_s);
    // Z. 1128 springt auf den Abschied -- das Gespraech endet.
    assert_false(with_lizard->is_active);
    assert_contains(texts, "ER WENDET SICH"_s);
    Ref<FireCastleConversation> without =
        _conversation(FireCastleDialogueData::ROLE_STABLE_HAND, dict({{"kroloc_alive"_s, false}, {"fire_lizard_present"_s, false}}));
    without->start();
    Array fallback = _texts(_say(without, "REIT"_s));
    assert_contains(fallback, "\"DAZU KANN"_s);
    assert_true(without->is_active);
    _cleanup();
}

// Z. 441-443.
void TestFireCastleConversation::test_unknown_keyword_gets_the_default_answer() {
    Ref<FireCastleConversation> conversation = _conversation(FireCastleDialogueData::ROLE_GUARD);
    conversation->start();
    Array texts = _texts(_say(conversation, "XYZW"_s));
    assert_contains(texts, "\"DAZU KANN"_s);
    assert_contains(texts, "SAGEN.\""_s);
    assert_true(conversation->is_active);
    _cleanup();
}

// Z. 415/449.
void TestFireCastleConversation::test_insult_gets_the_ferkel_answer() {
    Ref<FireCastleConversation> conversation = _conversation(FireCastleDialogueData::ROLE_GUARD);
    conversation->start();
    Array texts = _texts(_say(conversation, "PORN"_s));
    assert_contains(texts, "\"DU BIST EIN"_s);
    assert_contains(texts, "ALTES FERKEL!\""_s);
    assert_true(conversation->is_active);
    _cleanup();
}

// Z. 420/880-898: das Gespraech endet mit dem gelben Abschied.
void TestFireCastleConversation::test_wied_ends_the_conversation_with_the_farewell() {
    Ref<FireCastleConversation> conversation = _conversation(FireCastleDialogueData::ROLE_GUARD);
    conversation->start();
    Array steps = _say(conversation, "WIED"_s);
    assert_eq(prop(steps[0], "text"_s), "ERSEHEN."_s);
    Array texts = _texts(steps);
    assert_contains(texts, "\"ICH MUSS WEITER"_s);
    assert_contains(texts, "WACHE SCHIEBEN.\""_s);
    assert_contains(texts, "ER WENDET SICH"_s);
    assert_contains(texts, "AB."_s);
    assert_false(conversation->is_active);
    assert_eq(prop(steps[steps.size() - 1], "kind"_s), LocationDialogueStep::Kind::END);
    _cleanup();
}

// Z. 910: Enter mit leerem Puffer sendet "WIED".
void TestFireCastleConversation::test_enter_on_an_empty_buffer_sends_wied() {
    Ref<FireCastleConversation> conversation = _conversation(FireCastleDialogueData::ROLE_CASTELLAN);
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_enter();
    assert_eq(steps[0]->text, "WIED"_s);
    assert_contains(_texts(steps), "\"FEUER ERHELLE"_s);
    assert_false(conversation->is_active);
    _cleanup();
}

void TestFireCastleConversation::test_backspace_removes_one_letter() {
    Ref<FireCastleConversation> conversation = _conversation(FireCastleDialogueData::ROLE_GUARD);
    conversation->start();
    conversation->handle_letter("W"_s);
    conversation->handle_letter("A"_s);
    assert_eq(conversation->input_buffer, "WA"_s);
    conversation->handle_backspace();
    assert_eq(conversation->input_buffer, "W"_s);
    _cleanup();
}

// Z. 400: der 5 %-Abbruch verwirft das eingegebene Wort und verabschiedet.
void TestFireCastleConversation::test_abort_chance_discards_the_keyword_and_says_goodbye() {
    Ref<FireCastleDialogueData> data = _dialogue();
    data->self_intro_chance = 0.0;
    data->abort_chance = 1.0;
    Ref<FireCastleConversation> conversation =
        make<FireCastleConversation>(data, FireCastleDialogueData::ROLE_GUARD, nullptr, Dictionary());
    conversation->start();
    Array steps = _say(conversation, "WAEC"_s);
    assert_eq(prop(steps[0], "text"_s), " "_s);
    Array texts = _texts(steps);
    assert_contains(texts, "\"ICH MUSS WEITER"_s);
    assert_false(conversation->is_active);
    _cleanup();
}

// --- FULGAR ------------------------------------------------------------------

// Z. 2002: die Begruessung setzt den Charakternamen ein.
void TestFireCastleConversation::test_fulgar_greets_the_player_by_name() {
    Ref<GameStateData> state = _game_state();
    state->character->character_name = "KARLOS"_s;
    Ref<FireCastleConversation> conversation =
        _conversation(FireCastleDialogueData::ROLE_FIRE_DEMON, dict({{"kroloc_alive"_s, true}}), state);
    Array texts = _texts(conversation->start());
    assert_contains(texts, "DER FEUERDÄMON"_s);
    assert_contains(texts, "\"SEI WILLKOMMEN,"_s);
    assert_contains(texts, "KARLOS!"_s);
    _cleanup();
}

// Z. 297: FULGAR erreicht die Schluesselwortabfrage nie.
void TestFireCastleConversation::test_fulgar_never_shows_the_keyword_prompt() {
    Ref<GameStateData> state = _game_state();
    Ref<FireCastleConversation> conversation =
        _conversation(FireCastleDialogueData::ROLE_FIRE_DEMON, dict({{"kroloc_alive"_s, true}}), state);
    assert_false(_kinds(conversation->start()).has(LocationDialogueStep::Kind::PROMPT));
    assert_eq(conversation->handle_letter("W"_s).size(), 0);
    assert_eq(conversation->handle_enter().size(), 0);
    _cleanup();
}

// Z. 2020/2045/2154: drei aufeinanderfolgende J/N-Tore auf dem laengsten Pfad.
void TestFireCastleConversation::test_fulgar_quest_chain_runs_through_three_yes_no_gates() {
    Ref<GameStateData> state = _game_state();
    Ref<FireCastleConversation> conversation =
        _conversation(FireCastleDialogueData::ROLE_FIRE_DEMON, dict({{"kroloc_alive"_s, true}}), state);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->start();
    assert_contains(_texts(steps), "T'KUL IN MUBRAK"_s);
    assert_true(conversation->is_awaiting_yes_no);
    steps = conversation->handle_yes_no(true);
    assert_eq(conversation->current_scene_id, "tkul_met"_s);
    assert_contains(_texts(steps), "HAT T'KUL IHN"_s);
    assert_true(conversation->is_awaiting_yes_no);
    steps = conversation->handle_yes_no(true);
    assert_eq(conversation->current_scene_id, "quest_briefing"_s);
    assert_contains(_texts(steps), "GUT."_s);
    assert_contains(_texts(steps), "NIMMST DU DEN"_s);
    assert_true(conversation->is_awaiting_yes_no);
    steps = conversation->handle_yes_no(true);
    assert_eq(conversation->current_scene_id, "quest_accepted"_s);
    assert_contains(_texts(steps), "MEIN SEGEN BE-"_s);
    assert_false(conversation->is_active);
    _cleanup();
}

// Z. 2022-2030 und Z. 2050-2062 fuehren beide auf denselben Auftragstext.
void TestFireCastleConversation::test_both_tkul_branches_reach_the_quest_briefing() {
    Ref<GameStateData> state = _game_state();
    Ref<FireCastleConversation> not_met = _conversation(FireCastleDialogueData::ROLE_FIRE_DEMON, dict({{"kroloc_alive"_s, true}}), state);
    not_met->start();
    TypedArray<Ref<LocationDialogueStep>> steps = not_met->handle_yes_no(false);
    assert_contains(_texts(steps), "HM, NICHT WEITER"_s);
    assert_contains(_texts(steps), "MEIN AUFTRAG FÜR"_s);
    assert_eq(not_met->current_scene_id, "quest_briefing"_s);
    Ref<FireCastleConversation> no_dagger = _conversation(FireCastleDialogueData::ROLE_FIRE_DEMON, dict({{"kroloc_alive"_s, true}}), state);
    no_dagger->start();
    no_dagger->handle_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> missing = no_dagger->handle_yes_no(false);
    assert_contains(_texts(missing), "DIESER BLÖDE"_s);
    assert_contains(_texts(missing), "MEIN AUFTRAG FÜR"_s);
    assert_eq(no_dagger->current_scene_id, "quest_briefing"_s);
    _cleanup();
}

// Z. 2156: Ablehnung endet in der Beschimpfung.
void TestFireCastleConversation::test_declining_the_quest_ends_in_the_insult() {
    Ref<GameStateData> state = _game_state();
    Ref<FireCastleConversation> conversation =
        _conversation(FireCastleDialogueData::ROLE_FIRE_DEMON, dict({{"kroloc_alive"_s, true}}), state);
    conversation->start();
    conversation->handle_yes_no(false);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(false);
    assert_contains(_texts(steps), "DU ELENDER"_s);
    assert_contains(_texts(steps), "FEIGLING.\""_s);
    assert_false(conversation->is_active);
    _cleanup();
}

// Z. 2200-2226: nach Krolocs Tod gibt es den Feuerring; Z. 2222 setzt die
// Flagge, bevor die Belohnungsfrage kommt.
void TestFireCastleConversation::test_fulgar_grants_the_fire_ring_after_krolocs_death() {
    Ref<GameStateData> state = _game_state();
    assert_false(truthy(state->game_flag_state->get_value(FireCastleDialogueData::FIRE_RING_FLAG)));
    Ref<FireCastleConversation> conversation =
        _conversation(FireCastleDialogueData::ROLE_FIRE_DEMON, dict({{"kroloc_alive"_s, false}, {"has_fire_ring"_s, false}}), state);
    Array texts = _texts(conversation->start());
    assert_contains(texts, "HERZLICHEN"_s);
    assert_contains(texts, "ER ZIEHT SICH"_s);
    assert_contains(texts, "\"DIES IST EIN"_s);
    assert_contains(texts, "ALS BELOHNUNG?"_s);
    assert_true(truthy(state->game_flag_state->get_value(FireCastleDialogueData::FIRE_RING_FLAG)));
    assert_true(conversation->is_awaiting_yes_no);
    _cleanup();
}

// Z. 2228: wer zufrieden ist, bekommt kein Gold.
void TestFireCastleConversation::test_accepting_the_ring_grants_no_gold() {
    Ref<GameStateData> state = _game_state();
    Int gold_before = state->character->gold;
    Ref<FireCastleConversation> conversation =
        _conversation(FireCastleDialogueData::ROLE_FIRE_DEMON, dict({{"kroloc_alive"_s, false}, {"has_fire_ring"_s, false}}), state);
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    assert_contains(_texts(steps), "NUTZE IHN GUT.\""_s);
    assert_eq(state->character->gold, gold_before);
    assert_false(conversation->is_active);
    _cleanup();
}

// Z. 2238: exakt 500 Goldstuecke, nie mehr.
void TestFireCastleConversation::test_haggling_once_grants_exactly_500_gold() {
    Ref<GameStateData> state = _game_state();
    Int gold_before = state->character->gold;
    Ref<FireCastleConversation> conversation =
        _conversation(FireCastleDialogueData::ROLE_FIRE_DEMON, dict({{"kroloc_alive"_s, false}, {"has_fire_ring"_s, false}}), state);
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> offer = conversation->handle_yes_no(false);
    assert_contains(_texts(offer), "GENÜGEN DIR 500"_s);
    assert_eq(state->character->gold, gold_before);
    TypedArray<Ref<LocationDialogueStep>> granted = conversation->handle_yes_no(true);
    assert_contains(_texts(granted), "BITTE SEHR.\""_s);
    assert_eq(state->character->gold, gold_before + FireCastleConversation::GOLD_REWARD);
    assert_false(conversation->is_active);
    _cleanup();
}

// Z. 2240-2242: wer weiter feilscht, bekommt gar nichts.
void TestFireCastleConversation::test_haggling_twice_grants_nothing() {
    Ref<GameStateData> state = _game_state();
    Int gold_before = state->character->gold;
    Ref<FireCastleConversation> conversation =
        _conversation(FireCastleDialogueData::ROLE_FIRE_DEMON, dict({{"kroloc_alive"_s, false}, {"has_fire_ring"_s, false}}), state);
    conversation->start();
    conversation->handle_yes_no(false);
    TypedArray<Ref<LocationDialogueStep>> refused = conversation->handle_yes_no(false);
    assert_contains(_texts(refused), "JETZT REICHT ES!"_s);
    assert_contains(_texts(refused), "GAR KEIN GOLD.\""_s);
    assert_eq(state->character->gold, gold_before);
    _cleanup();
}

// Z. 2290-2300: Ring vorhanden, Echse noch im Stall.
void TestFireCastleConversation::test_fulgar_welcomes_the_ring_bearer_at_home() {
    Ref<GameStateData> state = _game_state();
    Ref<FireCastleConversation> conversation = _conversation(
        FireCastleDialogueData::ROLE_FIRE_DEMON,
        dict({{"kroloc_alive"_s, false}, {"has_fire_ring"_s, true}, {"fire_lizard_taken"_s, false}}), state);
    Array texts = _texts(conversation->start());
    assert_contains(texts, "FÜHL' DICH IN"_s);
    assert_contains(texts, "ZU HAUSE.\""_s);
    assert_false(conversation->is_active);
    _cleanup();
}

// Z. 2400-2434: Ring vorhanden, Echse genommen.
void TestFireCastleConversation::test_fulgar_lectures_about_the_borrowed_lizard() {
    Ref<GameStateData> state = _game_state();
    Ref<FireCastleConversation> conversation = _conversation(
        FireCastleDialogueData::ROLE_FIRE_DEMON,
        dict({{"kroloc_alive"_s, false}, {"has_fire_ring"_s, true}, {"fire_lizard_taken"_s, true}}), state);
    Array texts = _texts(conversation->start());
    assert_contains(texts, "ICH BIN ETWAS"_s);
    assert_contains(texts, "WIEDER ZURÜCK.\""_s);
    assert_false(conversation->is_active);
    _cleanup();
}

// Alle FULGAR-Szenen muessen erreichbar sein und in Frage, Folgeszene oder
// Ende muenden -- sonst haengt das Gespraech.
void TestFireCastleConversation::test_every_fulgar_scene_has_a_valid_continuation() {
    Ref<FireCastleDialogueData> data = _dialogue();
    for (Variant scene_id : data->fulgar_scenes.keys()) {
        Ref<FireCastleDialogueData::Scene> scene = data->fulgar_scenes[scene_id].to<FireCastleDialogueData::Scene>();
        bool has_exit = scene->has_yes_no || scene->ends_conversation || !scene->next_scene.is_empty();
        assert_true(has_exit, "Szene '%s' hat keinen Ausgang."_s % scene_id);
        for (String target : array_of<String>({scene->yes_scene, scene->no_scene, scene->next_scene})) {
            if (!target.is_empty()) {
                assert_true(
                    data->fulgar_scenes.has(target), "Szene '%s' verweist auf unbekanntes Ziel '%s'."_s % array({scene_id, target}));
            }
        }
    }
    for (Variant entry_key : data->fulgar_entry.keys()) {
        assert_true(
            data->fulgar_scenes.has(to_string(data->fulgar_entry[entry_key])),
            "Einstieg '%s' verweist auf unbekannte Szene."_s % entry_key);
    }
    _cleanup();
}

// Kein Text darf breiter sein als das 16 Zeichen breite Textfenster -- der
// Umbruch dort ist rein zeichenbasiert und wuerde mitten in Woertern
// trennen.
void TestFireCastleConversation::test_no_dialogue_line_exceeds_the_text_window_width() {
    Ref<FireCastleDialogueData> data = _dialogue();
    Int checked = 0;
    // Die erste Zeile einer Dienerantwort bekommt das oeffnende
    // Anfuehrungszeichen (GOSUB800) und hat dadurch nur 15 Zeichen Platz;
    // Antworten auf eine J/N-Frage und FULGARs Folgeszenen bekommen keines,
    // weil das Original das Zeichen der ersten Antwort offen laesst.
    for (Ref<FireCastleDialogueData::Topic> topic : data->topics) {
        checked += _assert_pages_fit(topic->pages, topic->id, true);
        checked += _assert_pages_fit(topic->yes_pages, topic->id, false);
        checked += _assert_pages_fit(topic->no_pages, topic->id, false);
    }
    checked += _assert_pages_fit(data->default_pages, "default"_s, true);
    checked += _assert_pages_fit(data->insult_pages, "insult"_s, true);
    checked += _assert_pages_fit(data->fulgar_greeting_pages, "fulgar_greeting"_s, true);
    for (Variant scene_id : data->fulgar_scenes.keys()) {
        Ref<FireCastleDialogueData::Scene> scene = data->fulgar_scenes[scene_id].to<FireCastleDialogueData::Scene>();
        checked += _assert_pages_fit(scene->pages, to_string(scene_id), scene->header);
    }
    assert_gt(checked, 200);
    _cleanup();
}

// Zaehlt die geprueften Zeilen. `first_line_gets_quote` verkuerzt das Limit
// der allerersten Zeile um die Spalte des Anfuehrungszeichens.
Int TestFireCastleConversation::_assert_pages_fit(TypedArray<PackedStringArray> pages, String label, bool first_line_gets_quote) {
    Int count = 0;
    bool is_first = true;
    for (PackedStringArray page : pages) {
        for (String line : page) {
            Int limit = IngameScreen::MESSAGE_LOG_LINE_WIDTH;
            if (is_first && first_line_gets_quote) {
                limit -= 1;
            }
            assert_true(
                line.length() <= limit, "'%s': Zeile '%s' ist %d Zeichen lang (max. %d)."_s % array({label, line, line.length(), limit}));
            is_first = false;
            count += 1;
        }
    }
    return count;
}

// --- Abweichung Nr. 270: die Leerzeile HINTER dem Seitenumbruch --------------

// Z. 960 endet selbst auf `SYS5681` -- hinter einem Seitenumbruch steht die
// Wartezeile und sonst nichts. Eine WEITERE Leerzeile entsteht nur, wenn die
// fortsetzende Originalzeile mit einem eigenen `SYS5681` anfaengt. Von den
// 28 Umbruechen in `twno` trifft das auf genau zwei zu.
//
// Der erste ist Z. 2042 der G64 (Abweichung Nr. 215, dieselbe Stelle wie
// oben):
//
//     2042 ...:PRINT"FÜR DICH HABE.{13}":GOSUB960
//     2043 SYS5681:PRINT"DAZU BENÖTIGST{13}
//
// Die Leerzeile steht in den Daten (`page_break_blank_lines`), nicht im
// Code -- sie ist eine Eigenschaft dieser Originalzeile, keine Regel des
// Ortes.
void TestFireCastleConversation::test_the_briefing_page_break_carries_one_blank_line() {
    Ref<GameStateData> state = _game_state();
    Ref<FireCastleConversation> conversation =
        _conversation(FireCastleDialogueData::ROLE_FIRE_DEMON, dict({{"kroloc_alive"_s, true}}), state);
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    assert_eq(conversation->current_scene_id, "tkul_met"_s);
    Int wait = _kinds(steps).find(LocationDialogueStep::Kind::WAIT);
    assert_true(wait >= 0, "Z. 2042 endet auf GOSUB960: %s"_s % array({_texts(steps)}));
    if (wait < 0) {
        _cleanup();
        return;
    }
    assert_eq(
        steps[wait + 1]->kind, LocationDialogueStep::Kind::BLANK, "G64 Z. 2043 beginnt mit einem eigenen SYS5681 -- eine Leerzeile"_s);
    assert_eq(steps[wait + 2]->kind, LocationDialogueStep::Kind::LINE, "und danach kommt die Rede, keine zweite Leerzeile"_s);
    assert_eq(steps[wait + 2]->text, "DAZU BENÖTIGST"_s);
    _cleanup();
}

// Der zweite ist Z. 2212 -- und er hat ZWEI Leerzeilen, weil `GOSUB800`
// ueber `GOSUB999` mit zwei `SYS5681` anfaengt:
//
//     2212 PRINT"DIR.{13}":GOSUB960:GOSUB800:PRINT"DIES IST EIN{13}"
//      800 GOSUB999:PRINT"{9E}DER ";
//      999 SYS5681:SYS5681:RETURN
//
// Bis zum 2026-09-07 sah diese Stelle im Port richtig aus -- eine Leerzeile
// kam aus `_speaker_header_steps()`, die andere aus dem bedingungslosen
// `push_blank_line()` des Ortscontrollers. Richtig war sie nur zufaellig:
// dasselbe `push_blank_line()` setzte an 26 anderen Umbruechen von `twno`
// eine Zeile zu viel.
void TestFireCastleConversation::test_the_ring_handover_page_break_carries_two_blank_lines() {
    Ref<GameStateData> state = _game_state();
    Ref<FireCastleConversation> conversation =
        _conversation(FireCastleDialogueData::ROLE_FIRE_DEMON, dict({{"kroloc_alive"_s, false}, {"has_fire_ring"_s, false}}), state);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->start();
    // Z. 2212 ist der Umbruch unmittelbar hinter "DIR." (Z. 2208-2212) --
    // NICHT der letzte der Szene: hinter der Ringerklaerung stehen weitere.
    Int wait = -1;
    for (Int index = 0, index_end = steps.size(); index < index_end; ++index) {
        if (steps[index]->kind == LocationDialogueStep::Kind::LINE && steps[index]->text == "DIR."_s) {
            wait = index + 1;
            break;
        }
    }
    assert_true(wait > 0 && wait < steps.size(), "Z. 2208-2212 fehlt: %s"_s % array({_texts(steps)}));
    if (wait <= 0 || wait >= steps.size()) {
        _cleanup();
        return;
    }
    assert_eq(steps[wait]->kind, LocationDialogueStep::Kind::WAIT, "Z. 2212 endet auf GOSUB960"_s);
    if (wait < 0) {
        _cleanup();
        return;
    }
    assert_eq(steps[wait + 1]->kind, LocationDialogueStep::Kind::BLANK, "GOSUB800 -> GOSUB999: die erste der zwei Leerzeilen"_s);
    assert_eq(steps[wait + 2]->kind, LocationDialogueStep::Kind::BLANK, "GOSUB800 -> GOSUB999: die zweite"_s);
    assert_eq(steps[wait + 3]->kind, LocationDialogueStep::Kind::LINE, "danach die gelbe Sprecherkopfzeile aus Z. 800"_s);
    assert_eq(steps[wait + 3]->role, LocationDialogueStep::Role::HEADER);
    _cleanup();
}

// Das bewegliche Gegenstueck, und der eigentliche Kern von Nr. 270: an den
// uebrigen 26 Umbruechen von `twno` steht KEINE Leerzeile. Der Waechter
// bricht bei `BURG` um (Z. 1001-1006) und druckt direkt weiter.
void TestFireCastleConversation::test_an_ordinary_page_break_carries_no_blank_line() {
    Ref<FireCastleConversation> conversation = _conversation(FireCastleDialogueData::ROLE_GUARD);
    conversation->start();
    Array steps = _say(conversation, "BURG"_s);
    Int wait = _kinds(steps).find(LocationDialogueStep::Kind::WAIT);
    assert_true(wait >= 0, "BURG bricht um: %s"_s % array({_texts(steps)}));
    if (wait < 0) {
        _cleanup();
        return;
    }
    assert_eq(
        prop(steps[wait + 1], "kind"_s), LocationDialogueStep::Kind::LINE,
        "hinter einem gewoehnlichen GOSUB960 kommt sofort die naechste Zeile"_s);
    _cleanup();
}

// Nr. 381: eine Leerzeile entsteht nur, wo zwei `SYS5681` aufeinanderfolgen.
// Z. 2050 und 2206 haben nur eines, Z. 2238 eines zusaetzlich zu Z. 999.
void TestFireCastleConversation::test_fulgar_blank_lines_follow_the_listing() {
    String source = FileAccess::get_file_as_string("res://data/fire_castle/dialogue.json"_s);
    assert_true(source.contains("\"IDIOT. ICH HABE\", \"IHM EXTRA GE-\""_s), "Z. 2050/2052"_s);
    assert_true(source.contains("\"GANZ BESONDERES\", \"SCHENKEN."_s), "Z. 2206/2208"_s);
    assert_true(source.contains("[[\"\", \"BITTE SEHR."_s), "Z. 2228/2238"_s);
}

static const ClassBinder<TestFireCastleConversation> binder_TestFireCastleConversation(
    "TestFireCastleConversation", "res://tests/test_fire_castle_conversation.gd", [](ClassInfo& c) {
        c.test(
            "test_dialogue_file_loads_with_all_topics_and_scenes",
            &TestFireCastleConversation::test_dialogue_file_loads_with_all_topics_and_scenes);
        c.test("test_speaker_header_is_two_lines_per_role", &TestFireCastleConversation::test_speaker_header_is_two_lines_per_role);
        c.test(
            "test_fulgar_briefing_follows_the_g64_wording_and_page_break",
            &TestFireCastleConversation::test_fulgar_briefing_follows_the_g64_wording_and_page_break);
        c.test("test_shared_pages_are_resolved_by_the_loader", &TestFireCastleConversation::test_shared_pages_are_resolved_by_the_loader);
        c.test("test_insult_filter_matches_the_original_words", &TestFireCastleConversation::test_insult_filter_matches_the_original_words);
        c.test(
            "test_servant_conversation_starts_with_the_keyword_prompt",
            &TestFireCastleConversation::test_servant_conversation_starts_with_the_keyword_prompt);
        c.test(
            "test_self_intro_replaces_the_prompt_when_the_roll_hits",
            &TestFireCastleConversation::test_self_intro_replaces_the_prompt_when_the_roll_hits);
        c.test(
            "test_waec_completes_the_typed_word_and_answers", &TestFireCastleConversation::test_waec_completes_the_typed_word_and_answers);
        c.test(
            "test_burg_asks_the_guard_question_across_a_page_break",
            &TestFireCastleConversation::test_burg_asks_the_guard_question_across_a_page_break);
        c.test(
            "test_burg_no_sends_the_player_to_the_castellan", &TestFireCastleConversation::test_burg_no_sends_the_player_to_the_castellan);
        c.test(
            "test_burg_answers_differently_for_the_castellan",
            &TestFireCastleConversation::test_burg_answers_differently_for_the_castellan);
        c.test(
            "test_feue_answers_the_stable_hand_about_his_lizards_from_the_start",
            &TestFireCastleConversation::test_feue_answers_the_stable_hand_about_his_lizards_from_the_start);
        c.test(
            "test_the_stable_hand_keeps_that_answer_after_krolocs_death",
            &TestFireCastleConversation::test_the_stable_hand_keeps_that_answer_after_krolocs_death);
        c.test(
            "test_the_guard_still_gets_the_long_lecture_while_kroloc_is_alive",
            &TestFireCastleConversation::test_the_guard_still_gets_the_long_lecture_while_kroloc_is_alive);
        c.test(
            "test_reit_only_answers_while_the_fire_lizard_is_there",
            &TestFireCastleConversation::test_reit_only_answers_while_the_fire_lizard_is_there);
        c.test("test_unknown_keyword_gets_the_default_answer", &TestFireCastleConversation::test_unknown_keyword_gets_the_default_answer);
        c.test("test_insult_gets_the_ferkel_answer", &TestFireCastleConversation::test_insult_gets_the_ferkel_answer);
        c.test(
            "test_wied_ends_the_conversation_with_the_farewell",
            &TestFireCastleConversation::test_wied_ends_the_conversation_with_the_farewell);
        c.test("test_enter_on_an_empty_buffer_sends_wied", &TestFireCastleConversation::test_enter_on_an_empty_buffer_sends_wied);
        c.test("test_backspace_removes_one_letter", &TestFireCastleConversation::test_backspace_removes_one_letter);
        c.test(
            "test_abort_chance_discards_the_keyword_and_says_goodbye",
            &TestFireCastleConversation::test_abort_chance_discards_the_keyword_and_says_goodbye);
        c.test("test_fulgar_greets_the_player_by_name", &TestFireCastleConversation::test_fulgar_greets_the_player_by_name);
        c.test("test_fulgar_never_shows_the_keyword_prompt", &TestFireCastleConversation::test_fulgar_never_shows_the_keyword_prompt);
        c.test(
            "test_fulgar_quest_chain_runs_through_three_yes_no_gates",
            &TestFireCastleConversation::test_fulgar_quest_chain_runs_through_three_yes_no_gates);
        c.test(
            "test_both_tkul_branches_reach_the_quest_briefing",
            &TestFireCastleConversation::test_both_tkul_branches_reach_the_quest_briefing);
        c.test("test_declining_the_quest_ends_in_the_insult", &TestFireCastleConversation::test_declining_the_quest_ends_in_the_insult);
        c.test(
            "test_fulgar_grants_the_fire_ring_after_krolocs_death",
            &TestFireCastleConversation::test_fulgar_grants_the_fire_ring_after_krolocs_death);
        c.test("test_accepting_the_ring_grants_no_gold", &TestFireCastleConversation::test_accepting_the_ring_grants_no_gold);
        c.test("test_haggling_once_grants_exactly_500_gold", &TestFireCastleConversation::test_haggling_once_grants_exactly_500_gold);
        c.test("test_haggling_twice_grants_nothing", &TestFireCastleConversation::test_haggling_twice_grants_nothing);
        c.test("test_fulgar_welcomes_the_ring_bearer_at_home", &TestFireCastleConversation::test_fulgar_welcomes_the_ring_bearer_at_home);
        c.test(
            "test_fulgar_lectures_about_the_borrowed_lizard", &TestFireCastleConversation::test_fulgar_lectures_about_the_borrowed_lizard);
        c.test(
            "test_every_fulgar_scene_has_a_valid_continuation",
            &TestFireCastleConversation::test_every_fulgar_scene_has_a_valid_continuation);
        c.test(
            "test_no_dialogue_line_exceeds_the_text_window_width",
            &TestFireCastleConversation::test_no_dialogue_line_exceeds_the_text_window_width);
        c.test(
            "test_the_briefing_page_break_carries_one_blank_line",
            &TestFireCastleConversation::test_the_briefing_page_break_carries_one_blank_line);
        c.test(
            "test_the_ring_handover_page_break_carries_two_blank_lines",
            &TestFireCastleConversation::test_the_ring_handover_page_break_carries_two_blank_lines);
        c.test(
            "test_an_ordinary_page_break_carries_no_blank_line",
            &TestFireCastleConversation::test_an_ordinary_page_break_carries_no_blank_line);
        c.test("test_fulgar_blank_lines_follow_the_listing", &TestFireCastleConversation::test_fulgar_blank_lines_follow_the_listing);
    });

}  // namespace ddd
