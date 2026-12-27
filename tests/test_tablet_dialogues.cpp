// Uebersetzt aus tests/test_tablet_dialogues.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/quests/npc_keyword_conversation.h"

namespace ddd {

// Die Tafel-Hinweise (ddd.twn[d-j].prg Z. 3030ff. und 3120/3121).
//
// Zwei Sprecher je Stadt am selben Schluesselwort TAFE, unterschieden nur
// ueber die Rolle: der Druide nennt die REIHENFOLGE, der Zauberer den
// FUNDORT. Dazu Gahts dreiteilige Kette.
class TestTabletDialogues : public McpTestSuite {
    DDD_CLASS(TestTabletDialogues, McpTestSuite)
public:
    static const TypedArray<String>& CITIES();
    // Z. 3120: welche Stadt der Druide nennt und die wievielte Tafel dort liegt.
    static const Dictionary& DRUID_POINTS_TO();

    String suite_name() override;
    Ref<NpcKeywordConversation> _conversation(String city, String npc_id, String header, bool female = false);
    TypedArray<Ref<LocationDialogueStep>> _say(Ref<NpcKeywordConversation> conversation, String word);
    TypedArray<String> _texts(TypedArray<Ref<LocationDialogueStep>> steps);
    String _echo(TypedArray<Ref<LocationDialogueStep>> steps);
    String _joined(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_every_druid_names_another_city_and_an_ordinal();
    void test_druid_speaker_header_is_present();
    void test_every_wizard_answers_tafe();
    void test_wizard_hints_match_their_source_lines();
    void test_ackbah_wizard_hands_over_the_password();
    void test_damraskan_hint_has_two_page_breaks();
    void test_gaht_wizard_refuses_first();
    void test_gaht_chain_unlocks_the_hint();
    void test_gaht_chain_has_no_prerequisites();
    void test_keyword_echo_completes_the_word();
    void test_gaht_echoes_reveal_the_names();
    void test_farewell_echo_completes_wiedersehen();
    void test_unknown_keyword_echoes_a_blank();
    void test_druids_and_wizards_are_reachable();
};

String TestTabletDialogues::suite_name() {
    return "tablet_dialogues"_s;
}

const TypedArray<String>& TestTabletDialogues::CITIES() {
    static const TypedArray<String> value =
        array_of<String>({"trisdic"_s, "worthal"_s, "gaht"_s, "ackbah"_s, "damraskan"_s, "muspel"_s, "mubrak"_s});
    return value;
}

const Dictionary& TestTabletDialogues::DRUID_POINTS_TO() {
    static const Dictionary value = dict(
        {{"trisdic"_s, array_of<String>({"MUSPEL"_s, "SIEBTE"_s})},
         {"worthal"_s, array_of<String>({"ACKBAH"_s, "FÜNFTE"_s})},
         {"gaht"_s, array_of<String>({"WORTHAL"_s, "DRITTE"_s})},
         {"ackbah"_s, array_of<String>({"DAMRASKAN"_s, "SECHSTE"_s})},
         {"damraskan"_s, array_of<String>({"TRISDIC"_s, "VIERTE"_s})},
         {"muspel"_s, array_of<String>({"MUBRAK"_s, "ZWEITE"_s})},
         {"mubrak"_s, array_of<String>({"GAHT"_s, "ERSTE"_s})}});
    return value;
}

Ref<NpcKeywordConversation> TestTabletDialogues::_conversation(String city, String npc_id, String header, bool female) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->gold = 100;
    TypedArray<String> headers = array_of<String>({header});
    return make<NpcKeywordConversation>(npc_id, city, "TEST"_s, character, nullptr, headers, female);
}

TypedArray<Ref<LocationDialogueStep>> TestTabletDialogues::_say(Ref<NpcKeywordConversation> conversation, String word) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (Int i = 0; i < 4; ++i) {
        steps = conversation->handle_letter(word.substr(i, 1));
    }
    return steps;
}

TypedArray<String> TestTabletDialogues::_texts(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            out.append(step->text);
        }
    }
    return out;
}

String TestTabletDialogues::_echo(TypedArray<Ref<LocationDialogueStep>> steps) {
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::APPEND) {
            return step->text;
        }
    }
    return ""_s;
}

String TestTabletDialogues::_joined(TypedArray<Ref<LocationDialogueStep>> steps) {
    return " "_s.join(PackedStringArray(_texts(steps)));
}

// --- Der Druide nennt die Reihenfolge ---

void TestTabletDialogues::test_every_druid_names_another_city_and_an_ordinal() {
    for (String city : CITIES()) {
        Ref<NpcKeywordConversation> conversation = _conversation(city, "%s_druid_01"_s % city, "DER DRUIDE"_s);
        conversation->start();
        TypedArray<Ref<LocationDialogueStep>> steps = _say(conversation, "TAFE"_s);
        String body = _joined(steps);
        Array expected = DRUID_POINTS_TO()[city].to<TypedArray<String>>();
        assert_true(body.contains(to_string(expected[0])), "Druide in %s muss auf %s verweisen: %s"_s % array({city, expected[0], body}));
        assert_true(
            body.contains(to_string(expected[1])), "Druide in %s muss die %s Tafel nennen: %s"_s % array({city, expected[1], body}));
        // Z. 3120 verweist immer auf eine ANDERE Stadt.
        assert_false(to_string(expected[0]).to_lower() == city, "Der Druide darf nicht auf die eigene Stadt verweisen"_s);
    }
}

void TestTabletDialogues::test_druid_speaker_header_is_present() {
    Ref<NpcKeywordConversation> conversation = _conversation("trisdic"_s, "trisdic_druid_01"_s, "DER DRUIDE"_s);
    conversation->start();
    TypedArray<String> texts = _texts(_say(conversation, "TAFE"_s));
    assert_true(texts.has("DER DRUIDE"_s));
    assert_true(texts.has("SAGT:"_s));
}

// --- Der Zauberer nennt den Fundort ---

void TestTabletDialogues::test_every_wizard_answers_tafe() {
    for (String city : CITIES()) {
        Ref<NpcKeywordConversation> conversation = _conversation(city, "%s_wizard_01"_s % city, "DER ZAUBERER"_s);
        conversation->start();
        String body = _joined(_say(conversation, "TAFE"_s));
        assert_false(body.contains("DAZU KANN"_s), "Zauberer in %s hat keine TAFE-Antwort"_s % city);
    }
}

void TestTabletDialogues::test_wizard_hints_match_their_source_lines() {
    Dictionary expectations = dict(
        {{"trisdic"_s, "MITTEN ÜBER DEM"_s},
         {"worthal"_s, "BEIM HEILER IST"_s},
         {"gaht"_s, "HM, ICH BIN"_s},
         {"ackbah"_s, "ICH HABE SIE"_s},
         {"damraskan"_s, "DU SUCHST EINEN"_s},
         {"muspel"_s, "LATSCH' MAL"_s},
         {"mubrak"_s, "GEH' MAL IN DIE"_s}});
    for (Variant city : expectations.keys()) {
        Ref<NpcKeywordConversation> conversation = _conversation(to_string(city), "%s_wizard_01"_s % city, "DER ZAUBERER"_s);
        conversation->start();
        TypedArray<String> texts = _texts(_say(conversation, "TAFE"_s));
        assert_true(
            texts.has("\"%s"_s % to_string(expectations[city])) || texts.has(to_string(expectations[city])),
            "Erste Hinweiszeile in %s: %s"_s % array({city, texts}));
    }
}

// Z. 3026-3029: Ackbahs Zauberer gibt Name und Losungswort fuer Gaht mit.
void TestTabletDialogues::test_ackbah_wizard_hands_over_the_password() {
    Ref<NpcKeywordConversation> conversation = _conversation("ackbah"_s, "ackbah_wizard_01"_s, "DER ZAUBERER"_s);
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = _say(conversation, "TAFE"_s);
    String body = _joined(steps);
    assert_true(body.contains("THELOM"_s), "Name des Kollegen in Gaht fehlt"_s);
    assert_true(body.contains("GHOR"_s), "Losungswort fehlt"_s);
    // Z. 3033 springt auf 3026, das mit GOSUB960 einen Seitenumbruch setzt.
    bool has_wait = false;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::WAIT) {
            has_wait = true;
        }
    }
    assert_true(has_wait, "Der Seitenumbruch aus Z. 3026 fehlt"_s);
}

// Z. 3032/3035: Damraskans Wegbeschreibung hat ZWEI Seitenumbrueche.
void TestTabletDialogues::test_damraskan_hint_has_two_page_breaks() {
    Ref<NpcKeywordConversation> conversation = _conversation("damraskan"_s, "damraskan_wizard_01"_s, "DER ZAUBERER"_s);
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = _say(conversation, "TAFE"_s);
    Int waits = 0;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::WAIT) {
            waits += 1;
        }
    }
    assert_eq(waits, 2);
    String body = _joined(steps);
    assert_true(body.contains("'K'"_s), "Der Bezugspunkt K fehlt"_s);
    assert_true(body.contains("VIER NACH OSTEN."_s));
}

// --- Gahts Kette (Z. 3034-3036) ---

void TestTabletDialogues::test_gaht_wizard_refuses_first() {
    Ref<NpcKeywordConversation> conversation = _conversation("gaht"_s, "gaht_wizard_01"_s, "DER ZAUBERER"_s);
    conversation->start();
    String body = _joined(_say(conversation, "TAFE"_s));
    assert_true(body.contains("SAGEN DARF"_s), "Die Abfuhr aus Z. 3033 fehlt"_s);
}

void TestTabletDialogues::test_gaht_chain_unlocks_the_hint() {
    Ref<NpcKeywordConversation> conversation = _conversation("gaht"_s, "gaht_wizard_01"_s, "DER ZAUBERER"_s);
    conversation->start();
    assert_true(_joined(_say(conversation, "GHOR"_s)).contains("WER HAT DICH"_s));
    assert_true(_joined(_say(conversation, "CAMA"_s)).contains("WO IST ER"_s));
    String final = _joined(_say(conversation, "ACKB"_s));
    assert_true(final.contains("NORDÖSTLICHEN"_s), "Der Fundort fehlt: %s"_s % final);
    assert_true(final.contains("ECKE DER STADT"_s));
}

// Die Kette ist NICHT sequenziell abgesichert: Z. 427-429 pruefen kein Flag.
// Wer die Woerter kennt, kann direkt fragen.
void TestTabletDialogues::test_gaht_chain_has_no_prerequisites() {
    Ref<NpcKeywordConversation> conversation = _conversation("gaht"_s, "gaht_wizard_01"_s, "DER ZAUBERER"_s);
    conversation->start();
    String final = _joined(_say(conversation, "ACKB"_s));
    assert_true(final.contains("NORDÖSTLICHEN"_s), "Das Original verlangt keine Reihenfolge -- ACKB wirkt sofort"_s);
}

// --- Die Wortergaenzung (Z. 3030 "L" -> TAFEL) ---

void TestTabletDialogues::test_keyword_echo_completes_the_word() {
    Ref<NpcKeywordConversation> conversation = _conversation("trisdic"_s, "trisdic_druid_01"_s, "DER DRUIDE"_s);
    conversation->start();
    assert_eq(_echo(_say(conversation, "TAFE"_s)), "L"_s, "TAFE + L = TAFEL"_s);
}

void TestTabletDialogues::test_gaht_echoes_reveal_the_names() {
    // Erst die Ergaenzung macht die Woerter lesbar -- das ist der Kern des
    // Raetsels, nicht blosse Zierde.
    Ref<NpcKeywordConversation> conversation = _conversation("gaht"_s, "gaht_wizard_01"_s, "DER ZAUBERER"_s);
    conversation->start();
    assert_eq(_echo(_say(conversation, "CAMA"_s)), "CH"_s, "CAMA + CH = CAMACH"_s);
    assert_eq(_echo(_say(conversation, "ACKB"_s)), "AH"_s, "ACKB + AH = ACKBAH"_s);
    assert_eq(_echo(_say(conversation, "GHOR"_s)), " "_s, "GHOR hat keine Ergaenzung"_s);
}

void TestTabletDialogues::test_farewell_echo_completes_wiedersehen() {
    // Z. 420: aus WIED wird WIEDERSEHEN.
    Ref<NpcKeywordConversation> conversation = _conversation("trisdic"_s, "trisdic_druid_01"_s, "DER DRUIDE"_s);
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = _say(conversation, "WIED"_s);
    assert_eq(_echo(steps), "ERSEHEN."_s);
}

void TestTabletDialogues::test_unknown_keyword_echoes_a_blank() {
    // Z. 440 beginnt mit `PRINT" {13}"`.
    Ref<NpcKeywordConversation> conversation = _conversation("trisdic"_s, "trisdic_druid_01"_s, "DER DRUIDE"_s);
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = _say(conversation, "XYZQ"_s);
    assert_eq(_echo(steps), " "_s);
    assert_true(_joined(steps).contains("DAZU KANN"_s));
}

// --- Stadtdaten ---

void TestTabletDialogues::test_druids_and_wizards_are_reachable() {
    // Ohne speaker_header laeuft das Gespraech zwar, aber ohne die gelbe
    // Kopfzeile aus GOSUB800.
    for (String city : CITIES()) {
        Ref<FileAccess> file = FileAccess::open("res://data/cities/%s.json"_s % city, FileAccess::READ);
        assert_true(file != nullptr);
        Variant parsed = JSON::parse_string(file->get_as_text());
        file->close();
        Int seen = 0;
        for (Variant spawn : each<Variant>(parsed.to<Dictionary>().get("npc_spawns"_s, Array()))) {
            String role = to_string(spawn.to<Dictionary>().get("role"_s, ""_s));
            if (role != "druid"_s && role != "wizard"_s) {
                continue;
            }
            seen += 1;
            Array header = spawn.to<Dictionary>().get("speaker_header"_s, Array()).to<Array>();
            assert_false(header.is_empty(), "%s in %s ohne Kopfzeile"_s % array({role, city}));
            // Thorwals Zauberin ist die einzige weibliche Rolle (H=16).
            bool female = truthy(spawn.to<Dictionary>().get("speaker_is_female"_s, false));
            if (city == "worthal"_s && role == "wizard"_s) {
                assert_true(female, "H=16 -> SIE WENDET SICH AB"_s);
                assert_eq(to_string(header[0]), "DIE ZAUBERIN"_s);
            } else {
                assert_false(female);
            }
        }
        assert_eq(seen, 2, "%s braucht Druide und Zauberer"_s % city);
    }
}

static const ClassBinder<TestTabletDialogues> binder_TestTabletDialogues(
    "TestTabletDialogues", "res://tests/test_tablet_dialogues.gd", [](ClassInfo& c) {
        c.test(
            "test_every_druid_names_another_city_and_an_ordinal", &TestTabletDialogues::test_every_druid_names_another_city_and_an_ordinal);
        c.test("test_druid_speaker_header_is_present", &TestTabletDialogues::test_druid_speaker_header_is_present);
        c.test("test_every_wizard_answers_tafe", &TestTabletDialogues::test_every_wizard_answers_tafe);
        c.test("test_wizard_hints_match_their_source_lines", &TestTabletDialogues::test_wizard_hints_match_their_source_lines);
        c.test("test_ackbah_wizard_hands_over_the_password", &TestTabletDialogues::test_ackbah_wizard_hands_over_the_password);
        c.test("test_damraskan_hint_has_two_page_breaks", &TestTabletDialogues::test_damraskan_hint_has_two_page_breaks);
        c.test("test_gaht_wizard_refuses_first", &TestTabletDialogues::test_gaht_wizard_refuses_first);
        c.test("test_gaht_chain_unlocks_the_hint", &TestTabletDialogues::test_gaht_chain_unlocks_the_hint);
        c.test("test_gaht_chain_has_no_prerequisites", &TestTabletDialogues::test_gaht_chain_has_no_prerequisites);
        c.test("test_keyword_echo_completes_the_word", &TestTabletDialogues::test_keyword_echo_completes_the_word);
        c.test("test_gaht_echoes_reveal_the_names", &TestTabletDialogues::test_gaht_echoes_reveal_the_names);
        c.test("test_farewell_echo_completes_wiedersehen", &TestTabletDialogues::test_farewell_echo_completes_wiedersehen);
        c.test("test_unknown_keyword_echoes_a_blank", &TestTabletDialogues::test_unknown_keyword_echoes_a_blank);
        c.test("test_druids_and_wizards_are_reachable", &TestTabletDialogues::test_druids_and_wizards_are_reachable);
    });

}  // namespace ddd
