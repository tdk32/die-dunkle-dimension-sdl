#include "game/ui/ddd_map_name_banner.h"

#include "game/ui/c64_palette.h"
#include "game/ui/ddd_bitmap_font.h"

namespace ddd {

DddMapNameBanner::DddMapNameBanner() {
    border_color = C64Palette::COLORS()[BORDER_COLOR_INDEX];
}

void DddMapNameBanner::set_endcap_left_column(Int value) {
    endcap_left_column = value;
    queue_redraw();
}

void DddMapNameBanner::set_text_field_columns(Int value) {
    text_field_columns = value;
    queue_redraw();
}

void DddMapNameBanner::set_text(String value) {
    text = value;
    queue_redraw();
}

void DddMapNameBanner::set_border_color(Color value) {
    border_color = value;
    queue_redraw();
}

void DddMapNameBanner::_ready() {
    _ensure_loaded();
    queue_redraw();
}

void DddMapNameBanner::_ensure_loaded() {
    if (_atlas_texture == nullptr && ResourceLoader::exists(BORDER_ATLAS_PATH)) {
        _atlas_texture = cast<Texture2D>(load(BORDER_ATLAS_PATH));
    }
    if (_endcap_regions.is_empty() && FileAccess::file_exists(BORDER_JSON_PATH)) {
        Ref<FileAccess> file = FileAccess::open(BORDER_JSON_PATH, FileAccess::READ);
        Ref<JSON> json = make<JSON>();
        if (json->parse(file->get_as_text()) == OK) {
            Dictionary root = json->get_data().to<Dictionary>();
            Dictionary extra_tiles = root.get("extra_tiles"_s, Dictionary()).to<Dictionary>();
            for (Variant tile_name : extra_tiles.keys()) {
                Dictionary region = invoke(extra_tiles[tile_name], "get"_s, "region"_s, Dictionary()).to<Dictionary>();
                _endcap_regions.set(
                    tile_name, Rect2(
                                   double(to_int(region.get("x"_s, 0))), double(to_int(region.get("y"_s, 0))),
                                   double(to_int(region.get("width"_s, 0))), double(to_int(region.get("height"_s, 0)))));
            }
        }
        file->close();
    }
    if (_font == nullptr) {
        _font = make<DddBitmapFont>();
        _font->load_from_files();
    }
}

void DddMapNameBanner::_draw() {
    if (text.is_empty()) {
        return;
    }
    _ensure_loaded();
    if (_atlas_texture == nullptr || _font == nullptr || _font->texture == nullptr) {
        return;
    }
    Rect2 left_region = _endcap_regions.get("banner_endcap_left"_s, Rect2()).to<Rect2>();
    Rect2 right_region = _endcap_regions.get("banner_endcap_right"_s, Rect2()).to<Rect2>();
    Int left_x = endcap_left_column * CHAR_SIZE;
    Int right_x = (endcap_left_column + 1 + text_field_columns) * CHAR_SIZE;
    // Original-Hardware-Textmodus: jede Zeichenzelle ist UNDURCHSICHTIG,
    // auch ein Leerzeichen loescht die darunterliegende Zelle vollstaendig
    // (siehe DungeonStampRenderer._draw_char()-Klassendoku fuer denselben
    // Grundsatz). Ohne diese Vorab-Loeschung schien die durchgehende
    // MapBorder-Kantenlinie durch die transparenten Bereiche der Endkappen-
    // und Leerzeichen-Glyphen weiter hindurch (Korrekturauftrag). Deckt den
    // kompletten Bannerbereich (beide Endkappen + Textfeld) auf einmal ab,
    // bevor irgendein Glyph gezeichnet wird.
    draw_rect(Rect2(double(left_x), 0.0, double(right_x + CHAR_SIZE - left_x), double(CHAR_SIZE)), Color::BLACK);
    draw_texture_rect_region(_atlas_texture, Rect2(double(left_x), 0.0, double(CHAR_SIZE), double(CHAR_SIZE)), left_region, border_color);
    draw_texture_rect_region(_atlas_texture, Rect2(double(right_x), 0.0, double(CHAR_SIZE), double(CHAR_SIZE)), right_region, border_color);
    String padded = _center_in_field(text.to_upper(), text_field_columns);
    Vector2i glyph_size = _font->get_glyph_size();
    Int text_origin_x = left_x + CHAR_SIZE;
    for (Int char_index = 0, char_index_end = padded.length(); char_index < char_index_end; ++char_index) {
        Int codepoint = padded.unicode_at(char_index);
        if (codepoint == 32) {
            continue;
        }
        Vector2i atlas_position = _font->get_glyph_atlas_position(codepoint);
        Vector2 dest_position = Vector2(double(text_origin_x + char_index * glyph_size.x), 0.0);
        Rect2 dest_rect = Rect2(dest_position, Vector2(glyph_size));
        Rect2 source_rect = Rect2(Vector2(atlas_position), Vector2(glyph_size));
        draw_texture_rect_region(_font->texture, dest_rect, source_rect, TEXT_COLOR);
    }
}

// Zentriert `value` symmetrisch in einem Feld von `width` Zeichen
// (Leerzeichen-Padding); laengere Texte werden von rechts abgeschnitten,
// um das Textfeld nie zu sprengen (im Original nicht vorgesehen, aber als
// Sicherheitsnetz sinnvoll).
String DddMapNameBanner::_center_in_field(String value, Int width) {
    String clipped = value.length() <= width ? value : value.substr(0, width);
    Int total_padding = width - clipped.length();
    Int leading = total_padding / 2;
    Int trailing = total_padding - leading;
    return " "_s.repeat(leading) + clipped + " "_s.repeat(trailing);
}

static const ClassBinder<DddMapNameBanner> binder_DddMapNameBanner(
    "DddMapNameBanner", "res://scripts/ui/ddd_map_name_banner.gd", [](ClassInfo& c) {
        c.property(
            "endcap_left_column", [](Object* o) { return Variant(static_cast<DddMapNameBanner*>(o)->endcap_left_column); },
            [](Object* o, const Variant& v) { static_cast<DddMapNameBanner*>(o)->set_endcap_left_column(v.to<Int>()); });
        c.property(
            "text_field_columns", [](Object* o) { return Variant(static_cast<DddMapNameBanner*>(o)->text_field_columns); },
            [](Object* o, const Variant& v) { static_cast<DddMapNameBanner*>(o)->set_text_field_columns(v.to<Int>()); });
        c.property(
            "text", [](Object* o) { return Variant(static_cast<DddMapNameBanner*>(o)->text); },
            [](Object* o, const Variant& v) { static_cast<DddMapNameBanner*>(o)->set_text(v.to<String>()); });
        c.property(
            "border_color", [](Object* o) { return Variant(static_cast<DddMapNameBanner*>(o)->border_color); },
            [](Object* o, const Variant& v) { static_cast<DddMapNameBanner*>(o)->set_border_color(v.to<Color>()); });
    });

}  // namespace ddd
