#include "game/character/character_name_field_view.h"

#include "game/ui/ddd_bitmap_font.h"

namespace ddd {

void CharacterNameFieldView::set_typed_text(String value) {
    typed_text = value;
    queue_redraw();
}

void CharacterNameFieldView::set_input_active(bool value) {
    input_active = value;
    queue_redraw();
}

void CharacterNameFieldView::_ready() {
    _ensure_font();
}

Vector2i CharacterNameFieldView::get_glyph_size() {
    _ensure_font();
    return _font != nullptr ? _font->get_glyph_size() : Vector2i::ZERO;
}

bool CharacterNameFieldView::is_cursor_on() {
    return _blink_on;
}

// Die Spalte, auf der der Cursor steht -- der erste unbenutzte Platz.
Int CharacterNameFieldView::get_cursor_column() {
    return FIELD_START_COLUMN + typed_text.length();
}

// Ob an der Eingabestelle gerade der Stern steht. Falsch, sobald das Feld
// voll ist oder die Eingabe abgeschlossen wurde.
bool CharacterNameFieldView::is_cursor_visible() {
    return input_active && _blink_on && typed_text.length() < MAX_LENGTH;
}

// Fuer Tests: erzwingt den naechsten Blink-Schritt, ohne auf `_process()`
// zu warten (analog zu StartMenuCursor.advance_frame()).
void CharacterNameFieldView::advance_blink() {
    _blink_on = !_blink_on;
    _blink_elapsed = 0.0;
    queue_redraw();
}

void CharacterNameFieldView::_process(double delta) {
    if (!input_active || typed_text.length() >= MAX_LENGTH) {
        return;
    }
    _blink_elapsed += delta;
    double duration = _blink_on ? CURSOR_ON_SECONDS : CURSOR_OFF_SECONDS;
    while (_blink_elapsed >= duration) {
        _blink_elapsed -= duration;
        _blink_on = !_blink_on;
        queue_redraw();
        duration = _blink_on ? CURSOR_ON_SECONDS : CURSOR_OFF_SECONDS;
    }
}

void CharacterNameFieldView::_ensure_font() {
    if (_font == nullptr) {
        _font = make<DddBitmapFont>();
        if (!_font->load_from_files()) {
            push_error("CharacterNameFieldView: %s"_s % _font->last_error);
        }
    }
}

void CharacterNameFieldView::_draw() {
    _ensure_font();
    if (_font == nullptr || _font->texture == nullptr) {
        return;
    }
    _draw_char(0, ">"_s, COLOR_LIGHT_RED);
    _draw_char(1, ">"_s, COLOR_LIGHT_RED);
    _draw_char(2, ">"_s, COLOR_LIGHT_RED);
    Int typed_length = typed_text.length();
    for (Int slot = 0; slot < MAX_LENGTH; ++slot) {
        Int column = FIELD_START_COLUMN + slot;
        if (slot < typed_length) {
            _draw_char(column, typed_text[slot], COLOR_WHITE);
        } else if (slot == typed_length && is_cursor_visible()) {
            _draw_char(column, CURSOR_CHARACTER, CURSOR_COLOR);
        } else {
            _draw_char(column, IDLE_CHARACTER, IDLE_COLOR);
        }
    }
    Int closing_column = FIELD_START_COLUMN + MAX_LENGTH + 1;
    _draw_char(closing_column, "<"_s, COLOR_LIGHT_RED);
    _draw_char(closing_column + 1, "<"_s, COLOR_LIGHT_RED);
    _draw_char(closing_column + 2, "<"_s, COLOR_LIGHT_RED);
}

void CharacterNameFieldView::_draw_char(Int column, String character, Color color) {
    Vector2i glyph_size = _font->get_glyph_size();
    Int codepoint = character.unicode_at(0);
    Vector2i atlas_position = _font->get_glyph_atlas_position(codepoint);
    Rect2 dest_rect = Rect2(Vector2(double(column * glyph_size.x), 0.0), Vector2(glyph_size));
    Rect2 source_rect = Rect2(Vector2(atlas_position), Vector2(glyph_size));
    draw_texture_rect_region(_font->texture, dest_rect, source_rect, color);
}

static const ClassBinder<CharacterNameFieldView> binder_CharacterNameFieldView(
    "CharacterNameFieldView", "res://scripts/character/character_name_field_view.gd", [](ClassInfo& c) {
        c.constant("COLOR_YELLOW", [] { return Variant(CharacterNameFieldView::COLOR_YELLOW); });
        c.constant("COLOR_LIGHT_RED", [] { return Variant(CharacterNameFieldView::COLOR_LIGHT_RED); });
        c.property(
            "typed_text", [](Object* o) { return Variant(static_cast<CharacterNameFieldView*>(o)->typed_text); },
            [](Object* o, const Variant& v) { static_cast<CharacterNameFieldView*>(o)->set_typed_text(v.to<String>()); });
        c.property(
            "input_active", [](Object* o) { return Variant(static_cast<CharacterNameFieldView*>(o)->input_active); },
            [](Object* o, const Variant& v) { static_cast<CharacterNameFieldView*>(o)->set_input_active(v.to<bool>()); });
    });

}  // namespace ddd
