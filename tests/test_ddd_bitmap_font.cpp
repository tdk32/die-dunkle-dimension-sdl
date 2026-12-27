// Uebersetzt aus tests/test_ddd_bitmap_font.gd
#include "tests/suite.h"

#include "game/ui/ddd_bitmap_font.h"

namespace ddd {

// Prueft den extrahierten Ingame-Bitmapfont (siehe
// docs/ingame_font_analysis.md, tools/extract_ingame_font.py). Quelle ist
// der native C64-Zeichensatz ddd.chra.prg (8x8 Pixel je Zeichen, kein
// Downscaling), nicht die fruehere DDD_Font.pcx-PC-Remake-Bitmap.
class TestDddBitmapFont : public McpTestSuite {
    DDD_CLASS(TestDddBitmapFont, McpTestSuite)
public:
    inline static const String ATLAS_PATH = "res://assets/ui/font/ddd_ingame_font.png"_s;
    inline static const String JSON_PATH = "res://assets/ui/font/ddd_ingame_font.json"_s;
    inline static const String MANIFEST_PATH = "res://assets/ui/font/ddd_ingame_font_manifest.json"_s;

    String suite_name() override;
    Ref<DddBitmapFont> _load();
    void test_font_atlas_exists();
    void test_manifest_exists();
    void test_glyph_size_is_8x8();
    void test_character_mapping_is_unique();
    void test_frame_glyphs_sit_on_their_screen_codes();
    void test_degree_and_minute_characters_are_present();
    void test_all_required_status_characters_present();
    void test_digits_complete();
    void test_punctuation_present();
    void test_german_special_characters_present();
    void test_german_special_characters_map_to_correct_glyph_position();
    void test_gender_symbols_and_percent_sit_on_their_original_glyphs();
    void test_unknown_codepoint_uses_safe_fallback();
    void test_arrow_bullet_and_slashed_zero_present();
    void test_water_cursor_followup_glyph_present();
};

String TestDddBitmapFont::suite_name() {
    return "ddd_bitmap_font"_s;
}

Ref<DddBitmapFont> TestDddBitmapFont::_load() {
    Ref<DddBitmapFont> font = make<DddBitmapFont>();
    bool ok = font->load_from_files(ATLAS_PATH, JSON_PATH);
    assert_true(ok, font->last_error);
    return font;
}

void TestDddBitmapFont::test_font_atlas_exists() {
    assert_true(ResourceLoader::exists(ATLAS_PATH), "Font-Atlas fehlt: %s"_s % ATLAS_PATH);
}

void TestDddBitmapFont::test_manifest_exists() {
    assert_true(FileAccess::file_exists(MANIFEST_PATH), "Manifest fehlt: %s"_s % MANIFEST_PATH);
}

void TestDddBitmapFont::test_glyph_size_is_8x8() {
    Ref<DddBitmapFont> font = _load();
    // Verbindliche C64-Bildschirmbasis (siehe AGENTS.md): 8x8 Pixel je
    // Zeichen. ddd.chra.prg liefert bereits nativ 8x8 -- kein Downscaling
    // noetig (siehe docs/ingame_font_analysis.md).
    assert_eq(font->get_glyph_size(), Vector2i(8, 8));
}

void TestDddBitmapFont::test_character_mapping_is_unique() {
    Ref<FileAccess> file = FileAccess::open(JSON_PATH, FileAccess::READ);
    Ref<JSON> json = make<JSON>();
    json->parse(file->get_as_text());
    file->close();
    Dictionary root = json->get_data().to<Dictionary>();
    Array glyphs = root.get("glyphs"_s, Array()).to<Array>();
    Dictionary seen;
    for (Variant entry : glyphs) {
        Int codepoint = invoke(entry, "get"_s, "codepoint"_s, -1).to<Int>();
        assert_false(seen.has(codepoint), "Codepunkt %d ist doppelt vergeben"_s % codepoint);
        seen.set(codepoint, true);
    }
    // 62 statt 61 seit 2026-08-08: Index 38 ist das Gradzeichen der
    // Positionsanzeige (DDD-Quellcode.bas Z. 425), frueher als "nicht
    // benoetigt" uebersprungen.
    // 64 statt 62 seit 2026-08-12: Index 30/31 sind die beiden
    // Geschlechtssymbole hinter dem Charakternamen, Index 37 das
    // Prozentzeichen (siehe docs/status_panel_analysis.md Abschnitt 2).
    // 70 statt 64 seit Nr. 341: die sechs Rahmenglyphen des Lavatods.
    assert_eq(seen.size(), 70);
}

// Abweichung Nr. 341: `ddd.twno.prg` Z. 6300-6302 rahmen "DU BIST TOT!" mit
// den Bildschirmcodes 112/64/110 (oben), 35 (Seiten) und 109/64/125
// (unten). Sie stehen byteidentisch in ddd.chra.prg und ddd.chro.prg; der
// Font fuehrt sie an ihrer Zeichensatzposition (16 Zeichen je Atlaszeile).
void TestDddBitmapFont::test_frame_glyphs_sit_on_their_screen_codes() {
    Ref<DddBitmapFont> font = _load();
    Dictionary screen_code_by_character = dict({{"║"_s, 35}, {"═"_s, 64}, {"╔"_s, 112}, {"╗"_s, 110}, {"╚"_s, 109}, {"╝"_s, 125}});
    for (String character : each<String>(screen_code_by_character.keys())) {
        Int code = screen_code_by_character[character].to<Int>();
        Int codepoint = character.unicode_at(0);
        assert_true(font->has_codepoint(codepoint), "Rahmenzeichen fehlt: %s"_s % character);
        assert_eq(
            font->get_glyph_atlas_position(codepoint), Vector2i((code & 15) * 8, (code >> 4) * 8),
            "Falsche Atlasposition fuer '%s'"_s % character);
    }
    assert_false(font->has_codepoint(ord("#"_s)), "`#` bleibt ungemappt, der Port schreibt ║"_s);
}

// Z. 425 druckt Laenge und Breite als "<Buchstabe>° <Buchstabe>'" -- beide
// Zeichen muessen im Ingame-Font vorhanden sein, sonst zeigt die
// Positionsanzeige Platzhalter.
void TestDddBitmapFont::test_degree_and_minute_characters_are_present() {
    Ref<DddBitmapFont> font = _load();
    assert_true(font->has_codepoint(0x00B0), "Gradzeichen fehlt im Font"_s);
    assert_true(font->has_codepoint(ord("'"_s)), "Minutenzeichen fehlt im Font"_s);
}

void TestDddBitmapFont::test_all_required_status_characters_present() {
    Ref<DddBitmapFont> font = _load();
    String required_text = "SPIELERNAME VITAL. ASTRAL ANG. VER. STR. GES. KLG. CHA. ERF. GOLDSTÜCKE NAHR.VORRAT ICH BIN CERFAX."_s;
    for (Int i = 0, i_end = required_text.length(); i < i_end; ++i) {
        Int codepoint = required_text.unicode_at(i);
        assert_true(font->has_codepoint(codepoint), "Zeichen fehlt: '%s' (0x%02X)"_s % array({required_text[i], codepoint}));
    }
}

void TestDddBitmapFont::test_digits_complete() {
    Ref<DddBitmapFont> font = _load();
    for (Int digit = 0; digit < 10; ++digit) {
        Int codepoint = ("%d"_s % digit).unicode_at(0);
        assert_true(font->has_codepoint(codepoint), "Ziffer %d fehlt"_s % digit);
    }
}

void TestDddBitmapFont::test_punctuation_present() {
    Ref<DddBitmapFont> font = _load();
    // Siehe docs/ingame_font_analysis.md Abschnitt 5: alle fuer Statusanzeige
    // und Cerfax-Dialoge benoetigten Satzzeichen.
    for (String character : array_of<String>({"."_s, ":"_s, "!"_s, "'"_s, "("_s, ")"_s, "%"_s, "-"_s, "/"_s})) {
        assert_true(font->has_codepoint(character.unicode_at(0)), "Satzzeichen fehlt: %s"_s % character);
    }
}

// Der native Zeichensatz ddd.chra.prg hat keine Kleinbuchstaben (das
// Original zeigt Ingame-Text ausschliesslich in Grossbuchstaben, siehe
// bereits vorhandenes .to_upper() in world_map_view.gd/ddd_player_status_panel.gd).
// Nur Ä/Ö/Ü werden deshalb benoetigt und geprueft, keine Kleinbuchstaben/ß.
void TestDddBitmapFont::test_german_special_characters_present() {
    Ref<DddBitmapFont> font = _load();
    for (String character : array_of<String>({"Ä"_s, "Ö"_s, "Ü"_s})) {
        assert_true(font->has_codepoint(character.unicode_at(0)), "Sonderzeichen fehlt: %s"_s % character);
    }
}

void TestDddBitmapFont::test_german_special_characters_map_to_correct_glyph_position() {
    Ref<DddBitmapFont> font = _load();
    Dictionary expected_atlas_position = dict({{"Ä"_s, Vector2i(88, 8)}, {"Ö"_s, Vector2i(96, 8)}, {"Ü"_s, Vector2i(104, 8)}});
    for (String character : each<String>(expected_atlas_position.keys())) {
        Int codepoint = character.unicode_at(0);
        assert_eq(
            font->get_glyph_atlas_position(codepoint), expected_atlas_position[character],
            "Falsche Atlasposition fuer Sonderzeichen '%s'"_s % character);
    }
}

// Zeichen 30/31 sind die beiden Geschlechtssymbole hinter dem
// Charakternamen (Maschinenroutine $15CB rechnet `$1E + Geschlecht`),
// Zeichen 37 ist das Prozentzeichen -- byteidentisch mit Zeichen 34 (`"`),
// was `PRINT"%RETURN%"` erklaert. Bis 2026-08-12 war 30 als `%` gemappt
// und 31 gar nicht (siehe docs/status_panel_analysis.md Abschnitt 2).
void TestDddBitmapFont::test_gender_symbols_and_percent_sit_on_their_original_glyphs() {
    Ref<DddBitmapFont> font = _load();
    Dictionary expected_atlas_position = dict({{"♂"_s, Vector2i(112, 8)}, {"♀"_s, Vector2i(120, 8)}, {"%"_s, Vector2i(40, 16)}});
    for (String character : each<String>(expected_atlas_position.keys())) {
        Int codepoint = character.unicode_at(0);
        assert_true(font->has_codepoint(codepoint), "Zeichen fehlt: %s"_s % character);
        assert_eq(
            font->get_glyph_atlas_position(codepoint), expected_atlas_position[character], "Falsche Atlasposition fuer '%s'"_s % character);
    }
}

void TestDddBitmapFont::test_unknown_codepoint_uses_safe_fallback() {
    Ref<DddBitmapFont> font = _load();
    Vector2i fallback_position = font->get_glyph_atlas_position(DddBitmapFont::FALLBACK_CODEPOINT);
    Vector2i unknown_position = font->get_glyph_atlas_position(0x10FFFF);
    assert_eq(unknown_position, fallback_position);
}

// Beide Original-Eigenheiten (siehe docs/ingame_font_analysis.md Abschnitt
// 3.1) sind Bestandteil des echten C64-Zeichensatzes, keine PC-Remake-
// Erfindung: Index 0 ist ein rechtsweisendes Dreieck (Aufzaehlungssymbol,
// U+25B6), Ziffer '0' traegt eine diagonale Schraegstrich-Verzierung.
// Beides ist gegen die unskalierten Referenzscreenshots
// (game_screen_example1.png u.a.) pixelgenau verifiziert.
void TestDddBitmapFont::test_arrow_bullet_and_slashed_zero_present() {
    Ref<DddBitmapFont> font = _load();
    assert_true(font->has_codepoint(0x25B6), "Dreieck-Aufzaehlungszeichen fehlt"_s);
    assert_true(font->has_codepoint("0"_s.unicode_at(0)), "Ziffer '0' (geschraegt) fehlt"_s);
}

// Cursor-Folgezeichen (Nutzerhinweis, verifiziert, siehe
// docs/ingame_screen_layout_analysis.md Abschnitt 10.3.1): das obere linke
// Achtel der animierten "flaches Wasser"-Gelaendekachel (Zeichensatz-Index
// 69 in ddd.chra.prg), auf den Private-Use-Area-Codepunkt U+E000
// abgebildet (kein druckbares Zeichen).
void TestDddBitmapFont::test_water_cursor_followup_glyph_present() {
    Ref<DddBitmapFont> font = _load();
    assert_true(font->has_codepoint(0xE000), "Cursor-Folgezeichen (Wasser-Kachel, oben-links) fehlt"_s);
    Vector2i position = font->get_glyph_atlas_position(0xE000);
    // Erwartete Position: Zeichensatz-Index 69 -> Spalte 5, Zeile 4 im
    // 16x16-Atlas (69 = 4*16 + 5), bei 8x8 je Zeichen.
    assert_eq(position, Vector2i(40, 32));
}

static const ClassBinder<TestDddBitmapFont> binder_TestDddBitmapFont(
    "TestDddBitmapFont", "res://tests/test_ddd_bitmap_font.gd", [](ClassInfo& c) {
        c.test("test_font_atlas_exists", &TestDddBitmapFont::test_font_atlas_exists);
        c.test("test_manifest_exists", &TestDddBitmapFont::test_manifest_exists);
        c.test("test_glyph_size_is_8x8", &TestDddBitmapFont::test_glyph_size_is_8x8);
        c.test("test_character_mapping_is_unique", &TestDddBitmapFont::test_character_mapping_is_unique);
        c.test("test_frame_glyphs_sit_on_their_screen_codes", &TestDddBitmapFont::test_frame_glyphs_sit_on_their_screen_codes);
        c.test("test_degree_and_minute_characters_are_present", &TestDddBitmapFont::test_degree_and_minute_characters_are_present);
        c.test("test_all_required_status_characters_present", &TestDddBitmapFont::test_all_required_status_characters_present);
        c.test("test_digits_complete", &TestDddBitmapFont::test_digits_complete);
        c.test("test_punctuation_present", &TestDddBitmapFont::test_punctuation_present);
        c.test("test_german_special_characters_present", &TestDddBitmapFont::test_german_special_characters_present);
        c.test(
            "test_german_special_characters_map_to_correct_glyph_position",
            &TestDddBitmapFont::test_german_special_characters_map_to_correct_glyph_position);
        c.test(
            "test_gender_symbols_and_percent_sit_on_their_original_glyphs",
            &TestDddBitmapFont::test_gender_symbols_and_percent_sit_on_their_original_glyphs);
        c.test("test_unknown_codepoint_uses_safe_fallback", &TestDddBitmapFont::test_unknown_codepoint_uses_safe_fallback);
        c.test("test_arrow_bullet_and_slashed_zero_present", &TestDddBitmapFont::test_arrow_bullet_and_slashed_zero_present);
        c.test("test_water_cursor_followup_glyph_present", &TestDddBitmapFont::test_water_cursor_followup_glyph_present);
    });

}  // namespace ddd
