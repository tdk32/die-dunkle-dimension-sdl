// Uebersetzt aus tests/test_original_boot_phase_catalog.gd
#include "tests/suite.h"

#include "game/boot/original_intro_catalog.h"
#include "game/boot/original_intro_phase.h"
#include "game/ui/c64_palette.h"

namespace ddd {

// Prueft OriginalIntroCatalog gegen die live-VICE-verifizierten Befunde
// aus docs/original_boot_intro_phase_inventory.md.
class TestOriginalBootPhaseCatalog : public McpTestSuite {
    DDD_CLASS(TestOriginalBootPhaseCatalog, McpTestSuite)
public:
    String suite_name() override;
    TypedArray<String> _phase_ids(TypedArray<Ref<OriginalIntroPhase>> phases);
    void test_catalog_has_exactly_the_confirmed_phases_in_order();
    void test_g64_additions_insert_the_extra_title_picture();
    void test_scroll_text_under_the_dragon_only_with_the_g64_additions();
    void test_g64_title_picture_waits_for_a_key_with_music_text_and_star();
    void test_the_two_g64_pictures_carry_the_two_g64_tunes();
    void test_without_the_g64_additions_title_picture_and_text_screen_carry_music();
    void test_title_screen_is_the_final_phase();
    void test_all_non_final_phases_chain_to_an_existing_next_phase();
    void test_all_phases_are_skippable();
    void test_no_display_line_is_empty_or_fabricated_placeholder();
};

String TestOriginalBootPhaseCatalog::suite_name() {
    return "original_boot_phase_catalog"_s;
}

TypedArray<String> TestOriginalBootPhaseCatalog::_phase_ids(TypedArray<Ref<OriginalIntroPhase>> phases) {
    TypedArray<String> ids;
    for (Ref<OriginalIntroPhase> phase : phases) {
        ids.append(phase->phase_id);
    }
    return ids;
}

// Ohne die G64-Zutaten steht genau die live verifizierte Reihenfolge
// unserer eigenen Auflage (Golden Disk / GDG-D64 / D81).
void TestOriginalBootPhaseCatalog::test_catalog_has_exactly_the_confirmed_phases_in_order() {
    assert_eq(
        _phase_ids(OriginalIntroCatalog::build_phases(false)),
        array(
            {OriginalIntroCatalog::PHASE_GDG_LOGO_PRESENTS, OriginalIntroCatalog::PHASE_GDG_LOGO_ALONE,
             OriginalIntroCatalog::PHASE_TITLE_PICTURE, OriginalIntroCatalog::PHASE_TITLE_SCREEN}));
}

// Mit ihnen schiebt sich das Sternenfeldbild der G64 zwischen das
// GDG-Logo und das Drachenbild -- drei Introbilder statt zwei
// (docs/original_edition_comparison.md Abschnitt 2.1/32).
void TestOriginalBootPhaseCatalog::test_g64_additions_insert_the_extra_title_picture() {
    assert_eq(
        _phase_ids(OriginalIntroCatalog::build_phases(true)),
        array(
            {OriginalIntroCatalog::PHASE_GDG_LOGO_PRESENTS, OriginalIntroCatalog::PHASE_GDG_LOGO_ALONE,
             OriginalIntroCatalog::PHASE_G64_TITLE_PICTURE, OriginalIntroCatalog::PHASE_TITLE_PICTURE,
             OriginalIntroCatalog::PHASE_TITLE_SCREEN}));
}

// Die Laufschrift haengt an der G64-Zutat und NUR dort: unsere Auflage
// zeigt das Drachenbild ohne Text darunter.
void TestOriginalBootPhaseCatalog::test_scroll_text_under_the_dragon_only_with_the_g64_additions() {
    Ref<OriginalIntroPhase> without =
        OriginalIntroCatalog::find_phase(OriginalIntroCatalog::build_phases(false), OriginalIntroCatalog::PHASE_TITLE_PICTURE);
    assert_eq(without->scroll_text, ""_s, "unsere Auflage zeigt das Drachenbild ohne Laufschrift"_s);
    Ref<OriginalIntroPhase> with_g64 =
        OriginalIntroCatalog::find_phase(OriginalIntroCatalog::build_phases(true), OriginalIntroCatalog::PHASE_TITLE_PICTURE);
    assert_false(with_g64->scroll_text.is_empty());
    assert_true(with_g64->scroll_text.contains("ZUM EINFRIEREN DIESER LAUFSCHRIFT"_s), "Text aus ddd.dtxt der G64"_s);
    assert_false(with_g64->scroll_text.contains("FREEWARE"_s), "der Fanremake-Text darf hier nicht stehen"_s);
    assert_eq(with_g64->scroll_position, OriginalIntroCatalog::G64_TITLE_PICTURE_SCROLL_POSITION);
    assert_eq(with_g64->scroll_glyph_horizontal_scale, 2, "Multicolor-Doppelpixel"_s);
    assert_false(with_g64->scroll_color_cycle, "die G64-Laufschrift ist einfarbig weiss"_s);
}

void TestOriginalBootPhaseCatalog::test_g64_title_picture_waits_for_a_key_with_music_text_and_star() {
    Ref<OriginalIntroPhase> phase =
        OriginalIntroCatalog::find_phase(OriginalIntroCatalog::build_phases(true), OriginalIntroCatalog::PHASE_G64_TITLE_PICTURE);
    assert_eq(phase->background_graphic_path, OriginalIntroCatalog::G64_TITLE_PICTURE_SCREEN);
    assert_eq(phase->auto_advance_delay_sec, 0.0, "im Original wartet das Bild auf eine Taste"_s);
    assert_true(phase->skippable);
    assert_false(phase->dynamic_star_enabled, "der Zeichenstern gehoert der Golden Disk"_s);
    // Nr. 552: `ddd.dbas` Z. 10 startet die Laufschrift schon hier, gelb und
    // auf Spritezeile 235 statt 241.
    assert_true(phase->g64_sparkle_star_enabled, "der Stern aus ddd.dspr"_s);
    assert_true(phase->scroll_text.contains("ZUM EINFRIEREN DIESER LAUFSCHRIFT"_s), "Text aus ddd.dtxt der G64"_s);
    assert_eq(phase->scroll_position, Vector2i(0, 184), "sechs Zeilen hoeher als auf dem Drachenbild"_s);
    assert_eq(phase->scroll_base_color, C64Palette::COLORS()[7], "gelb"_s);
    assert_false(phase->scroll_color_cycle, "einfarbig"_s);
    // Bis zum 2026-08-20 stand hier "ohne Musik" -- das war ein ungeprueftes
    // Negativurteil. Live gemessen laeuft waehrend des Standbilds Stueck 1
    // der G64-Introengine (ddd.dsnd).
    assert_eq(phase->music_audio_id, OriginalIntroCatalog::MUSIC_G64_INTRO_THEME_DSND);
}

void TestOriginalBootPhaseCatalog::test_the_two_g64_pictures_carry_the_two_g64_tunes() {
    // Live belegt (docs/g64_intro_scroll_speed_measurement.md Abschnitt 5):
    // das Sternenfeldbild traegt Stueck 1 (ddd.dsnd), das Drachenbild danach
    // Stueck 2 (ddd.dtun) -- zwei verschiedene Stuecke, beide ohne ein
    // gemeinsames Byte mit unserer eigenen Titelmusik.
    TypedArray<Ref<OriginalIntroPhase>> phases = OriginalIntroCatalog::build_phases(true);
    for (Ref<OriginalIntroPhase> phase : phases) {
        const String subject = phase->phase_id;
        if (subject == OriginalIntroCatalog::PHASE_G64_TITLE_PICTURE) {
            assert_eq(phase->music_audio_id, OriginalIntroCatalog::MUSIC_G64_INTRO_THEME_DSND);
        } else if (subject == OriginalIntroCatalog::PHASE_TITLE_PICTURE) {
            assert_eq(phase->music_audio_id, OriginalIntroCatalog::MUSIC_G64_INTRO_THEME_DTUN);
        } else if (subject == OriginalIntroCatalog::PHASE_TITLE_SCREEN) {
            assert_eq(phase->music_audio_id, OriginalIntroCatalog::MUSIC_TITLE_SCREEN_JINGLE);
        } else {
            assert_eq(phase->music_audio_id, ""_s, "Phase %s traegt in der G64 keine Musik"_s % phase->phase_id);
        }
    }
    assert_ne(
        OriginalIntroCatalog::MUSIC_G64_INTRO_THEME_DSND, OriginalIntroCatalog::MUSIC_G64_INTRO_THEME_DTUN,
        "es sind zwei verschiedene Stuecke, kein Stueck an zwei Bildern"_s);
}

void TestOriginalBootPhaseCatalog::test_without_the_g64_additions_title_picture_and_text_screen_carry_music() {
    // Live bestaetigt (siehe docs/original_title_sequence_analysis.md
    // Abschnitt 1): in unserer eigenen Auflage laeuft die SID-Titelmusik
    // bereits auf dem Titelbild (Ritter/Drache), nicht erst auf dem
    // nachfolgenden Textbildschirm.
    TypedArray<Ref<OriginalIntroPhase>> phases = OriginalIntroCatalog::build_phases(false);
    for (Ref<OriginalIntroPhase> phase : phases) {
        if (phase->phase_id == OriginalIntroCatalog::PHASE_TITLE_PICTURE) {
            assert_eq(phase->music_audio_id, OriginalIntroCatalog::MUSIC_TITLE_THEME);
        } else if (phase->phase_id == OriginalIntroCatalog::PHASE_TITLE_SCREEN) {
            // Nr. 556: `ddd.intr` Z. 515 SYS37700,1.
            assert_eq(phase->music_audio_id, OriginalIntroCatalog::MUSIC_TITLE_SCREEN_JINGLE);
        } else {
            assert_eq(phase->music_audio_id, ""_s, "Phase %s darf laut Live-SID-Messung keine Musik tragen"_s % phase->phase_id);
        }
    }
}

void TestOriginalBootPhaseCatalog::test_title_screen_is_the_final_phase() {
    TypedArray<Ref<OriginalIntroPhase>> phases = OriginalIntroCatalog::build_phases();
    Ref<OriginalIntroPhase> title_screen = OriginalIntroCatalog::find_phase(phases, OriginalIntroCatalog::PHASE_TITLE_SCREEN);
    assert_true(title_screen->is_final_phase);
    assert_eq(title_screen->next_phase_id, ""_s);
}

void TestOriginalBootPhaseCatalog::test_all_non_final_phases_chain_to_an_existing_next_phase() {
    TypedArray<Ref<OriginalIntroPhase>> phases = OriginalIntroCatalog::build_phases();
    for (Ref<OriginalIntroPhase> phase : phases) {
        if (phase->is_final_phase) {
            continue;
        }
        Ref<OriginalIntroPhase> next_phase = OriginalIntroCatalog::find_phase(phases, phase->next_phase_id);
        assert_true(
            next_phase != nullptr, "Phase %s verweist auf unbekannte Folgephase '%s'"_s % array({phase->phase_id, phase->next_phase_id}));
    }
}

void TestOriginalBootPhaseCatalog::test_all_phases_are_skippable() {
    // Live bestaetigt: RETURN schaltet an jeder Phase zuverlaessig weiter
    // (siehe docs/vice_boot_intro_live_capture.md Abschnitt 1).
    for (Ref<OriginalIntroPhase> phase : OriginalIntroCatalog::build_phases()) {
        assert_true(phase->skippable);
    }
}

void TestOriginalBootPhaseCatalog::test_no_display_line_is_empty_or_fabricated_placeholder() {
    for (Ref<OriginalIntroPhase> phase : OriginalIntroCatalog::build_phases()) {
        assert_true(phase->display_lines.size() > 0, "Phase %s hat keinen Anzeigetext"_s % phase->phase_id);
        for (String line : phase->display_lines) {
            assert_false(line.is_empty());
        }
    }
}

static const ClassBinder<TestOriginalBootPhaseCatalog> binder_TestOriginalBootPhaseCatalog(
    "TestOriginalBootPhaseCatalog", "res://tests/test_original_boot_phase_catalog.gd", [](ClassInfo& c) {
        c.test(
            "test_catalog_has_exactly_the_confirmed_phases_in_order",
            &TestOriginalBootPhaseCatalog::test_catalog_has_exactly_the_confirmed_phases_in_order);
        c.test(
            "test_g64_additions_insert_the_extra_title_picture",
            &TestOriginalBootPhaseCatalog::test_g64_additions_insert_the_extra_title_picture);
        c.test(
            "test_scroll_text_under_the_dragon_only_with_the_g64_additions",
            &TestOriginalBootPhaseCatalog::test_scroll_text_under_the_dragon_only_with_the_g64_additions);
        c.test(
            "test_g64_title_picture_waits_for_a_key_with_music_text_and_star",
            &TestOriginalBootPhaseCatalog::test_g64_title_picture_waits_for_a_key_with_music_text_and_star);
        c.test(
            "test_the_two_g64_pictures_carry_the_two_g64_tunes",
            &TestOriginalBootPhaseCatalog::test_the_two_g64_pictures_carry_the_two_g64_tunes);
        c.test(
            "test_without_the_g64_additions_title_picture_and_text_screen_carry_music",
            &TestOriginalBootPhaseCatalog::test_without_the_g64_additions_title_picture_and_text_screen_carry_music);
        c.test("test_title_screen_is_the_final_phase", &TestOriginalBootPhaseCatalog::test_title_screen_is_the_final_phase);
        c.test(
            "test_all_non_final_phases_chain_to_an_existing_next_phase",
            &TestOriginalBootPhaseCatalog::test_all_non_final_phases_chain_to_an_existing_next_phase);
        c.test("test_all_phases_are_skippable", &TestOriginalBootPhaseCatalog::test_all_phases_are_skippable);
        c.test(
            "test_no_display_line_is_empty_or_fabricated_placeholder",
            &TestOriginalBootPhaseCatalog::test_no_display_line_is_empty_or_fabricated_placeholder);
    });

}  // namespace ddd
