#include "game/boot/original_intro_scroller.h"

#include "game/ui/c64_palette.h"
#include "game/ui/ddd_bitmap_font.h"

namespace ddd {

OriginalIntroScroller::OriginalIntroScroller() {
    font_atlas_path = FONT_ATLAS_PATH;
    font_json_path = FONT_JSON_PATH;
}

const TypedArray<Int>& OriginalIntroScroller::COLOR_TABLE() {
    static const TypedArray<Int> value = array_of<Int>({13, 13, 13, 13, 13, 5,  5,  5,  5,  5, 6, 6, 6, 6, 6, 14, 14, 14, 14, 14, 4,
                                                        4,  4,  4,  4,  10, 10, 10, 10, 10, 7, 7, 7, 7, 7, 1, 1,  1,  1,  1,  1});
    return value;
}

const TypedArray<Color>& OriginalIntroScroller::C64_PALETTE() {
    static const TypedArray<Color> value = C64Palette::COLORS();
    return value;
}

void OriginalIntroScroller::set_text(String value) {
    text = value;
    _scrolled_pixels = 0.0;
}

void OriginalIntroScroller::set_font_atlas_path(String value) {
    font_atlas_path = value;
    _font = nullptr;
}

void OriginalIntroScroller::set_font_json_path(String value) {
    font_json_path = value;
    _font = nullptr;
}

void OriginalIntroScroller::_ready() {
    texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    _ensure_font();
}

void OriginalIntroScroller::_ensure_font() {
    if (_font == nullptr) {
        _font = make<DddBitmapFont>();
        String atlas_path = !font_atlas_path.is_empty() ? font_atlas_path : FONT_ATLAS_PATH;
        String json_path = !font_json_path.is_empty() ? font_json_path : FONT_JSON_PATH;
        if (!_font->load_from_files(atlas_path, json_path)) {
            push_error("OriginalIntroScroller: %s"_s % _font->last_error);
        }
    }
}

// Bildschirmbreite eines Zeichens einschliesslich seines Abstands -- das
// Mass, in dem gescrollt und die Farbtabelle weitergeschoben wird.
Int OriginalIntroScroller::_advance_width() {
    if (_font == nullptr) {
        return 0;
    }
    return _font->get_glyph_size().x * maxi(glyph_horizontal_scale, 1) + maxi(glyph_spacing, 0);
}

void OriginalIntroScroller::_process(double delta) {
    if (Engine::is_editor_hint()) {
        return;
    }
    if (text.is_empty() || frozen) {
        return;
    }
    _ensure_font();
    if (_font == nullptr || _font->texture == nullptr) {
        return;
    }
    advance_pixels(pixels_per_second * delta);
}

void OriginalIntroScroller::advance_pixels(double pixels) {
    _scrolled_pixels += pixels;
    queue_redraw();
}

// Linke Kante des ersten Zeichens; wird negativ, sobald es hinausgelaufen ist.
// Das Original schiebt ganze Glyphenpixel, bei doppelter Breite also zwei.
Int OriginalIntroScroller::text_start_x() {
    Int step = maxi(glyph_horizontal_scale, 1);
    return Int(get_size().x) + lead_in_pixels - Int(floorf(_scrolled_pixels / step)) * step;
}

// Farbe einer Bildschirmspalte. Die Tabelle rueckt mit JEDEM Pixel des Textes um
// eine ganze Spalte nach links und wird dabei rueckwaerts gelesen (`$38DC`).
Int OriginalIntroScroller::color_index_at(Int column) {
    Int shifts = Int(floorf(_scrolled_pixels));
    return COLOR_TABLE()[posmod(COLOR_START_INDEX + COLOR_LAST_COLUMN + 1 - shifts - column, COLOR_TABLE().size())];
}

void OriginalIntroScroller::_draw() {
    _ensure_font();
    if (_font == nullptr || _font->texture == nullptr || text.is_empty()) {
        return;
    }
    Vector2i glyph_size = _font->get_glyph_size();
    Int advance = _advance_width();
    if (advance <= 0) {
        return;
    }
    Vector2 draw_size = Vector2(double(glyph_size.x * maxi(glyph_horizontal_scale, 1)), double(glyph_size.y));
    Int start = text_start_x();
    Int index = maxi(-floori(double(start) / advance) - 1, 0);
    Int x = start + index * advance;
    while (x < get_size().x) {
        _draw_glyph(text.unicode_at(imod(index, text.length())), x, draw_size, Vector2(glyph_size));
        index += 1;
        x += advance;
    }
}

void OriginalIntroScroller::_draw_glyph(Int codepoint, Int x, Vector2 draw_size, Vector2 glyph_size) {
    Rect2 source = Rect2(Vector2(_font->get_glyph_atlas_position(codepoint)), glyph_size);
    if (!color_cycle) {
        draw_texture_rect_region(_font->texture, Rect2(Vector2(double(x), 0.0), draw_size), source, base_color);
        return;
    }
    // Die Farbe haengt an der Bildschirmspalte: ein Zeichen zwischen zwei Spalten
    // traegt zwei Farben.
    Int column = floori(x / draw_size.x);
    double split = (column + 1) * draw_size.x - x;
    _draw_slice(double(x), 0.0, split, source, column);
    _draw_slice(x + split, split, draw_size.x - split, source, column + 1);
}

void OriginalIntroScroller::_draw_slice(double x, double offset, double width, Rect2 source, Int column) {
    if (width <= 0.0) {
        return;
    }
    Rect2 part = Rect2(source.position + Vector2(offset, 0.0), Vector2(width, source.size.y));
    draw_texture_rect_region(_font->texture, Rect2(Vector2(x, 0.0), part.size), part, C64_PALETTE()[color_index_at(column)]);
}

static const ClassBinder<OriginalIntroScroller> binder_OriginalIntroScroller(
    "OriginalIntroScroller", "res://scripts/boot/original_intro_scroller.gd", [](ClassInfo& c) {
        c.property(
            "text", [](Object* o) { return Variant(static_cast<OriginalIntroScroller*>(o)->text); },
            [](Object* o, const Variant& v) { static_cast<OriginalIntroScroller*>(o)->set_text(v.to<String>()); });
        c.field("pixels_per_second", &OriginalIntroScroller::pixels_per_second);
        c.field("color_cycle", &OriginalIntroScroller::color_cycle);
        c.field("base_color", &OriginalIntroScroller::base_color);
        c.property(
            "font_atlas_path", [](Object* o) { return Variant(static_cast<OriginalIntroScroller*>(o)->font_atlas_path); },
            [](Object* o, const Variant& v) { static_cast<OriginalIntroScroller*>(o)->set_font_atlas_path(v.to<String>()); });
        c.property(
            "font_json_path", [](Object* o) { return Variant(static_cast<OriginalIntroScroller*>(o)->font_json_path); },
            [](Object* o, const Variant& v) { static_cast<OriginalIntroScroller*>(o)->set_font_json_path(v.to<String>()); });
        c.field("glyph_horizontal_scale", &OriginalIntroScroller::glyph_horizontal_scale);
        c.field("glyph_spacing", &OriginalIntroScroller::glyph_spacing);
        c.field("lead_in_pixels", &OriginalIntroScroller::lead_in_pixels);
    });

}  // namespace ddd
