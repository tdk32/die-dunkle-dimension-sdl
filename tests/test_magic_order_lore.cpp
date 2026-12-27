// Uebersetzt aus tests/test_magic_order_lore.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/magic_orders/spell_teacher_catalog.h"
#include "game/quests/npc_keyword_conversation.h"
#include "game/quests/npc_keyword_conversation_state.h"

namespace ddd {

// Die Loretexte der beiden Magierorden (Abweichung Nr. 111): alle
// Verteilerzweige von `twnk`/`twnl`, die KEIN Zauberwort sind.
//
//     twnk 401-403  WEIS/ZIRK/ZAUB -> 1000/1001
//     twnk 404      MAGI -> 1010 (Meister) bzw. 1020/1021 (Adept)
//     twnk 430-433  MEIS/SCHU/BOES
//     twnl 401-404  SCHW/ZIRK/ZAUB/MAGI
//     twnl 427/428  MEIS/BOES
//
// `twnk` Z. 2820-2862 ist der wichtigste Textblock des Spiels: dort steht,
// dass der Name des Boesen RUECKWAERTS gerufen werden muss -- der Grund,
// warum die sieben Tafeln TROFNIH ergeben.
class TestMagicOrderLore : public McpTestSuite {
    DDD_CLASS(TestMagicOrderLore, McpTestSuite)
public:
    String suite_name() override;
    Ref<GameStateData> _state();
    Ref<NpcKeywordConversation> _talk_to(String location_id, String npc_id, Ref<GameStateData> state);
    TypedArray<Ref<LocationDialogueStep>> _type(Ref<NpcKeywordConversation> conversation, String keyword);
    TypedArray<String> _plain(TypedArray<Ref<LocationDialogueStep>> steps);
    Ref<LocationDialogueStep> _echo_step(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_the_master_explains_the_name_of_the_evil();
    void test_rueckwaerts_is_highlighted_in_white();
    void test_adepts_send_the_player_to_the_master();
    void test_the_long_block_has_six_page_breaks();
    void test_black_tower_tells_the_story_of_the_seven_tablets();
    void test_declining_the_question_withholds_the_tablet_hint();
    void test_accepting_the_question_gives_the_tablet_hint();
    void test_black_tower_master_is_dead();
    void test_schueler_echo_overwrites_the_typed_u();
    void test_every_other_echo_only_appends();
    void test_both_orders_describe_themselves_with_their_own_words();
    void test_each_adept_names_his_own_spell();
    void test_the_master_answers_magi_differently();
    void test_the_master_no_longer_answers_with_a_placeholder();
};

String TestMagicOrderLore::suite_name() {
    return "magic_order_lore"_s;
}

Ref<GameStateData> TestMagicOrderLore::_state() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    state->character->intelligence = 20;
    state->character->gold = 1000;
    return state;
}

Ref<NpcKeywordConversation> TestMagicOrderLore::_talk_to(String location_id, String npc_id, Ref<GameStateData> state) {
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
    conversation->self_introduction_chance = 0.0;
    Ref<SpellTeacherData> teacher = SpellTeacherCatalog::get_teacher_for_npc(location_id, npc_id);
    if (teacher != nullptr) {
        conversation->attach_spell_teacher(teacher);
    }
    conversation->start();
    return conversation;
}

TypedArray<Ref<LocationDialogueStep>> TestMagicOrderLore::_type(Ref<NpcKeywordConversation> conversation, String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (Int index = 0, index_end = keyword.length(); index < index_end; ++index) {
        steps = conversation->handle_letter(keyword.substr(index, 1));
    }
    return steps;
}

// Nur die REDE, ohne die gelbe Sprecherkopfzeile (GOSUB800) und ohne das
// Original-Anfuehrungszeichen.
TypedArray<String> TestMagicOrderLore::_plain(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE && step->role == LocationDialogueStep::Role::SPEECH) {
            out.append(step->text.replace(LocationDialogueStep::QUOTE_GLYPH, ""_s));
        }
    }
    return out;
}

Ref<LocationDialogueStep> TestMagicOrderLore::_echo_step(TypedArray<Ref<LocationDialogueStep>> steps) {
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::APPEND) {
            return step;
        }
    }
    return nullptr;
}

// --- Der Kerntext: der Name des Boesen (twnk Z. 2820-2862) ---

// Nur der Zaubermeister erzaehlt ihn (Z. 432 `IFH=1ANDN$="BOES"`).
void TestMagicOrderLore::test_the_master_explains_the_name_of_the_evil() {
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_garthim"_s, _state());
    TypedArray<String> lines = _plain(_type(conversation, "BOES"_s));
    assert_contains(lines, "DER NAME DES"_s);
    assert_contains(lines, "MÄCHTIGSTE WAFFE"_s);
    assert_contains(lines, "MUSST IHN IM"_s);
    assert_contains(lines, "RÜCKWÄRTS!"_s);
    assert_contains(lines, "HAUSE ZURÜCKGE-"_s);
    assert_eq(lines.size(), 47, "Z. 2820-2862 sind 47 gedruckte Zeilen"_s);
}

// Z. 2842 `PRINT"{05}RÜCKWÄRTS{99}!"`: "RÜCKWÄRTS" steht WEISS mitten im
// hellgruenen Absatz -- die einzige Hervorhebung dieser Art in beiden
// Treibern. Das "!" dahinter ist wieder hellgruen.
void TestMagicOrderLore::test_rueckwaerts_is_highlighted_in_white() {
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_garthim"_s, _state());
    TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, "BOES"_s);
    TypedArray<Ref<LocationDialogueStep>> emphasised;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE && step->emphasis_length > 0) {
            emphasised.append(step);
        }
    }
    assert_eq(emphasised.size(), 1, "genau eine hervorgehobene Zeile"_s);
    assert_eq(emphasised[0]->text, "RÜCKWÄRTS!"_s);
    assert_eq(emphasised[0]->emphasis_length, 9, "nur RÜCKWÄRTS, nicht das Ausrufezeichen"_s);
}

// Bewegliches Pruefmass: die Adepten haben denselben Zweig NICHT (Z. 433
// `IFN$="BOES"GOTO2890`) -- sie verweisen auf den Meister.
void TestMagicOrderLore::test_adepts_send_the_player_to_the_master() {
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_ralph"_s, _state());
    TypedArray<String> lines = _plain(_type(conversation, "BOES"_s));
    assert_contains(lines, "FRAGE UNSEREN"_s);
    assert_contains(lines, "MEISTER DANACH."_s);
    assert_false(" "_s.join(PackedStringArray(lines)).contains("RÜCKWÄRTS"_s));
}

// Z. 2826/2832/2840/2842/2852/2856: sechs `GOSUB960` im laengsten Block
// des Spiels.
void TestMagicOrderLore::test_the_long_block_has_six_page_breaks() {
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_garthim"_s, _state());
    TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, "BOES"_s);
    Int waits = 0;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::WAIT) {
            waits += 1;
        }
    }
    assert_eq(waits, 6);
}

// --- Der Bericht des Schwarzen Turms (twnl Z. 2810-2853) ---

// Die Vorgeschichte der sieben Tafeln, mit der J/N-Frage in Z. 2848/2849.
void TestMagicOrderLore::test_black_tower_tells_the_story_of_the_seven_tablets() {
    Ref<NpcKeywordConversation> conversation = _talk_to("black_tower"_s, "black_tower_ortwin"_s, _state());
    TypedArray<String> lines = _plain(_type(conversation, "BOES"_s));
    assert_contains(lines, "ES WAR ALLES"_s);
    assert_contains(lines, "IN SIEBEN TEILE."_s);
    assert_contains(lines, "STABEN DES GRAU-"_s);
    // Z. 2848 endet auf der Frage -- der Rest kommt erst nach "J".
    assert_contains(lines, "WAHR?"_s);
    assert_false(" "_s.join(PackedStringArray(lines)).contains("FRAG DIE ZAUBE-"_s));
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::PRE_CONFIRM);
}

// Z. 2849 `IFU$="N"THENPRINT"DU GLÜCKLICHER."`: wer die Frage verneint,
// bekommt den entscheidenden Hinweis NICHT.
void TestMagicOrderLore::test_declining_the_question_withholds_the_tablet_hint() {
    Ref<NpcKeywordConversation> conversation = _talk_to("black_tower"_s, "black_tower_ortwin"_s, _state());
    _type(conversation, "BOES"_s);
    TypedArray<String> lines = _plain(conversation->handle_yes_no(false));
    assert_contains(lines, "DU GLÜCKLICHER."_s);
    assert_false(" "_s.join(PackedStringArray(lines)).contains("FRAG DIE ZAUBE-"_s));
}

void TestMagicOrderLore::test_accepting_the_question_gives_the_tablet_hint() {
    Ref<NpcKeywordConversation> conversation = _talk_to("black_tower"_s, "black_tower_ortwin"_s, _state());
    _type(conversation, "BOES"_s);
    TypedArray<String> lines = _plain(conversation->handle_yes_no(true));
    assert_contains(lines, "FRAG DIE ZAUBE-"_s);
    assert_contains(lines, "REIHENFOLGE DER"_s);
    assert_contains(lines, "BUCHSTABEN."_s);
}

// Z. 2800/2801: der Meister des Schwarzen Zirkels ist tot.
void TestMagicOrderLore::test_black_tower_master_is_dead() {
    Ref<NpcKeywordConversation> conversation = _talk_to("black_tower"_s, "black_tower_ortwin"_s, _state());
    TypedArray<String> lines = _plain(_type(conversation, "MEIS"_s));
    assert_contains(lines, "DER NAME DES"_s);
    assert_contains(lines, "GETÖTET."_s);
}

// --- Die Wortergaenzungen ---

// Z. 2810 `PRINT"{9D}ÜLER"`: `{9D}` ist CRSR LINKS -- aus dem getippten
// `SCHU` wird `SCHÜLER`, nicht `SCHUÜLER`.
void TestMagicOrderLore::test_schueler_echo_overwrites_the_typed_u() {
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_garthim"_s, _state());
    Ref<LocationDialogueStep> echo = _echo_step(_type(conversation, "SCHU"_s));
    assert_true(echo != nullptr);
    assert_eq(echo->text, "ÜLER"_s);
    assert_eq(echo->backspace_count, 1);
}

// Bewegliches Pruefmass: jede andere Wortergaenzung haengt nur an.
void TestMagicOrderLore::test_every_other_echo_only_appends() {
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_garthim"_s, _state());
    Ref<LocationDialogueStep> echo = _echo_step(_type(conversation, "MEIS"_s));
    assert_eq(echo->text, "TER"_s);
    assert_eq(echo->backspace_count, 0);
    Ref<LocationDialogueStep> second = _echo_step(_type(conversation, "WEIS"_s));
    assert_eq(second->text, "SER ZIRKEL"_s);
    assert_eq(second->backspace_count, 0);
}

// --- Die Selbstbeschreibung ---

// Z. 1000/1001 gegen Z. 1000-1002: beide Orden beschreiben sich, aber mit
// verschiedenen Worten. In `twnk` fehlt dem Original die Silbe "SCHAFT" --
// Z. 1001 setzt direkt mit "BEHERRSCHEN DIE" fort.
void TestMagicOrderLore::test_both_orders_describe_themselves_with_their_own_words() {
    Ref<NpcKeywordConversation> white = _talk_to("white_circle"_s, "white_circle_ralph"_s, _state());
    TypedArray<String> white_lines = _plain(_type(white, "ZIRK"_s));
    assert_eq(white_lines, array_of<String>({"DIE ZAUBERER"_s, "UNSERER BRUDER-"_s, "BEHERRSCHEN DIE"_s, "WEISSE MAGIE."_s}));
    Ref<NpcKeywordConversation> black = _talk_to("black_tower"_s, "black_tower_ortwin"_s, _state());
    TypedArray<String> black_lines = _plain(_type(black, "ZIRK"_s));
    assert_eq(
        black_lines, array_of<String>({"DIE ZAUBERER"_s, "UNSERER BRUDER-"_s, "SCHAFT BEHERR-"_s, "SCHEN DIE"_s, "SCHWARZE MAGIE."_s}));
}

// Z. 1021 `PRINTZ$(H-2)"-"`: jeder Adept nennt SEINEN Zauber. Der Name
// kommt aus DATA 50000-50002 der Ordenstreiber und weicht von den
// abgekuerzten Kampfmenue-Namen ab ("MAGISCH. LICHT" gegen "MAG. LICHT").
void TestMagicOrderLore::test_each_adept_names_his_own_spell() {
    TypedArray<String> ralph = _plain(_type(_talk_to("white_circle"_s, "white_circle_ralph"_s, _state()), "MAGI"_s));
    assert_contains(ralph, "MAGISCH. LICHT-"_s);
    TypedArray<String> ortwin = _plain(_type(_talk_to("black_tower"_s, "black_tower_ortwin"_s, _state()), "MAGI"_s));
    assert_contains(ortwin, "DONNERKEIL-"_s);
    assert_false(" "_s.join(PackedStringArray(ralph)).contains("DONNERKEIL"_s));
}

// Z. 1010/1011: der Meister lehrt selbst keinen Zauber -- er hat als
// einziger eine andere MAGI-Antwort.
void TestMagicOrderLore::test_the_master_answers_magi_differently() {
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_garthim"_s, _state());
    TypedArray<String> lines = _plain(_type(conversation, "MAGI"_s));
    assert_eq(lines, array_of<String>({"ICH LEHRE SIE"_s, "AN MEINE"_s, "SCHÜLER."_s}));
}

// --- Der Platzhalter ist weg ---

// Bis 2026-08-21 antwortete der Zaubermeister mit "NICHT IMPLEMENTIERT." --
// dem einzigen Entwicklertext, der im Spiel sichtbar wurde.
void TestMagicOrderLore::test_the_master_no_longer_answers_with_a_placeholder() {
    Ref<NpcKeywordConversation> conversation = _talk_to("white_circle"_s, "white_circle_garthim"_s, _state());
    for (String keyword : array_of<String>({"NAME"_s, "BERU"_s, "GESU"_s, "MEIS"_s, "BOES"_s, "MAGI"_s, "WEIS"_s})) {
        TypedArray<String> lines = _plain(_type(conversation, keyword));
        assert_false(" "_s.join(PackedStringArray(lines)).contains("NICHT IMPLEMENTIERT"_s), "%s: %s"_s % array({keyword, lines}));
        assert_false(lines.is_empty(), "%s bleibt unbeantwortet"_s % keyword);
    }
}

static const ClassBinder<TestMagicOrderLore> binder_TestMagicOrderLore(
    "TestMagicOrderLore", "res://tests/test_magic_order_lore.gd", [](ClassInfo& c) {
        c.test("test_the_master_explains_the_name_of_the_evil", &TestMagicOrderLore::test_the_master_explains_the_name_of_the_evil);
        c.test("test_rueckwaerts_is_highlighted_in_white", &TestMagicOrderLore::test_rueckwaerts_is_highlighted_in_white);
        c.test("test_adepts_send_the_player_to_the_master", &TestMagicOrderLore::test_adepts_send_the_player_to_the_master);
        c.test("test_the_long_block_has_six_page_breaks", &TestMagicOrderLore::test_the_long_block_has_six_page_breaks);
        c.test(
            "test_black_tower_tells_the_story_of_the_seven_tablets",
            &TestMagicOrderLore::test_black_tower_tells_the_story_of_the_seven_tablets);
        c.test(
            "test_declining_the_question_withholds_the_tablet_hint",
            &TestMagicOrderLore::test_declining_the_question_withholds_the_tablet_hint);
        c.test("test_accepting_the_question_gives_the_tablet_hint", &TestMagicOrderLore::test_accepting_the_question_gives_the_tablet_hint);
        c.test("test_black_tower_master_is_dead", &TestMagicOrderLore::test_black_tower_master_is_dead);
        c.test("test_schueler_echo_overwrites_the_typed_u", &TestMagicOrderLore::test_schueler_echo_overwrites_the_typed_u);
        c.test("test_every_other_echo_only_appends", &TestMagicOrderLore::test_every_other_echo_only_appends);
        c.test(
            "test_both_orders_describe_themselves_with_their_own_words",
            &TestMagicOrderLore::test_both_orders_describe_themselves_with_their_own_words);
        c.test("test_each_adept_names_his_own_spell", &TestMagicOrderLore::test_each_adept_names_his_own_spell);
        c.test("test_the_master_answers_magi_differently", &TestMagicOrderLore::test_the_master_answers_magi_differently);
        c.test(
            "test_the_master_no_longer_answers_with_a_placeholder",
            &TestMagicOrderLore::test_the_master_no_longer_answers_with_a_placeholder);
    });

}  // namespace ddd
