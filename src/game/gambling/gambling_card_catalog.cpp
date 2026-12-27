#include "game/gambling/gambling_card_catalog.h"

#include "game/ui/c64_palette.h"

namespace ddd {

Dictionary& GamblingCardCatalog::_manifest() {
    static Dictionary value = Dictionary();
    return value;
}

Dictionary& GamblingCardCatalog::_textures() {
    static Dictionary value = Dictionary();
    return value;
}

Dictionary GamblingCardCatalog::manifest(String path) {
    if (!_manifest().is_empty()) {
        return _manifest();
    }
    if (!FileAccess::file_exists(path)) {
        push_error("GamblingCardCatalog: Manifest fehlt: %s"_s % path);
        return Dictionary();
    }
    String text = FileAccess::get_file_as_string(path);
    Variant parsed = JSON::parse_string(text);
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        push_error("GamblingCardCatalog: Manifest nicht lesbar: %s"_s % path);
        return Dictionary();
    }
    _manifest() = parsed.to<Dictionary>();
    return _manifest();
}

// Nur fuer Tests: erzwingt ein erneutes Laden.
void GamblingCardCatalog::clear_cache() {
    _manifest() = Dictionary();
    _textures() = Dictionary();
}

Dictionary GamblingCardCatalog::part(String name) {
    Dictionary parts = manifest().get("parts"_s, Dictionary()).to<Dictionary>();
    Variant entry = parts.get(name, Dictionary());
    return typeof_(entry) == TYPE_DICTIONARY ? entry.to<Dictionary>() : Dictionary();
}

Ref<Texture2D> GamblingCardCatalog::texture(String name) {
    if (_textures().has(name)) {
        return _textures()[name].to<Texture2D>();
    }
    String path = to_string(part(name).get("texture_path"_s, ""_s));
    if (path.is_empty()) {
        return nullptr;
    }
    Ref<Texture2D> loaded = cast<Texture2D>(load(path));
    _textures().set(name, loaded);
    return loaded;
}

// Die C64-Farbe eines Teils mit fester Farbe (Rahmen, Rueckseite, Ziffern).
Color GamblingCardCatalog::color(String name) {
    return C64Palette::color(to_int(part(name).get("color_index"_s, 1)));
}

// Z. 5040: die Farbe des Symbols, gewuerfelt je Karte. `index` ist der
// Platz im MID$-String (0..7), nicht die C64-Farbe.
Color GamblingCardCatalog::pip_color(Int index) {
    Array indices = part("pip"_s).get("color_indices"_s, Array()).to<Array>();
    if (index < 0 || index >= indices.size()) {
        return C64Palette::color(1);
    }
    return C64Palette::color(to_int(indices[index]));
}

// Zellversatz eines Teils innerhalb der Karte.
Vector2i GamblingCardCatalog::cell_offset(String name) {
    Dictionary offset = part(name).get("cell_offset"_s, Dictionary()).to<Dictionary>();
    return Vector2i(to_int(offset.get("x"_s, 0)), to_int(offset.get("y"_s, 0)));
}

// Mehrfache Zellversaetze (Ziffernzeilen, Verbindungszeichen).
TypedArray<Vector2i> GamblingCardCatalog::cell_offsets(String name) {
    TypedArray<Vector2i> result;
    for (Variant entry : each<Variant>(part(name).get("cell_offsets"_s, Array()))) {
        Dictionary offset = entry.to<Dictionary>();
        result.append(Vector2i(to_int(offset.get("x"_s, 0)), to_int(offset.get("y"_s, 0))));
    }
    return result;
}

Int GamblingCardCatalog::glyph_size() {
    return to_int(manifest().get("glyph_size"_s, 8));
}

static const ClassBinder<GamblingCardCatalog> binder_GamblingCardCatalog(
    "GamblingCardCatalog", "res://scripts/gambling/gambling_card_catalog.gd", [](ClassInfo& c) {
        c.method("manifest", &GamblingCardCatalog::manifest, [] { return array({GamblingCardCatalog::MANIFEST_PATH}); });
        c.method("part", &GamblingCardCatalog::part);
        c.method("texture", &GamblingCardCatalog::texture);
        c.method("color", &GamblingCardCatalog::color);
        c.method("pip_color", &GamblingCardCatalog::pip_color);
        c.method("cell_offset", &GamblingCardCatalog::cell_offset);
        c.method("cell_offsets", &GamblingCardCatalog::cell_offsets);
        c.method("glyph_size", &GamblingCardCatalog::glyph_size);
    });

}  // namespace ddd
