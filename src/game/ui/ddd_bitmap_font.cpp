#include "game/ui/ddd_bitmap_font.h"

namespace ddd {

bool DddBitmapFont::load_from_files(String atlas_path, String json_path) {
    last_error = ""_s;
    if (!ResourceLoader::exists(atlas_path)) {
        last_error = "Font-Atlas fehlt: %s"_s % atlas_path;
        return false;
    }
    texture = cast<Texture2D>(load(atlas_path));
    if (texture == nullptr) {
        last_error = "Font-Atlas konnte nicht geladen werden: %s"_s % atlas_path;
        return false;
    }
    if (!FileAccess::file_exists(json_path)) {
        last_error = "Font-Metadaten fehlen: %s"_s % json_path;
        return false;
    }
    Ref<FileAccess> file = FileAccess::open(json_path, FileAccess::READ);
    if (file == nullptr) {
        last_error = "Font-Metadaten konnten nicht geoeffnet werden: %s"_s % json_path;
        return false;
    }
    String text = file->get_as_text();
    file->close();
    Ref<JSON> json = make<JSON>();
    if (json->parse(text) != OK) {
        last_error = "JSON-Fehler in %s, Zeile %d: %s"_s % array({json_path, json->get_error_line(), json->get_error_message()});
        return false;
    }
    Variant root = json->get_data();
    if (!is<Dictionary>(root)) {
        last_error = "Unerwartetes Font-Metadatenschema in %s."_s % json_path;
        return false;
    }
    glyph_width = to_int(invoke(root.to<Dictionary>().get("glyph_size"_s, Dictionary()), "get"_s, "width"_s, 0));
    glyph_height = to_int(invoke(root.to<Dictionary>().get("glyph_size"_s, Dictionary()), "get"_s, "height"_s, 0));
    columns = to_int(root.to<Dictionary>().get("columns"_s, 0));
    rows = to_int(root.to<Dictionary>().get("rows"_s, 0));
    first_codepoint = to_int(root.to<Dictionary>().get("first_codepoint"_s, 0x20));
    Variant glyphs = root.to<Dictionary>().get("glyphs"_s, Array());
    if (!is<Array>(glyphs)) {
        last_error = "Font-Metadaten enthalten keine Glyphenliste."_s;
        return false;
    }
    _atlas_position_by_codepoint.clear();
    for (Variant entry : each<Variant>(glyphs)) {
        if (!is<Dictionary>(entry)) {
            continue;
        }
        Int codepoint = to_int(entry.to<Dictionary>().get("codepoint"_s, -1));
        Variant position = entry.to<Dictionary>().get("atlas_position"_s, Dictionary());
        if (is<Dictionary>(position)) {
            _atlas_position_by_codepoint.set(
                codepoint, Vector2i(to_int(position.to<Dictionary>().get("x"_s, 0)), to_int(position.to<Dictionary>().get("y"_s, 0))));
        }
    }
    return glyph_width > 0 && glyph_height > 0 && !_atlas_position_by_codepoint.is_empty();
}

bool DddBitmapFont::has_codepoint(Int codepoint) {
    return _atlas_position_by_codepoint.has(codepoint);
}

// Liefert die Pixelposition der Glyphe im Atlas fuer den gegebenen
// Codepunkt, oder die Position des Fallback-Zeichens, falls unbekannt.
Vector2i DddBitmapFont::get_glyph_atlas_position(Int codepoint) {
    if (_atlas_position_by_codepoint.has(codepoint)) {
        return _atlas_position_by_codepoint[codepoint].to<Vector2i>();
    }
    return _atlas_position_by_codepoint.get(FALLBACK_CODEPOINT, Vector2i::ZERO).to<Vector2i>();
}

Vector2i DddBitmapFont::get_glyph_size() {
    return Vector2i(glyph_width, glyph_height);
}

static const ClassBinder<DddBitmapFont> binder_DddBitmapFont("DddBitmapFont", "res://scripts/ui/ddd_bitmap_font.gd", [](ClassInfo& c) {
    c.field("texture", &DddBitmapFont::texture);
    c.field("columns", &DddBitmapFont::columns);
    c.field("rows", &DddBitmapFont::rows);
    c.field("first_codepoint", &DddBitmapFont::first_codepoint);
});

}  // namespace ddd
