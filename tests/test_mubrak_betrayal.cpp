// Uebersetzt aus tests/test_mubrak_betrayal.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/generic_npc_reply_catalog.h"
#include "game/quests/location_greeting_override_catalog.h"
#include "game/quests/npc_keyword_conversation.h"

namespace ddd {

// Die Folge des Koenigsverrats (Abweichung Nr. 117).
//
//     ddd.twnc.prg 2028 ...:POKE49352,1:GP=GP+2E3    <- Belohnung
//     ddd.twnj.prg  297 PRINT"AN.{13}":IFPEEK(49352)GOTO1200
//     ddd.twnj.prg 1200-1205                          <- Zurueckweisung
//
// Wer dem Koenig die Koordinaten Mubraks verraet, bekommt 2000 Goldstuecke
// -- und danach redet in Mubrak niemand mehr mit ihm. Die Pruefung steht
// im Anredeblock, hinter dem "AN." und VOR der Rollenauswertung: sie gilt
// fuer jeden NPC, auch fuer die mit eigener Dienstleisterklasse.
//
// Im Port wurde das Flag gesetzt, aber nie gelesen.
class TestMubrakBetrayal : public McpTestSuite {
    DDD_CLASS(TestMubrakBetrayal, McpTestSuite)
public:
    inline static const String BETRAYAL_FLAG = "original_49352_mubrak_reported_to_king"_s;
    // Z. 1200-1205, an den Original-PRINT-Grenzen. Der Punkt hinter
    // "ERSCHLAGEN" kommt aus Z. 897 (`PRINT".%"`): Z. 1205 endet auf `;`, den
    // Satzabschluss setzt erst der Erzaehlerblock.
    static const TypedArray<String>& BETRAYAL_LINES();

    String suite_name() override;
    Ref<GameStateData> _state(bool betrayed);
    Ref<NpcKeywordConversation> _talk_to(String city, String npc_id, Ref<GameStateData> state);
    TypedArray<String> _speech(TypedArray<Ref<LocationDialogueStep>> steps);
    TypedArray<Int> _kinds(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_before_the_betrayal_mubrak_talks_normally();
    void test_after_the_betrayal_every_npc_refuses();
    void test_the_refusal_skips_the_farewell_phrase();
    void test_the_refusal_ends_with_the_narrator_line();
    void test_the_refusal_has_one_page_break();
    void test_no_other_city_reacts_to_the_flag();
    void test_the_catalog_returns_nothing_without_the_flag();
};

String TestMubrakBetrayal::suite_name() {
    return "mubrak_betrayal"_s;
}

const TypedArray<String>& TestMubrakBetrayal::BETRAYAL_LINES() {
    static const TypedArray<String> value = array_of<String>(
        {"DU HAST UNSERE"_s, "STADT AN DEN"_s, "KÖNIG VERRATEN,"_s, "UND DA WAGST DU"_s, "ES NOCH, DICH"_s, "HIER BLICKEN ZU"_s,
         "LASSEN?"_s, "VERSCHWINDE"_s, "BLOSS VON HIER,"_s, "BEVOR WIR DICH"_s, "ERSCHLAGEN."_s});
    return value;
}

Ref<GameStateData> TestMubrakBetrayal::_state(bool betrayed) {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    state->character->gold = 1000;
    if (betrayed) {
        state->game_flag_state->set_flag(BETRAYAL_FLAG, true);
    }
    return state;
}

Ref<NpcKeywordConversation> TestMubrakBetrayal::_talk_to(String city, String npc_id, Ref<GameStateData> state) {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    Ref<CityMapData> map_data = loader->load_city(city);
    assert_true(map_data != nullptr, loader->last_error);
    Dictionary npc;
    for (Dictionary spawn : map_data->get_npc_spawns()) {
        if (to_string(spawn.get("npc_id"_s, ""_s)) == npc_id) {
            npc = spawn;
            break;
        }
    }
    assert_false(npc.is_empty(), "NPC %s fehlt in %s"_s % array({npc_id, city}));
    TypedArray<String> speaker_header;
    for (Variant line : each<Variant>(npc.get("speaker_header"_s, Array()))) {
        speaker_header.append(to_string(line));
    }
    TypedArray<String> greeting_lines;
    for (Variant line : each<Variant>(npc.get("greeting_lines"_s, Array()))) {
        greeting_lines.append(to_string(line));
    }
    Ref<NpcKeywordConversation> conversation = make<NpcKeywordConversation>(
        npc_id, city, to_string(npc.get("display_name"_s, ""_s)), state->character, state, speaker_header,
        truthy(npc.get("speaker_is_female"_s, false)), greeting_lines);
    conversation->self_introduction_chance = 0.0;
    return conversation;
}

TypedArray<String> TestMubrakBetrayal::_speech(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE && step->role == LocationDialogueStep::Role::SPEECH) {
            out.append(step->text.replace(LocationDialogueStep::QUOTE_GLYPH, ""_s));
        }
    }
    return out;
}

TypedArray<Int> TestMubrakBetrayal::_kinds(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<Int> out;
    for (Ref<LocationDialogueStep> step : steps) {
        out.append(step->kind);
    }
    return out;
}

void TestMubrakBetrayal::test_before_the_betrayal_mubrak_talks_normally() {
    Ref<NpcKeywordConversation> conversation = _talk_to("mubrak"_s, "mubrak_druid_01"_s, _state(false));
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->start();
    assert_true(conversation->is_active);
    assert_false(" "_s.join(PackedStringArray(_speech(steps))).contains("VERRATEN"_s));
    // Der Verteiler laeuft: die Anrede endet mit der Eingabeaufforderung.
    assert_true(_kinds(steps).has(LocationDialogueStep::Kind::PROMPT));
}

void TestMubrakBetrayal::test_after_the_betrayal_every_npc_refuses() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    Ref<CityMapData> map_data = loader->load_city("mubrak"_s);
    assert_true(map_data != nullptr, loader->last_error);
    Int refused = 0;
    for (Dictionary spawn : map_data->get_npc_spawns()) {
        String npc_id = to_string(spawn.get("npc_id"_s, ""_s));
        if (GenericNpcReplyCatalog::get_entry("mubrak"_s, npc_id).is_empty()) {
            // Die beweglichen Statisten haben im Original keine Rollennummer.
            continue;
        }
        Ref<NpcKeywordConversation> conversation = _talk_to("mubrak"_s, npc_id, _state(true));
        TypedArray<Ref<LocationDialogueStep>> steps = conversation->start();
        [&] {
            const TypedArray<String> part1 = _speech(steps);
            const String part3 = "%s: %s"_s % array({npc_id, _speech(steps)});
            return assert_eq(part1, BETRAYAL_LINES(), part3);
        }();
        assert_false(conversation->is_active, "%s: Gespraech muss zu sein"_s % npc_id);
        refused += 1;
    }
    assert_true(refused >= 20, "nur %d NPCs geprueft"_s % refused);
}

// Z. 1205 endet auf `GOTO897`, nicht auf `GOTO880`: es gibt den
// Erzaehlertext, aber KEINE Abschiedsfloskel.
void TestMubrakBetrayal::test_the_refusal_skips_the_farewell_phrase() {
    Ref<NpcKeywordConversation> conversation = _talk_to("mubrak"_s, "mubrak_druid_01"_s, _state(true));
    TypedArray<String> lines = _speech(conversation->start());
    assert_false(" "_s.join(PackedStringArray(lines)).contains("GUTE REISE"_s));
    assert_false(" "_s.join(PackedStringArray(lines)).contains("MÖGE DIE MAGIE"_s));
}

void TestMubrakBetrayal::test_the_refusal_ends_with_the_narrator_line() {
    Ref<NpcKeywordConversation> conversation = _talk_to("mubrak"_s, "mubrak_druid_01"_s, _state(true));
    TypedArray<String> narration;
    for (Ref<LocationDialogueStep> step : conversation->start()) {
        if (step->kind == LocationDialogueStep::Kind::LINE && step->role == LocationDialogueStep::Role::NARRATOR) {
            narration.append(step->text);
        }
    }
    assert_eq(narration, array_of<String>({"ER WENDET SICH"_s, "AB."_s}));
}

// Z. 1203 `GOSUB960`: ein Wartepunkt hinter "LASSEN?".
void TestMubrakBetrayal::test_the_refusal_has_one_page_break() {
    Ref<NpcKeywordConversation> conversation = _talk_to("mubrak"_s, "mubrak_druid_01"_s, _state(true));
    Int waits = 0;
    for (Ref<LocationDialogueStep> step : conversation->start()) {
        if (step->kind == LocationDialogueStep::Kind::WAIT) {
            waits += 1;
        }
    }
    assert_eq(waits, 1);
}

// Bewegliches Pruefmass: Z. 297 steht NUR in `twnj`. Derselbe Weltzustand
// aendert in keiner anderen Stadt etwas.
void TestMubrakBetrayal::test_no_other_city_reacts_to_the_flag() {
    for (TypedArray<String> pair : array_of<TypedArray<String>>(
             {array_of<String>({"trisdic"_s, "trisdic_druid_01"_s}), array_of<String>({"ackbah"_s, "ackbah_druid_01"_s}),
              array_of<String>({"gaht"_s, "gaht_druid_01"_s})})) {
        Ref<NpcKeywordConversation> conversation = _talk_to(pair[0], pair[1], _state(true));
        TypedArray<Ref<LocationDialogueStep>> steps = conversation->start();
        assert_true(conversation->is_active, "%s darf nicht zumachen"_s % pair[0]);
        assert_false(" "_s.join(PackedStringArray(_speech(steps))).contains("VERRATEN"_s), pair[0]);
    }
}

// Die Ueberschreibung haengt am Flag, nicht am Ort allein.
void TestMubrakBetrayal::test_the_catalog_returns_nothing_without_the_flag() {
    Ref<GameStateData> without = _state(false);
    assert_true(LocationGreetingOverrideCatalog::get_override("mubrak"_s, without->game_flag_state).is_empty());
    Ref<GameStateData> with_flag = _state(true);
    assert_false(LocationGreetingOverrideCatalog::get_override("mubrak"_s, with_flag->game_flag_state).is_empty());
    assert_true(LocationGreetingOverrideCatalog::get_override("trisdic"_s, with_flag->game_flag_state).is_empty());
}

static const ClassBinder<TestMubrakBetrayal> binder_TestMubrakBetrayal(
    "TestMubrakBetrayal", "res://tests/test_mubrak_betrayal.gd", [](ClassInfo& c) {
        c.test("test_before_the_betrayal_mubrak_talks_normally", &TestMubrakBetrayal::test_before_the_betrayal_mubrak_talks_normally);
        c.test("test_after_the_betrayal_every_npc_refuses", &TestMubrakBetrayal::test_after_the_betrayal_every_npc_refuses);
        c.test("test_the_refusal_skips_the_farewell_phrase", &TestMubrakBetrayal::test_the_refusal_skips_the_farewell_phrase);
        c.test("test_the_refusal_ends_with_the_narrator_line", &TestMubrakBetrayal::test_the_refusal_ends_with_the_narrator_line);
        c.test("test_the_refusal_has_one_page_break", &TestMubrakBetrayal::test_the_refusal_has_one_page_break);
        c.test("test_no_other_city_reacts_to_the_flag", &TestMubrakBetrayal::test_no_other_city_reacts_to_the_flag);
        c.test("test_the_catalog_returns_nothing_without_the_flag", &TestMubrakBetrayal::test_the_catalog_returns_nothing_without_the_flag);
    });

}  // namespace ddd
