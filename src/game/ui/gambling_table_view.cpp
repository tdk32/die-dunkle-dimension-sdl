#include "game/ui/gambling_table_view.h"

#include "game/gambling/gambling_card_catalog.h"
#include "game/ui/c64_palette.h"

namespace ddd {

void GamblingTableView::_init() {
    mouse_filter = Control::MOUSE_FILTER_IGNORE;
}

// Raeumt den Tisch (Z. 4130: zehn Leerzeilen, danach beginnt die Runde).
void GamblingTableView::reset_table() {
    _cards.clear();
    _scrolled_rows = 0;
    queue_redraw();
}

// Legt eine Karte ab oder deckt eine liegende auf (Z. 5000-5020 gegen
// Z. 5040-5050). `index` ist der Platz im Faecher der jeweiligen Seite.
void GamblingTableView::place_card(Int side, Int index, Int value, Int pip_color, bool face_up) {
    for (Dictionary card : _cards) {
        if (to_int(card.get("side"_s, -1)) == side && to_int(card.get("index"_s, -1)) == index) {
            card.set("value"_s, value);
            card.set("pip_color"_s, pip_color);
            card.set("face_up"_s, face_up);
            queue_redraw();
            return;
        }
    }
    _cards.append(dict({{"side"_s, side}, {"index"_s, index}, {"value"_s, value}, {"pip_color"_s, pip_color}, {"face_up"_s, face_up}}));
    queue_redraw();
}

// Nur fuer Tests: die aktuell gezeichneten Karten.
TypedArray<Dictionary> GamblingTableView::drawn_cards() {
    return _cards.duplicate(true);
}

Int GamblingTableView::scrolled_rows() {
    return _scrolled_rows;
}

// An IngameScreen.message_log_scrolled haengen.
void GamblingTableView::_on_message_log_scrolled() {
    if (_cards.is_empty()) {
        return;
    }
    _scrolled_rows += 1;
    queue_redraw();
}

void GamblingTableView::_draw() {
    if (_cards.is_empty()) {
        return;
    }
    Int cell = GamblingCardCatalog::glyph_size();
    Ref<Texture2D> frame = GamblingCardCatalog::texture("frame"_s);
    if (frame == nullptr) {
        return;
    }
    for (Dictionary card : _cards) {
        _draw_card(card, cell);
    }
}

// Die Flaeche, die eine Karte VOLL ueberdeckt (Abweichung Nr. 385): auf dem
// C64 ersetzt jedes gedruckte Zeichen das alte samt Hintergrund, die Karte
// darunter scheint also nicht durch.
Rect2 GamblingTableView::opaque_area(Vector2 origin) {
    return Rect2(origin, GamblingCardCatalog::texture("frame"_s)->get_size());
}

// Die zwei Eckzellen, die ab der zweiten Karte ein Verbindungszeichen statt
// der eigenen linken Ecke tragen (Z. 5000/5010 `IFKTHENPRINT"{9D}..."`).
TypedArray<Rect2> GamblingTableView::join_areas(Vector2 origin, Int index, Int cell) {
    TypedArray<Rect2> areas;
    if (index > 0) {
        for (Vector2i offset : GamblingCardCatalog::cell_offsets("joins"_s)) {
            areas.append(Rect2(origin + Vector2(offset * cell), Vector2(double(cell), double(cell))));
        }
    }
    return areas;
}

void GamblingTableView::_draw_card(Dictionary card, Int cell) {
    Int side = to_int(card.get("side"_s, SIDE_PLAYER));
    Int index = to_int(card.get("index"_s, 0));
    Vector2 origin = _card_origin(side, index, cell);
    Color frame_color = GamblingCardCatalog::color("frame"_s);
    [&] {
        const Rect2 part1 = opaque_area(origin);
        const Color part2 = C64Palette::color(0);
        return draw_rect(part1, part2);
    }();
    draw_texture(GamblingCardCatalog::texture("frame"_s), origin, frame_color);
    TypedArray<Rect2> joins = join_areas(origin, index, cell);
    for (Int row = 0, row_end = joins.size(); row < row_end; ++row) {
        draw_rect(joins[row], C64Palette::color(0));
        draw_texture_rect_region(
            GamblingCardCatalog::texture("joins"_s), joins[row], Rect2(0.0, double(row * cell), double(cell), double(cell)), frame_color);
    }
    if (!truthy(card.get("face_up"_s, false))) {
        Vector2i fill_offset = GamblingCardCatalog::cell_offset("back_fill"_s);
        [&] {
            const Ref<Texture2D> part1 = GamblingCardCatalog::texture("back_fill"_s);
            const Vector2 part2 = origin + Vector2(double(fill_offset.x * cell), double(fill_offset.y * cell));
            const Color part3 = GamblingCardCatalog::color("back_fill"_s);
            return draw_texture(part1, part2, part3);
        }();
        return;
    }
    // Z. 5040/5050: zwei Ziffernzeilen und das Symbol dazwischen.
    Ref<Texture2D> digits = GamblingCardCatalog::texture("digits"_s);
    Int digit_row = maxi(to_int(card.get("value"_s, 1)) - 1, 0);
    Vector2 digits_size = Vector2(double(digits->get_width()), double(cell));
    for (Vector2i offset : GamblingCardCatalog::cell_offsets("digits"_s)) {
        draw_texture_rect_region(
            digits, Rect2(origin + Vector2(double(offset.x * cell), double(offset.y * cell)), digits_size),
            Rect2(0.0, double(digit_row * cell), double(digits->get_width()), double(cell)), GamblingCardCatalog::color("digits"_s));
    }
    Vector2i pip_offset = GamblingCardCatalog::cell_offset("pip"_s);
    [&] {
        const Ref<Texture2D> part1 = GamblingCardCatalog::texture("pip"_s);
        const Vector2 part2 = origin + Vector2(double(pip_offset.x * cell), double(pip_offset.y * cell));
        const Color part3 = GamblingCardCatalog::pip_color(to_int(card.get("pip_color"_s, 0)));
        return draw_texture(part1, part2, part3);
    }();
}

// Linke obere Ecke einer Karte im Meldungsbereich.
Vector2 GamblingTableView::_card_origin(Int side, Int index, Int cell) {
    bool is_player = side == SIDE_PLAYER;
    Int column = (is_player ? PLAYER_FIRST_COLUMN : DEALER_FIRST_COLUMN) + COLUMN_STEP * index;
    Int row = (is_player ? PLAYER_CARD_ROW : DEALER_CARD_ROW) + LOG_TOP_ROW - _scrolled_rows;
    return Vector2(double(column * cell), double(row * cell));
}

static const ClassBinder<GamblingTableView> binder_GamblingTableView(
    "GamblingTableView", "res://scripts/ui/gambling_table_view.gd", [](ClassInfo&) {

    });

}  // namespace ddd
