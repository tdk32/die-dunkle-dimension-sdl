// Uebersetzt aus tests/test_druid_cerfax_reference.gd
#include "tests/suite.h"

namespace ddd {

// Abweichung Nr. 110: der Druide verweist in allen sieben Städten auf
// Cerfax — nur die Wörter, auf die er hört, sind je Treiber andere:
//
//   twnd 429 IFH=7 THEN IFN$="KRIS"ORN$="SPLI"ORN$="BOES"ORN$="GLEI"  GOTO3130
//   twne 427 IFH=10THEN IFN$="KRIS"ORN$="SPLI"ORN$="GLEI"ORN$="BOES"  GOTO3130
//   twnf 433 IFH=10THEN IFN$="KRIS"ORN$="SPLI"ORN$="BOES"ORN$="GLEI"  GOTO3130
//   twng 430 IFH=10THEN IFN$="KRIS"ORN$="SPLI"ORN$="BOES"ORN$="GLEIC" GOTO3130
//   twnh 431 IFH=10THEN IFN$="BOES"ORN$="SPLI"ORN$="KRIS"ORN$="GLEI"ORN$="UMST" GOTO3130
//   twni 431 wie twnh
//   twnj 431 wie twnh
//
// Im Port fehlte **Ackbah** ganz. Und Ackbah ist zugleich der Sonderfall:
// `N$="GLEIC"` hat fünf Buchstaben, `N$` ist über Z. 930
// (`IFZ=4THENRETURN`) immer genau vier lang — der Vergleich ist nie wahr.
//
// Geprüft wird die REGEL ("jede Stadt hört auf die Wörter IHRER
// Sprungzeile"), nicht eine Gesamtzahl. Das bewegliche Prüfmaß ist
// `test_ackbah_does_not_answer_glei()`: wer die Antwort einfach von einer
// anderen Stadt kopiert, nimmt GLEI mit und wird dort rot.
class TestDruidCerfaxReference : public McpTestSuite {
    DDD_CLASS(TestDruidCerfaxReference, McpTestSuite)
public:
    inline static const String RULES_PATH = "res://data/quests/dialogue_rules.json"_s;
    static const TypedArray<String>& CERFAX_LINES();
    // Stadt -> die Wörter der jeweiligen Sprungzeile (nur die WIRKSAMEN).
    static const Dictionary& EXPECTED();

    String suite_name() override;
    Array _rules();
    TypedArray<String> _cerfax_words(String location_id);
    void test_every_city_answers_exactly_its_own_words();
    void test_ackbah_does_not_answer_glei();
    void test_only_three_cities_know_umst();
    void test_the_answer_is_identical_in_all_seven_cities();
};

const TypedArray<String>& TestDruidCerfaxReference::CERFAX_LINES() {
    static const TypedArray<String> value = array_of<String>({"DAZU KANN DIR"_s, "CERFAX MEHR"_s, "SAGEN ALS ICH."_s});
    return value;
}

const Dictionary& TestDruidCerfaxReference::EXPECTED() {
    static const Dictionary value = dict(
        {{"trisdic"_s, array_of<String>({"KRIS"_s, "SPLI"_s, "BOES"_s, "GLEI"_s})},
         {"worthal"_s, array_of<String>({"KRIS"_s, "SPLI"_s, "GLEI"_s, "BOES"_s})},
         {"gaht"_s, array_of<String>({"KRIS"_s, "SPLI"_s, "BOES"_s, "GLEI"_s})},
         {"ackbah"_s, array_of<String>({"KRIS"_s, "SPLI"_s, "BOES"_s})},
         {"damraskan"_s, array_of<String>({"BOES"_s, "SPLI"_s, "KRIS"_s, "GLEI"_s, "UMST"_s})},
         {"muspel"_s, array_of<String>({"BOES"_s, "SPLI"_s, "KRIS"_s, "GLEI"_s, "UMST"_s})},
         {"mubrak"_s, array_of<String>({"BOES"_s, "SPLI"_s, "KRIS"_s, "GLEI"_s, "UMST"_s})}});
    return value;
}

String TestDruidCerfaxReference::suite_name() {
    return "druid_cerfax_reference"_s;
}

Array TestDruidCerfaxReference::_rules() {
    Ref<FileAccess> file = FileAccess::open(RULES_PATH, FileAccess::READ);
    assert_true(file != nullptr, "dialogue_rules.json fehlt"_s);
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    return parsed.to<Dictionary>().get("dialogue_rules"_s, Array()).to<Array>();
}

// Alle Wörter, auf die der Druide einer Stadt mit dem Cerfax-Satz antwortet.
TypedArray<String> TestDruidCerfaxReference::_cerfax_words(String location_id) {
    TypedArray<String> out;
    for (Variant rule : _rules()) {
        if (to_string(invoke(rule, "get"_s, "location_id"_s, ""_s)) != location_id) {
            continue;
        }
        if (invoke(rule, "get"_s, "messages"_s, Array()) != CERFAX_LINES()) {
            continue;
        }
        out.append(to_string(invoke(rule, "get"_s, "normalized_text"_s, ""_s)));
    }
    out.sort();
    return out;
}

void TestDruidCerfaxReference::test_every_city_answers_exactly_its_own_words() {
    for (String location_id : each<String>(EXPECTED().keys())) {
        Array expected = EXPECTED()[location_id].to<TypedArray<String>>().duplicate();
        expected.sort();
        assert_eq(_cerfax_words(location_id), expected, "%s hört auf die falschen Wörter"_s % location_id);
    }
}

// Bewegliches Prüfmaß: Ackbahs vierter Zweig ist tot (`GLEIC`, fünf
// Buchstaben). Eine aus einer anderen Stadt kopierte Antwortliste bringt
// GLEI mit und wird hier rot.
void TestDruidCerfaxReference::test_ackbah_does_not_answer_glei() {
    assert_false(_cerfax_words("ackbah"_s).has("GLEI"_s), "twng Z. 430 schreibt GLEIC -- der Zweig greift nie"_s);
    // Gegenprobe im selben Test: die sechs anderen Städte tun es sehr wohl.
    for (String location_id : array_of<String>({"trisdic"_s, "worthal"_s, "gaht"_s, "damraskan"_s, "muspel"_s, "mubrak"_s})) {
        assert_true(_cerfax_words(location_id).has("GLEI"_s), "%s muss GLEI beantworten"_s % location_id);
    }
}

// Nur die drei größten Städte kennen UMST (twnh/twni/twnj Z. 431) -- ein
// fünftes Wort, das die vier kleineren nicht haben.
void TestDruidCerfaxReference::test_only_three_cities_know_umst() {
    for (String location_id : array_of<String>({"damraskan"_s, "muspel"_s, "mubrak"_s})) {
        assert_true(_cerfax_words(location_id).has("UMST"_s), "%s muss UMST beantworten"_s % location_id);
    }
    for (String location_id : array_of<String>({"trisdic"_s, "worthal"_s, "gaht"_s, "ackbah"_s})) {
        assert_false(_cerfax_words(location_id).has("UMST"_s), "%s kennt UMST im Original nicht"_s % location_id);
    }
}

// Der Wortlaut ist in allen sieben Treibern zeilengleich (Z. 3130/3131) --
// eine Stadt mit abweichendem Text wäre ein Tippfehler im Port.
void TestDruidCerfaxReference::test_the_answer_is_identical_in_all_seven_cities() {
    Int seen = 0;
    for (Variant rule : _rules()) {
        if (!EXPECTED().has(to_string(invoke(rule, "get"_s, "location_id"_s, ""_s)))) {
            continue;
        }
        if (!one_of(to_string(invoke(rule, "get"_s, "normalized_text"_s, ""_s)), {"KRIS"_s, "SPLI"_s, "BOES"_s, "GLEI"_s, "UMST"_s})) {
            continue;
        }
        seen += 1;
        assert_eq(
            invoke(rule, "get"_s, "messages"_s), CERFAX_LINES(),
            "%s weicht im Wortlaut ab"_s % invoke(rule, "get"_s, "dialogue_rule_id"_s));
        assert_eq(to_string(invoke(rule, "get"_s, "echo"_s, ""_s)), "..."_s, "Z. 3130 druckt drei Punkte als Ergänzung"_s);
    }
    assert_eq(seen, 4 + 4 + 4 + 3 + 5 + 5 + 5, "Erwartet werden 30 Regeln über sieben Städte"_s);
}

static const ClassBinder<TestDruidCerfaxReference> binder_TestDruidCerfaxReference(
    "TestDruidCerfaxReference", "res://tests/test_druid_cerfax_reference.gd", [](ClassInfo& c) {
        c.test("test_every_city_answers_exactly_its_own_words", &TestDruidCerfaxReference::test_every_city_answers_exactly_its_own_words);
        c.test("test_ackbah_does_not_answer_glei", &TestDruidCerfaxReference::test_ackbah_does_not_answer_glei);
        c.test("test_only_three_cities_know_umst", &TestDruidCerfaxReference::test_only_three_cities_know_umst);
        c.test(
            "test_the_answer_is_identical_in_all_seven_cities",
            &TestDruidCerfaxReference::test_the_answer_is_identical_in_all_seven_cities);
    });

}  // namespace ddd
