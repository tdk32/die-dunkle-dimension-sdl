// Uebersetzt aus scripts/vision/viewport_shadow_table.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Laedt data/vision/viewport_shadow_table.json -- die 112 (Quelle -> Ziel)-
// Paare, mit denen das Original entscheidet, welche Felder des 11x11-Sicht-
// fensters ueberhaupt gezeichnet werden. Reine Ladeklasse ohne Zustand
// (Projektmuster, siehe CityTabletCatalog/HerbalistCatalog).
//
// Die Datei wird von tools/extract_viewport_shadow_table.py aus
// ddd.code.prg ($C720/$C790) erzeugt, die Regel selbst steht in der
// Maschinenroutine $1182 (SYS4482). Siehe docs/line_of_sight_analysis.md.
//
// **Die Reihenfolge der Eintraege ist fachlich bedeutsam** und darf nicht
// umsortiert werden: die Paare laufen in vier konzentrischen Ringen von
// innen nach aussen, und weil ein bereits geschwaerztes Feld selbst wieder
// sichtbehindernd ist, kaskadiert der Schatten dadurch nach aussen. Eine
// andere Reihenfolge ergibt ein anderes Bild.
class ViewportShadowTable : public RefCounted {
    DDD_CLASS(ViewportShadowTable, RefCounted)
public:
    inline static const String DATA_FILE_PATH = "res://data/vision/viewport_shadow_table.json"_s;
    // Fallback-Werte, falls die Datendatei fehlt -- bewusst identisch zu den im
    // Original gemessenen Konstanten, damit ein Ladefehler nicht stillschweigend
    // eine andere Regel etabliert.
    static constexpr Int VIEWPORT_SIZE = 11;
    static constexpr Int CENTER_INDEX = 60;
    static constexpr Int SHADOW_TILE_VALUE = 20;
    static const TypedArray<Int>& BLOCKING_TILE_VALUES();

    static Dictionary load_data(String data_file_path = DATA_FILE_PATH);
    static PackedInt32Array build_pairs(String data_file_path = DATA_FILE_PATH);
    static TypedArray<Int> build_blocking_values(String data_file_path = DATA_FILE_PATH);
};

}  // namespace ddd
