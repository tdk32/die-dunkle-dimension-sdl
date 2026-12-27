// Uebersetzt aus tests/test_g64_sparkle_star.gd
#include "tests/suite.h"

#include "game/boot/original_intro_catalog.h"
#include "game/boot/original_intro_phase.h"
#include "game/boot/original_intro_sparkle_star.h"
#include "game/core/original_timing.h"

namespace ddd {

// Prueft OriginalIntroSparkleStar gegen die Live-Messung der G64-Routine
// `$119A` (docs/g64_intro_scroll_speed_measurement.md Abschnitt 6).
class TestG64SparkleStar : public McpTestSuite {
    DDD_CLASS(TestG64SparkleStar, McpTestSuite)
public:
    String suite_name() override;
    Ref<OriginalIntroSparkleStar> _star();
    void test_phase_frames_grow_and_shrink_then_go_dark();
    void test_running_through_ten_phases_returns_to_the_first_frame();
    void test_stop_leaves_no_star_standing();
    void test_odd_raster_lines_push_the_star_a_screen_to_the_right();
    void test_low_raster_values_appear_twice_as_often();
    void test_y_walks_in_the_measured_jiffy_step();
    void test_roughly_half_the_appearances_land_off_screen();
    void test_sparkle_atlas_has_the_five_original_sizes();
    void test_only_the_star_field_picture_sparkles();
    void test_the_two_star_effects_never_share_a_phase();
};

String TestG64SparkleStar::suite_name() {
    return "g64_sparkle_star"_s;
}

Ref<OriginalIntroSparkleStar> TestG64SparkleStar::_star() {
    Ref<OriginalIntroSparkleStar> star = make<OriginalIntroSparkleStar>();
    star->set_size(Vector2(320.0, 200.0));
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(star);
    return star;
}

// Die Zeigerfolge des Originals: $3C-$3B-$3A-$39-$38-$39-$3A-$3B-$3C, dann
// eine dunkle Phase. Im Atlas ist Frame 0 der groesste Stern ($38), Frame 4
// der kleinste ($3C) -- der Stern waechst also und schrumpft wieder.
void TestG64SparkleStar::test_phase_frames_grow_and_shrink_then_go_dark() {
    TypedArray<Int> frames = OriginalIntroSparkleStar::PHASE_FRAMES();
    assert_eq(frames.size(), OriginalTiming::G64_SPARKLE_PHASES);
    assert_eq(frames, array_of<Int>({4, 3, 2, 1, 0, 1, 2, 3, 4, -1}));
    assert_eq(frames[0], OriginalIntroSparkleStar::FRAME_COUNT - 1, "beginnt beim kleinsten Stern"_s);
    assert_eq(frames[4], 0, "in der Mitte der groesste"_s);
    assert_eq(frames[frames.size() - 1], -1, "die letzte Phase ist dunkel"_s);
}

void TestG64SparkleStar::test_running_through_ten_phases_returns_to_the_first_frame() {
    Ref<OriginalIntroSparkleStar> star = _star();
    star->start();
    assert_eq(star->current_frame(), 4);
    TypedArray<Int> seen;
    for (Int _step = 0; _step < OriginalTiming::G64_SPARKLE_PHASES; ++_step) {
        seen.append(star->current_frame());
        star->_on_phase();
    }
    assert_eq(seen, OriginalIntroSparkleStar::PHASE_FRAMES());
    assert_eq(star->current_frame(), 4, "nach zehn Phasen beginnt der naechste Auftritt"_s);
    star->queue_free();
}

void TestG64SparkleStar::test_stop_leaves_no_star_standing() {
    Ref<OriginalIntroSparkleStar> star = _star();
    star->start();
    star->_on_phase();
    assert_true(star->current_frame() >= 0);
    star->stop();
    assert_eq(star->current_frame(), -1, "ein Phasenwechsel darf keinen Stern stehen lassen"_s);
    star->queue_free();
}

// Das X-MSB kommt aus Bit 0 derselben Rasterzeile, die die X-Position
// liefert: ein ungerader Wert schiebt den Stern um 256 Pixel nach rechts.
void TestG64SparkleStar::test_odd_raster_lines_push_the_star_a_screen_to_the_right() {
    Ref<OriginalIntroSparkleStar> star = _star();
    Int right = 0;
    Int left = 0;
    for (Int _step = 0; _step < 400; ++_step) {
        star->_choose_position();
        Int x = star->current_position().x + OriginalIntroSparkleStar::SPRITE_ORIGIN.x;
        if ((x & 0x100) != 0) {
            assert_true((x & 0x01) != 0, "MSB nur bei ungerader Rasterzeile"_s);
            right += 1;
        } else {
            assert_true((x & 0x01) == 0, "gerade Rasterzeile ohne MSB"_s);
            left += 1;
        }
    }
    assert_true(right > 0 && left > 0, "beide Faelle muessen vorkommen"_s);
    star->queue_free();
}

// Der X-Wuerfel laeuft ueber 312 Rasterzeilen, von denen nur die unteren
// acht Bit ankommen -- die Werte 0..55 kommen deshalb doppelt so haeufig
// vor. Live gemessen: 9 von 25 Auftritten (36 %), erwartet 112/312 = 36 %.
void TestG64SparkleStar::test_low_raster_values_appear_twice_as_often() {
    Ref<OriginalIntroSparkleStar> star = _star();
    Int low = 0;
    Int total = 2000;
    for (Int _step = 0, step_end = total; _step < step_end; ++_step) {
        star->_choose_position();
        Int x_low = (star->current_position().x + OriginalIntroSparkleStar::SPRITE_ORIGIN.x) & 0xFF;
        if (x_low <= 55) {
            low += 1;
        }
    }
    double share = double(low) / double(total);
    assert_true(absf(share - 112.0 / 312.0) < 0.06, "erwartet rund 36 %% im Bereich 0-55, waren %.1f %%"_s % (share * 100.0));
    star->queue_free();
}

// Y ist die Jiffy-Uhr, kein Wuerfel: zwischen zwei Auftritten rueckt sie um
// 227 Ticks vor (29 Auftritte gemessen, 226 bis 229).
void TestG64SparkleStar::test_y_walks_in_the_measured_jiffy_step() {
    Ref<OriginalIntroSparkleStar> star = _star();
    star->start();
    Int previous = star->current_position().y;
    for (Int _cycle = 0; _cycle < 8; ++_cycle) {
        for (Int _phase = 0; _phase < OriginalTiming::G64_SPARKLE_PHASES; ++_phase) {
            star->_on_phase();
        }
        Int current = star->current_position().y;
        Int step = posmod(current - previous, 256);
        assert_true(absf(step - 227.0) <= 2.0, "live beobachtet 226 bis 229 Jiffies je Auftritt, war %d"_s % step);
        previous = current;
    }
    star->queue_free();
}

// Fast die Haelfte der Auftritte liegt ausserhalb des Bildes -- das gehoert
// zum Original (11 von 25 in der Messung) und ist keine Panne im Nachbau.
void TestG64SparkleStar::test_roughly_half_the_appearances_land_off_screen() {
    Ref<OriginalIntroSparkleStar> star = _star();
    star->start();
    Int visible_count = 0;
    Int total = 200;
    for (Int _step = 0, step_end = total; _step < step_end; ++_step) {
        Vector2i p = star->current_position();
        bool on_screen =
            p.x > -OriginalIntroSparkleStar::FRAME_WIDTH && p.x < 320 && p.y > -OriginalIntroSparkleStar::FRAME_HEIGHT && p.y < 200;
        if (on_screen) {
            visible_count += 1;
        }
        for (Int _phase = 0; _phase < OriginalTiming::G64_SPARKLE_PHASES; ++_phase) {
            star->_on_phase();
        }
    }
    double share = double(visible_count) / double(total);
    assert_true(share > 0.35 && share < 0.75, "live 14 von 25 sichtbar (56 %%), im Nachbau %.1f %%"_s % (share * 100.0));
    star->queue_free();
}

// Der Atlas selbst: fuenf Frames a 24x21, aus ddd.dspr erzeugt.
void TestG64SparkleStar::test_sparkle_atlas_has_the_five_original_sizes() {
    Ref<Texture2D> texture = cast<Texture2D>(load(OriginalIntroSparkleStar::SPARKLE_ATLAS_PATH));
    assert_true(texture != nullptr, "Atlas fehlt: %s"_s % OriginalIntroSparkleStar::SPARKLE_ATLAS_PATH);
    assert_eq(texture->get_width(), OriginalIntroSparkleStar::FRAME_COUNT * OriginalIntroSparkleStar::FRAME_WIDTH);
    assert_eq(texture->get_height(), OriginalIntroSparkleStar::FRAME_HEIGHT);
    // Frame 0 (Zeiger $38) muss mehr Pixel tragen als Frame 4 ($3C) --
    // sonst waere die Groessenfolge im Atlas verdreht.
    Ref<Image> image = texture->get_image();
    TypedArray<Int> counts;
    for (Int frame = 0; frame < OriginalIntroSparkleStar::FRAME_COUNT; ++frame) {
        Int count = 0;
        for (Int x = 0; x < OriginalIntroSparkleStar::FRAME_WIDTH; ++x) {
            for (Int y = 0; y < OriginalIntroSparkleStar::FRAME_HEIGHT; ++y) {
                if (image->get_pixel(frame * OriginalIntroSparkleStar::FRAME_WIDTH + x, y).a > 0.0) {
                    count += 1;
                }
            }
        }
        counts.append(count);
    }
    for (Int frame = 0, frame_end = OriginalIntroSparkleStar::FRAME_COUNT - 1; frame < frame_end; ++frame) {
        assert_true(
            counts[frame] > counts[frame + 1],
            "Frame %d muss groesser sein als Frame %d (%d vs %d)"_s % array({frame, frame + 1, counts[frame], counts[frame + 1]}));
    }
}

// Verdrahtung (Nr. 552): der Stern funkelt auf dem Sternenfeldbild. Vor dem
// Drachenbild loescht `ddd.dbas` Z. 8 seine Spritedaten.
void TestG64SparkleStar::test_only_the_star_field_picture_sparkles() {
    for (Ref<OriginalIntroPhase> phase : OriginalIntroCatalog::build_phases(true)) {
        bool expected = phase->phase_id == OriginalIntroCatalog::PHASE_G64_TITLE_PICTURE;
        assert_eq(phase->g64_sparkle_star_enabled, expected, "Phase %s: Funkelstern erwartet=%s"_s % array({phase->phase_id, expected}));
    }
    for (Ref<OriginalIntroPhase> phase : OriginalIntroCatalog::build_phases(false)) {
        assert_false(phase->g64_sparkle_star_enabled, "ohne G64-Uebernahmen funkelt nichts"_s);
    }
}

// Die beiden Sterneffekte duerfen nie gleichzeitig auf einer Phase stehen:
// der eine gehoert unserer Auflage, der andere der G64.
void TestG64SparkleStar::test_the_two_star_effects_never_share_a_phase() {
    for (bool include_g64 : array_of<bool>({true, false})) {
        for (Ref<OriginalIntroPhase> phase : OriginalIntroCatalog::build_phases(include_g64)) {
            assert_false(
                phase->dynamic_star_enabled && phase->g64_sparkle_star_enabled, "Phase %s traegt beide Sterneffekte"_s % phase->phase_id);
        }
    }
}

static const ClassBinder<TestG64SparkleStar> binder_TestG64SparkleStar(
    "TestG64SparkleStar", "res://tests/test_g64_sparkle_star.gd", [](ClassInfo& c) {
        c.test("test_phase_frames_grow_and_shrink_then_go_dark", &TestG64SparkleStar::test_phase_frames_grow_and_shrink_then_go_dark);
        c.test(
            "test_running_through_ten_phases_returns_to_the_first_frame",
            &TestG64SparkleStar::test_running_through_ten_phases_returns_to_the_first_frame);
        c.test("test_stop_leaves_no_star_standing", &TestG64SparkleStar::test_stop_leaves_no_star_standing);
        c.test(
            "test_odd_raster_lines_push_the_star_a_screen_to_the_right",
            &TestG64SparkleStar::test_odd_raster_lines_push_the_star_a_screen_to_the_right);
        c.test("test_low_raster_values_appear_twice_as_often", &TestG64SparkleStar::test_low_raster_values_appear_twice_as_often);
        c.test("test_y_walks_in_the_measured_jiffy_step", &TestG64SparkleStar::test_y_walks_in_the_measured_jiffy_step);
        c.test("test_roughly_half_the_appearances_land_off_screen", &TestG64SparkleStar::test_roughly_half_the_appearances_land_off_screen);
        c.test("test_sparkle_atlas_has_the_five_original_sizes", &TestG64SparkleStar::test_sparkle_atlas_has_the_five_original_sizes);
        c.test("test_only_the_star_field_picture_sparkles", &TestG64SparkleStar::test_only_the_star_field_picture_sparkles);
        c.test("test_the_two_star_effects_never_share_a_phase", &TestG64SparkleStar::test_the_two_star_effects_never_share_a_phase);
    });

}  // namespace ddd
