#include "game/ui/ddd_bitmap_label.h"

#include "game/ui/ddd_bitmap_font.h"

namespace ddd {

void DddBitmapLabel::set_text(String value) {
    text = value;
    queue_redraw();
}

void DddBitmapLabel::set_font_color(Color value) {
    font_color = value;
    queue_redraw();
}

void DddBitmapLabel::set_inverted(bool value) {
    inverted = value;
    queue_redraw();
}

void DddBitmapLabel::set_max_columns(Int value) {
    max_columns = value;
    queue_redraw();
}

void DddBitmapLabel::set_line_colors(TypedArray<Color> value) {
    line_colors = value;
    queue_redraw();
}

void DddBitmapLabel::set_line_color_splits(TypedArray<Int> value) {
    line_color_splits = value;
    queue_redraw();
}

void DddBitmapLabel::set_line_colors_secondary(TypedArray<Color> value) {
    line_colors_secondary = value;
    queue_redraw();
}

void DddBitmapLabel::set_line_color_splits_second(TypedArray<Int> value) {
    line_color_splits_second = value;
    queue_redraw();
}

void DddBitmapLabel::set_line_colors_tertiary(TypedArray<Color> value) {
    line_colors_tertiary = value;
    queue_redraw();
}

void DddBitmapLabel::set_line_highlight_columns(TypedArray<PackedInt32Array> value) {
    line_highlight_columns = value;
    queue_redraw();
}

void DddBitmapLabel::set_animated_cursor_codepoint(Int value) {
    animated_cursor_codepoint = value;
    queue_redraw();
}

void DddBitmapLabel::set_hidden_tail_characters(Int value) {
    Int clamped = maxi(0, value);
    if (clamped == hidden_tail_characters) {
        return;
    }
    hidden_tail_characters = clamped;
    queue_redraw();
}

void DddBitmapLabel::_ready() {
    texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    _ensure_font();
    queue_redraw();
}

void DddBitmapLabel::_ensure_font() {
    if (_font == nullptr) {
        _font = make<DddBitmapFont>();
        if (!_font->load_from_files()) {
            push_error("DddBitmapLabel: %s"_s % _font->last_error);
        }
    }
}

// Erlaubt das Teilen einer bereits geladenen Font-Instanz zwischen
// mehreren Labels, statt sie mehrfach von Platte zu laden.
void DddBitmapLabel::set_font(Ref<DddBitmapFont> font) {
    _font = font;
    queue_redraw();
}

Ref<DddBitmapFont> DddBitmapLabel::get_font() {
    _ensure_font();
    return _font;
}

Vector2i DddBitmapLabel::get_glyph_size() {
    _ensure_font();
    if (_font == nullptr) {
        return Vector2i::ZERO;
    }
    return _font->get_glyph_size();
}

// Die aktuelle Animationsphase des Eingabecursors.
//
// Abgeleitet aus der Laufzeituhr statt aus einem eigenen Timer: im Original
// treibt **ein** IRQ das **eine** Cursorzeichen, alle Cursor auf dem Schirm
// laufen deshalb zwangslaeufig im Gleichtakt. Eine gemeinsame Zeitquelle
// bildet das ohne gemeinsamen Zustand nach -- zwei Labels, die denselben
// Cursor zeigen, koennen gar nicht auseinanderlaufen.
Int DddBitmapLabel::get_cursor_frame() {
    if (_cursor_frame_override >= 0) {
        return imod(_cursor_frame_override, CURSOR_FRAME_COUNT);
    }
    Int elapsed_frames = Int(Time::get_ticks_msec() / (CURSOR_FRAME_DURATION_SECONDS * 1000.0));
    return imod(elapsed_frames, CURSOR_FRAME_COUNT);
}

// Nur fuer Tests: friert die Animationsphase auf einen festen Wert ein.
// `-1` gibt sie wieder frei.
void DddBitmapLabel::set_cursor_frame_override(Int frame) {
    _cursor_frame_override = frame;
    queue_redraw();
}

Ref<Texture2D> DddBitmapLabel::_ensure_cursor_texture() {
    if (_cursor_texture == nullptr && ResourceLoader::exists(CURSOR_FRAME_TEXTURE_PATH)) {
        _cursor_texture = cast<Texture2D>(load(CURSOR_FRAME_TEXTURE_PATH));
    }
    return _cursor_texture;
}

bool DddBitmapLabel::_has_animated_cursor() {
    return animated_cursor_codepoint != 0 && text.contains(String::chr(animated_cursor_codepoint));
}

// Neu zeichnen nur beim Phasenwechsel und nur, wenn ueberhaupt ein Cursor
// im Text steht -- kein Neuzeichnen pro Bild.
void DddBitmapLabel::_process(double _delta) {
    if (!_has_animated_cursor()) {
        return;
    }
    if (get_cursor_frame() != _last_drawn_cursor_frame) {
        queue_redraw();
    }
}

// Gesamtgroesse des aktuell gesetzten Textes in Pixeln (fuer Layoutcode,
// der die Groesse vorab kennen muss).
Vector2i DddBitmapLabel::get_rendered_size() {
    Vector2i glyph_size = get_glyph_size();
    if (glyph_size == Vector2i::ZERO) {
        return Vector2i::ZERO;
    }
    TypedArray<String> lines = _wrap_text(text);
    Int max_length = 0;
    for (String line : lines) {
        max_length = maxi(max_length, line.length());
    }
    return Vector2i(max_length * glyph_size.x, lines.size() * glyph_size.y);
}

TypedArray<String> DddBitmapLabel::_wrap_text(String value) {
    PackedStringArray raw_lines = value.split("\n"_s);
    TypedArray<String> wrapped;
    if (max_columns <= 0) {
        for (String raw_line : raw_lines) {
            wrapped.append(raw_line);
        }
        return wrapped;
    }
    for (String raw_line : raw_lines) {
        String remaining = raw_line;
        while (remaining.length() > max_columns) {
            wrapped.append(remaining.substr(0, max_columns));
            remaining = remaining.substr(max_columns);
        }
        wrapped.append(remaining);
    }
    return wrapped;
}

// Gesamtzahl der zeichenbaren Zeichen (ohne Zeilenumbrueche), auf dem
// bereits umgebrochenen Text. Bezugsgroesse fuer hidden_tail_characters.
Int DddBitmapLabel::get_total_character_count() {
    Int total = 0;
    for (String line : _wrap_text(text)) {
        total += line.length();
    }
    return total;
}

void DddBitmapLabel::_draw() {
    _ensure_font();
    if (_font == nullptr || _font->texture == nullptr) {
        return;
    }
    Vector2i glyph_size = _font->get_glyph_size();
    TypedArray<String> lines = _wrap_text(text);
    // Zeichenweiser Aufbau: die letzten `hidden_tail_characters` Zeichen
    // bleiben ungezeichnet. `-1` heisst unbegrenzt -- der Normalfall, und
    // damit ist der Pfad ohne Aufbau exakt der alte.
    Int visible_budget = -1;
    if (hidden_tail_characters > 0) {
        Int total = 0;
        for (String line : lines) {
            total += line.length();
        }
        visible_budget = maxi(0, total - hidden_tail_characters);
    }
    for (Int line_index = 0, line_index_end = lines.size(); line_index < line_index_end; ++line_index) {
        String line = lines[line_index];
        Color line_color = line_index >= line_colors.size() ? font_color : line_colors[line_index];
        Int split_at = line_index >= line_color_splits.size() ? -1 : line_color_splits[line_index];
        Color secondary_color = line_index >= line_colors_secondary.size() ? line_color : line_colors_secondary[line_index];
        Int split_at_2 = line_index >= line_color_splits_second.size() ? -1 : line_color_splits_second[line_index];
        Color tertiary_color = line_index >= line_colors_tertiary.size() ? secondary_color : line_colors_tertiary[line_index];
        Int draw_count = line.length();
        if (visible_budget >= 0) {
            draw_count = mini(draw_count, visible_budget);
            visible_budget -= draw_count;
        }
        for (Int char_index = 0, char_index_end = draw_count; char_index < char_index_end; ++char_index) {
            Color char_color = split_at >= 0 && char_index >= split_at ? secondary_color : line_color;
            if (split_at_2 >= 0 && char_index >= split_at_2) {
                char_color = tertiary_color;
            }
            if (line_index < line_highlight_columns.size() && line_highlight_columns[line_index].has(char_index)) {
                char_color = highlight_color;
            }
            Int codepoint = line.unicode_at(char_index);
            Vector2i atlas_position = _font->get_glyph_atlas_position(codepoint);
            Vector2 dest_position = Vector2(double(char_index * glyph_size.x), double(line_index * glyph_size.y));
            Rect2 dest_rect = Rect2(dest_position, Vector2(glyph_size));
            Rect2 source_rect = Rect2(Vector2(atlas_position), Vector2(glyph_size));
            if (codepoint == animated_cursor_codepoint && animated_cursor_codepoint != 0) {
                Ref<Texture2D> cursor_texture = _ensure_cursor_texture();
                if (cursor_texture != nullptr) {
                    Int frame = get_cursor_frame();
                    _last_drawn_cursor_frame = frame;
                    Rect2 cursor_rect = Rect2(Vector2(0.0, double(frame * glyph_size.y)), Vector2(glyph_size));
                    if (inverted) {
                        draw_rect(dest_rect, char_color);
                        draw_texture_rect_region(cursor_texture, dest_rect, cursor_rect, Color::BLACK);
                    } else {
                        draw_texture_rect_region(cursor_texture, dest_rect, cursor_rect, char_color);
                    }
                    continue;
                }
            }
            if (inverted) {
                draw_rect(dest_rect, char_color);
                draw_texture_rect_region(_font->texture, dest_rect, source_rect, Color::BLACK);
            } else {
                draw_texture_rect_region(_font->texture, dest_rect, source_rect, char_color);
            }
        }
    }
}

static const ClassBinder<DddBitmapLabel> binder_DddBitmapLabel("DddBitmapLabel", "res://scripts/ui/ddd_bitmap_label.gd", [](ClassInfo& c) {
    c.property(
        "text", [](Object* o) { return Variant(static_cast<DddBitmapLabel*>(o)->text); },
        [](Object* o, const Variant& v) { static_cast<DddBitmapLabel*>(o)->set_text(v.to<String>()); });
    c.property(
        "font_color", [](Object* o) { return Variant(static_cast<DddBitmapLabel*>(o)->font_color); },
        [](Object* o, const Variant& v) { static_cast<DddBitmapLabel*>(o)->set_font_color(v.to<Color>()); });
    c.property(
        "inverted", [](Object* o) { return Variant(static_cast<DddBitmapLabel*>(o)->inverted); },
        [](Object* o, const Variant& v) { static_cast<DddBitmapLabel*>(o)->set_inverted(v.to<bool>()); });
    c.property(
        "max_columns", [](Object* o) { return Variant(static_cast<DddBitmapLabel*>(o)->max_columns); },
        [](Object* o, const Variant& v) { static_cast<DddBitmapLabel*>(o)->set_max_columns(v.to<Int>()); });
    c.property(
        "line_colors", [](Object* o) { return Variant(static_cast<DddBitmapLabel*>(o)->line_colors); },
        [](Object* o, const Variant& v) { static_cast<DddBitmapLabel*>(o)->set_line_colors(v.to<TypedArray<Color>>()); });
    c.property(
        "line_color_splits", [](Object* o) { return Variant(static_cast<DddBitmapLabel*>(o)->line_color_splits); },
        [](Object* o, const Variant& v) { static_cast<DddBitmapLabel*>(o)->set_line_color_splits(v.to<TypedArray<Int>>()); });
    c.property(
        "line_colors_secondary", [](Object* o) { return Variant(static_cast<DddBitmapLabel*>(o)->line_colors_secondary); },
        [](Object* o, const Variant& v) { static_cast<DddBitmapLabel*>(o)->set_line_colors_secondary(v.to<TypedArray<Color>>()); });
    c.property(
        "line_color_splits_second", [](Object* o) { return Variant(static_cast<DddBitmapLabel*>(o)->line_color_splits_second); },
        [](Object* o, const Variant& v) { static_cast<DddBitmapLabel*>(o)->set_line_color_splits_second(v.to<TypedArray<Int>>()); });
    c.property(
        "line_colors_tertiary", [](Object* o) { return Variant(static_cast<DddBitmapLabel*>(o)->line_colors_tertiary); },
        [](Object* o, const Variant& v) { static_cast<DddBitmapLabel*>(o)->set_line_colors_tertiary(v.to<TypedArray<Color>>()); });
    c.property(
        "animated_cursor_codepoint", [](Object* o) { return Variant(static_cast<DddBitmapLabel*>(o)->animated_cursor_codepoint); },
        [](Object* o, const Variant& v) { static_cast<DddBitmapLabel*>(o)->set_animated_cursor_codepoint(v.to<Int>()); });
    c.property(
        "hidden_tail_characters", [](Object* o) { return Variant(static_cast<DddBitmapLabel*>(o)->hidden_tail_characters); },
        [](Object* o, const Variant& v) { static_cast<DddBitmapLabel*>(o)->set_hidden_tail_characters(v.to<Int>()); });
    c.constant("CURSOR_FRAME_COUNT", [] { return Variant(DddBitmapLabel::CURSOR_FRAME_COUNT); });
});

}  // namespace ddd
