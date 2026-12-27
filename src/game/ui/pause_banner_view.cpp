#include "game/ui/pause_banner_view.h"

#include "game/ui/c64_palette.h"
#include "game/ui/ddd_bitmap_font.h"

namespace ddd {

PauseBannerView::PauseBannerView() {
    rng = make<RandomNumberGenerator>();
}

const TypedArray<String>& PauseBannerView::LETTERS() {
    static const TypedArray<String> value = array_of<String>({"P"_s, "A"_s, "U"_s, "S"_s, "E"_s});
    return value;
}

void PauseBannerView::_init() {
    mouse_filter = Control::MOUSE_FILTER_IGNORE;
    rng->randomize();
    _roll_colors();
}

void PauseBannerView::_process(double delta) {
    advance(delta);
}

// Ein Zeitschritt. Tests takten von Hand, `_process()` ruft dasselbe.
void PauseBannerView::advance(double delta) {
    if (blink_seconds <= 0.0) {
        return;
    }
    _elapsed += delta;
    while (_elapsed >= blink_seconds) {
        _elapsed -= blink_seconds;
        _roll_colors();
        queue_redraw();
    }
}

// Z. 458: alle fuenf Zellen neu, in einem Durchlauf.
void PauseBannerView::_roll_colors() {
    _color_indices.clear();
    for (Int _index = 0, index_end = LETTERS().size(); _index < index_end; ++_index) {
        _color_indices.append(rng->randi_range(MIN_COLOR_INDEX, MAX_COLOR_INDEX));
    }
}

// Nur fuer Tests: die aktuell gezeichneten Farbindizes.
TypedArray<Int> PauseBannerView::color_indices() {
    return _color_indices.duplicate();
}

Int PauseBannerView::scrolled_rows() {
    return _scrolled_rows;
}

// An IngameScreen.message_log_scrolled haengen (Z. 459 schiebt die Anzeige
// mit sieben `SYS5681` aus dem Fenster).
void PauseBannerView::_on_message_log_scrolled() {
    _scrolled_rows += 1;
    queue_redraw();
}

void PauseBannerView::_draw() {
    if (_font == nullptr) {
        _font = make<DddBitmapFont>();
        if (!_font->load_from_files()) {
            _font = nullptr;
            return;
        }
    }
    if (_font->texture == nullptr) {
        return;
    }
    Vector2i glyph = _font->get_glyph_size();
    Int row = LOG_ROW + LOG_TOP_ROW - _scrolled_rows;
    for (Int index = 0, index_end = LETTERS().size(); index < index_end; ++index) {
        Int codepoint = LETTERS()[index].unicode_at(0);
        Rect2 source = Rect2(Vector2(_font->get_glyph_atlas_position(codepoint)), Vector2(glyph));
        Rect2 destination = Rect2(Vector2(double((FIRST_COLUMN + COLUMN_STEP * index) * glyph.x), double(row * glyph.y)), Vector2(glyph));
        Int color_index = index < _color_indices.size() ? _color_indices[index] : MIN_COLOR_INDEX;
        draw_texture_rect_region(_font->texture, destination, source, C64Palette::color(color_index));
    }
}

static const ClassBinder<PauseBannerView> binder_PauseBannerView(
    "PauseBannerView", "res://scripts/ui/pause_banner_view.gd", [](ClassInfo& c) {
        c.field("rng", &PauseBannerView::rng);
        c.method("color_indices", &PauseBannerView::color_indices);
    });

}  // namespace ddd
