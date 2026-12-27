// Uebersetzt aus tests/test_location_wide_keywords.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/healing/healer_catalog.h"
#include "game/healing/healing_conversation.h"
#include "game/herbalist/herbalist_catalog.h"
#include "game/herbalist/herbalist_conversation.h"
#include "game/innkeepers/innkeeper_catalog.h"
#include "game/innkeepers/innkeeper_conversation.h"
#include "game/merchant/merchant_catalog.h"
#include "game/merchant/merchant_data.h"
#include "game/quests/generic_npc_reply_catalog.h"
#include "game/quests/npc_keyword_conversation.h"
#include "game/quests/service_keyword_fallback.h"
#include "game/training/trainer_catalog.h"
#include "game/training/training_conversation.h"

namespace ddd {

// Verteilerzweige OHNE Rollenbedingung (Abweichung Nr. 116).
//
// Fast jeder Zweig eines Ortsverteilers haengt an einer Rollennummer
// (`IFH=6ANDN$="GURU"GOTO1100`). Im Bereich Z. 400-470 aller acht
// Ortstreiber gibt es genau **einen**, der das nicht tut und trotzdem kein
// Standardwort ist:
//
//     ddd.twng.prg Z. 412  IFN$="OPEC"GOTO1120
//
// In Ackbah beantwortet damit JEDER ansprechbare NPC das Wort `OPEC` mit
// dem Lobpreis des Wuestengottes -- die Wache genauso wie der Druide.
//
// Die Referenzauflage schreibt hier `RAST` und RASTULLAH; die G64 hat
// beides ersetzt, und das Handbuch nennt den Gott ebenfalls OPEC
// (Kap. 4, Ackbah). Abweichung Nr. 171.
class TestLocationWideKeywords : public McpTestSuite {
    DDD_CLASS(TestLocationWideKeywords, McpTestSuite)
public:
    // Z. 1120/1121, an den Original-PRINT-Grenzen.
    static const TypedArray<String>& OPEC_LINES();
    // Die Referenzauflage ergaenzt in Z. 1120 mit `PRINT"ULLAH{13}"` das
    // getippte RAST zu RASTULLAH. Die G64 druckt dort nur noch ein `{11}`:
    // OPEC ist mit vier Buchstaben vollstaendig, es bleibt nichts zu
    // ergaenzen.
    //
    // **KORREKTUR 2026-09-03 (Abweichung Nr. 214.8.2).** Hier stand bis dahin
    // `const OPEC_ECHO := " "` mit der Begruendung "wie bei jeder Regel ohne
    // Ergaenzung, siehe Z. 440 `PRINT" {13}"`". Das war eine Annahme, keine
    // Messung -- und sie war falsch. `{11}` ist CRSR RUNTER und schreibt an der
    // Cursorstelle GAR NICHTS, waehrend das Leerzeichen aus Z. 440 den
    // Eingabecursor aus Z. 930 (`PRINT U$"{C7}{9D}"`) ueberschreibt.
    //
    // In VICE am laufenden Original gemessen: nach `{11}` steht in
    // Bildschirmzeile 23 `@OPEC` + Schirmcode `$47`, nach `" "` dagegen
    // `@OPEC` + Leerzeichen. Der Cursor bleibt also stehen und wandert mit dem
    // Fenster nach oben. Kein Bildlauf, keine Extrazeile -- genau ein Zeichen.
    // Das Bild dazu prueft die Suite `keyword_echo_cursor`.
    inline static const String OPEC_ECHO = ""_s;

    String suite_name() override;
    Ref<GameStateData> _state();
    Ref<NpcKeywordConversation> _talk_to(String city, String npc_id, Ref<GameStateData> state);
    TypedArray<Ref<LocationDialogueStep>> _type(Ref<NpcKeywordConversation> conversation, String keyword);
    TypedArray<String> _speech(TypedArray<Ref<LocationDialogueStep>> steps);
    String _echo(TypedArray<Ref<LocationDialogueStep>> steps);
    bool _keeps_cursor(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_every_ackbah_npc_answers_opec();
    void test_opec_is_unknown_in_every_other_city();
    void test_the_same_npc_role_answers_in_ackbah();
    TypedArray<String> _service_lines(Ref<Object> conversation, String keyword);
    String _service_echo(Ref<Object> conversation, String keyword);
    void test_the_healer_of_ackbah_answers_opec();
    void test_the_innkeeper_of_ackbah_answers_opec();
    void test_the_herbalist_of_ackbah_answers_opec();
    void test_the_trainer_of_ackbah_answers_opec();
    void test_the_service_classes_echo_nothing_too();
    void test_a_service_keyword_with_an_echo_still_erases_the_cursor();
    Array _ackbah_service_conversations();
    bool _service_keeps_cursor(Ref<Object> conversation, String keyword);
    void test_a_word_without_a_rule_still_gets_the_default_answer();
    void test_a_gated_rule_is_not_answered_by_the_fallback();
    void test_the_two_merchants_are_no_longer_a_bypass();
};

String TestLocationWideKeywords::suite_name() {
    return "location_wide_keywords"_s;
}

const TypedArray<String>& TestLocationWideKeywords::OPEC_LINES() {
    static const TypedArray<String> value = array_of<String>({"GEPRIESEN SEI"_s, "OPEC, DER"_s, "ALLMÄCHTIGE GOTT"_s, "DER WÜSTE."_s});
    return value;
}

Ref<GameStateData> TestLocationWideKeywords::_state() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    state->character->gold = 1000;
    return state;
}

Ref<NpcKeywordConversation> TestLocationWideKeywords::_talk_to(String city, String npc_id, Ref<GameStateData> state) {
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
    Ref<NpcKeywordConversation> conversation = make<NpcKeywordConversation>(
        npc_id, city, to_string(npc.get("display_name"_s, ""_s)), state->character, state, speaker_header,
        truthy(npc.get("speaker_is_female"_s, false)));
    conversation->self_introduction_chance = 0.0;
    conversation->start();
    return conversation;
}

TypedArray<Ref<LocationDialogueStep>> TestLocationWideKeywords::_type(Ref<NpcKeywordConversation> conversation, String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (Int index = 0, index_end = keyword.length(); index < index_end; ++index) {
        steps = conversation->handle_letter(keyword.substr(index, 1));
    }
    return steps;
}

TypedArray<String> TestLocationWideKeywords::_speech(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE && step->role == LocationDialogueStep::Role::SPEECH) {
            out.append(step->text.replace(LocationDialogueStep::QUOTE_GLYPH, ""_s));
        }
    }
    return out;
}

String TestLocationWideKeywords::_echo(TypedArray<Ref<LocationDialogueStep>> steps) {
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::APPEND) {
            return step->text;
        }
    }
    return ""_s;
}

// `twng` Z. 1120 der G64 (`PRINT"{11}{13}"`) laesst den Eingabecursor
// stehen, statt ihn mit einem Leerzeichen zu loeschen (Nr. 214.8.2).
bool TestLocationWideKeywords::_keeps_cursor(TypedArray<Ref<LocationDialogueStep>> steps) {
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::APPEND) {
            return step->keeps_cursor;
        }
    }
    return false;
}

// Z. 412 hat keine `IFH=`-Bedingung: das Wort gilt fuer jede Rolle.
void TestLocationWideKeywords::test_every_ackbah_npc_answers_opec() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    Ref<CityMapData> map_data = loader->load_city("ackbah"_s);
    assert_true(map_data != nullptr, loader->last_error);
    Int answered = 0;
    for (Dictionary spawn : map_data->get_npc_spawns()) {
        String npc_id = to_string(spawn.get("npc_id"_s, ""_s));
        if (GenericNpcReplyCatalog::get_entry("ackbah"_s, npc_id).is_empty()) {
            // Nur ZWEI der vier beweglichen Figuren bleiben ohne
            // Rollennummer: `DATA 50100` gibt ihnen die Kacheln 17,17,21,21,
            // und Z. 260 macht aus Kachel 21 die Wache H=1. Die beiden mit
            // Kachel 17 stehen in keiner Bedingung und fallen in Z. 279
            // ("KEINE ANTWORT!") -- sie allein werden hier uebersprungen
            // (Abweichung Nr. 213).
            continue;
        }
        Ref<NpcKeywordConversation> conversation = _talk_to("ackbah"_s, npc_id, _state());
        TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, "OPEC"_s);
        assert_eq(_speech(steps), OPEC_LINES(), npc_id);
        assert_eq(_echo(steps), OPEC_ECHO, npc_id);
        // Nicht nur "kein Text", sondern der richtige Grund dafuer: der
        // Schritt muss den Eingabecursor stehen lassen. Ohne diese
        // Zusicherung waere ein verlorengegangenes Echo genauso gruen.
        assert_true(_keeps_cursor(steps), "%s: der Cursor muss stehen bleiben"_s % npc_id);
        answered += 1;
    }
    // 19 stehende plus die zwei patrouillierenden Wachen (Nr. 213).
    assert_eq(answered, 21, "alle einundzwanzig sprechenden NPCs Ackbahs"_s);
}

// Bewegliches Pruefmass: `OPEC` steht in KEINEM anderen Ortstreiber. Wer
// es in Mubrak tippt, bekommt die Standardabsage aus Z. 440.
void TestLocationWideKeywords::test_opec_is_unknown_in_every_other_city() {
    for (TypedArray<String> pair : array_of<TypedArray<String>>(
             {array_of<String>({"mubrak"_s, "mubrak_druid_01"_s}), array_of<String>({"trisdic"_s, "trisdic_druid_01"_s}),
              array_of<String>({"gaht"_s, "gaht_druid_01"_s})})) {
        Ref<NpcKeywordConversation> conversation = _talk_to(pair[0], pair[1], _state());
        TypedArray<String> lines = _speech(_type(conversation, "OPEC"_s));
        assert_true(
            " "_s.join(PackedStringArray(lines)).contains("DAZU KANN"_s),
            "%s soll OPEC nicht kennen, sagte aber: %s"_s % array({pair[0], lines}));
    }
}

// Der Gegenbeweis zur Regel selbst: dasselbe Wort bei demselben NPC in
// Ackbah -- damit der Test darueber nicht nur beweist, dass irgendwo eine
// Absage kommt.
void TestLocationWideKeywords::test_the_same_npc_role_answers_in_ackbah() {
    Ref<NpcKeywordConversation> conversation = _talk_to("ackbah"_s, "ackbah_druid_01"_s, _state());
    assert_eq(_speech(_type(conversation, "OPEC"_s)), OPEC_LINES());
}

// --- Die vier Dienstleister Ackbahs (Abweichung Nr. 149) ---

// Der Test darueber prueft die REGELN. Bis zum 2026-08-21 erreichten vier
// NPCs Ackbahs sie im Spiel nicht: Heiler, Gastwirt, Kraeuterweib und
// Trainer starten im CityController eine eigene Dienstleisterklasse, die
// den Verteiler ERSETZT.
//
// Der strukturelle Bypass besteht weiter -- die Klassen werden weiterhin
// vor `_begin_npc_keyword_conversation()` abgefangen. Was nicht mehr
// besteht, ist seine WIRKUNG: jede der fuenf Klassen fragt fuer ein Wort,
// das sie selbst nicht kennt, erst den Verteiler
// (`ServiceKeywordFallback`), bevor sie mit "DAZU KANN ICH DIR NICHTS
// SAGEN." antwortet.
//
// Diese Tests gehen deshalb ueber die ECHTEN Gespraechsklassen, nicht ueber
// `NpcKeywordConversation` -- sonst pruefen sie den Weg, den der Spieler
// gar nicht nimmt.
TypedArray<String> TestLocationWideKeywords::_service_lines(Ref<Object> conversation, String keyword) {
    Array steps;
    for (Int index = 0, index_end = keyword.length(); index < index_end; ++index) {
        steps = invoke(conversation, "handle_letter"_s, keyword.substr(index, 1)).to<Array>();
    }
    TypedArray<String> out;
    for (Variant step : steps) {
        if (prop(step, "kind"_s) == LocationDialogueStep::Kind::LINE && prop(step, "role"_s) == LocationDialogueStep::Role::SPEECH) {
            out.append(to_string(prop(step, "text"_s)).replace(LocationDialogueStep::QUOTE_GLYPH, ""_s));
        }
    }
    return out;
}

String TestLocationWideKeywords::_service_echo(Ref<Object> conversation, String keyword) {
    Array steps;
    for (Int index = 0, index_end = keyword.length(); index < index_end; ++index) {
        steps = invoke(conversation, "handle_letter"_s, keyword.substr(index, 1)).to<Array>();
    }
    for (Variant step : steps) {
        if (prop(step, "kind"_s) == LocationDialogueStep::Kind::APPEND) {
            return to_string(prop(step, "text"_s));
        }
    }
    return ""_s;
}

void TestLocationWideKeywords::test_the_healer_of_ackbah_answers_opec() {
    Ref<GameStateData> state = _state();
    Ref<HealingConversation> conversation = make<HealingConversation>(HealerCatalog::get_healer("infarktus"_s), state->character);
    conversation->start();
    assert_eq(_service_lines(conversation, "OPEC"_s), OPEC_LINES());
}

void TestLocationWideKeywords::test_the_innkeeper_of_ackbah_answers_opec() {
    Ref<GameStateData> state = _state();
    Ref<InnkeeperConversation> conversation =
        make<InnkeeperConversation>(InnkeeperCatalog::get_innkeeper("ackbah_ali"_s), state->character, state);
    conversation->start();
    assert_eq(_service_lines(conversation, "OPEC"_s), OPEC_LINES());
}

void TestLocationWideKeywords::test_the_herbalist_of_ackbah_answers_opec() {
    Ref<GameStateData> state = _state();
    Ref<HerbalistConversation> conversation = make<HerbalistConversation>();
    conversation->character_override = state->character;
    conversation->start(HerbalistCatalog::get_for_city("ackbah"_s));
    assert_eq(_service_lines(conversation, "OPEC"_s), OPEC_LINES());
}

void TestLocationWideKeywords::test_the_trainer_of_ackbah_answers_opec() {
    Ref<GameStateData> state = _state();
    Ref<TrainingConversation> conversation = make<TrainingConversation>(TrainerCatalog::get_trainer("ueselguer"_s), state->character);
    conversation->start();
    assert_eq(_service_lines(conversation, "OPEC"_s), OPEC_LINES());
}

// Die Wortergaenzung kommt aus derselben Regel: die G64 laesst sie in
// Z. 1120 leer, weil OPEC schon vollstaendig getippt ist.
// **Alle vier Ackbah-Dienstleister, nicht nur der Heiler.** `OPEC` ist der
// einzige Verteilerzweig ohne `IFH=`-Bedingung (Z. 412) und gilt damit
// gerade fuer die Rollen, die im Port eine eigene Klasse haben. Sie laufen
// ueber `ServiceKeywordFallback`, nicht ueber `NpcKeywordConversation` --
// zwei Wege durch dieselbe Originalzeile, die auseinanderdriften koennen.
//
// Bis zum 2026-09-03 stand hier nur der Heiler, und der Vergleich galt
// einem Leerzeichen. Beides ist nachgezogen: geprueft wird jetzt jede der
// vier Klassen, und zwar auf den stehenden Eingabecursor aus Z. 1120 der
// G64 (Nr. 214.8.2).
void TestLocationWideKeywords::test_the_service_classes_echo_nothing_too() {
    for (Variant entry : _ackbah_service_conversations()) {
        String label = to_string(entry[0]);
        Ref<Object> conversation = entry[1].to<Object>();
        assert_eq(_service_echo(conversation, "OPEC"_s), OPEC_ECHO, label);
        assert_true(_service_keeps_cursor(conversation, "OPEC"_s), "%s: der Cursor muss stehen bleiben wie im Verteilerweg"_s % label);
    }
}

// Gegenprobe im selben Weg: ein Wort MIT Ergaenzung darf den Cursor nicht
// stehen lassen. Ohne diesen Fall waere die Zusicherung oben auch mit einer
// Umsetzung gruen, die den Cursor immer stehen laesst.
void TestLocationWideKeywords::test_a_service_keyword_with_an_echo_still_erases_the_cursor() {
    for (Variant entry : _ackbah_service_conversations()) {
        String label = to_string(entry[0]);
        Ref<Object> conversation = entry[1].to<Object>();
        // Z. 420 `IFN$="WIED"THENPRINT"ERSEHEN.{13}"` -- der gemeinsame
        // Rahmen, den jede Rolle kennt.
        assert_eq(_service_echo(conversation, "WIED"_s), "ERSEHEN."_s, label);
        assert_false(_service_keeps_cursor(conversation, "WIED"_s), label);
    }
}

Array TestLocationWideKeywords::_ackbah_service_conversations() {
    Array out;
    Ref<GameStateData> healer_state = _state();
    Ref<HealingConversation> healer = make<HealingConversation>(HealerCatalog::get_healer("infarktus"_s), healer_state->character);
    healer->start();
    out.append(array({"Heiler"_s, healer}));
    Ref<GameStateData> herb_state = _state();
    Ref<HerbalistConversation> herbalist = make<HerbalistConversation>();
    herbalist->character_override = herb_state->character;
    herbalist->start(HerbalistCatalog::get_for_city("ackbah"_s));
    out.append(array({"Kraeuterweib"_s, herbalist}));
    Ref<GameStateData> trainer_state = _state();
    Ref<TrainingConversation> trainer = make<TrainingConversation>(TrainerCatalog::get_trainer("ueselguer"_s), trainer_state->character);
    trainer->start();
    out.append(array({"Trainer"_s, trainer}));
    Ref<GameStateData> inn_state = _state();
    Ref<InnkeeperConversation> innkeeper =
        make<InnkeeperConversation>(InnkeeperCatalog::get_innkeeper("ackbah_ali"_s), inn_state->character, inn_state);
    innkeeper->start();
    out.append(array({"Wirt"_s, innkeeper}));
    return out;
}

// `true`, wenn der Wortergaenzungsschritt den Eingabecursor stehen laesst.
bool TestLocationWideKeywords::_service_keeps_cursor(Ref<Object> conversation, String keyword) {
    Array steps;
    for (Int index = 0, index_end = keyword.length(); index < index_end; ++index) {
        steps = invoke(conversation, "handle_letter"_s, keyword.substr(index, 1)).to<Array>();
    }
    for (Variant step : steps) {
        if (prop(step, "kind"_s) == LocationDialogueStep::Kind::APPEND) {
            return prop(step, "keeps_cursor"_s).to<bool>();
        }
    }
    return false;
}

// Das bewegliche Pruefmass: der Rueckfallweg antwortet NUR auf Regeln
// dieses NPC. Ein Wort ohne Regel bleibt bei der Sammelabsage -- sonst
// waere "der Verteiler wird gefragt" auch dann erfuellt, wenn die Klasse
// jede beliebige Regel des ganzen Katalogs beantwortete.
void TestLocationWideKeywords::test_a_word_without_a_rule_still_gets_the_default_answer() {
    Ref<GameStateData> state = _state();
    Ref<HealingConversation> conversation = make<HealingConversation>(HealerCatalog::get_healer("infarktus"_s), state->character);
    conversation->start();
    TypedArray<String> lines = _service_lines(conversation, "XYZW"_s);
    assert_eq(lines, array_of<String>({"DAZU KANN"_s, "ICH DIR NICHTS"_s, "SAGEN."_s}));
}

// Und der zweite Gegenfall: eine Regel MIT Tor bleibt gesperrt. Der
// Rueckfallweg hat keinen Eingabemodus fuer Kostenfragen, J/N-Ketten oder
// Quizfragen -- eine halb beantwortete Regel waere schlimmer als eine
// Absage. `castle_king_01` `MUBR` ist Stand 2026-08-21 die einzige solche
// Regel hinter einem Dienstleister.
void TestLocationWideKeywords::test_a_gated_rule_is_not_answered_by_the_fallback() {
    assert_true(
        ServiceKeywordFallback::lines_for("castle"_s, "castle_king_01"_s, "MUBR"_s).is_empty(),
        "MUBR traegt ein Tor (required_followup_text, reward, set_flag_ids)"_s);
    assert_false(ServiceKeywordFallback::lines_for("ackbah"_s, "ackbah_healer_01"_s, "OPEC"_s).is_empty(), "OPEC ist torlos"_s);
}

// Gegenprobe: die beiden Haendler sind seit Nr. 112 KEIN Sonderweg mehr.
// Sie stehen im Verteiler und bekommen `OPEC` damit im Spiel.
void TestLocationWideKeywords::test_the_two_merchants_are_no_longer_a_bypass() {
    Ref<NpcKeywordConversation> conversation = _talk_to("ackbah"_s, "ackbah_armorer_01"_s, _state());
    assert_eq(_speech(_type(conversation, "OPEC"_s)), OPEC_LINES());
    // ... und ihr Handelswort funktioniert daneben weiter.
    Ref<MerchantData> merchant = MerchantCatalog::get_merchant("ackbah_armorer_01"_s);
    assert_true(merchant != nullptr);
    assert_eq(merchant->npc_dialogue_keyword, "RUES"_s);
}

static const ClassBinder<TestLocationWideKeywords> binder_TestLocationWideKeywords(
    "TestLocationWideKeywords", "res://tests/test_location_wide_keywords.gd", [](ClassInfo& c) {
        c.test("test_every_ackbah_npc_answers_opec", &TestLocationWideKeywords::test_every_ackbah_npc_answers_opec);
        c.test("test_opec_is_unknown_in_every_other_city", &TestLocationWideKeywords::test_opec_is_unknown_in_every_other_city);
        c.test("test_the_same_npc_role_answers_in_ackbah", &TestLocationWideKeywords::test_the_same_npc_role_answers_in_ackbah);
        c.test("test_the_healer_of_ackbah_answers_opec", &TestLocationWideKeywords::test_the_healer_of_ackbah_answers_opec);
        c.test("test_the_innkeeper_of_ackbah_answers_opec", &TestLocationWideKeywords::test_the_innkeeper_of_ackbah_answers_opec);
        c.test("test_the_herbalist_of_ackbah_answers_opec", &TestLocationWideKeywords::test_the_herbalist_of_ackbah_answers_opec);
        c.test("test_the_trainer_of_ackbah_answers_opec", &TestLocationWideKeywords::test_the_trainer_of_ackbah_answers_opec);
        c.test("test_the_service_classes_echo_nothing_too", &TestLocationWideKeywords::test_the_service_classes_echo_nothing_too);
        c.test(
            "test_a_service_keyword_with_an_echo_still_erases_the_cursor",
            &TestLocationWideKeywords::test_a_service_keyword_with_an_echo_still_erases_the_cursor);
        c.test(
            "test_a_word_without_a_rule_still_gets_the_default_answer",
            &TestLocationWideKeywords::test_a_word_without_a_rule_still_gets_the_default_answer);
        c.test(
            "test_a_gated_rule_is_not_answered_by_the_fallback",
            &TestLocationWideKeywords::test_a_gated_rule_is_not_answered_by_the_fallback);
        c.test("test_the_two_merchants_are_no_longer_a_bypass", &TestLocationWideKeywords::test_the_two_merchants_are_no_longer_a_bypass);
    });

}  // namespace ddd
