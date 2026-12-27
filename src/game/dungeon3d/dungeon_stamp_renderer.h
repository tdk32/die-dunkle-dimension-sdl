// Uebersetzt aus scripts/dungeon3d/dungeon_stamp_renderer.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class DddBitmapFont;
class DungeonLevelData;

// Originalgetreuer 2D-Stempel-Renderer fuer die Ego-3D-Dungeon-Korridor-
// ansicht -- ersetzt die vorherige 3D-Perspektivkamera-Darstellung
// vollstaendig (Nutzerentscheidung, siehe
// docs/kroloc_castle_stamp_renderer_analysis.md fuer den vollstaendigen
// Befund per Live-VICE-Disassemblierung von SYS49650).
//
// Das Original ist KEIN 3D-Projektionssystem: es stempelt abhaengig von
// einer 15-Byte-Sichtmaske ($0341-$034F) feste Zeichen-/Farbrechtecke an
// feste Positionen in einem 22x22-Zeichen-Sichtfenster. Diese Klasse
// bildet das 1:1 nach: Sichtmaske berechnen (siehe compute_sight_mask(),
// exakte BASIC-Strahlformeln Zeile 308/310/320) -> Stempeltabelle
// anwenden (siehe render_viewport(), data/dungeon3d/wall_stamp_table.json).
class DungeonStampRenderer : public RefCounted {
    DDD_CLASS(DungeonStampRenderer, RefCounted)
public:
    inline static const String STAMP_TABLE_PATH = "res://data/dungeon3d/wall_stamp_table.json"_s;
    inline static const String GLYPH_ATLAS_PATH = "res://assets/dungeon3d/wall_glyphs.png"_s;
    inline static const String GLYPH_MANIFEST_PATH = "res://assets/dungeon3d/wall_glyphs.json"_s;
    // **Die vier Zustaende der Torbogen-Ueberlagerung** (Abweichung Nr. 300,
    // am 2026-09-12 in beiden Dungeons gemessen). Bis dahin war es ein
    // `bool` -- und der konnte zwei der vier Faelle nicht darstellen.
    //
    // | Zustand | Original | Bild |
    // |---|---|---|
    // | `ARCH_NONE` | vor dem SUCHEN, oder ohne Licht | keine Ueberlagerung |
    // | `ARCH_CLOSED` | `twnm`/`twnp` Z. 6200-6206 | Bogen mit gefuellter Mitte und drei Zierzeichen |
    // | `ARCH_KEYHOLE` | `twnm` Z. 6220 (MAG. RUESTUNG) | wie CLOSED, plus `$A3` unter dem Schluesselloch |
    // | `ARCH_OPENED` | `twnp` Z. 6210 (MAG. RUESTUNG) | Rahmen und obere Kante bleiben, Mitte LEER, keine Zierzeichen |
    //
    // Der schmale Geheimgang-Bogen (Code 2, Z. 6100) kennt nur NONE und
    // CLOSED -- er hat in keinem Treiber eine Ruestungsreaktion.
    static constexpr Int ARCH_NONE = 0;
    static constexpr Int ARCH_CLOSED = 1;
    static constexpr Int ARCH_KEYHOLE = 2;
    static constexpr Int ARCH_OPENED = 3;
    static constexpr Int GLYPH_SIZE = 8;
    static constexpr Int SPACE_CHAR = 0x20;
    // Original-Verarbeitungsreihenfolge (weit -> nah, siehe Analysedokument
    // Abschnitt 5) -- JSON-Schluesselreihenfolge wird beim Laden uebernommen,
    // dieses Array ist nur die dokumentierte Absicherung/Fallback-Reihenfolge.
    static const TypedArray<String>& MASK_ORDER();
    // FRONT-Masken zeichnen bei Wand (Original BEQ-Sprungrichtung, z.B. $C242
    // "LDA $0345 / BEQ" -- ueberspringt den $4E-Stempel bei offen), LINKS/
    // RECHTS-Masken zeichnen bei offenem Durchgang (Original BNE, z.B. $C208
    // "LDA $034A / BNE" -- ueberspringt bei Wand). Zweifach per direkter
    // Live-Disassemblierung von $C1F2 verifiziert (siehe Analysedokument
    // Abschnitt 3). WICHTIG: diese 15 Masken-Bloecke sind nur ein Overlay --
    // der durchgehende Wandkeil, der eine komplett vermauerte Seite optisch
    // "solide" aussehen laesst, kommt aus einer zusaetzlichen, UNBEDINGTEN
    // Basiszeichnung (siehe _draw_base_wedge(), Original-Subroutinen $C114/
    // $C122), die unabhaengig von jeder Maske immer laeuft.
    static const TypedArray<String>& FRONT_MASK_KEYS();
    // Original zeichnet den 15-Masken-Overlay in absoluten Bildschirmspalten
    // $0429-$043E (Screen-Spalten 1-22), waehrend Screen-Spalte 0 (Zeichen
    // $23, siehe Analysedokument Abschnitt 3a) eine feste, maskenunabhaengige
    // Randdekoration AUSSERHALB des 22 Zeichen breiten Sichtfensters ist.
    // Die Stempeltabelle (wall_stamp_table.json) verwendet noch die
    // Original-Screen-Spalten 1-22 unveraendert -- dieser Versatz gleicht
    // das beim Zeichnen auf das 0-basierte 22-breite Sichtfenster aus.
    static constexpr Int SCREEN_COL_TO_TEXTURE_OFFSET = -1;
    // Farbe des Mittelbands im Tuerbogen (siehe _draw_locked_overlay_ring1()).
    // Sie steht NICHT fest: `twnm` Z. 6202 setzt dort `{9E}` (gelb, Index 7),
    // `twnp` Z. 6202 `{95}` (braun, Index 9) -- passend zur "SCHWEREN
    // HOLZTUER" der Burg Kroloc. Der Aufrufer reicht den Index durch
    // (DungeonMapData.locked_arch_color_index), aufgeloest wird er ueber
    // C64Palette.
    //
    // KORRIGIERT 2026-08-20 (Nr. 104): hier stand ein fest verdrahteter
    // Colodore-Gelbwert (237/241/113). Das Projekt hat sich mit Nr. 65 auf
    // das **dschwen**-Profil festgelegt -- dieselbe Tabelle, aus der die
    // Glyphen dieses Atlas extrahiert wurden. Der Bogen leuchtete also in
    // einem Gelb, das keine andere Flaeche des Bildschirms benutzt.
    static constexpr Int DEFAULT_LOCKED_ARCH_COLOR_INDEX = 7;
    static const TypedArray<String>& _LEFT_KEYS();
    static const TypedArray<String>& _RIGHT_KEYS();
    // Original (docs/original_3d_dungeon_map_format.md Abschnitt 6, BASIC
    // Zeile 300-302 in ddd.twnm.prg): bei erschoepftem Lichtvorrat (`F=0`)
    // wird SYS49650 mit umgeleiteten Zeropage-Zeigern aufgerufen (POKE49666,76
    // vor / POKE49666,32 nach dem Aufruf), sodass der Renderer nur Leerraum
    // erzeugt -- direkt danach druckt das BASIC-Programm selbst
    // "ES IST DUNKEL!" (nach 5 Cursor-rechts-Schritten) in das ansonsten
    // schwarze Sichtfenster. Bewegung bleibt moeglich, nur die Wanddarstellung
    // entfaellt (siehe DungeonLightService/dungeon_3d_controller.gd
    // _apply_darkness() -- Meldung erscheint NUR hier, nicht mehr zusaetzlich
    // im rechten Meldungsbereich, siehe Korrekturauftrag).
    // **Live gemessen am 2026-09-11** (Abweichung Nr. 298). Die volle Zeile
    // lautet:
    //
    // `302 …:PRINTLEFT$(D$,12)"{1D}{1D}{1D}{1D}{1D}{97}ES IST DUNKEL!"`
    //
    // `LEFT$(D$,12)` ist Home plus elf Cursor-runter, also **Bildschirmzeile
    // 11** = Sichtfensterzeile 10; danach **fuenf** Cursor-rechts, also
    // **Bildschirmspalte 5**. Im Bildschirmspeicher des laufenden `twnp`
    // steht das `E` genau dort.
    //
    // **Die Zeile war richtig geraten** ("vertikal zentriert angenommen"),
    // **die Spalte nicht**: hier stand 6 statt 5, obwohl der Absatz darueber
    // "nach 5 Cursor-rechts-Schritten" sagt. Die Meldung stand also eine
    // Spalte zu weit rechts.
    //
    // Farbe dunkelgrau ($0B, dieselbe Farbe wie die Basiskeil-Vorfuellung,
    // siehe _draw_base_wedge()) nach Nutzerhinweis ("in Dunkelgrau oder so").
    // Das `{97}` der Originalzeile ist Farbindex 11 ($0B) -- passt.
    static const String& DARK_MESSAGE();
    static constexpr Int DARK_MESSAGE_ROW = 10;
    static constexpr Int DARK_MESSAGE_SCREEN_COLUMN = 5;
    // ----- Der Weg nach draussen (twnm/twnp Z. 950-970, Nr. 375) -----

    // `POKE833,1:POKE838,1:POKE843,1:SYS49650:GOSUB6100` zeichnet die nahe
    // Wand mit offenem Durchgang, auch ohne Licht. Danach fuellt
    // `FORI=1TO9:PRINTLEFT$(D$,9+I)SPC(10)"{C9}{C9}{C9}{C9}"` ihn von oben nach
    // unten: sieben Zeilen Himmel (`{9F}`), zwei Zeilen Boden (`{95}` ab I=7).
    static constexpr Int EXIT_LIGHT_ROWS = 9;
    static constexpr Int EXIT_SKY_ROWS = 7;
    static constexpr Int EXIT_FIRST_ROW = 8;
    static constexpr Int EXIT_FIRST_SCREEN_COLUMN = 10;
    static constexpr Int EXIT_COLUMNS = 4;
    static constexpr Int EXIT_FILL_CHAR = 0x49;
    static constexpr Int EXIT_SKY_COLOR_CODE = 0x9F;
    static constexpr Int EXIT_GROUND_COLOR_CODE = 0x95;
    // ----- Splitter-Szene der Schatzhoehle (twnm Z. 5524-5552, Nr. 241.5) -----
    // Die drei Bilder der Glasfloeten-Szene liegen NICHT in der Stempeltabelle:
    // das Original druckt sie mit gewoehnlichen `PRINT`-Zeilen ueber den
    // fertigen Dungeonblick, waehrend die Sichtmaske unveraendert bleibt. Sie
    // werden deshalb als eigene, weitgehend durchsichtige Ueberlagerung
    // erzeugt (FORMAT_RGBA8) und vom Dungeon3DView ueber `_stamp_view` gelegt
    // -- genau wie die Kampfmonstergrafik, die im Original ebenfalls ueber den
    // Blick geschrieben wird.
    //
    // **Die Geometrie steht in den PRINT-Zeilen selbst.** `D$` (Z. 20) ist
    // `{13}` plus 24x `{11}`, also HOME gefolgt von Cursor-ab: `LEFT$(D$,N)`
    // setzt den Cursor damit auf die absolute Bildschirmzeile **N-1**, und
    // `SPC(11)` auf die absolute Bildschirmspalte 11. Das Sichtfenster beginnt
    // bei Bildschirmzeile 1 / Spalte 1 (siehe SCREEN_COL_TO_TEXTURE_OFFSET und
    // Dungeon3DView.MONSTER_CELL_ROW), eine Fensterzeile `row` ist also die
    // absolute Bildschirmzeile `row + 1`; die Spalten zaehlt
    // `_draw_char_screen_col()` ohnehin schon absolut.
    //
    // Belegt an zwei unabhaengigen Stellen desselben Treibers: die
    // Leiteransicht Z. 385 setzt `{13}{11}` (Bildschirmzeile 1) plus fuenf
    // `{1D}` (Spalte 5) und trifft damit `_draw_ladder_overlay_ring0_up()`
    // Zelle (row 0, screen_col 5); die Monstergrafik schreibt ab `$0610`
    // (Bildschirmzeile 13) und sitzt im Fenster auf row 12.

    // `SPC(11)` in Z. 5524/5540/5552 -- alle drei Bilder stehen in denselben
    // zwei Spalten, die Grafik ist 2x2 Zeichen gross.
    static constexpr Int SHARD_SCREEN_COLUMN = 11;
    static constexpr Int SHARD_CELL_SIZE = 2;
    // `FORI=3TO13` (Z. 5540): der Splitter steht in den Bildschirmzeilen `I`
    // und `I+1`, seine Oberkante wandert also von Bildschirmzeile 3 auf 13 --
    // im Fenster von row 2 auf row 12. Elf Schritte.
    static constexpr Int SHARD_FIRST_TOP_ROW = 2;
    static constexpr Int SHARD_LAST_TOP_ROW = 12;
    static constexpr Int SHARD_DESCENT_STEPS = SHARD_LAST_TOP_ROW - SHARD_FIRST_TOP_ROW + 1;
    // `IFI>7THEN...` (Z. 5540): erst ab `I=8` wird in der freigeraeumten Zeile
    // darueber der Wandhintergrund wiederhergestellt, davor bleibt sie leer.
    // Die geraeumte Zeile ist die Bildschirmzeile `I-1`, im Fenster also
    // `row = I-2`; aus `I>7` wird damit `row >= 6`.
    static constexpr Int SHARD_WALL_FIRST_RESTORED_ROW = 6;
    // Z. 5542 `{9F}{12}&'` / `()` -- der fallende Splitter, Bildschirmcodes
    // `0xA6`-`0xA9` (PETSCII `&'()` plus `0x80` aus dem `{12}` = RVS ON), im
    // Atlas cyan.
    static const TypedArray<Int>& SHARD_FALLING_CODES();
    // Z. 5524 `{05}{12}*+` / `,-` -- das Erscheinungsbild, Bildschirmcodes
    // `0xAA`-`0xAD`, im Atlas weiss.
    static const TypedArray<Int>& SHARD_REVEAL_CODES();

    static Dictionary& _stamp_table_cache();
    static Ref<Image>& _glyph_atlas_cache();
    static Dictionary& _glyph_column_by_char();
    static Dictionary& _glyph_color_by_char();
    static Color& _wall_color();
    // Zeichencode-Raster der zuletzt per render_viewport() erzeugten Ansicht
    // (22x22, Screen-Spalten 1-22 wie im Original, 0 = Leerraum) -- fuer
    // direkten, zeichengenauen Abgleich gegen echte VICE-Bildschirm-RAM-Bytes
    // in Tests/Debugging (siehe tests/test_dungeon_stamp_renderer.gd).
    static Array& _last_char_grid();
    static Ref<DddBitmapFont>& _dark_message_font();

    static Array get_last_char_grid();
    static void _ensure_loaded();
    static Dictionary compute_sight_mask(Ref<DungeonLevelData> level, Int row, Int col, Int facing);
    static String _left_key(Int ring);
    static String _right_key(Int ring);
    static Ref<ImageTexture> render_viewport(
        Dictionary mask, bool is_lit, Dictionary ladder_tiles = Dictionary(), Int locked_arch_color_index = DEFAULT_LOCKED_ARCH_COLOR_INDEX,
        Int arch_state = ARCH_NONE);
    static void _draw_dark_message(Ref<Image> image);
    static void _draw_ladder_overlay_ring0_up(Ref<Image> image);
    static void _draw_ladder_overlay_ring0_down(Ref<Image> image);
    static void _draw_ladder_overlay_ring1_up(Ref<Image> image);
    static void _draw_ladder_overlay_ring1_down(Ref<Image> image);
    static void _draw_ladder_overlay_ring2_up(Ref<Image> image);
    static void _draw_ladder_overlay_ring2_down(Ref<Image> image);
    static void _draw_ladder_overlay_ring3_up(Ref<Image> image);
    static void _draw_ladder_overlay_ring3_down(Ref<Image> image);
    static void _draw_ladder_overlay_ring4_up(Ref<Image> image);
    static void _draw_ladder_overlay_ring4_down(Ref<Image> image);
    static void _draw_ladder_overlay_ring5_up(Ref<Image> image);
    static void _draw_ladder_overlay_ring5_down(Ref<Image> image);
    static void _draw_door_overlay_ring1(Ref<Image> image);
    static void _draw_locked_overlay_ring1(Ref<Image> image, Color arch_color, Int arch_state = ARCH_CLOSED);
    static Color _locked_gray_color(Int char_code);
    static void _draw_base_wedge(Ref<Image> image);
    static void _draw_char_screen_col(Ref<Image> image, Int row, Int screen_col, Int char_code, Variant color_override = Variant());
    static void _apply_op(Ref<Image> image, Dictionary op);
    static void _draw_char(Ref<Image> image, Int row, Int col, Int char_code, Variant color_override = Variant());
    static Ref<ImageTexture> render_special_room_view();
    static Ref<ImageTexture> render_exit_view(Int light_rows);
    static TypedArray<Int> shard_wall_codes(Int row);
    static Ref<Image> _create_shard_overlay_image();
    static void _draw_shard_block(Ref<Image> image, Int top_row, TypedArray<Int> codes);
    static Ref<ImageTexture> render_shard_reveal_overlay();
    static Ref<ImageTexture> render_shard_descent_overlay(Int step);
    static Ref<ImageTexture> render_shard_taken_overlay();
    static Ref<ImageTexture> render_shard_ceiling_overlay();
};

}  // namespace ddd
