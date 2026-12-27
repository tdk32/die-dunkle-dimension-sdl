#include "game/boot/original_intro_catalog.h"

#include "game/boot/original_intro_phase.h"
#include "game/boot/original_intro_scroller.h"
#include "game/ui/c64_palette.h"

namespace ddd {

const TypedArray<String>& OriginalIntroCatalog::GDG_LOGO_PRESENTS_TRIANGLE_CYCLE() {
    static const TypedArray<String> value = array_of<String>(
        {"res://assets/intro/images/gdg_logo_presents_triangle_c1.png"_s, "res://assets/intro/images/gdg_logo_presents_triangle_c2.png"_s,
         "res://assets/intro/images/gdg_logo_presents_triangle_c3.png"_s});
    return value;
}

// `include_g64_additions` schaltet die beiden Uebernahmen aus der
// G64-Auflage zu: das zusaetzliche Sternenfeldbild vor dem Drachenbild und
// die Laufschrift darunter. `false` liefert exakt die Reihenfolge unserer
// eigenen Auflage (Golden Disk / GDG-D64 / D81), wie sie live verifiziert
// ist -- beide Faelle sind in tests/test_original_intro_phase_order.gd
// abgedeckt.
TypedArray<Ref<OriginalIntroPhase>> OriginalIntroCatalog::build_phases(bool include_g64_additions) {
    TypedArray<Ref<OriginalIntroPhase>> phases;
    Ref<OriginalIntroPhase> gdg_logo_presents = OriginalIntroPhase::create(
        PHASE_GDG_LOGO_PRESENTS, array_of<String>({"GERMAN DESIGN GROUP"_s, "PRAESENTIERT:"_s, "DIE DUNKLE DIMENSION"_s}),
        PHASE_GDG_LOGO_ALONE);
    gdg_logo_presents->background_graphic_path = GDG_LOGO_PRESENTS_STAGE1;
    gdg_logo_presents->overlay_graphic_path = GDG_LOGO_PRESENTS_TRIANGLE_CYCLE()[0];
    gdg_logo_presents->overlay_position = GDG_LOGO_PRESENTS_TRIANGLE_POSITION;
    gdg_logo_presents->overlay_color_cycle_paths = GDG_LOGO_PRESENTS_TRIANGLE_CYCLE();
    gdg_logo_presents->delayed_graphic_path = GDG_LOGO_PRESENTS_BOX;
    gdg_logo_presents->delayed_graphic_delay_sec = GDG_LOGO_PRESENTS_LOOP_DELAY_SEC;
    gdg_logo_presents->ring_logo_enabled = true;
    gdg_logo_presents->box_reveal_region = GDG_LOGO_PRESENTS_BOX_REVEAL_REGION;
    gdg_logo_presents->box_reveal_steps = GDG_LOGO_PRESENTS_BOX_REVEAL_STEPS;
    gdg_logo_presents->box_reveal_step_sec = GDG_LOGO_PRESENTS_BOX_REVEAL_STEP_SEC;
    gdg_logo_presents->scroll_text = load_scroll_text(SCROLL_TEXT_JSON_PATH);
    gdg_logo_presents->scroll_position = GDG_LOGO_PRESENTS_SCROLL_POSITION;
    gdg_logo_presents->scroll_lead_in_pixels = GDG_LOGO_PRESENTS_SCROLL_LEAD_IN;
    gdg_logo_presents->dynamic_star_enabled = true;
    phases.append(gdg_logo_presents);
    Ref<OriginalIntroPhase> gdg_logo_alone = OriginalIntroPhase::create(
        PHASE_GDG_LOGO_ALONE, array_of<String>({"GERMAN DESIGN GROUP"_s}),
        include_g64_additions ? PHASE_G64_TITLE_PICTURE : PHASE_TITLE_PICTURE);
    gdg_logo_alone->background_graphic_path = GDG_LOGO_ALONE_SCREEN;
    gdg_logo_alone->auto_advance_delay_sec = GDG_LOGO_ALONE_AUTO_ADVANCE_SEC;
    gdg_logo_alone->reveal_sequence_paths = build_praesentiert_reveal_paths();
    gdg_logo_alone->reveal_sequence_position = GDG_LOGO_ALONE_REVEAL_POSITION;
    phases.append(gdg_logo_alone);
    if (include_g64_additions) {
        Ref<OriginalIntroPhase> g64_title_picture = OriginalIntroPhase::create(
            PHASE_G64_TITLE_PICTURE, array_of<String>({"GERMAN DESIGN GROUP"_s, "PRAESENTIERT:"_s, "DIE DUNKLE DIMENSION"_s}),
            PHASE_TITLE_PICTURE);
        g64_title_picture->background_graphic_path = G64_TITLE_PICTURE_SCREEN;
        // Das Standbild ist NICHT stumm -- live belegt (siehe
        // MUSIC_G64_INTRO_THEME_DSND). Die Musik laeuft schon, waehrend das
        // Bild auf eine Taste wartet.
        g64_title_picture->music_audio_id = MUSIC_G64_INTRO_THEME_DSND;
        _add_g64_scroll_text(
            g64_title_picture, G64_STARFIELD_SCROLL_POSITION, G64_STARFIELD_SCROLL_COLOR,
            OriginalTiming::G64_STARFIELD_SCROLL_PIXELS_PER_SECOND);
        g64_title_picture->g64_sparkle_star_enabled = true;
        _add_g64_dissolve(g64_title_picture, OriginalTiming::G64_STARFIELD_DISSOLVE_IN_SECONDS, G64_STARFIELD_BACKGROUND_COLOR);
        phases.append(g64_title_picture);
    }
    Ref<OriginalIntroPhase> title_picture = OriginalIntroPhase::create(
        PHASE_TITLE_PICTURE, array_of<String>({"DIE DUNKLE DIMENSION"_s}), PHASE_TITLE_SCREEN, MUSIC_TITLE_THEME);
    title_picture->background_graphic_path = TITLE_PICTURE_SCREEN;
    if (include_g64_additions) {
        // Die G64 laesst ihre Laufschrift HIER laufen, nicht auf dem
        // GDG-Logo-Bildschirm -- in eigenem Zeichensatz, doppelt breit und
        // einfarbig weiss (siehe OriginalIntroScroller.G64_FONT_ATLAS_PATH).
        _add_g64_scroll_text(
            title_picture, G64_TITLE_PICTURE_SCROLL_POSITION, G64_TITLE_PICTURE_SCROLL_COLOR, G64_TITLE_PICTURE_SCROLL_PIXELS_PER_SECOND);
        _add_g64_dissolve(title_picture, OriginalTiming::G64_DRAGON_DISSOLVE_IN_SECONDS, G64_DRAGON_BACKGROUND_COLOR);
        // Und sie spielt hier ihr ZWEITES Stueck: `ddd.dbas` Z. 20 schaltet
        // das erste mit SYS52232 ab und laedt `ddd.dtun` ueber `ddd.dsnd`,
        // Z. 30 startet es mit SYS52992. Unsere eigene Titelmusik bleibt in
        // dieser Kette ungenutzt (Nutzerentscheidung, siehe
        // MUSIC_TITLE_THEME).
        title_picture->music_audio_id = MUSIC_G64_INTRO_THEME_DTUN;
    }
    phases.append(title_picture);
    Ref<OriginalIntroPhase> title_screen = OriginalIntroPhase::create(
        PHASE_TITLE_SCREEN, array_of<String>({"DIE DUNKLE DIMENSION"_s, "EIN FANTASY-ROLLENSPIEL"_s}), ""_s, MUSIC_TITLE_SCREEN_JINGLE,
        true);
    title_screen->background_graphic_path = TITLE_TEXT_SCREEN;
    title_screen->auto_advance_delay_sec = TITLE_TEXT_SCREEN_AUTO_ADVANCE_SEC;
    phases.append(title_screen);
    return phases;
}

void OriginalIntroCatalog::_add_g64_dissolve(Ref<OriginalIntroPhase> phase, double seconds, Int background) {
    phase->dissolve_in_seconds = seconds;
    phase->dissolve_out_seconds = OriginalTiming::G64_DISSOLVE_OUT_SECONDS;
    phase->dissolve_empty_color = C64Palette::COLORS()[background];
}

// Die Laufschrift der G64-Engine: eigener Zeichensatz, doppelt breit, einfarbig.
// Beide G64-Bilder zeigen denselben Text, jedes beginnt ihn von vorn.
void OriginalIntroCatalog::_add_g64_scroll_text(
    Ref<OriginalIntroPhase> phase, Vector2i position, Int color_index, double pixels_per_second) {
    phase->scroll_text = load_scroll_text(G64_TITLE_PICTURE_SCROLL_JSON_PATH);
    phase->scroll_position = position;
    phase->scroll_lead_in_pixels = G64_SCROLL_LEAD_IN;
    phase->scroll_freezes_on_shift = true;
    phase->scroll_pixels_per_second = pixels_per_second;
    phase->scroll_font_atlas_path = OriginalIntroScroller::G64_FONT_ATLAS_PATH;
    phase->scroll_font_json_path = OriginalIntroScroller::G64_FONT_JSON_PATH;
    phase->scroll_glyph_horizontal_scale = OriginalIntroScroller::G64_GLYPH_HORIZONTAL_SCALE;
    phase->scroll_glyph_spacing = OriginalIntroScroller::G64_GLYPH_SPACING;
    phase->scroll_color_cycle = false;
    phase->scroll_base_color = C64Palette::COLORS()[color_index];
}

// Laedt den vollstaendig aus `ddd.dtxt.prg` dekodierten Laufschrifttext
// (siehe data/intro/gdg_logo_presents_scroll_text.json). Leerer String bei
// fehlender/kaputter Datei -- kein Platzhaltertext, damit ein fehlendes
// Datenfile sofort sichtbar bleibt statt einen erfundenen Text zu zeigen.
String OriginalIntroCatalog::load_scroll_text(String json_path) {
    if (!FileAccess::file_exists(json_path)) {
        return ""_s;
    }
    Ref<FileAccess> file = FileAccess::open(json_path, FileAccess::READ);
    if (file == nullptr) {
        return ""_s;
    }
    String content = file->get_as_text();
    file->close();
    Ref<JSON> json = make<JSON>();
    if (json->parse(content) != OK) {
        return ""_s;
    }
    Variant root = json->get_data();
    if (!is<Dictionary>(root)) {
        return ""_s;
    }
    return to_string(root.to<Dictionary>().get("text"_s, ""_s));
}

TypedArray<String> OriginalIntroCatalog::build_praesentiert_reveal_paths() {
    TypedArray<String> paths;
    for (Int i = 1, i_end = GDG_LOGO_ALONE_REVEAL_FRAME_COUNT + 1; i < i_end; ++i) {
        paths.append(GDG_LOGO_ALONE_REVEAL_DIR % i);
    }
    return paths;
}

Ref<OriginalIntroPhase> OriginalIntroCatalog::find_phase(TypedArray<Ref<OriginalIntroPhase>> phases, String phase_id) {
    for (Ref<OriginalIntroPhase> phase : phases) {
        if (phase->phase_id == phase_id) {
            return phase;
        }
    }
    return nullptr;
}

static const ClassBinder<OriginalIntroCatalog> binder_OriginalIntroCatalog(
    "OriginalIntroCatalog", "res://scripts/boot/original_intro_catalog.gd", [](ClassInfo&) {

    });

}  // namespace ddd
