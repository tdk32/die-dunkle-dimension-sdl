// Uebersetzt aus tests/test_queen_speech_quotes.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/quests/keyword_interaction_result.h"
#include "game/quests/keyword_interaction_service.h"
#include "game/quests/npc_keyword_conversation.h"
#include "game/ui/c64_palette.h"

namespace ddd {

// Abweichung Nr. 295 — **die Königin unterbricht ihre Rede.**
//
// `ddd.twnc.prg` (G64), Schlüsselwort `ABKO`:
//
// ```
// 819  …:PRINT"SAGT:{13}":SYS5681:PRINT"{99}%";:RETURN     GOSUB800 endet
// 1154 PRINT"MMEN{13}":GOSUB800:PRINT"ICH...% {9E}(WEINT){13}"
//      :SYS5681:PRINT"{99}%...KANN NICHT.{13}
// 1155 …"FRAG MEINEN MANN{13}":…"NACH UNSERER{13}
// 1156 …"TOCHTER.%{13}":GOTO400
// ```
//
// `%` ist **kein Prozentzeichen**, sondern das Anführungszeichen des
// Ortszeichensatzes. Sichtbar steht dort also:
//
// ```
// "ICH..." (WEINT)        das öffnende " aus Z. 819, das schliessende aus Z. 1154
// "...KANN NICHT.         Z. 1154 zweites PRINT
// FRAG MEINEN MANN
// NACH UNSERER
// TOCHTER."
// ```
//
// Der Port führte `ICH... (WEINT)` und `...KANN NICHT.` — **zwei
// Anführungszeichen fehlten**, und `(WEINT)` stand in der Farbe der Rede
// statt in Gelb.
//
// ## Warum das so lange unbemerkt blieb
//
// Werkzeug 12 (`compare_print_literals.py`) hat die Stelle **doppelt**
// verdeckt (beides am 2026-09-10 behoben):
//
// 1. Es löschte das `%` ersatzlos. Damit suchte es `ICH... (WEINT)` —
//    genau das, was der Port fälschlich führte. Die Zeile galt als in
//    Ordnung.
// 2. Sein Muster `PRINT"([^"]*)"` verlangte ein schliessendes
//    Anführungszeichen. Das zweite Literal der Z. 1154 läuft aber ohne
//    eines bis zum Zeilenende — **1591 von 5489 Literalen (22 %) waren so
//    nie geprüft**, in `twnc` allein 119.
//
// Im ganzen Spiel gibt es nur **zwei** Farbwechsel mitten in einem Text:
// diesen und `twnq` Z. 2000 (`BENUTZE {9E}- WAS?`, Abweichung Nr. 183,
// längst gebaut). Und nur **eine** Stelle mit `%` mitten in einem Literal,
// die der Port führen muss: diese.
class TestQueenSpeechQuotes : public McpTestSuite {
    DDD_CLASS(TestQueenSpeechQuotes, McpTestSuite)
public:
    String suite_name() override;
    Ref<GameStateData> _state();
    Ref<NpcKeywordConversation> _queen(Ref<GameStateData> state);
    TypedArray<Ref<LocationDialogueStep>> _type(Ref<NpcKeywordConversation> conversation, String keyword);
    TypedArray<String> _rendered_lines(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_the_queen_closes_and_reopens_her_speech();
    void test_the_stage_direction_is_yellow();
    void test_the_speech_before_it_keeps_its_own_colour();
    void test_a_rule_without_the_field_stays_one_line();
    void test_an_unusable_entry_is_ignored();
};

String TestQueenSpeechQuotes::suite_name() {
    return "queen_speech_quotes"_s;
}

Ref<GameStateData> TestQueenSpeechQuotes::_state() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    state->character->gold = 1000;
    return state;
}

Ref<NpcKeywordConversation> TestQueenSpeechQuotes::_queen(Ref<GameStateData> state) {
    Ref<CityMapData> data = make<CityMapLoader>()->load_city("castle"_s);
    Dictionary npc;
    for (Dictionary spawn : data->get_npc_spawns()) {
        if (to_string(spawn.get("npc_id"_s, ""_s)) == "castle_queen_01"_s) {
            npc = spawn;
            break;
        }
    }
    assert_false(npc.is_empty(), "die Koenigin steht in castle"_s);
    if (npc.is_empty()) {
        return nullptr;
    }
    TypedArray<String> header;
    for (Variant line : each<Variant>(npc.get("speaker_header"_s, Array()))) {
        header.append(to_string(line));
    }
    Ref<NpcKeywordConversation> conversation = make<NpcKeywordConversation>(
        "castle_queen_01"_s, "castle"_s, to_string(npc.get("display_name"_s, ""_s)), state->character, state, header,
        truthy(npc.get("speaker_is_female"_s, false)));
    conversation->start();
    return conversation;
}

TypedArray<Ref<LocationDialogueStep>> TestQueenSpeechQuotes::_type(Ref<NpcKeywordConversation> conversation, String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : keyword) {
        steps = conversation->handle_letter(letter);
    }
    return steps;
}

// Die Texte, wie sie im Fenster stehen würden: `LINE` beginnt eine Zeile,
// `APPEND` hängt an die vorige an — genau wie `IngameScreen` es tut.
TypedArray<String> TestQueenSpeechQuotes::_rendered_lines(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            out.append(step->text);
        } else if (step->kind == LocationDialogueStep::Kind::APPEND && !out.is_empty()) {
            out.set(out.size() - 1, out[out.size() - 1] + step->text);
        }
    }
    return out;
}

// Der Kern: beide Anführungszeichen stehen da, an der richtigen Stelle.
void TestQueenSpeechQuotes::test_the_queen_closes_and_reopens_her_speech() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _queen(state);
    if (conversation == nullptr) {
        return;
    }
    TypedArray<String> lines = _rendered_lines(_type(conversation, "ABKO"_s));
    assert_true(
        lines.has("\"ICH...\" (WEINT)"_s),
        "Z. 1154: das oeffnende \" aus Z. 819, das schliessende vor (WEINT) -- steht: %s"_s % str(lines));
    assert_true(lines.has("\"...KANN NICHT."_s), "Z. 1154: die Rede beginnt wieder -- steht: %s"_s % str(lines));
    assert_true(lines.has("TOCHTER.\""_s), "Z. 1156: und schliesst am Ende -- steht: %s"_s % str(lines));
}

// Die Regieanweisung steht in **Gelb** (`{9E}`), die Rede nicht.
//
// Gemessen wird am `color_index` des Schritts, nicht an einer Rolle: nach
// Abweichung Nr. 283 trägt der Schritt das Steuerbyte der Originalzeile.
void TestQueenSpeechQuotes::test_the_stage_direction_is_yellow() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _queen(state);
    if (conversation == nullptr) {
        return;
    }
    TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, "ABKO"_s);
    Ref<LocationDialogueStep> direction;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::APPEND && step->text.contains("WEINT"_s)) {
            direction = step;
            break;
        }
    }
    assert_true(direction != nullptr, "die Regieanweisung ist ein eigener, farbiger Anhang"_s);
    if (direction == nullptr) {
        return;
    }
    assert_eq(direction->text, "(WEINT)"_s, "nur die Regieanweisung ist gelb, nicht die Rede"_s);
    assert_eq(direction->color_index, C64Palette::color_index_for_petscii(0x9E), "{9E} ist Gelb"_s);
}

// Und die Zeile davor bleibt die Rede — der Farbwechsel darf sie nicht
// mitnehmen.
void TestQueenSpeechQuotes::test_the_speech_before_it_keeps_its_own_colour() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _queen(state);
    if (conversation == nullptr) {
        return;
    }
    TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, "ABKO"_s);
    Ref<LocationDialogueStep> head;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE && step->text.begins_with("\"ICH"_s)) {
            head = step;
            break;
        }
    }
    assert_true(head != nullptr, "die Rede steht als eigene Zeile vor dem Anhang"_s);
    if (head == nullptr) {
        return;
    }
    assert_eq(head->text, "\"ICH...\" "_s, "der Kopf endet mit dem Anfuehrungszeichen und dem Leerzeichen des Originals"_s);
    assert_eq(head->role, LocationDialogueStep::Role::SPEECH, "die Rede behaelt ihre Rolle"_s);
}

// Eine Zeile **ohne** das neue Feld darf sich nicht ändern — sonst hinge
// der ganze Regelweg an einer Sonderbehandlung.
void TestQueenSpeechQuotes::test_a_rule_without_the_field_stays_one_line() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _queen(state);
    if (conversation == nullptr) {
        return;
    }
    TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, "ABKO"_s);
    Int appends = 0;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::APPEND) {
            appends += 1;
        }
    }
    // Genau zwei: die Wortergaenzung "MMEN" und die Regieanweisung.
    assert_eq(appends, 2, "nur die Worergaenzung und der eine farbige Anhang, kein Schritt mehr"_s);
}

// Der Dienstweg selbst: ein unbrauchbarer Eintrag färbt nichts.
void TestQueenSpeechQuotes::test_an_unusable_entry_is_ignored() {
    Ref<KeywordInteractionService> service = make<KeywordInteractionService>();
    Dictionary source = dict(
        {{"messages"_s, array({"EINS"_s, "ZWEI"_s})},
         {"messages_tail_colour"_s, dict({{"0"_s, dict({{"petscii"_s, 158}})}, {"1"_s, dict({{"split"_s, 2}})}})}});
    Ref<KeywordInteractionResult> result = make<KeywordInteractionResult>();
    service->_set_messages(result, source, "messages"_s);
    assert_true(result->message_tail_colours.is_empty(), "ein fehlender Split und eine fehlende Farbe faerben nichts"_s);
}

static const ClassBinder<TestQueenSpeechQuotes> binder_TestQueenSpeechQuotes(
    "TestQueenSpeechQuotes", "res://tests/test_queen_speech_quotes.gd", [](ClassInfo& c) {
        c.test("test_the_queen_closes_and_reopens_her_speech", &TestQueenSpeechQuotes::test_the_queen_closes_and_reopens_her_speech);
        c.test("test_the_stage_direction_is_yellow", &TestQueenSpeechQuotes::test_the_stage_direction_is_yellow);
        c.test("test_the_speech_before_it_keeps_its_own_colour", &TestQueenSpeechQuotes::test_the_speech_before_it_keeps_its_own_colour);
        c.test("test_a_rule_without_the_field_stays_one_line", &TestQueenSpeechQuotes::test_a_rule_without_the_field_stays_one_line);
        c.test("test_an_unusable_entry_is_ignored", &TestQueenSpeechQuotes::test_an_unusable_entry_is_ignored);
    });

}  // namespace ddd
