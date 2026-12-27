// Uebersetzt aus tests/test_city_keyword_abort.gd
#include "tests/suite.h"

#include "game/cities/city_keyword_abort.h"

namespace ddd {

// Prueft den zufaelligen Gespraechsabbruch nach einem Schluesselwort gegen
// ddd.twnd.prg Z. 400 (siehe CityKeywordAbort und
// docs/original_idle_timer_and_conversation_extras.md Abschnitt 3).
class TestCityKeywordAbort : public McpTestSuite {
    DDD_CLASS(TestCityKeywordAbort, McpTestSuite)
public:
    String suite_name() override;
    Ref<CityKeywordAbort> _abort(Int seed_value = 1);
    void test_default_chance_matches_the_original();
    void test_roll_happens_only_on_the_completing_letter();
    void test_chance_zero_never_aborts();
    void test_hit_rate_is_close_to_five_percent();
    void test_same_seed_reproduces_the_same_sequence();
};

String TestCityKeywordAbort::suite_name() {
    return "city_keyword_abort"_s;
}

Ref<CityKeywordAbort> TestCityKeywordAbort::_abort(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return make<CityKeywordAbort>(rng);
}

void TestCityKeywordAbort::test_default_chance_matches_the_original() {
    assert_eq(CityKeywordAbort::DEFAULT_CHANCE, 0.05);
    assert_eq(CityKeywordAbort::KEYWORD_LENGTH, 4);
    assert_eq(_abort()->chance, CityKeywordAbort::DEFAULT_CHANCE);
}

// Original: gewuerfelt wird erst, wenn GOSUB900 zurueckkehrt -- also genau
// beim vierten Buchstaben, nie waehrend der Eingabe.
void TestCityKeywordAbort::test_roll_happens_only_on_the_completing_letter() {
    Ref<CityKeywordAbort> abort = _abort();
    abort->chance = 1.0;
    assert_false(abort->should_abort(0));
    assert_false(abort->should_abort(1));
    assert_false(abort->should_abort(2));
    assert_true(abort->should_abort(3));
    // Ein voller Puffer kann im Original gar nicht auftreten (Z. 930 kehrt bei
    // Z=4 sofort zurueck) -- trotzdem darf hier nicht gewuerfelt werden.
    assert_false(abort->should_abort(4));
}

void TestCityKeywordAbort::test_chance_zero_never_aborts() {
    Ref<CityKeywordAbort> abort = _abort();
    abort->chance = 0.0;
    for (Int i = 0; i < 200; ++i) {
        assert_false(abort->should_abort(3));
    }
}

// Ueber viele Wuerfe muss die Trefferquote in der Naehe der 5 % liegen --
// sichert ab, dass nicht versehentlich eine andere Wahrscheinlichkeit oder
// ein falscher Vergleichsoperator verwendet wird.
void TestCityKeywordAbort::test_hit_rate_is_close_to_five_percent() {
    Ref<CityKeywordAbort> abort = _abort(20260807);
    Int hits = 0;
    Int rolls = 20000;
    for (Int i = 0, i_end = rolls; i < i_end; ++i) {
        if (abort->should_abort(3)) {
            hits += 1;
        }
    }
    double rate = double(hits) / double(rolls);
    assert_true(rate > 0.03 && rate < 0.07, "Trefferquote %.4f liegt nicht in der Naehe von 0.05"_s % rate);
}

void TestCityKeywordAbort::test_same_seed_reproduces_the_same_sequence() {
    TypedArray<bool> first;
    TypedArray<bool> second;
    Ref<CityKeywordAbort> abort_a = _abort(99);
    Ref<CityKeywordAbort> abort_b = _abort(99);
    for (Int i = 0; i < 50; ++i) {
        first.append(abort_a->should_abort(3));
        second.append(abort_b->should_abort(3));
    }
    assert_eq(first, second);
}

static const ClassBinder<TestCityKeywordAbort> binder_TestCityKeywordAbort(
    "TestCityKeywordAbort", "res://tests/test_city_keyword_abort.gd", [](ClassInfo& c) {
        c.test("test_default_chance_matches_the_original", &TestCityKeywordAbort::test_default_chance_matches_the_original);
        c.test("test_roll_happens_only_on_the_completing_letter", &TestCityKeywordAbort::test_roll_happens_only_on_the_completing_letter);
        c.test("test_chance_zero_never_aborts", &TestCityKeywordAbort::test_chance_zero_never_aborts);
        c.test("test_hit_rate_is_close_to_five_percent", &TestCityKeywordAbort::test_hit_rate_is_close_to_five_percent);
        c.test("test_same_seed_reproduces_the_same_sequence", &TestCityKeywordAbort::test_same_seed_reproduces_the_same_sequence);
    });

}  // namespace ddd
