#include "game/dungeon3d/dungeon_stamp_renderer.h"

#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_light_service.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/ui/c64_palette.h"
#include "game/ui/ddd_bitmap_font.h"

namespace ddd {

const TypedArray<String>& DungeonStampRenderer::MASK_ORDER() {
    static const TypedArray<String> value = array_of<String>(
        {"034A"_s, "034F"_s, "0345"_s, "0349"_s, "034E"_s, "034E_wall"_s, "0344"_s, "0348"_s, "034D"_s, "0343"_s, "0347"_s, "034C"_s,
         "0342"_s, "0346"_s, "034B"_s, "0341"_s});
    return value;
}

const TypedArray<String>& DungeonStampRenderer::FRONT_MASK_KEYS() {
    static const TypedArray<String> value = array_of<String>({"0341"_s, "0342"_s, "0343"_s, "0344"_s, "0345"_s});
    return value;
}

Dictionary& DungeonStampRenderer::_stamp_table_cache() {
    static Dictionary value = Dictionary();
    return value;
}

Ref<Image>& DungeonStampRenderer::_glyph_atlas_cache() {
    static Ref<Image> value = nullptr;
    return value;
}

Dictionary& DungeonStampRenderer::_glyph_column_by_char() {
    static Dictionary value = Dictionary();
    return value;
}

Dictionary& DungeonStampRenderer::_glyph_color_by_char() {
    static Dictionary value = Dictionary();
    return value;
}

Color& DungeonStampRenderer::_wall_color() {
    static Color value = C64Palette::COLORS()[12];
    return value;
}

Array& DungeonStampRenderer::_last_char_grid() {
    static Array value = Array();
    return value;
}

Array DungeonStampRenderer::get_last_char_grid() {
    return _last_char_grid();
}

void DungeonStampRenderer::_ensure_loaded() {
    if (_stamp_table_cache().is_empty()) {
        Ref<FileAccess> file = FileAccess::open(STAMP_TABLE_PATH, FileAccess::READ);
        if (file != nullptr) {
            Variant parsed = JSON::parse_string(file->get_as_text());
            file->close();
            if (is<Dictionary>(parsed) && parsed.to<Dictionary>().has("masks"_s)) {
                _stamp_table_cache() = parsed.to<Dictionary>()["masks"_s].to<Dictionary>();
            }
        }
    }
    if (_glyph_atlas_cache() == nullptr) {
        Ref<Texture2D> texture = cast<Texture2D>(load(GLYPH_ATLAS_PATH));
        if (texture != nullptr) {
            _glyph_atlas_cache() = texture->get_image();
        }
        Ref<FileAccess> manifest_file = FileAccess::open(GLYPH_MANIFEST_PATH, FileAccess::READ);
        if (manifest_file != nullptr) {
            Variant manifest = JSON::parse_string(manifest_file->get_as_text());
            manifest_file->close();
            if (is<Dictionary>(manifest)) {
                for (Variant entry : each<Variant>(manifest.to<Dictionary>().get("glyphs"_s, Array()))) {
                    Int char_code = to_int(entry["char_code"_s]);
                    _glyph_column_by_char().set(char_code, to_int(entry["atlas_column"_s]));
                    if (truthy(invoke(entry, "has"_s, "color_rgb"_s))) {
                        Array rgb = entry["color_rgb"_s].to<Array>();
                        _glyph_color_by_char().set(
                            char_code, Color(to_int(rgb[0]) / 255.0, to_int(rgb[1]) / 255.0, to_int(rgb[2]) / 255.0));
                    }
                }
            }
        }
    }
}

// Original Zeile 308/310/320 (siehe docs/original_3d_dungeon_map_format.md):
// FRONT-Strahl I Zellen voraus; LINKS-/RECHTS-Strahl (I-1) Zellen voraus
// plus ein Schritt seitlich. Liefert ein Dictionary Maskenschluessel
// ("0341".."034F") -> bool (true = Wand/Tuer/Sonderzelle an der Position).
Dictionary DungeonStampRenderer::compute_sight_mask(Ref<DungeonLevelData> level, Int row, Int col, Int facing) {
    Dictionary mask;
    if (level == nullptr) {
        return mask;
    }
    Int fwd_r = DungeonRuntimeState::row_offset(facing);
    Int fwd_c = DungeonRuntimeState::col_offset(facing);
    Int left_facing = DungeonRuntimeState::turn_left(facing);
    Int left_r = DungeonRuntimeState::row_offset(left_facing);
    Int left_c = DungeonRuntimeState::col_offset(left_facing);
    Int right_facing = DungeonRuntimeState::turn_right(facing);
    Int right_r = DungeonRuntimeState::row_offset(right_facing);
    Int right_c = DungeonRuntimeState::col_offset(right_facing);
    for (Int i = 1; i < 6; ++i) {
        Int front_tile = level->get_tile_code(row + fwd_r * i, col + fwd_c * i);
        mask.set("034%d"_s % i, DungeonCellData::blocks_line_of_sight(front_tile));
        Int left_row = row + fwd_r * (i - 1) + left_r;
        Int left_col = col + fwd_c * (i - 1) + left_c;
        Int left_tile = level->get_tile_code(left_row, left_col);
        mask.set(_left_key(i), DungeonCellData::blocks_line_of_sight(left_tile));
        Int right_row = row + fwd_r * (i - 1) + right_r;
        Int right_col = col + fwd_c * (i - 1) + right_c;
        Int right_tile = level->get_tile_code(right_row, right_col);
        mask.set(_right_key(i), DungeonCellData::blocks_line_of_sight(right_tile));
    }
    return mask;
}

const TypedArray<String>& DungeonStampRenderer::_LEFT_KEYS() {
    static const TypedArray<String> value = array_of<String>({"0346"_s, "0347"_s, "0348"_s, "0349"_s, "034A"_s});
    return value;
}

const TypedArray<String>& DungeonStampRenderer::_RIGHT_KEYS() {
    static const TypedArray<String> value = array_of<String>({"034B"_s, "034C"_s, "034D"_s, "034E"_s, "034F"_s});
    return value;
}

String DungeonStampRenderer::_left_key(Int ring) {
    return _LEFT_KEYS()[ring - 1];
}

String DungeonStampRenderer::_right_key(Int ring) {
    return _RIGHT_KEYS()[ring - 1];
}

// Rendert das 22x22-Zeichen-Sichtfenster (176x176px) fuer die uebergebene
// Sichtmaske und gibt es als Textur zurueck. `is_lit`: bei fehlendem
// Licht bleibt das Fenster vollstaendig schwarz (siehe
// docs/original_3d_dungeon_map_format.md Abschnitt 6, "ES IST DUNKEL!").
// `ladder_tiles`: Original-Tile-Codes (siehe DungeonCellData) an der
// Spielerposition selbst (Schluessel 0) und den FRONT-Ringen 1-5
// (Schluessel 1-5) -- bei LADDER_UP/LADDER_DOWN an einer dieser
// Distanzen wird zusaetzlich die passende, distanzabhaengige Leiter-
// Grafik ueberlagert (siehe _draw_ladder_overlay_ring0_up()-_ring5_up()
// und _ring0_down()-_ring5_down(), NACH dem Masken-Overlay gezeichnet,
// analog zum Original: "BASIC ueberlagert die Leiter-Grafik nach
// SYS49650", siehe Analysedokument Abschnitt "Leiter"; Original-BASIC-
// Zeilen 340-390 in ddd.twnm.prg, je eine eigene Grafik pro Ring mit
// unterschiedlichem Glyphensatz). WICHTIG: LADDER_UP und LADDER_DOWN sind
// NICHT dieselbe Grafik (nur um 180 Grad gedreht angenommen). Das
// Original haelt fuer JEDE der sechs Entfernungen zwei eigene
// Programmzeilen bereit, eine je Tilecode -- I=0: Z. 380-382 (J=4) gegen
// Z. 385-387 (J=3), I=1: Z. 370-372 gegen Z. 374-375, I=2: Z. 366 gegen
// Z. 368, I=3: Z. 362 gegen Z. 364, I=4: Z. 352 gegen Z. 354, I=5:
// Z. 342 gegen Z. 344. Dabei ist J=3 LADDER_UP und J=4 LADDER_DOWN.
// Stand 2026-09-11 sind **HOCH und RUNTER in JEDER der sechs Entfernungen**
// per Live-VICE-Vergleich zeichengenau belegt -- die Luecke ist zu.
// Ring0/Ring1 RUNTER teilen sich den Glyphensatz mit HOCH, Ring2 RUNTER hat
// einen komplett eigenen [0x73-0x7A], Ring3 [0x65-0x68], Ring4
// [0x63/0x64], Ring5 [0x5F/0x60]. Die Messungen stehen in
// tests/test_dungeon_viewport_matches_original.gd.
//
// **Ring5 RUNTER brauchte Burg Kroloc:** in der ganzen Schatzhoehle gibt es
// ueber alle acht Ebenen und alle vier Blickrichtungen KEINE Zelle, von der
// aus er sichtbar waere. In Kroloc gibt es drei; gemessen ist (11,13) nach
// WESTEN. **Die Herleitung von Nr. 234 war an allen sechs Entfernungen
// richtig** -- was sie NICHT selbstverstaendlich macht, sondern nachtraeglich
// belegt.
// Derselbe `ladder_tiles`-Schluessel 1 (FRONT-Ring1, die Zelle direkt
// davor) wird ausserdem fuer Geheimtueren wiederverwendet: ist das dortige
// Tile DOOR UND `door_open` gesetzt, wird die flache Ziegelwand ($0341-
// Stempel) durch eine ausgesparte Torbogenform ersetzt (siehe
// _draw_door_overlay_ring1()) -- per Live-VICE-Vergleich bestaetigt.
// `door_open` entspricht `DungeonRuntimeState.door_pass_flag` (siehe
// dungeon_door_service.gd) -- ein EINMALIGER Passierschein, der beim
// SUCHEN-Erfolg gesetzt und bei der naechsten Drehung/Bewegung wieder
// geloescht wird (Original-Verhalten, per Live-Test bestaetigt: der
// Torbogen ist nur fuer genau eine Aktion sichtbar, nicht dauerhaft --
// die Sichtmaske selbst kennt zwar keinen Tuerzustand, siehe
// DungeonCellData.blocks_line_of_sight(), aber die Ueberlagerung hier
// sehr wohl).
Ref<ImageTexture> DungeonStampRenderer::render_viewport(
    Dictionary mask, bool is_lit, Dictionary ladder_tiles, Int locked_arch_color_index, Int arch_state) {
    _ensure_loaded();
    Int rows = 22;
    Int cols = 22;
    Ref<Image> image = Image::create(cols * GLYPH_SIZE, rows * GLYPH_SIZE, false, Image::FORMAT_RGB8);
    image->fill(Color::BLACK);
    _last_char_grid() = Array();
    for (Int _r = 0, r_end = rows; _r < r_end; ++_r) {
        Array line;
        line.resize(cols);
        line.fill(0);
        _last_char_grid().append(line);
    }
    if (is_lit && _glyph_atlas_cache() != nullptr) {
        _draw_base_wedge(image);
        for (String mask_key : MASK_ORDER()) {
            if (!_stamp_table_cache().has(mask_key)) {
                continue;
            }
            // Manche Ringe zeichnen je nach Zustand DERSELBEN Maske
            // unterschiedlichen Inhalt (z.B. "034E_wall" fuer eine
            // schliessende Eckmarkierung, wenn Ring4 RECHTS eine Wand
            // statt eines offenen Durchgangs ist -- per Live-VICE-
            // Vergleich bestaetigt, siehe Analysedokument). Der Suffix
            // nach "_" waehlt nur den Tabelleneintrag, die tatsaechliche
            // Maskenabfrage bleibt auf dem Basis-Schluessel (vor "_").
            String base_key = mask_key.split("_"_s)[0];
            if (!mask.has(base_key)) {
                continue;
            }
            Dictionary entry = _stamp_table_cache()[mask_key].to<Dictionary>();
            String trigger = entry.get("trigger"_s, "open"_s).to<String>();
            bool mask_set = mask[base_key].to<bool>();
            bool should_draw = trigger == "wall"_s ? mask_set : !mask_set;
            if (!should_draw) {
                continue;
            }
            for (Variant op : each<Variant>(entry.get("ops"_s, Array()))) {
                _apply_op(image, op.to<Dictionary>());
            }
        }
        Int own_tile_code = to_int(ladder_tiles.get(0, -1));
        if (own_tile_code == DungeonCellData::LADDER_UP) {
            _draw_ladder_overlay_ring0_up(image);
        } else if (own_tile_code == DungeonCellData::LADDER_DOWN) {
            _draw_ladder_overlay_ring0_down(image);
        }
        // Sichtverdeckung: eine Leiter (oder Tuer) an Ring N ist nur sichtbar,
        // wenn KEIN naeherer FRONT-Ring (1..N-1) eine echte Wand/Tuer/Sonder-
        // zelle ist -- sonst blockiert diese naehere Wand den Blick, bevor er
        // Ring N ueberhaupt erreicht (per Live-VICE-Vergleich bestaetigt: bei
        // FRONT-Ring1=Wand zeigt das Original ueberhaupt keine Leiter, auch
        // wenn tatsaechlich eine weiter hinten in der Kartendatei steht --
        // die Original-BASIC-Schleife prueft dies vermutlich ebenfalls,
        // siehe Analysedokument Abschnitt "Leiter"). `front_open_so_far`
        // faengt bei Ring1 immer offen an (nichts liegt naeher als Ring1
        // selbst) und wird nach jedem Ring mit dessen eigenem FRONT-Masken-
        // bit aktualisiert, bevor der naechste Ring geprueft wird.
        bool front_open_so_far = true;
        Int ring1_tile_code = to_int(ladder_tiles.get(1, -1));
        if (front_open_so_far && ring1_tile_code == DungeonCellData::LADDER_UP) {
            _draw_ladder_overlay_ring1_up(image);
        } else if (front_open_so_far && ring1_tile_code == DungeonCellData::LADDER_DOWN) {
            _draw_ladder_overlay_ring1_down(image);
        }
        if (front_open_so_far && ring1_tile_code == DungeonCellData::DOOR && arch_state != ARCH_NONE) {
            _draw_door_overlay_ring1(image);
        } else if (front_open_so_far && ring1_tile_code == DungeonCellData::LOCKED && arch_state != ARCH_NONE) {
            _draw_locked_overlay_ring1(image, C64Palette::color(locked_arch_color_index), arch_state);
        }
        front_open_so_far = front_open_so_far && !truthy(mask.get(FRONT_MASK_KEYS()[0], false));
        Int ring2_tile_code = to_int(ladder_tiles.get(2, -1));
        if (front_open_so_far && ring2_tile_code == DungeonCellData::LADDER_UP) {
            _draw_ladder_overlay_ring2_up(image);
        } else if (front_open_so_far && ring2_tile_code == DungeonCellData::LADDER_DOWN) {
            _draw_ladder_overlay_ring2_down(image);
        }
        front_open_so_far = front_open_so_far && !truthy(mask.get(FRONT_MASK_KEYS()[1], false));
        Int ring3_tile_code = to_int(ladder_tiles.get(3, -1));
        if (front_open_so_far && ring3_tile_code == DungeonCellData::LADDER_UP) {
            _draw_ladder_overlay_ring3_up(image);
        } else if (front_open_so_far && ring3_tile_code == DungeonCellData::LADDER_DOWN) {
            _draw_ladder_overlay_ring3_down(image);
        }
        front_open_so_far = front_open_so_far && !truthy(mask.get(FRONT_MASK_KEYS()[2], false));
        Int ring4_tile_code = to_int(ladder_tiles.get(4, -1));
        if (front_open_so_far && ring4_tile_code == DungeonCellData::LADDER_UP) {
            _draw_ladder_overlay_ring4_up(image);
        } else if (front_open_so_far && ring4_tile_code == DungeonCellData::LADDER_DOWN) {
            _draw_ladder_overlay_ring4_down(image);
        }
        front_open_so_far = front_open_so_far && !truthy(mask.get(FRONT_MASK_KEYS()[3], false));
        Int ring5_tile_code = to_int(ladder_tiles.get(5, -1));
        if (front_open_so_far && ring5_tile_code == DungeonCellData::LADDER_UP) {
            _draw_ladder_overlay_ring5_up(image);
        } else if (front_open_so_far && ring5_tile_code == DungeonCellData::LADDER_DOWN) {
            _draw_ladder_overlay_ring5_down(image);
        }
    } else if (!is_lit) {
        _draw_dark_message(image);
    }
    return ImageTexture::create_from_image(image);
}

const String& DungeonStampRenderer::DARK_MESSAGE() {
    static const String value = DungeonLightService::MSG_DARK;
    return value;
}

Ref<DddBitmapFont>& DungeonStampRenderer::_dark_message_font() {
    static Ref<DddBitmapFont> value = nullptr;
    return value;
}

void DungeonStampRenderer::_draw_dark_message(Ref<Image> image) {
    if (_dark_message_font() == nullptr) {
        _dark_message_font() = make<DddBitmapFont>();
        _dark_message_font()->load_from_files();
    }
    if (_dark_message_font()->texture == nullptr) {
        return;
    }
    Ref<Image> font_image = _dark_message_font()->texture->get_image();
    Vector2i glyph_size = _dark_message_font()->get_glyph_size();
    // Wiederverwendet dieselbe $0B-Dunkelgrau-Farbzuordnung wie
    // _draw_base_wedge() (Zeichen $49, siehe _locked_gray_color()), statt
    // einen neuen RGB-Wert zu erfinden.
    Color dark_grey = _locked_gray_color(0x49);
    for (Int char_index = 0, char_index_end = DARK_MESSAGE().length(); char_index < char_index_end; ++char_index) {
        Int codepoint = DARK_MESSAGE().unicode_at(char_index);
        if (codepoint == 32) {
            continue;
        }
        Vector2i atlas_position = _dark_message_font()->get_glyph_atlas_position(codepoint);
        Int dest_col = DARK_MESSAGE_SCREEN_COLUMN + SCREEN_COL_TO_TEXTURE_OFFSET + char_index;
        Int base_x = dest_col * GLYPH_SIZE;
        Int base_y = DARK_MESSAGE_ROW * GLYPH_SIZE;
        for (Int y = 0, y_end = glyph_size.y; y < y_end; ++y) {
            for (Int x = 0, x_end = glyph_size.x; x < x_end; ++x) {
                Color pixel = font_image->get_pixel(atlas_position.x + x, atlas_position.y + y);
                if (pixel.a > 0.5) {
                    image->set_pixel(base_x + x, base_y + y, dark_grey);
                }
            }
        }
    }
}

// Original-BASIC-Ueberlagerung fuer "Spieler steht auf Leiterkachel HOCH"
// (LADDER_UP, ddd.twnm.prg Zeile 380-390, siehe docs/kroloc_castle_
// stamp_renderer_analysis.md Abschnitt "Leiter") -- per Live-VICE-
// Vergleich an der Original-Startposition (Schatzhoehle) byte-exakt
// verifiziert: zwei senkrechte Schienen ($94 links, $95 rechts), drei
// Sprossen ($9D/$93x4/$9E bei Zeile 2/5/8) und eine trichterfoermige
// "Haube" oben (Zeile 0-1). Farbe VIC-II $0F (hellgrau).
// LADDER_DOWN nutzt NICHT dieselbe Grafik -- siehe
// _draw_ladder_overlay_ring0_down() (per Live-VICE-Vergleich an einer
// eigenen Testposition bestaetigt, derselbe Glyphensatz, aber ein
// eigenstaendiges, deutlich groesseres Layout weiter unten im Bild statt
// einer blossen 180-Grad-Drehung dieser Zellen).
// Abweichung Nr. 296: die Schleife lief bis 2026-09-10 nur `range(9)` und
// brach damit **zwei Zeilen zu frueh** ab. Das Original malt die Sprossen
// in einer Schleife ueber DREI Durchlaeufe, und jeder Durchlauf traegt
// drei Zeilen (eine Sprosse, zwei Schienen):
//
//   386 …:FORK=1TO3
//   387 …PRINT"{12}Ü{11}{9D}T{11}{9D}T{91}{91}SSSS^{11}{9D}U{11}{9D}U…";:NEXT
//
// Zwei Zeilen Haube plus 3x3 Zeilen ergeben **elf** Zeilen, nicht neun.
// Nach der letzten Sprosse (Zeile 8) laufen die Schienen also noch bis
// Zeile 10 weiter, bevor die Wandfuellung uebernimmt. Am laufenden
// Original an der Startposition der Schatzhoehle nachgemessen: dort stehen
// in den Bildschirmzeilen 10 und 11 die Codes `$94`/`$95`, wo der Port
// `$50` (Wandfuellung) fuehrte.
void DungeonStampRenderer::_draw_ladder_overlay_ring0_up(Ref<Image> image) {
    for (Int row = 0; row < 11; ++row) {
        if (row == 0) {
            _draw_char_screen_col(image, row, 5, 0x89);
            _draw_char_screen_col(image, row, 9, 0x94);
            _draw_char_screen_col(image, row, 14, 0x95);
            _draw_char_screen_col(image, row, 18, 0x84);
        } else if (row == 1) {
            _draw_char_screen_col(image, row, 5, 0x8A);
            _draw_char_screen_col(image, row, 6, 0x89);
            _draw_char_screen_col(image, row, 9, 0x94);
            _draw_char_screen_col(image, row, 14, 0x95);
            _draw_char_screen_col(image, row, 17, 0x84);
            _draw_char_screen_col(image, row, 18, 0x87);
        } else if (row == 2 || row == 5 || row == 8) {
            _draw_char_screen_col(image, row, 9, 0x9D);
            _draw_char_screen_col(image, row, 10, 0x93);
            _draw_char_screen_col(image, row, 11, 0x93);
            _draw_char_screen_col(image, row, 12, 0x93);
            _draw_char_screen_col(image, row, 13, 0x93);
            _draw_char_screen_col(image, row, 14, 0x9E);
            if (row == 2) {
                _draw_char_screen_col(image, row, 6, 0x8A);
                _draw_char_screen_col(image, row, 7, 0x86);
                _draw_char_screen_col(image, row, 8, 0x86);
                _draw_char_screen_col(image, row, 15, 0x86);
                _draw_char_screen_col(image, row, 16, 0x86);
                _draw_char_screen_col(image, row, 17, 0x87);
            }
        } else {
            _draw_char_screen_col(image, row, 9, 0x94);
            _draw_char_screen_col(image, row, 14, 0x95);
        }
    }
}

// Original-BASIC-Ueberlagerung fuer "Spieler steht auf Leiterkachel
// RUNTER" (LADDER_DOWN) -- per Live-VICE-Vergleich byte-exakt
// verifiziert. Nutzt DENSELBEN Glyphen-Fundus wie _draw_ladder_overlay_
// ring0_up()/_ring1() (keine neuen Zeichencodes, alle bereits im Atlas),
// aber ein eigenstaendiges Layout: Schienen/Sprossen ($94/$95/$9D/$93/
// $9E) beginnen erst bei Zeile 12 (nicht Zeile 0) und reichen bis zum
// unteren Bildrand (Zeile 21), wo sich die Leiter zusaetzlich mit den
// kleineren Ring1-Haubenglyphen ($84/$85/$86/$87/$88/$89/$8A/$8B/$8D)
// nach aussen weitet -- der Effekt einer nach unten wegfuehrenden
// Perspektive statt der nach oben zulaufenden Haube von LADDER_UP. Farbe
// durchgaengig $0F (hellgrau).
void DungeonStampRenderer::_draw_ladder_overlay_ring0_down(Ref<Image> image) {
    Array cells = array({array({12, 9, 0x94}),  array({12, 14, 0x95}), array({13, 9, 0x94}),  array({13, 14, 0x95}), array({14, 9, 0x9D}),
                         array({14, 10, 0x93}), array({14, 11, 0x93}), array({14, 12, 0x93}), array({14, 13, 0x93}), array({14, 14, 0x9E}),
                         array({15, 9, 0x94}),  array({15, 14, 0x95}), array({16, 9, 0x94}),  array({16, 14, 0x95}), array({17, 9, 0x9D}),
                         array({17, 10, 0x93}), array({17, 11, 0x93}), array({17, 12, 0x93}), array({17, 13, 0x93}), array({17, 14, 0x9E}),
                         array({18, 9, 0x94}),  array({18, 14, 0x95}), array({19, 9, 0x94}),  array({19, 14, 0x95}), array({20, 6, 0x84}),
                         array({20, 7, 0x8B}),  array({20, 8, 0x86}),  array({20, 9, 0x9D}),  array({20, 10, 0x93}), array({20, 11, 0x93}),
                         array({20, 12, 0x93}), array({20, 13, 0x93}), array({20, 14, 0x9E}), array({20, 15, 0x86}), array({20, 16, 0x8D}),
                         array({20, 17, 0x89}), array({21, 5, 0x84}),  array({21, 6, 0x87}),  array({21, 7, 0x85}),  array({21, 9, 0x94}),
                         array({21, 14, 0x95}), array({21, 16, 0x88}), array({21, 17, 0x8A}), array({21, 18, 0x89})});
    for (Variant cell : cells) {
        _draw_char_screen_col(image, cell[0].to<Int>(), cell[1].to<Int>(), cell[2].to<Int>());
    }
}

// Original-BASIC-Ueberlagerung fuer "Leiter HOCH einen Schritt voraus"
// (ddd.twnm.prg Zeile 370-375) -- eigener, kleinerer Glyphensatz
// gegenueber Ring0 (siehe _draw_ladder_overlay_ring0_up()), per Live-
// VICE-Vergleich byte-exakt verifiziert (nur die Zellen, die tatsaechlich
// zur Leiter gehoeren -- Zellen im selben Bildbereich, die zu FRONT-
// Ring2 [0342] oder zum Basiskeil gehoeren, bleiben unangetastet, damit
// diese Systeme in anderen Maskenkombinationen weiterhin korrekt
// arbeiten). LADDER_DOWN nutzt ein eigenes Layout, siehe
// _draw_ladder_overlay_ring1_down().
// Zelle [4,16] traegt $A2 und NICHT $83, obwohl der PRINT-String von
// Z. 374 an dieser Stelle `43` ("C" unter RVS, also Bildschirmcode $83)
// fuehrt: die naechste Zeile ueberschreibt sie sofort per POKE.
//
//   375 IFJ=3ANDI=1THENPOKE1240,162:PRINT"..."
//
// 1240 ist Bildschirmzeile 5, Spalte 16 -- also genau diese Zelle -- und
// 162 ist $A2. Am 2026-08-30 im Zeichen-RAM des laufenden Originals
// gegengeprueft: alle zwoelf Zellen dieser Zeile stimmen mit der Tabelle
// unten ueberein. Nr. 234.6 hatte $83 gefordert und ist damit erledigt;
// der Fehler lag darin, nur den PRINT-String zu lesen (siehe
// docs/port_vs_original_deviations.md Nr. 234.6).
void DungeonStampRenderer::_draw_ladder_overlay_ring1_up(Ref<Image> image) {
    Array cells = array({array({4, 6, 0x8A}),  array({4, 7, 0xA1}),  array({4, 8, 0x86}),  array({4, 9, 0x8B}),  array({4, 10, 0x8B}),
                         array({4, 11, 0x86}), array({4, 12, 0x86}), array({4, 13, 0x8D}), array({4, 14, 0x8D}), array({4, 15, 0x86}),
                         array({4, 16, 0xA2}), array({4, 17, 0x8C}), array({5, 7, 0x8A}),  array({5, 8, 0x89}),  array({5, 9, 0x85}),
                         array({5, 10, 0x8B}), array({5, 11, 0x86}), array({5, 12, 0x86}), array({5, 13, 0x8D}), array({5, 14, 0x88}),
                         array({5, 15, 0x84}), array({5, 16, 0x87}), array({6, 8, 0x8A}),  array({6, 9, 0x86}),  array({6, 10, 0x8B}),
                         array({6, 11, 0x86}), array({6, 12, 0x86}), array({6, 13, 0x8D}), array({6, 14, 0x86}), array({6, 15, 0x87}),
                         array({7, 10, 0x8B}), array({7, 11, 0x86}), array({7, 12, 0x86}), array({7, 13, 0x8D}), array({8, 10, 0x85}),
                         array({8, 13, 0x88}), array({9, 10, 0x8B}), array({9, 11, 0x86}), array({9, 12, 0x86}), array({9, 13, 0x8D})});
    for (Variant cell : cells) {
        _draw_char_screen_col(image, cell[0].to<Int>(), cell[1].to<Int>(), cell[2].to<Int>());
    }
}

// Original-BASIC-Ueberlagerung fuer "Leiter RUNTER einen Schritt voraus"
// -- per Live-VICE-Vergleich byte-exakt verifiziert. Nutzt denselben
// Glyphen-Fundus wie _draw_ladder_overlay_ring0_down()/_ring1_up() (keine
// neuen Zeichencodes), aber ein eigenes Layout: beginnt tiefer im Bild
// (Zeile 13 statt 4) und weitet sich nach unten zu einer breiten,
// durchgehenden Bodenreihe ($86 x10 bei Zeile 19) auf -- der Effekt einer
// nach unten wegfuehrenden Perspektive, analog zu
// _draw_ladder_overlay_ring0_down(). Farbe $0F (hellgrau).
void DungeonStampRenderer::_draw_ladder_overlay_ring1_down(Ref<Image> image) {
    Array cells =
        array({array({13, 10, 0x85}), array({13, 13, 0x88}), array({14, 10, 0x8B}), array({14, 11, 0x86}), array({14, 12, 0x86}),
               array({14, 13, 0x8D}), array({15, 10, 0x85}), array({15, 13, 0x88}), array({16, 10, 0x8B}), array({16, 11, 0x86}),
               array({16, 12, 0x86}), array({16, 13, 0x8D}), array({17, 8, 0x84}),  array({17, 9, 0x8B}),  array({17, 10, 0x8B}),
               array({17, 11, 0x86}), array({17, 12, 0x86}), array({17, 13, 0x8D}), array({17, 14, 0x8D}), array({17, 15, 0x89}),
               array({18, 7, 0x84}),  array({18, 8, 0x87}),  array({18, 9, 0x85}),  array({18, 10, 0x8B}), array({18, 11, 0x86}),
               array({18, 12, 0x86}), array({18, 13, 0x8D}), array({18, 14, 0x88}), array({18, 15, 0x8A}), array({18, 16, 0x89}),
               array({19, 7, 0x86}),  array({19, 8, 0x86}),  array({19, 9, 0x86}),  array({19, 10, 0x86}), array({19, 11, 0x86}),
               array({19, 12, 0x86}), array({19, 13, 0x86}), array({19, 14, 0x86}), array({19, 15, 0x86}), array({19, 16, 0x86})});
    for (Variant cell : cells) {
        _draw_char_screen_col(image, cell[0].to<Int>(), cell[1].to<Int>(), cell[2].to<Int>());
    }
}

// Original-BASIC-Ueberlagerung fuer "Leiter HOCH zwei Schritte voraus"
// (ddd.twnm.prg Zeile 340-390, I=2) -- kleinster/am weitesten entfernter
// Leiter-Glyphensatz, per Live-VICE-Vergleich byte-exakt verifiziert (nur
// 8 Zellen in 3 Zeilen). ANDERS als Ring0/Ring1: KEINE eigene Farbe --
// nutzt durchgaengig die normale Wandfarbe $0C (siehe
// tools/extract_dungeon_wall_glyphs.py). LADDER_DOWN nutzt einen eigenen
// Glyphensatz, siehe _draw_ladder_overlay_ring2_down().
void DungeonStampRenderer::_draw_ladder_overlay_ring2_up(Ref<Image> image) {
    Array cells = array(
        {array({7, 10, 0x80}), array({7, 11, 0x81}), array({7, 12, 0x82}), array({7, 13, 0x83}), array({8, 11, 0x7B}), array({8, 12, 0x7C}),
         array({9, 11, 0x7E}), array({9, 12, 0x7F})});
    for (Variant cell : cells) {
        _draw_char_screen_col(image, cell[0].to<Int>(), cell[1].to<Int>(), cell[2].to<Int>());
    }
}

// Original-BASIC-Ueberlagerung fuer "Leiter RUNTER zwei Schritte voraus"
// -- per Live-VICE-Vergleich byte-exakt verifiziert (8 Zellen in 3
// Zeilen, eingebettet im FRONT-Ring3-Ziegelblock [0343]). Eigener
// Glyphensatz (0x73-0x7A), NICHT identisch mit Ring2 HOCH. ANDERS als
// Ring2 HOCH: alle 8 Zellen nutzen durchgaengig die normale Wandfarbe
// $0C, keine dunklere Akzentzelle (per vollstaendigem, zeilenweisem
// Live-Farb-RAM-Vergleich bestaetigt). Spaltenwerte per skriptbasierter
// Neuextraktion um 1 nach rechts korrigiert (die urspruengliche manuelle
// Abschrift der VICE-Bildschirmzeilen hatte einen Off-by-One-Fehler,
// der die Leiter 1 Spalte zu weit links vom Sichtfenster-Zentrum
// [Bildschirmspalte 11.5] platzierte).
void DungeonStampRenderer::_draw_ladder_overlay_ring2_down(Ref<Image> image) {
    Array cells = array(
        {array({13, 11, 0x73}), array({13, 12, 0x74}), array({14, 11, 0x75}), array({14, 12, 0x76}), array({15, 10, 0x77}),
         array({15, 11, 0x78}), array({15, 12, 0x79}), array({15, 13, 0x7A})});
    for (Variant cell : cells) {
        _draw_char_screen_col(image, cell[0].to<Int>(), cell[1].to<Int>(), cell[2].to<Int>());
    }
}

// Original-BASIC-Ueberlagerung fuer "Leiter drei Schritte voraus"
// (ddd.twnm.prg Zeile 340-390, I=3, konkret Zeile 364).
//
// Korrektur (zwei aufeinanderfolgende Nutzerfeststellungen): (1) die
// schliessende Wand hinter der Leiter sah zunaechst aus "als gaebe es eine
// Abzweigung", (2) nach einer ersten Korrektur verdeckte die Leiter immer
// noch "zuviel" von der Wand dahinter -- sie sollte nur einen ganz kleinen
// Teil verdecken. Ursache fuer beides: eine fruehere Fassung nahm an, der
// Original-Code zeichne zusaetzlich ein groesseres "Rahmensymbol" aus
// wiederverwendeten Basiskeil-Eckzeichen ($4A/$4B/$4C/$4D, $0B) und dem
// Ring4-Fuellstempel ($4F) rund um die eigentlichen Leiter-Glyphen. Diese
// Annahme war NICHT durch den Quelltext gedeckt. Vollstaendige
// Detokenisierung von Zeile 364 (`ddd.twnm.prg`) zeigt: das Original
// druckt dort ausschliesslich 4 neue Glyphen ($69/$6A/$6F/$6C, Farbe
// $0C/grau) als sauberes 2x2-Quadrat (per Cursor-runter + 2x Cursor-links
// nach den ersten beiden Zeichen belegt) -- **kein** zusaetzliches
// Rahmensymbol. Der Rest des darunterliegenden Ring4-Wandstempels
// ("0344" in wall_stamp_table.json, 4x4-Block auf Bildschirmspalten
// 10-13) bleibt UNVERAENDERT sichtbar; die Leiter verdeckt davon nur die
// eigenen 4 Zellen (Zeilen 8-9, Spalten 11-12).
void DungeonStampRenderer::_draw_ladder_overlay_ring3_up(Ref<Image> image) {
    Array cells = array({array({8, 11, 0x69}), array({8, 12, 0x6A}), array({9, 11, 0x6F}), array({9, 12, 0x6C})});
    for (Variant cell : cells) {
        _draw_char_screen_col(image, cell[0].to<Int>(), cell[1].to<Int>(), cell[2].to<Int>());
    }
}

// Original-BASIC-Ueberlagerung fuer "Leiter drei Schritte voraus, nach
// UNTEN" (LADDER_DOWN, Tilecode J=4) -- ddd.twnm.prg Zeile 362:
// `PRINT LEFT$(D$,14)SPC(11)"{98}{A5}{A6}{11}{9D}{9D}{A7}{A8}"`.
//
// Wie das HOCH-Gegenstueck ein 2x2-Quadrat (Cursor runter, zweimal links
// nach den ersten beiden Zeichen), aber vier Zeilen TIEFER -- Zeilen
// 12-13 statt 8-9, also unterhalb der Fluchtlinie statt darueber. Farbe
// $0C (grau), PETSCII-Farbcode {98} wie bei Ring3 HOCH.
//
// Die Herleitung (Nr. 234) kam rein aus dem Programmtext. **Am
// 2026-09-11 ist sie live bestaetigt**: (8,10) nach SUEDEN auf Ebene 1
// zeigt im Original genau diese vier Zellen (siehe
// tests/test_dungeon_viewport_matches_original.gd). Das Verfahren, mit
// dem sie gewonnen wurde, war also richtig. Das Verfahren -- Bildschirmzeile = Anzahl der `LEFT$(D$,n)`
// minus 2, Bildschirmspalte = Argument von `SPC()`, PETSCII->Bildschirm-
// code nach der ueblichen Regel -- ist an der live verifizierten
// Ring2-RUNTER-Routine geeicht: auf Zeile 366 angewandt liefert es exakt
// deren acht Zellen (siehe _draw_ladder_overlay_ring2_down()). Zweiter,
// unabhaengiger Beleg aus dem Zeichensatz `ddd.chrm.prg`: die hier
// benutzten Glyphen sind Bit fuer Bit die VERTIKALE SPIEGELUNG der
// HOCH-Glyphen, und das Original druckt sie in gespiegelter Reihenfolge.
void DungeonStampRenderer::_draw_ladder_overlay_ring3_down(Ref<Image> image) {
    Array cells = array({array({12, 11, 0x65}), array({12, 12, 0x66}), array({13, 11, 0x67}), array({13, 12, 0x68})});
    for (Variant cell : cells) {
        _draw_char_screen_col(image, cell[0].to<Int>(), cell[1].to<Int>(), cell[2].to<Int>());
    }
}

// Original-BASIC-Ueberlagerung fuer "Leiter vier Schritte voraus"
// (ddd.twnm.prg Zeile 340-390, konkret Zeile 354).
//
// Korrektur (dieselbe fehlerhafte "Rahmen"-Annahme wie bei Ring3, siehe
// dortige Klassendoku): vollstaendige Detokenisierung von Zeile 354 zeigt
// `PRINT LEFT$(D$,11)SPC(11)"{$97}{$A1}{$A2}"` -- Farbe $97=GREY1 (VIC-II
// $0B, dunkelgrau), danach GENAU 2 neue Glyphen ($61/$62) OHNE jede
// Cursorbewegung dazwischen, also ein einfaches horizontales Paar. Kein
// zusaetzliches Rahmensymbol aus wiederverwendeten Basiskeil-/Ring5-
// Glyphen -- der Rest des darunterliegenden Wandstempels bleibt
// unveraendert sichtbar.
void DungeonStampRenderer::_draw_ladder_overlay_ring4_up(Ref<Image> image) {
    Array cells = array({array({9, 11, 0x61}), array({9, 12, 0x62})});
    for (Variant cell : cells) {
        _draw_char_screen_col(image, cell[0].to<Int>(), cell[1].to<Int>(), cell[2].to<Int>());
    }
}

// Original-BASIC-Ueberlagerung fuer "Leiter vier Schritte voraus, nach
// UNTEN" (LADDER_DOWN, Tilecode J=4) -- ddd.twnm.prg Zeile 352:
// `PRINT LEFT$(D$,14)SPC(11)"{97}{A3}{A4}"`.
//
// Ein horizontales Glyphenpaar ohne jede Cursorbewegung, wie das
// HOCH-Gegenstueck, aber auf Zeile 12 statt 9. Farbe $0B (dunkelgrau),
// PETSCII-Farbcode {97} wie bei Ring4 HOCH.
//
// Die Herleitung (Nr. 234) kam rein aus dem Programmtext. **Am
// 2026-09-11 ist sie live bestaetigt**: (1,6) nach OSTEN auf Ebene 4
// zeigt im Original genau dieses Glyphenpaar (siehe
// tests/test_dungeon_viewport_matches_original.gd). Das Verfahren -- Bildschirmzeile = Anzahl der `LEFT$(D$,n)`
// minus 2, Bildschirmspalte = Argument von `SPC()`, PETSCII->Bildschirm-
// code nach der ueblichen Regel -- ist an der live verifizierten
// Ring2-RUNTER-Routine geeicht: auf Zeile 366 angewandt liefert es exakt
// deren acht Zellen (siehe _draw_ladder_overlay_ring2_down()). Zweiter,
// unabhaengiger Beleg aus dem Zeichensatz `ddd.chrm.prg`: die hier
// benutzten Glyphen sind Bit fuer Bit die VERTIKALE SPIEGELUNG der
// HOCH-Glyphen, und das Original druckt sie in gespiegelter Reihenfolge.
void DungeonStampRenderer::_draw_ladder_overlay_ring4_down(Ref<Image> image) {
    Array cells = array({array({12, 11, 0x63}), array({12, 12, 0x64})});
    for (Variant cell : cells) {
        _draw_char_screen_col(image, cell[0].to<Int>(), cell[1].to<Int>(), cell[2].to<Int>());
    }
}

// Original-BASIC-Ueberlagerung fuer "Leiter fuenf Schritte voraus"
// (ddd.twnm.prg Zeile 340-390, konkret Zeile 344, groesste Entfernung).
//
// Korrektur (dieselbe fehlerhafte "Rahmen"-Annahme wie bei Ring3/Ring4):
// vollstaendige Detokenisierung von Zeile 344 zeigt
// `PRINT LEFT$(D$,12)SPC(11)"{$97}{$DD}{$FF}"` -- Farbe $97=GREY1 (VIC-II
// $0B, dunkelgrau), danach GENAU 2 neue Glyphen ($5D, dann $5E -- PETSCII
// $FF ist der bekannte Sonderfall "Pi-Symbol", das abweichend vom
// generischen $C0-$FF-Muster auf Bildschirmcode $5E statt $7F abgebildet
// wird) OHNE Cursorbewegung dazwischen, also ein einfaches horizontales
// Paar. Kein zusaetzliches Rautenpaar aus wiederverwendeten Basiskeil-
// Eckzeichen.
void DungeonStampRenderer::_draw_ladder_overlay_ring5_up(Ref<Image> image) {
    Array cells = array({array({10, 11, 0x5D}), array({10, 12, 0x5E})});
    for (Variant cell : cells) {
        _draw_char_screen_col(image, cell[0].to<Int>(), cell[1].to<Int>(), cell[2].to<Int>());
    }
}

// Original-BASIC-Ueberlagerung fuer "Leiter fuenf Schritte voraus, nach
// UNTEN" (LADDER_DOWN, Tilecode J=4) -- ddd.twnm.prg Zeile 342:
// `PRINT LEFT$(D$,13)SPC(11)"{97}{DF}{A0}"`.
//
// Kleinstes RUNTER-Symbol, ein horizontales Glyphenpaar auf Zeile 11 --
// eine Zeile unter der Fluchtlinie, so wie das HOCH-Gegenstueck eine
// darueber liegt. Farbe $0B (dunkelgrau), PETSCII-Farbcode {97}. Das Byte
// $A0 ist hier NICHT als Leerzeichen zu lesen: es bildet auf
// Bildschirmcode $60 ab, und $60 ist im Ortszeichensatz ein gefuelltes
// Leitergrafikzeichen (die Spiegelung von $5E).
//
// Die Herleitung (Nr. 234) kam rein aus dem Programmtext. **Am 2026-09-11
// ist sie live bestaetigt** -- und dafuer brauchte es Burg Kroloc: in der
// Schatzhoehle ist diese Entfernung ueber alle acht Ebenen und alle vier
// Blickrichtungen nicht sichtbar. Gemessen an (11,13) nach WESTEN, dort
// steht `0x5F 0x60` in Zeile 12, Spalten 11/12 (siehe
// tests/test_dungeon_viewport_matches_original.gd).
//
// Das Verfahren -- Bildschirmzeile = Anzahl der `LEFT$(D$,n)`
// minus 2, Bildschirmspalte = Argument von `SPC()`, PETSCII->Bildschirm-
// code nach der ueblichen Regel -- ist an der live verifizierten
// Ring2-RUNTER-Routine geeicht: auf Zeile 366 angewandt liefert es exakt
// deren acht Zellen (siehe _draw_ladder_overlay_ring2_down()). Zweiter,
// unabhaengiger Beleg aus dem Zeichensatz `ddd.chrm.prg`: die hier
// benutzten Glyphen sind Bit fuer Bit die VERTIKALE SPIEGELUNG der
// HOCH-Glyphen, und das Original druckt sie in gespiegelter Reihenfolge.
void DungeonStampRenderer::_draw_ladder_overlay_ring5_down(Ref<Image> image) {
    Array cells = array({array({11, 11, 0x5F}), array({11, 12, 0x60})});
    for (Variant cell : cells) {
        _draw_char_screen_col(image, cell[0].to<Int>(), cell[1].to<Int>(), cell[2].to<Int>());
    }
}

// Geheimtuer-Ueberlagerung fuer FRONT-Ring1 (Tile-Code DOOR unmittelbar
// vor dem Spieler) -- per Live-VICE-Vergleich byte-exakt verifiziert.
// Ersetzt einen Teil des flachen $0341-Ziegelmusters durch eine
// Torbogenform: eine obere Zeile mit abgeschraegten Eckzeichen ($59/$5C
// aussen, $5A/$5B innen, dazwischen Keilfuellung $49), darunter 9 Zeilen
// mit blossen Seitenpfosten ($49 an den Aussenkanten, dazwischen
// Leerraum), eine Zeile mit sich verjuengenden unteren Ecken ($4C/$4D),
// und eine letzte Zeile, in der sich die Toeffnung noch weiter zu den
// Basiskeil-Eckzeichen hin weitet. Farbe durchgaengig $0B (dunkelgrau).
void DungeonStampRenderer::_draw_door_overlay_ring1(Ref<Image> image) {
    _draw_char_screen_col(image, 7, 8, 0x59);
    _draw_char_screen_col(image, 7, 9, 0x5A);
    _draw_char_screen_col(image, 7, 10, 0x49);
    _draw_char_screen_col(image, 7, 11, 0x49);
    _draw_char_screen_col(image, 7, 12, 0x49);
    _draw_char_screen_col(image, 7, 13, 0x49);
    _draw_char_screen_col(image, 7, 14, 0x5B);
    _draw_char_screen_col(image, 7, 15, 0x5C);
    for (Int row = 8; row < 17; ++row) {
        _draw_char_screen_col(image, row, 8, 0x49);
        _draw_char_screen_col(image, row, 9, 0x49);
        _draw_char_screen_col(image, row, 10, 0x20);
        _draw_char_screen_col(image, row, 11, 0x20);
        _draw_char_screen_col(image, row, 12, 0x20);
        _draw_char_screen_col(image, row, 13, 0x20);
        _draw_char_screen_col(image, row, 14, 0x49);
        _draw_char_screen_col(image, row, 15, 0x49);
    }
    _draw_char_screen_col(image, 17, 8, 0x49);
    _draw_char_screen_col(image, 17, 9, 0x4C);
    _draw_char_screen_col(image, 17, 10, 0x20);
    _draw_char_screen_col(image, 17, 11, 0x20);
    _draw_char_screen_col(image, 17, 12, 0x20);
    _draw_char_screen_col(image, 17, 13, 0x20);
    _draw_char_screen_col(image, 17, 14, 0x4D);
    _draw_char_screen_col(image, 17, 15, 0x49);
    _draw_char_screen_col(image, 18, 8, 0x4C);
    _draw_char_screen_col(image, 18, 9, 0x20);
    _draw_char_screen_col(image, 18, 10, 0x20);
    _draw_char_screen_col(image, 18, 11, 0x20);
    _draw_char_screen_col(image, 18, 12, 0x20);
    _draw_char_screen_col(image, 18, 13, 0x20);
    _draw_char_screen_col(image, 18, 14, 0x20);
    _draw_char_screen_col(image, 18, 15, 0x4D);
}

// Magische-Tuer-Ueberlagerung fuer FRONT-Ring1 (Tile-Code LOCKED
// unmittelbar davor).
//
// **LIVE VERIFIZIERT am 2026-09-11** -- in Burg Kroloc, Ebene 4
// (`level_index` 3), (1,15) nach OSTEN. Die einzige LOCKED-Zelle der Burg
// liegt auf (1,16); dass sie im Spiel nur ueber ein Item-Raetsel
// erreichbar ist, spielt fuer die Messung keine Rolle, seit sich `P` und
// `A` direkt in der BASIC-Variablentabelle setzen lassen. Gemessen wurde
// nach `GOSUB300:GOTO6200` -- also mit dem Original-Zeichenweg selbst.
// Alle 484 Zellen stimmen, und das Farb-RAM zeigt in den Bildschirm-
// spalten 8-15 den Index **9** (braun), genau wie `twnp` Z. 6202 `{95}`
// ihn setzt. Die Gegenprobe traegt: ohne `door_open` weichen 144 Zellen ab.
//
// Die Herleitung davor stammte aus direkter Analyse des Original-BASIC
// (ddd.twnm.prg Zeile 6200-6206) und war **richtig**: derselbe Torbogen-Aufbau wie der Geheimtuer-Bogen (siehe
// _draw_door_overlay_ring1()), aber 4 Zeichen breiter (Bildschirmspalten
// 6-17 statt 8-15) und mit einem gelben Mittelband (Spalten 8-15 in den
// 9 Schienenreihen) statt durchgaengigem Dunkelgrau, plus zwei bzw. ein
// per direktem POKE eingesetztes Schluesselloch-Symbol ($A4) und zwei
// Zierzeichen ($A5) im gelben Bereich (POKE1432/1558/1672 im Original --
// Bildschirmadressen relativ zu $0400 in Bildschirmzeile/-spalte
// umgerechnet). Alle Positionen/Farben per Bytevergleich der PETSCII-
// Codes gegen die bereits live-verifizierte Geheimtuer-Struktur
// kalibriert (screen_code = petscii_code - $80 fuer $C0-$FF, siehe
// $D9->$59 usw.), nicht geraten.
void DungeonStampRenderer::_draw_locked_overlay_ring1(Ref<Image> image, Color arch_color, Int arch_state) {
    Color gray = _locked_gray_color(0x49);
    _draw_char_screen_col(image, 7, 6, 0x59, gray);
    _draw_char_screen_col(image, 7, 7, 0x5A, gray);
    for (Int c = 8; c < 16; ++c) {
        _draw_char_screen_col(image, 7, c, 0x49, gray);
    }
    _draw_char_screen_col(image, 7, 16, 0x5B, gray);
    _draw_char_screen_col(image, 7, 17, 0x5C, gray);
    // Schienenreihen mit gelbem Mittelband (Spalten 8-15); die drei per
    // Original-POKE eingesetzten Sonderzeichen ueberschreiben einzelne
    // $49-Zellen an festen Positionen (POKE1432/1672->row9/15,col8=$A5;
    // POKE1558->row12,col14=$A4), behalten aber die gelbe Farbe bei.
    Dictionary special_cells = dict({{"9,8"_s, 0xA5}, {"15,8"_s, 0xA5}, {"12,14"_s, 0xA4}});
    // **Das vierte Zeichen (Abweichung Nr. 300).** `twnm` Z. 6220
    // `POKE1598,163` setzt es erst, wenn beim Fund der magischen Tuer die
    // MAG. RUESTUNG getragen wird -- es steht direkt UNTER dem
    // Schluesselloch aus Z. 6206 (1598 - 1024 = 574 -> Bildschirmzeile 14,
    // Spalte 14) und traegt dieselbe gelbe Farbe. Am 2026-09-12 in VICE
    // gemessen; Burg Kroloc hat dort keinen Gegenpart.
    if (arch_state == ARCH_KEYHOLE) {
        special_cells.set("13,14"_s, 0xA3);
    }
    // **Nach dem Oeffnen ist die Mitte LEER** (Abweichung Nr. 300,
    // zweiter Teil): `twnp` Z. 6210 schreibt `SPC(8)"        "` in neun
    // Zeilen -- genau die Spalten 8-15. Rahmen (Spalten 6/7 und 16/17)
    // und obere Kante bleiben stehen, die drei Zierzeichen verschwinden
    // mit der Fuellung. Am 2026-09-12 in Burg Kroloc gemessen.
    bool mitte_offen = arch_state == ARCH_OPENED;
    if (mitte_offen) {
        special_cells.clear();
    }
    for (Int row = 8; row < 17; ++row) {
        _draw_char_screen_col(image, row, 6, 0x49, gray);
        _draw_char_screen_col(image, row, 7, 0x49, gray);
        for (Int c = 8; c < 16; ++c) {
            if (mitte_offen) {
                _draw_char_screen_col(image, row, c, SPACE_CHAR);
                continue;
            }
            String key = "%d,%d"_s % array({row, c});
            Int char_code = special_cells.get(key, 0x49).to<Int>();
            _draw_char_screen_col(image, row, c, char_code, arch_color);
        }
        _draw_char_screen_col(image, row, 16, 0x49, gray);
        _draw_char_screen_col(image, row, 17, 0x49, gray);
    }
    _draw_char_screen_col(image, 17, 6, 0x49, gray);
    _draw_char_screen_col(image, 17, 7, 0x4C, gray);
    for (Int c = 8; c < 16; ++c) {
        _draw_char_screen_col(image, 17, c, 0x20);
    }
    _draw_char_screen_col(image, 17, 16, 0x4D, gray);
    _draw_char_screen_col(image, 17, 17, 0x49, gray);
    _draw_char_screen_col(image, 18, 6, 0x4C, gray);
    for (Int c = 7; c < 17; ++c) {
        _draw_char_screen_col(image, 18, c, 0x20);
    }
    _draw_char_screen_col(image, 18, 17, 0x4D, gray);
}

// Kleine Hilfsfunktion: liefert die bereits im Atlas hinterlegte
// Basiskeil-Farbe ($0B) fuer den gegebenen Zeichencode, damit
// _draw_locked_overlay_ring1() nicht die Farbkonstante der Atlas-Datei
// dupliziert.
Color DungeonStampRenderer::_locked_gray_color(Int char_code) {
    return _glyph_color_by_char().get(char_code, _wall_color()).to<Color>();
}

// Unbedingte Basiskeil-Zeichnung ($C114/$C122, siehe Analysedokument
// Abschnitt 3a) -- laeuft laut Original VOR jeder der 15 Masken-Pruefungen,
// unabhaengig von jeder Sichtmaske. Formel per Live-Disassemblierung +
// Bildschirm-RAM-Abgleich hergeleitet (Screen-Spalten, vor Texturversatz):
// Zeile R=0..9 (obere Haelfte): Fuellung $49 Spalte[1,R], Eckzeichen $4A
// bei Spalte R+1 (links), $4B bei Spalte 22-R (rechts), Fuellung $49
// Spalte[22-R+1,22] (rechts, gespiegelt).
// Zeile R=10: wie oben, letzte Zeile der oberen Haelfte (nur $4A/$4B).
// Zeile R=11: erste Zeile der unteren Haelfte -- $4C bei Spalte 22-R,
// $4D bei Spalte R+1, beide Eckzeichen direkt nebeneinander (Spitze des
// Keils schliesst hier voll).
// Zeile R=12..21 (untere Haelfte): Fuellung $49 Spalte[1,21-R], Eckzeichen
// $4C bei Spalte 22-R, $4D bei Spalte R+1, Fuellung $49 Spalte[R+2,22].
void DungeonStampRenderer::_draw_base_wedge(Ref<Image> image) {
    for (Int row = 0; row < 22; ++row) {
        if (row <= 10) {
            Int edge = row + 1;
            for (Int c = 1, c_end = edge; c < c_end; ++c) {
                _draw_char_screen_col(image, row, c, 0x49);
            }
            _draw_char_screen_col(image, row, edge, 0x4A);
            Int mirror_edge = 22 - row;
            for (Int c = mirror_edge + 1; c < 23; ++c) {
                _draw_char_screen_col(image, row, c, 0x49);
            }
            _draw_char_screen_col(image, row, mirror_edge, 0x4B);
        } else {
            Int left_edge = 22 - row;
            for (Int c = 1, c_end = left_edge; c < c_end; ++c) {
                _draw_char_screen_col(image, row, c, 0x49);
            }
            _draw_char_screen_col(image, row, left_edge, 0x4C);
            Int right_edge = row + 1;
            for (Int c = right_edge + 1; c < 23; ++c) {
                _draw_char_screen_col(image, row, c, 0x49);
            }
            _draw_char_screen_col(image, row, right_edge, 0x4D);
        }
    }
}

void DungeonStampRenderer::_draw_char_screen_col(Ref<Image> image, Int row, Int screen_col, Int char_code, Variant color_override) {
    _draw_char(image, row, screen_col + SCREEN_COL_TO_TEXTURE_OFFSET, char_code, color_override);
}

void DungeonStampRenderer::_apply_op(Ref<Image> image, Dictionary op) {
    String op_type = op.get("type"_s, ""_s).to<String>();
    if (op_type == "char"_s) {
        _draw_char_screen_col(image, to_int(op["row"_s]), to_int(op["col"_s]), to_int(op["char"_s]));
    } else if (op_type == "fill_char"_s) {
        Int h = to_int(op["h"_s]);
        Int w = to_int(op["w"_s]);
        for (Int dr = 0, dr_end = h; dr < dr_end; ++dr) {
            for (Int dc = 0, dc_end = w; dc < dc_end; ++dc) {
                _draw_char_screen_col(image, to_int(op["row"_s]) + dr, to_int(op["col"_s]) + dc, to_int(op["char"_s]));
            }
        }
    } else if (op_type == "fill_color"_s) {
        // Original-Farb-RAM-Fuellung ohne Zeichenaenderung -- ohne
        // Original-Zeichen (Leerraum) unsichtbar (Textmodus-Hintergrund
        // bleibt schwarz), siehe Analysedokument Abschnitt 6. Kein
        // Effekt in dieser Portierung noetig.
    }
}

// Original-Hardware-Textmodus: jede Zeichenzelle ist UNDURCHSICHTIG --
// loescht immer zuerst die volle 8x8-Zelle auf Hintergrund, bevor das
// Zeichen (falls kein Leerzeichen) gezeichnet wird (siehe
// docs/kroloc_castle_stamp_renderer_analysis.md Abschnitt 6).
// `color_override`: optionaler Farb-Ersatz fuer diesen einen Aufruf, ohne
// die globale Atlas-Farbzuordnung des Zeichencodes zu aendern -- noetig
// fuer den magischen-Tuer-Bogen (siehe _draw_locked_overlay_ring1()), wo
// $49 (sonst durchgaengig dunkelgrau, siehe Basiskeil) im gelben
// Mittelbereich stattdessen gelb erscheinen muss.
void DungeonStampRenderer::_draw_char(Ref<Image> image, Int row, Int col, Int char_code, Variant color_override) {
    if (row < 0 || col < 0 || row >= idiv(image->get_height(), GLYPH_SIZE) || col >= idiv(image->get_width(), GLYPH_SIZE)) {
        return;
    }
    Int base_x = col * GLYPH_SIZE;
    Int base_y = row * GLYPH_SIZE;
    image->fill_rect(Rect2i(base_x, base_y, GLYPH_SIZE, GLYPH_SIZE), Color::BLACK);
    if (row < _last_char_grid().size() && col < _last_char_grid()[row].to<Array>().size()) {
        _last_char_grid()[row].to<Array>().set(col, char_code);
    }
    if (char_code == SPACE_CHAR || _glyph_atlas_cache() == nullptr) {
        return;
    }
    if (!_glyph_column_by_char().has(char_code)) {
        return;
    }
    Int atlas_column = _glyph_column_by_char()[char_code].to<Int>();
    Color draw_color =
        color_override != nullptr ? color_override.to<Color>() : _glyph_color_by_char().get(char_code, _wall_color()).to<Color>();
    for (Int y = 0; y < GLYPH_SIZE; ++y) {
        for (Int x = 0; x < GLYPH_SIZE; ++x) {
            Color pixel = _glyph_atlas_cache()->get_pixel(atlas_column * GLYPH_SIZE + x, y);
            if (pixel.a > 0.5) {
                image->set_pixel(base_x + x, base_y + y, draw_color);
            }
        }
    }
}

// Der kleine Raum hinter der Sonderkachel 5 (`twnm`/`twnp` Z. 5600, Nr. 376):
// `POKE833,0:POKE834,1:POKE838,1:POKE843,1:POKE839,1:POKE844,1:SYS49650` --
// eine Zelle Tiefe, ringsum Wand. Die Karte spielt dabei keine Rolle. Die
// uebrigen Maskenzellen liegen hinter der Rueckwand.
Ref<ImageTexture> DungeonStampRenderer::render_special_room_view() {
    Dictionary mask;
    for (String mask_key : MASK_ORDER()) {
        mask.set(mask_key.split("_"_s)[0], true);
    }
    mask.set(FRONT_MASK_KEYS()[0], false);
    return render_viewport(mask, true);
}

// `light_rows`: wie viele Zeilen Tageslicht schon stehen (0-9).
Ref<ImageTexture> DungeonStampRenderer::render_exit_view(Int light_rows) {
    Dictionary walls;
    for (String mask_key : MASK_ORDER()) {
        walls.set(mask_key.split("_"_s)[0], true);
    }
    Ref<ImageTexture> view = render_viewport(walls, true, dict({{1, DungeonCellData::DOOR}}), DEFAULT_LOCKED_ARCH_COLOR_INDEX, ARCH_CLOSED);
    Ref<Image> image = view->get_image();
    for (Int index = 0, index_end = mini(light_rows, EXIT_LIGHT_ROWS); index < index_end; ++index) {
        Int code = index < EXIT_SKY_ROWS ? EXIT_SKY_COLOR_CODE : EXIT_GROUND_COLOR_CODE;
        for (Int column = 0; column < EXIT_COLUMNS; ++column) {
            _draw_char_screen_col(
                image, EXIT_FIRST_ROW + index, EXIT_FIRST_SCREEN_COLUMN + column, EXIT_FILL_CHAR, C64Palette::petscii(code));
        }
    }
    return ImageTexture::create_from_image(image);
}

const TypedArray<Int>& DungeonStampRenderer::SHARD_FALLING_CODES() {
    static const TypedArray<Int> value = array_of<Int>({0xA6, 0xA7, 0xA8, 0xA9});
    return value;
}

const TypedArray<Int>& DungeonStampRenderer::SHARD_REVEAL_CODES() {
    static const TypedArray<Int> value = array_of<Int>({0xAA, 0xAB, 0xAC, 0xAD});
    return value;
}

// Z. 5540/5552 `{98}{D1}{D2}` bzw. `{D3}{D4}` -- der Ziegelverband der
// Ring-2-Wand in Grau. Er alterniert zeilenweise, und die Zuordnung ist
// **keine Annahme**: die Stempelmaske `0342` (Ring 2 FRONT, Wand) zeichnet
// in wall_stamp_table.json genau dieselben vier Codes an dieselben Spalten
// -- `0x51/0x52` auf geraden Fensterzeilen (6, 8, 10, 12, 14), `0x53/0x54`
// auf ungeraden. Beide Originalzeilen fuegen sich zellgenau in dieses
// Muster ein (Bildschirmzeile 7 -> `{D1}{D2}`, Zeile 8 -> `{D3}{D4}`, ...
// bis Zeile 14).
//
// Das heisst zugleich: was das Original hier "wiederherstellt", ist genau
// der Hintergrund, den die Maske ohnehin gezeichnet hat. Die Ueberlagerung
// bildet die Zeilen trotzdem woertlich nach, statt sich auf den
// durchscheinenden Untergrund zu verlassen -- der Spieler steht auf einer
// LOCKED-Zelle und kann sich vor dem `BENUTZE` drehen, und dann malt das
// Original diese Ziegel auch ueber einen Blick, in dem gar keine Ring-2-
// Wand steht.
TypedArray<Int> DungeonStampRenderer::shard_wall_codes(Int row) {
    if (row % 2 == 0) {
        return array_of<Int>({0x51, 0x52});
    }
    return array_of<Int>({0x53, 0x54});
}

Ref<Image> DungeonStampRenderer::_create_shard_overlay_image() {
    Ref<Image> image = Image::create(22 * GLYPH_SIZE, 22 * GLYPH_SIZE, false, Image::FORMAT_RGBA8);
    image->fill(Color(0.0, 0.0, 0.0, 0.0));
    return image;
}

// Zeichnet ein 2x2-Zeichenpaar in die Splitterspalten. `codes` ist
// [links oben, rechts oben, links unten, rechts unten].
void DungeonStampRenderer::_draw_shard_block(Ref<Image> image, Int top_row, TypedArray<Int> codes) {
    _draw_char_screen_col(image, top_row, SHARD_SCREEN_COLUMN, codes[0]);
    _draw_char_screen_col(image, top_row, SHARD_SCREEN_COLUMN + 1, codes[1]);
    _draw_char_screen_col(image, top_row + 1, SHARD_SCREEN_COLUMN, codes[2]);
    _draw_char_screen_col(image, top_row + 1, SHARD_SCREEN_COLUMN + 1, codes[3]);
}

// Z. 5524, zweiter Teil: `SPC(11)"{05}{12}*+{11}{9D}{9D},-"` nach drei
// `{11}` ab HOME -- das Erscheinungsbild in den Bildschirmzeilen 3/4, also
// genau dort, wo der Fall im ersten Schritt einsetzt und es ueberschreibt.
Ref<ImageTexture> DungeonStampRenderer::render_shard_reveal_overlay() {
    _ensure_loaded();
    Ref<Image> image = _create_shard_overlay_image();
    _draw_shard_block(image, SHARD_FIRST_TOP_ROW, SHARD_REVEAL_CODES());
    return ImageTexture::create_from_image(image);
}

// Z. 5540/5542, ein Schritt der Fallbewegung. `step` zaehlt ab 0
// (Originalschleife `I = step + 3`).
//
// Die Zeile raeumt IMMER erst die Zeile ueber dem neuen Splitterplatz
// (`SPC(11)"  "` -- dort stand im Schritt davor seine obere Haelfte) und
// stellt darin ab `I>7` den Ziegelverband wieder her; erst danach zeichnet
// Z. 5542 den Splitter eine Zeile tiefer. Dieselbe Reihenfolge hier.
Ref<ImageTexture> DungeonStampRenderer::render_shard_descent_overlay(Int step) {
    _ensure_loaded();
    Ref<Image> image = _create_shard_overlay_image();
    Int clamped_step = clampi(step, 0, SHARD_DESCENT_STEPS - 1);
    Int top_row = SHARD_FIRST_TOP_ROW + clamped_step;
    Int cleared_row = top_row - 1;
    if (cleared_row >= SHARD_WALL_FIRST_RESTORED_ROW) {
        TypedArray<Int> codes = shard_wall_codes(cleared_row);
        _draw_char_screen_col(image, cleared_row, SHARD_SCREEN_COLUMN, codes[0]);
        _draw_char_screen_col(image, cleared_row, SHARD_SCREEN_COLUMN + 1, codes[1]);
    } else {
        _draw_char_screen_col(image, cleared_row, SHARD_SCREEN_COLUMN, SPACE_CHAR);
        _draw_char_screen_col(image, cleared_row, SHARD_SCREEN_COLUMN + 1, SPACE_CHAR);
    }
    _draw_shard_block(image, top_row, SHARD_FALLING_CODES());
    return ImageTexture::create_from_image(image);
}

// Z. 5552 `PRINTLEFT$(D$,14)SPC(11)"{98}{D1}{D2}{11}{9D}{9D}{D3}{D4}"` --
// der Abschluss. Er zeichnet KEIN liegendes Bild: er legt den Ziegelverband
// ueber die letzte Splitterposition (Bildschirmzeilen 13/14) und loescht
// den Splitter damit vom Schirm. Das ist auch die Aussage der Zeile
// darueber -- "DU NIMMST DEN SPLITTER!".
Ref<ImageTexture> DungeonStampRenderer::render_shard_taken_overlay() {
    _ensure_loaded();
    Ref<Image> image = _create_shard_overlay_image();
    Int top_row = SHARD_LAST_TOP_ROW;
    TypedArray<Int> upper = shard_wall_codes(top_row);
    TypedArray<Int> lower = shard_wall_codes(top_row + 1);
    _draw_shard_block(image, top_row, array_of<Int>({upper[0], upper[1], lower[0], lower[1]}));
    return ImageTexture::create_from_image(image);
}

// Z. 5621 `PRINT"{13}{11}{11}{11}"SPC(11)"{12}{9F}&'{11}{9D}{9D}()"` --
// der Splitter, wie er beim Betreten des Schatzlagers noch an der Decke
// haengt (Abweichung Nr. 242).
//
// Dieselben vier Bildschirmcodes und dieselbe Stelle wie der erste
// Fallschritt: `{12}{9F}` statt `{9F}{12}` ist nur die umgekehrte
// Reihenfolge von RVS und Farbbyte, die Wirkung ist gleich. Der Unterschied
// zu render_shard_descent_overlay(0) ist, dass hier nichts geraeumt wird --
// es faellt ja noch nichts.
//
// Damit haengt die ganze Bildfolge der Schatzhoehle zusammen: der Splitter
// haengt an dieser Stelle (Z. 5621), wird dort weiss und massiver, wenn er
// auf den Ton antwortet (Z. 5524), und faellt von dort los (Z. 5540).
Ref<ImageTexture> DungeonStampRenderer::render_shard_ceiling_overlay() {
    _ensure_loaded();
    Ref<Image> image = _create_shard_overlay_image();
    _draw_shard_block(image, SHARD_FIRST_TOP_ROW, SHARD_FALLING_CODES());
    return ImageTexture::create_from_image(image);
}

static const ClassBinder<DungeonStampRenderer> binder_DungeonStampRenderer(
    "DungeonStampRenderer", "res://scripts/dungeon3d/dungeon_stamp_renderer.gd", [](ClassInfo&) {

    });

}  // namespace ddd
