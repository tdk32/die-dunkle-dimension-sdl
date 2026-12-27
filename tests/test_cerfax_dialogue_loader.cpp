// Uebersetzt aus tests/test_cerfax_dialogue_loader.gd
#include "tests/suite.h"

#include "game/locations/cerfax_dialogue_data.h"
#include "game/locations/cerfax_dialogue_loader.h"

namespace ddd {

// Prueft, dass data/locations/cerfax_dialogue.json korrekt geladen wird und
// die Original-Schluesselwortliste aus docs/druid_cottage_dialogue_analysis.md
// vollstaendig enthaelt -- inklusive der originalen Seiten-/Zeilenstruktur
// (jede Zeile ist ein eigenes PRINT im 16 Zeichen breiten Textfenster, jede
// Seite endet an einem GOSUB960-Wartepunkt).
class TestCerfaxDialogueLoader : public McpTestSuite {
    DDD_CLASS(TestCerfaxDialogueLoader, McpTestSuite)
public:
    inline static const String DIALOGUE_PATH = "res://data/locations/cerfax_dialogue.json"_s;
    // Textfensterbreite des Originals (siehe IngameScreen.MESSAGE_LOG_LINE_WIDTH).
    static constexpr Int MAX_LINE_WIDTH = 16;
    static const TypedArray<String>& EXPECTED_KEYWORDS();

    String suite_name() override;
    Ref<CerfaxDialogueData> _load();
    void test_all_original_keywords_present();
    void test_name_topic_matches_confirmed_original_quote();
    void test_drui_topic_keeps_original_page_break_and_hyphenation();
    void test_heil_topic_triggers_heal();
    void test_gesu_topic_has_yes_no_with_heal_on_no();
    void test_glei_topic_has_yes_no_without_heal();
    void test_kris_topic_ends_with_question_page();
    void test_wied_topic_ends_conversation();
    void test_insult_filter_matches_original_rule();
    void test_default_response_and_quick_answer_chance();
    void test_every_line_fits_the_original_text_window();
    void test_conversation_extras_match_the_original();
    void test_first_spoken_line_leaves_room_for_the_opening_quote();
};

const TypedArray<String>& TestCerfaxDialogueLoader::EXPECTED_KEYWORDS() {
    static const TypedArray<String> value = array_of<String>(
        {"NAME"_s, "BERU"_s, "DRUI"_s, "HILF"_s, "HELF"_s, "SEHE"_s, "WIED"_s, "GESU"_s, "HEIL"_s, "BOES"_s, "WELT"_s, "GLEI"_s, "KRIS"_s,
         "SPLI"_s});
    return value;
}

String TestCerfaxDialogueLoader::suite_name() {
    return "cerfax_dialogue_loader"_s;
}

Ref<CerfaxDialogueData> TestCerfaxDialogueLoader::_load() {
    Ref<CerfaxDialogueLoader> loader = make<CerfaxDialogueLoader>();
    Ref<CerfaxDialogueData> data = loader->load_from_file(DIALOGUE_PATH);
    assert_true(data != nullptr, "cerfax_dialogue.json konnte nicht geladen werden: %s"_s % loader->last_error);
    return data;
}

void TestCerfaxDialogueLoader::test_all_original_keywords_present() {
    Ref<CerfaxDialogueData> data = _load();
    assert_eq(data->topic_count(), EXPECTED_KEYWORDS().size());
    for (String keyword : EXPECTED_KEYWORDS()) {
        assert_true(data->has_topic(keyword), "Schluesselwort fehlt: %s"_s % keyword);
    }
}

void TestCerfaxDialogueLoader::test_name_topic_matches_confirmed_original_quote() {
    Ref<CerfaxDialogueData> data = _load();
    Ref<CerfaxDialogueData::Topic> topic = data->get_topic("NAME"_s);
    assert_eq(topic->pages.size(), 1);
    assert_eq(Array(topic->pages[0]), array({"ICH BIN"_s, "CERFAX.\""_s}));
}

// Original ddd.twnb.prg Z. 460-463: der Text bricht nach "ZAUBERER." fuer
// einen Tastendruck ab und trennt "NATURVER-/BUNDEN" von Hand.
void TestCerfaxDialogueLoader::test_drui_topic_keeps_original_page_break_and_hyphenation() {
    Ref<CerfaxDialogueData> data = _load();
    Ref<CerfaxDialogueData::Topic> topic = data->get_topic("DRUI"_s);
    assert_eq(topic->echo, "DE"_s);
    assert_eq(topic->pages.size(), 2);
    assert_eq(topic->pages[0][3], "MEHR NATURVER-"_s);
    assert_eq(topic->pages[0][4], "BUNDEN ALS DIE"_s);
    assert_eq(Array(topic->pages[1]), array({"WIR SEHEN, WIR"_s, "HEILEN UND"_s, "WIR HELFEN."_s}));
}

void TestCerfaxDialogueLoader::test_heil_topic_triggers_heal() {
    Ref<CerfaxDialogueData> data = _load();
    Ref<CerfaxDialogueData::Topic> topic = data->get_topic("HEIL"_s);
    assert_true(topic->triggers_heal);
    assert_false(topic->has_yes_no);
}

void TestCerfaxDialogueLoader::test_gesu_topic_has_yes_no_with_heal_on_no() {
    Ref<CerfaxDialogueData> data = _load();
    Ref<CerfaxDialogueData::Topic> topic = data->get_topic("GESU"_s);
    assert_true(topic->has_yes_no);
    assert_true(topic->no_triggers_heal);
    assert_eq(Array(topic->yes_pages[0]), array({"DAS FREUT MICH"_s, "FÜR DICH.\""_s}));
}

void TestCerfaxDialogueLoader::test_glei_topic_has_yes_no_without_heal() {
    Ref<CerfaxDialogueData> data = _load();
    Ref<CerfaxDialogueData::Topic> topic = data->get_topic("GLEI"_s);
    assert_true(topic->has_yes_no);
    assert_false(topic->no_triggers_heal);
    // Original Z. 479-489: die Vorgeschichte laeuft ueber drei Seiten.
    assert_eq(topic->yes_pages.size(), 3);
    assert_eq(topic->no_pages.size(), 1);
}

// Original Z. 490-529: die Kristallgeschichte endet mit der Frage
// "HAST DU DEN / SPLITTER?" auf einer eigenen, sechsten Seite.
void TestCerfaxDialogueLoader::test_kris_topic_ends_with_question_page() {
    Ref<CerfaxDialogueData> data = _load();
    Ref<CerfaxDialogueData::Topic> topic = data->get_topic("KRIS"_s);
    assert_true(topic->has_yes_no);
    assert_eq(topic->pages.size(), 6);
    assert_eq(Array(topic->pages[5]), array({"HAST DU DEN"_s, "SPLITTER?"_s}));
}

void TestCerfaxDialogueLoader::test_wied_topic_ends_conversation() {
    Ref<CerfaxDialogueData> data = _load();
    Ref<CerfaxDialogueData::Topic> topic = data->get_topic("WIED"_s);
    assert_true(topic->ends_conversation);
    assert_eq(topic->echo, "ERSEHEN."_s);
}

void TestCerfaxDialogueLoader::test_insult_filter_matches_original_rule() {
    Ref<CerfaxDialogueData> data = _load();
    assert_true(data->is_insult("FICK"_s));
    assert_true(data->is_insult("PISS"_s));
    assert_true(data->is_insult("ARSC"_s));
    assert_true(data->is_insult("PORN"_s));
    // Original: MID$(N$,2)="OTZ" -- alle vierbuchstabigen Woerter, deren
    // letzte drei Zeichen "OTZ" sind.
    assert_true(data->is_insult("KOTZ"_s));
    assert_true(data->is_insult("ROTZ"_s));
    assert_false(data->is_insult("NAME"_s));
}

void TestCerfaxDialogueLoader::test_default_response_and_quick_answer_chance() {
    Ref<CerfaxDialogueData> data = _load();
    assert_eq(Array(data->default_pages[0]), array({"DAMIT KANN"_s, "ICH DIR NICHT"_s, "WEITERHELFEN.\""_s}));
    assert_eq(data->quick_answer_keyword, "NAME"_s);
    assert_eq(data->quick_answer_chance, 0.5);
    assert_eq(Array(data->greeting_lines), array({"DU SPRICHST DEN"_s, "DRUIDEN AN."_s}));
    assert_eq(data->no_answer_message, "KEINE ANTWORT!"_s);
}

// Kern der 1:1-Darstellung: keine einzige Original-Zeile darf breiter sein
// als das Textfenster, sonst wuerde der zeichenbasierte Umbruch des
// Meldungslogs mitten im Wort trennen (siehe IngameScreen._wrap_to_width()).
void TestCerfaxDialogueLoader::test_every_line_fits_the_original_text_window() {
    Ref<CerfaxDialogueData> data = _load();
    TypedArray<Array> all_pages = array_of<Array>({data->default_pages, data->insult_pages});
    for (String keyword : EXPECTED_KEYWORDS()) {
        Ref<CerfaxDialogueData::Topic> topic = data->get_topic(keyword);
        all_pages.append(topic->pages);
        all_pages.append(topic->yes_pages);
        all_pages.append(topic->no_pages);
    }
    for (Array pages : all_pages) {
        for (Variant page : pages) {
            for (Variant line : each<Variant>(page)) {
                assert_true(
                    invoke(line, "length"_s) <= MAX_LINE_WIDTH,
                    "Zeile ist %d Zeichen breit: '%s'"_s % array({invoke(line, "length"_s), line}));
            }
        }
    }
    for (String line : data->greeting_lines) {
        assert_true(line.length() <= MAX_LINE_WIDTH, "Begruessungszeile zu breit: '%s'"_s % line);
    }
}

// Original Z. 410 / Z. 401 / Z. 280-294: Abbruchchance, Magieformel und die
// vier Katzenlaute stehen als Daten in derselben Datei.
void TestCerfaxDialogueLoader::test_conversation_extras_match_the_original() {
    Ref<CerfaxDialogueData> data = _load();
    assert_eq(data->abort_chance, 0.05);
    assert_eq(data->abort_echo, " "_s);
    // J = SU*25-26
    assert_eq(data->magic_receptivity_per_level, 25);
    assert_eq(data->magic_receptivity_offset, 26);
    assert_eq(data->magic_receptivity_for_level(4), 74);
    assert_eq(data->magic_receptivity_pages.size(), 1);
    assert_eq(data->magic_receptivity_pages[0][0], "OH, ICH SEHE,"_s);
    assert_eq(data->magic_receptivity_pages[0][2], "STUFE {level}. DARUM"_s);
    assert_eq(Array(data->cat_greeting_lines), array({"DU SPRICHST"_s, "EINE KATZE AN."_s}));
    assert_eq(data->cat_speaker_header, "DIE KATZE SAGT:"_s);
    assert_eq(Array(data->cat_sounds), array({"MIAU"_s, "MAUNZ"_s, "FAUCH"_s, "SCHNURR"_s}));
    // Auch mit Anfuehrungszeichen und Ausrufezeichen muss der Laut passen.
    for (String sound : data->cat_sounds) {
        assert_true(sound.length() + 3 <= MAX_LINE_WIDTH, "Laut zu lang: %s"_s % sound);
    }
}

// Die erste Redezeile bekommt beim Anzeigen zusaetzlich das oeffnende
// Anfuehrungszeichen vorangestellt (ddd.twnb.prg Z. 952) -- sie darf deshalb
// nur 15 Zeichen breit sein. Betrifft nur `pages`; die J/N-Antworten
// (`yes_pages`/`no_pages`) erhalten im Original kein Anfuehrungszeichen.
void TestCerfaxDialogueLoader::test_first_spoken_line_leaves_room_for_the_opening_quote() {
    Ref<CerfaxDialogueData> data = _load();
    TypedArray<Array> all_pages = array_of<Array>({data->default_pages, data->insult_pages});
    for (String keyword : EXPECTED_KEYWORDS()) {
        all_pages.append(data->get_topic(keyword)->pages);
    }
    for (Array pages : all_pages) {
        assert_true(!pages.is_empty(), "Antwort ohne jede Seite gefunden"_s);
        String first_line = pages[0][0].to<String>();
        assert_true(
            first_line.length() <= MAX_LINE_WIDTH - 1,
            "Erste Redezeile laesst keinen Platz fuer das Anfuehrungszeichen: '%s'"_s % first_line);
    }
}

static const ClassBinder<TestCerfaxDialogueLoader> binder_TestCerfaxDialogueLoader(
    "TestCerfaxDialogueLoader", "res://tests/test_cerfax_dialogue_loader.gd", [](ClassInfo& c) {
        c.test("test_all_original_keywords_present", &TestCerfaxDialogueLoader::test_all_original_keywords_present);
        c.test(
            "test_name_topic_matches_confirmed_original_quote",
            &TestCerfaxDialogueLoader::test_name_topic_matches_confirmed_original_quote);
        c.test(
            "test_drui_topic_keeps_original_page_break_and_hyphenation",
            &TestCerfaxDialogueLoader::test_drui_topic_keeps_original_page_break_and_hyphenation);
        c.test("test_heil_topic_triggers_heal", &TestCerfaxDialogueLoader::test_heil_topic_triggers_heal);
        c.test("test_gesu_topic_has_yes_no_with_heal_on_no", &TestCerfaxDialogueLoader::test_gesu_topic_has_yes_no_with_heal_on_no);
        c.test("test_glei_topic_has_yes_no_without_heal", &TestCerfaxDialogueLoader::test_glei_topic_has_yes_no_without_heal);
        c.test("test_kris_topic_ends_with_question_page", &TestCerfaxDialogueLoader::test_kris_topic_ends_with_question_page);
        c.test("test_wied_topic_ends_conversation", &TestCerfaxDialogueLoader::test_wied_topic_ends_conversation);
        c.test("test_insult_filter_matches_original_rule", &TestCerfaxDialogueLoader::test_insult_filter_matches_original_rule);
        c.test("test_default_response_and_quick_answer_chance", &TestCerfaxDialogueLoader::test_default_response_and_quick_answer_chance);
        c.test("test_every_line_fits_the_original_text_window", &TestCerfaxDialogueLoader::test_every_line_fits_the_original_text_window);
        c.test("test_conversation_extras_match_the_original", &TestCerfaxDialogueLoader::test_conversation_extras_match_the_original);
        c.test(
            "test_first_spoken_line_leaves_room_for_the_opening_quote",
            &TestCerfaxDialogueLoader::test_first_spoken_line_leaves_room_for_the_opening_quote);
    });

}  // namespace ddd
