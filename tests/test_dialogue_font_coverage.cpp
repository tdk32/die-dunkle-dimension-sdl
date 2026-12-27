// Uebersetzt aus tests/test_dialogue_font_coverage.gd
#include "tests/suite.h"

namespace ddd {

// Nr. 444: jedes Zeichen eines Gespraechstextes muss in der Schriftart
// stehen. `&` ist im Zeichensatz des Originals das Gradzeichen (Zeichen 38);
// im Port hat es keinen Glyphen, und drei Koordinatenangaben blieben leer.
class TestDialogueFontCoverage : public McpTestSuite {
    DDD_CLASS(TestDialogueFontCoverage, McpTestSuite)
public:
    inline static const String FONT_PATH = "res://assets/ui/font/ddd_ingame_font.json"_s;
    inline static const String RULES_PATH = "res://data/quests/dialogue_rules.json"_s;

    String suite_name() override;
    Dictionary _codepoints();
    void _collect(Variant value, String key, TypedArray<String> out);
    void test_every_dialogue_character_has_a_glyph();
};

String TestDialogueFontCoverage::suite_name() {
    return "dialogue_font_coverage"_s;
}

Dictionary TestDialogueFontCoverage::_codepoints() {
    Dictionary font = JSON::parse_string(FileAccess::get_file_as_string(FONT_PATH)).to<Dictionary>();
    Dictionary known;
    for (Variant value : font.values()) {
        if (is<Array>(value)) {
            for (Variant glyph : each<Variant>(value)) {
                if (is<Dictionary>(glyph) && glyph.to<Dictionary>().has("codepoint"_s)) {
                    known.set(to_int(glyph.to<Dictionary>()["codepoint"_s]), true);
                }
            }
        }
    }
    return known;
}

void TestDialogueFontCoverage::_collect(Variant value, String key, TypedArray<String> out) {
    if (is<Dictionary>(value)) {
        for (String child : each<String>(value)) {
            _collect(value.to<Dictionary>()[child], child, out);
        }
    } else if (is<Array>(value)) {
        for (Variant entry : each<Variant>(value)) {
            _collect(entry, key, out);
        }
    } else if (is<String>(value) && (key.ends_with("messages"_s) || key == "echo"_s)) {
        out.append(value.to<String>());
    }
}

void TestDialogueFontCoverage::test_every_dialogue_character_has_a_glyph() {
    Dictionary known = _codepoints();
    assert_true(known.size() > 60, "Schriftart nicht gelesen"_s);
    TypedArray<String> texts;
    _collect(JSON::parse_string(FileAccess::get_file_as_string(RULES_PATH)), ""_s, texts);
    assert_true(texts.size() > 1000, "Gespraechstexte nicht gelesen"_s);
    TypedArray<String> missing;
    Ref<RegEx> placeholder = RegEx::create_from_string("\\{[a-z_]+\\}"_s);
    for (String raw : texts) {
        String text = placeholder->sub(raw, ""_s, true);
        for (Int index = 0, index_end = text.length(); index < index_end; ++index) {
            if (!known.has(text.unicode_at(index)) && text[index] != "\n"_s) {
                missing.append(text);
                break;
            }
        }
    }
    assert_eq(missing, TypedArray<String>());
}

static const ClassBinder<TestDialogueFontCoverage> binder_TestDialogueFontCoverage(
    "TestDialogueFontCoverage", "res://tests/test_dialogue_font_coverage.gd", [](ClassInfo& c) {
        c.test("test_every_dialogue_character_has_a_glyph", &TestDialogueFontCoverage::test_every_dialogue_character_has_a_glyph);
    });

}  // namespace ddd
