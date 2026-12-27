// Uebersetzt aus tests/test_intro_scroll_text.gd
#include "tests/suite.h"

#include "game/boot/original_intro_catalog.h"
#include "game/boot/original_intro_scroller.h"
#include "game/ui/ddd_bitmap_font.h"

namespace ddd {

// Die beiden Laufschrifttexte des Intros, Zeichen fuer Zeichen aus den
// Originaldateien (Abweichung Nr. 550).
class TestIntroScrollText : public McpTestSuite {
    DDD_CLASS(TestIntroScrollText, McpTestSuite)
public:
    String suite_name() override;
    void test_the_golden_disk_text_keeps_the_striped_initials_and_the_copyright_sign();
    void test_the_golden_disk_text_wraps_after_its_blank_tail();
    void test_the_g64_text_wraps_after_its_blank_tail();
    void test_every_character_of_both_texts_has_its_own_glyph();
    void _check_glyphs(String text_path, String atlas_path, String json_path);
};

String TestIntroScrollText::suite_name() {
    return "intro_scroll_text"_s;
}

void TestIntroScrollText::test_the_golden_disk_text_keeps_the_striped_initials_and_the_copyright_sign() {
    String text = OriginalIntroCatalog::load_scroll_text(OriginalIntroCatalog::SCROLL_TEXT_JSON_PATH);
    assert_true(text.begins_with("*** #$ERMAN ESIGN #$ROUP,  D A S  DEUTSCHE"_s), "Anfang des Textes"_s);
    assert_true(text.contains("© 1989 BY #$#$, IM VERTRIEB"_s), "gestreiftes GDG im Text"_s);
}

// `$3896` prueft das Endzeichen erst NACH dem Laden: es laeuft als Leerfeld mit.
void TestIntroScrollText::test_the_golden_disk_text_wraps_after_its_blank_tail() {
    String text = OriginalIntroCatalog::load_scroll_text(OriginalIntroCatalog::SCROLL_TEXT_JSON_PATH);
    assert_eq(text.length(), 1266, "1265 Zeichen und das leere Endzeichen"_s);
    assert_eq(text.length() - text.strip_edges().length(), 41, "Leerfeld vor dem Neubeginn"_s);
}

// `$114D` springt schon VOR dem Endzeichen zurueck.
void TestIntroScrollText::test_the_g64_text_wraps_after_its_blank_tail() {
    String text = OriginalIntroCatalog::load_scroll_text(OriginalIntroCatalog::G64_TITLE_PICTURE_SCROLL_JSON_PATH);
    assert_eq(text.length(), 1871, "Zeichen von $4000 bis vor das Endzeichen"_s);
    assert_eq(text.length() - text.strip_edges().length(), 19, "Leerfeld vor dem Neubeginn"_s);
}

void TestIntroScrollText::test_every_character_of_both_texts_has_its_own_glyph() {
    _check_glyphs(
        OriginalIntroCatalog::SCROLL_TEXT_JSON_PATH, OriginalIntroScroller::FONT_ATLAS_PATH, OriginalIntroScroller::FONT_JSON_PATH);
    _check_glyphs(
        OriginalIntroCatalog::G64_TITLE_PICTURE_SCROLL_JSON_PATH, OriginalIntroScroller::G64_FONT_ATLAS_PATH,
        OriginalIntroScroller::G64_FONT_JSON_PATH);
}

void TestIntroScrollText::_check_glyphs(String text_path, String atlas_path, String json_path) {
    Ref<DddBitmapFont> font = make<DddBitmapFont>();
    assert_true(font->load_from_files(atlas_path, json_path), font->last_error);
    String missing = ""_s;
    for (String character : OriginalIntroCatalog::load_scroll_text(text_path)) {
        if (!font->has_codepoint(character.unicode_at(0))) {
            missing += character;
        }
    }
    assert_eq(missing, ""_s, "Zeichen ohne Glyphe in %s"_s % text_path);
}

static const ClassBinder<TestIntroScrollText> binder_TestIntroScrollText(
    "TestIntroScrollText", "res://tests/test_intro_scroll_text.gd", [](ClassInfo& c) {
        c.test(
            "test_the_golden_disk_text_keeps_the_striped_initials_and_the_copyright_sign",
            &TestIntroScrollText::test_the_golden_disk_text_keeps_the_striped_initials_and_the_copyright_sign);
        c.test(
            "test_the_golden_disk_text_wraps_after_its_blank_tail",
            &TestIntroScrollText::test_the_golden_disk_text_wraps_after_its_blank_tail);
        c.test("test_the_g64_text_wraps_after_its_blank_tail", &TestIntroScrollText::test_the_g64_text_wraps_after_its_blank_tail);
        c.test(
            "test_every_character_of_both_texts_has_its_own_glyph",
            &TestIntroScrollText::test_every_character_of_both_texts_has_its_own_glyph);
    });

}  // namespace ddd
