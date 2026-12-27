// Uebersetzt aus scripts/dungeon3d/dungeon_geometry_builder.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class DungeonLevelData;

class DungeonGeometryBuilder : public RefCounted {
    DDD_CLASS(DungeonGeometryBuilder, RefCounted)
public:
    // Erzeugt datengetrieben die 3D-Geometrie einer kompletten Dungeon-Ebene.
    // Fuer jede begehbare Zelle (Tile 0/3/4) entstehen Boden-/Deckenflaechen;
    // fuer jede der 4 Nachbarzellen entscheidet deren Tile-Code, ob dort eine
    // Wandflaeche entsteht (siehe DungeonCellData.blocks_line_of_sight()).
    // KEINE erfundenen Dekorationen/Props -- nur Boden/Decke/Wand-Quads.
    //
    // Wand-/Tuer-/Sonderzellen (Tile 1/2/5) werden fuer die Geometrie
    // einheitlich als "blockierend" behandelt (entspricht der Original-
    // Sichtmaske, die ebenfalls nicht zwischen Wand/Geheimtuer/Sondertuer
    // unterscheidet, siehe docs/original_3d_dungeon_map_format.md Abschnitt
    // 2/3). Tuer und Sonderzelle bekommen dennoch ein eigenes Material (wie im
    // Original eigene Glyphenbereiche $51-$54/$55-$58) -- keine
    // Geheimnisverletzung, da auch das Original sie sichtbar unterschiedlich
    // zeichnet, nur die begehbare Durchlaessigkeit ist verborgen.
    //
    // Pixeltexturen: Original-Zeichensatzglyphen aus `ddd.chrm.prg`
    // (`assets/dungeon3d/wall_glyphs.png`, siehe
    // tools/extract_dungeon_wall_glyphs.py), byte-genau per VICE-
    // Disassemblierung der Original-Renderroutine `SYS49650` identifiziert
    // (Live-Sitzung: Schatzhoehle, Gewoelbe 1, direkter Wandvergleich).
    // TEXTURE_FILTER_NEAREST, SHADING_MODE_UNSHADED (keine dynamischen
    // Schatten/PBR/Normalmaps, Auftragsvorgabe).
    //
    // Original-Befund (Disassembly $C1F2 ff.): der Renderer ist KEIN
    // 3D-Projektions-System, sondern stempelt je nach 15-Bit-Sichtmaske
    // ($0340-$034F) feste Zeichenrechtecke mit einer EINZIGEN, tiefen-
    // unabhaengigen Wandfarbe (VIC-II $0C "grey") an feste Bildschirm-
    // positionen. Boden/Decke werden nie beschrieben (siehe
    // _floor_material()/_ceiling_material() unten). Diese Portierung
    // uebernimmt die echten Glyphenformen UND die echte Wandfarbe, bildet
    // aber bewusst NICHT das 2D-Stempelsystem 1:1 nach (unvereinbar mit der
    // hier gewaehlten echten 3D-Quad-Geometrie) -- die Glyphen werden
    // stattdessen als gekachelte Wandtextur verwendet.
    static constexpr double CELL_SIZE = 2.0;
    static constexpr double CELL_HEIGHT = 2.0;
    static constexpr double EYE_HEIGHT = 1.0;
    inline static const String WALL_GLYPH_ATLAS_PATH = "res://assets/dungeon3d/wall_glyphs.png"_s;
    static constexpr Int GLYPH_SIZE = 8;
    // Atlasspalten, siehe assets/dungeon3d/wall_glyphs.json. KORRIGIERT
    // (diese Sitzung, direkter VICE-Wandvergleich mit bewegtem Spieler,
    // siehe tmp/vice_check1_big.png/vice_kroloc_screen2_big.png): Spalte 0
    // (Zeichencode $4E) zeigt beim Kacheln exakt das im Original sichtbare
    // Ziegel-Laufverband-Muster (versetzte Ziegelreihen mit Fugenlinie,
    // Bitmuster #.###.##/........ /###.###./........ -- 2 Ziegelreihen je
    // 8px-Glyphe). Spalte 1 ($4F, "dichtes Steinmuster") war eine falsche
    // Ersteinschaetzung anhand des blossen Bitmusters ohne Live-Abgleich --
    // das Original zeigt dieses Muster an der getesteten Wand NICHT.
    static constexpr Int GLYPH_COLUMN_WALL_BRICK = 0;
    static constexpr Int GLYPH_COLUMN_DOOR_JAMB = 5;
    static constexpr Int GLYPH_COLUMN_FRAME_BORDER = 6;
    // Wie oft die 8x8-Glyphe je Wandflaeche gekachelt wird. Die Glyphe $4E
    // enthaelt bereits 2 Ziegelreihen je 8px (siehe Bitmuster-Kommentar bei
    // GLYPH_COLUMN_WALL_BRICK) -- 8 Kachelungen ergeben die im VICE-
    // Livescreenshot ausgezaehlten 16 sichtbaren Ziegelreihen
    // (tmp/vice_check1_big.png dieser Sitzung). Bei 16 Kachelungen (=32
    // Reihen) wirkte das Muster durch den versetzten Ziegelverband zu fein/
    // diagonal-verwoben statt als klar getrennte horizontale Reihen wie im
    // Original (Nutzerkorrektur).
    static constexpr Int WALL_TILE_REPEAT = 8;
    // VIC-II Farbe $0C ("grey") -- einzige im Disassembly
    // beobachtete Wandfarbe, siehe Moduldokumentation oben.
    static const Color& WALL_INK_COLOR();
    static constexpr Color WALL_PAPER_COLOR = Color(0.0, 0.0, 0.0);
    static const TypedArray<Int>& _DIRECTIONS();

    static Ref<Node3D> build_level_geometry(Ref<DungeonLevelData> level);
    static void _add_floor_quad(Ref<SurfaceTool> st, Vector3 center);
    static void _add_ceiling_quad(Ref<SurfaceTool> st, Vector3 center);
    static void _add_wall_quad(Ref<SurfaceTool> st, Vector3 center, Int facing);
    static void _add_quad(Ref<SurfaceTool> st, Vector3 p0, Vector3 p1, Vector3 p2, Vector3 p3, Vector3 normal);
    static void _append_mesh_instance(
        Ref<Node3D> root, Ref<SurfaceTool> st, String mesh_name, Int quad_count, Ref<StandardMaterial3D> material);
    static Ref<ImageTexture> _build_glyph_texture(Int atlas_column, Int tile_repeat, Color ink_color, Color paper_color);
    static Ref<ImageTexture> _build_flat_texture(Color color);
    static Ref<StandardMaterial3D> _build_material(Ref<ImageTexture> texture);
    static Ref<StandardMaterial3D> _floor_material();
    static Ref<StandardMaterial3D> _ceiling_material();
    static Ref<StandardMaterial3D> _wall_material();
    static Ref<StandardMaterial3D> _door_material();
    static Ref<StandardMaterial3D> _locked_material();
    static Ref<StandardMaterial3D> _ladder_material();
};

}  // namespace ddd
