// Uebersetzt aus scripts/ui/ddd_bitmap_font.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Laedt den originalgetreuen Ingame-Bitmapfont (siehe
// docs/ingame_font_analysis.md und tools/extract_ingame_font.py). Reine
// Datenklasse: Atlastextur + Codepunkt-zu-Atlasposition-Mapping, keine
// Zeichenlogik (siehe DddBitmapLabel fuer die Darstellung).
class DddBitmapFont : public RefCounted {
    DDD_CLASS(DddBitmapFont, RefCounted)
public:
    inline static const String DEFAULT_ATLAS_PATH = "res://assets/ui/font/ddd_ingame_font.png"_s;
    inline static const String DEFAULT_JSON_PATH = "res://assets/ui/font/ddd_ingame_font.json"_s;
    // Fallback-Codepunkt fuer nicht im Font enthaltene Zeichen. `?` (0x3F) ist
    // im Font vorhanden und dient als sicherer, klar sichtbarer Platzhalter.
    static constexpr Int FALLBACK_CODEPOINT = 0x3F;

    Ref<Texture2D> texture;
    Int glyph_width = 0;
    Int glyph_height = 0;
    Int columns = 0;
    Int rows = 0;
    Int first_codepoint = 0;
    String last_error;
    Dictionary _atlas_position_by_codepoint;

    bool load_from_files(String atlas_path = DEFAULT_ATLAS_PATH, String json_path = DEFAULT_JSON_PATH);
    bool has_codepoint(Int codepoint);
    Vector2i get_glyph_atlas_position(Int codepoint);
    Vector2i get_glyph_size();
};

}  // namespace ddd
