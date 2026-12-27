// Uebersetzt aus scripts/gambling/gambling_card_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Laedt die vorgerenderten Kartenteile des Kasinos von Mubrak
// (data/cities/gambling_cards.json, erzeugt von
// tools/extract_gambling_cards.py). Reine Ladeklasse ohne Zustand -- wie
// CityTabletCatalog.
//
// Die Bilder sind weisse Masken; welche C64-Farbe darueber gelegt wird,
// steht im Manifest und kommt aus C64Palette. So bleibt es bei einer
// einzigen Farbtabelle im Projekt.
class GamblingCardCatalog : public RefCounted {
    DDD_CLASS(GamblingCardCatalog, RefCounted)
public:
    inline static const String MANIFEST_PATH = "res://data/cities/gambling_cards.json"_s;

    static Dictionary& _manifest();
    static Dictionary& _textures();

    static Dictionary manifest(String path = MANIFEST_PATH);
    static void clear_cache();
    static Dictionary part(String name);
    static Ref<Texture2D> texture(String name);
    static Color color(String name);
    static Color pip_color(Int index);
    static Vector2i cell_offset(String name);
    static TypedArray<Vector2i> cell_offsets(String name);
    static Int glyph_size();
};

}  // namespace ddd
