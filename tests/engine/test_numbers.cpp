#include "tests/suite.h"

namespace ddd {

// Zahlen aus Text. Von Hand geschrieben: auf dem Mac liest sie eine andere Funktion als unter Windows und Linux.
class TestNumbers : public McpTestSuite {
    DDD_CLASS(TestNumbers, McpTestSuite)
public:
    String suite_name() override {
        return "numbers"_s;
    }

    void test_to_float_reads_the_number_at_the_start() {
        assert_eq("1.5"_s.to_float(), 1.5);
        assert_eq(" +0.1 "_s.to_float(), 0.1);
        assert_eq("-.25"_s.to_float(), -0.25);
        assert_eq("7."_s.to_float(), 7.0);
        assert_eq("12e-2x"_s.to_float(), 0.12);
        assert_eq("3e"_s.to_float(), 3.0);
        assert_eq("0,5"_s.to_float(), 0.0);
        assert_eq("0x10"_s.to_float(), 0.0);
        assert_eq("0.30000000000000004"_s.to_float(), 0.1 + 0.2);
    }
    void test_words_are_not_numbers() {
        for (const String& text : {""_s, "."_s, "-"_s, "e5"_s, "INFO"_s, "nan"_s, "KOEN"_s}) {
            assert_eq(text.to_float(), 0.0);
            assert_false(text.is_valid_float());
        }
    }
    void test_is_valid_float_wants_the_whole_text() {
        for (const String& text : {"1"_s, "-1.5"_s, "+.5"_s, "2e3"_s})
            assert_true(text.is_valid_float());
        for (const String& text : {"1x"_s, "--1"_s, "+-1"_s, "1e"_s, "1 "_s, "0x10"_s, "1e999"_s})
            assert_false(text.is_valid_float());
    }
};

static const ClassBinder<TestNumbers> binder_TestNumbers("TestNumbers", "res://tests/engine/test_numbers.gd", [](ClassInfo& c) {
        c.test("test_to_float_reads_the_number_at_the_start", &TestNumbers::test_to_float_reads_the_number_at_the_start);
        c.test("test_words_are_not_numbers", &TestNumbers::test_words_are_not_numbers);
        c.test("test_is_valid_float_wants_the_whole_text", &TestNumbers::test_is_valid_float_wants_the_whole_text);
    });

}  // namespace ddd
