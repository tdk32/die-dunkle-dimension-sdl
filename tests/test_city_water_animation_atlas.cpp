// Uebersetzt aus tests/test_city_water_animation_atlas.gd
#include "tests/suite.h"

#include "game/map/map_tileset_builder.h"

namespace ddd {

// Abweichung Nr. 272: der Versatz in der Wasseranimation der Städte.
//
// **Die Animation des Originals ist eine Zeichensatzrotation**, live aus dem
// laufenden Spiel disassembliert (Custom-IRQ ab `$1000`):
//
//     101B DEC $033C : BNE $1018        ; nur jeder 12. IRQ
//     1025 LDX #$08 : LDA #$0F : STA $A7 : LDA #$0A : STA $A8
//     1031 LDA ($A7),Y : STA $02BF,X    ; unterste Zeile jedes Zeichens sichern
//     1044 LDX #$3F : ... : DEC $A7     ; 64-Byte-Block um EIN Byte nach unten
//     1052 LDA $02C5 : STA $0A08        ; Zeichen 65 <- unterste Zeile von 67
//     ...                               ; 66<-68, 67<-65, 68<-66, 69-72 aus sich selbst
//
// Jedes Zeichen scrollt also um genau eine Pixelzeile nach unten, und oben
// kommt die unterste Zeile seines Partnerzeichens nach. Daraus folgt eine
// Regel, die kein Bildvergleich braucht:
//
// **In jedem 8x8-Zeichen einer animierten Kachel muss Pixelzeile `y` des
// Frames `f+1` gleich Pixelzeile `y-1` des Frames `f` sein.**
//
// Genau daran ist der Atlas bis zum 2026-09-07 gescheitert -- an 1216 von
// 8064 Vergleichen (mit dem alten Atlas gegengeprobt). Die Ursache stand in
// `tools/extract_city_water_lava_animation.py`: dort war
// `CHARSET_HEADER_SIZE = 2`, obwohl `load_prg()` den PRG-Ladeadress-Header
// schon abschneidet. Simuliert und zurückgeschrieben wurde also zwei Bytes
// versetzt, gerendert (`draw_tile`) ohne Versatz -- in jedem Zeichen blieben
// die zwei obersten Pixelzeilen auf dem Basisframe stehen, während die
// unteren sechs liefen. Am Gerät sah das aus wie eine Kachel, die in sich
// zerreißt, und genau so hat der Auftraggeber es am 2026-09-06 gemeldet.
//
// Frame 0 war richtig (er kommt aus `draw_tile`), die Frames 1-15 nicht --
// ein Prüfmaß auf das Standbild hätte den Fehler deshalb nie gesehen.
//
// Die Weltkarte und der Kampfbildschirm sind NICHT betroffen: ihre
// Extraktoren erben `CHARSET_HEADER_SIZE` aus
// `extract_world_tiles`/`extract_combat_tiles`, wo die Zeichensatzdatei
// **mit** Header gelesen wird. Dieselbe Zahl war dort richtig.
class TestCityWaterAnimationAtlas : public McpTestSuite {
    DDD_CLASS(TestCityWaterAnimationAtlas, McpTestSuite)
public:
    inline static const String ATLAS_PATH = "res://assets/generated/cities/city_tiles.png"_s;
    // `CityTileCatalog.ROWS_PER_CITY_BLOCK` -- Basiszeile plus 15 Animationszeilen.
    static constexpr Int ROWS_PER_BLOCK = 16;
    static constexpr Int TILE_SIZE = 16;
    static constexpr Int CHARACTER_SIZE = 8;

    String suite_name() override;
    Ref<Image> _atlas_image();
    PackedInt32Array _row_bytes(Ref<Image> image, Int tile_id, Int atlas_row, Vector2i quadrant, Int y);
    void test_every_animation_frame_is_the_previous_one_scrolled_by_one_row();
    void test_the_water_tile_really_changes_between_frames();
    void test_the_base_frame_is_not_empty();
};

String TestCityWaterAnimationAtlas::suite_name() {
    return "city_water_animation_atlas"_s;
}

// CACHE_MODE_IGNORE_DEEP fängt den Ressourcencache des Editors ab; gegen
// eine veraltete `.ctex` hilft nur `filesystem_manage(op="scan")` (nicht
// `op="reimport"`), siehe MEMORY-Eintrag zur Reimport-Falle.
Ref<Image> TestCityWaterAnimationAtlas::_atlas_image() {
    Ref<Texture2D> texture = cast<Texture2D>(ResourceLoader::load(ATLAS_PATH, "Texture2D"_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    if (texture == nullptr) {
        return nullptr;
    }
    return texture->get_image();
}

PackedInt32Array TestCityWaterAnimationAtlas::_row_bytes(Ref<Image> image, Int tile_id, Int atlas_row, Vector2i quadrant, Int y) {
    PackedInt32Array out;
    Int origin_x = tile_id * TILE_SIZE + quadrant.x * CHARACTER_SIZE;
    Int origin_y = atlas_row * TILE_SIZE + quadrant.y * CHARACTER_SIZE + y;
    for (Int x = 0; x < CHARACTER_SIZE; ++x) {
        out.append(image->get_pixel(origin_x + x, origin_y).to_rgba32());
    }
    return out;
}

// Die Rotationsregel, über alle acht Stadtblöcke und alle vier animierten
// Kacheln. `frame_counts` stammt aus derselben Tabelle, die der Renderer
// benutzt -- ein Frame jenseits davon gehört der Kachel nicht mehr.
void TestCityWaterAnimationAtlas::test_every_animation_frame_is_the_previous_one_scrolled_by_one_row() {
    Ref<Image> image = _atlas_image();
    assert_true(image != nullptr, "der Stadt-Atlas ist ladbar"_s);
    if (image == nullptr) {
        return;
    }
    Int blocks = idiv(image->get_height(), ROWS_PER_BLOCK * TILE_SIZE);
    assert_eq(blocks, 8, "acht Städte/Burg je 16 Atlaszeilen"_s);
    Int violations = 0;
    Int comparisons = 0;
    String first_failure = ""_s;
    for (Int tile_id : each<Int>(MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS().keys())) {
        Int frame_count = MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS()[tile_id].to<Int>();
        for (Int block = 0, block_end = blocks; block < block_end; ++block) {
            Int base = block * ROWS_PER_BLOCK;
            for (Int frame = 0, frame_end = frame_count - 1; frame < frame_end; ++frame) {
                for (Int quadrant_x = 0; quadrant_x < 2; ++quadrant_x) {
                    for (Int quadrant_y = 0; quadrant_y < 2; ++quadrant_y) {
                        Vector2i quadrant = Vector2i(quadrant_x, quadrant_y);
                        for (Int y = 1; y < CHARACTER_SIZE; ++y) {
                            comparisons += 1;
                            PackedInt32Array current = _row_bytes(image, tile_id, base + frame + 1, quadrant, y);
                            PackedInt32Array previous = _row_bytes(image, tile_id, base + frame, quadrant, y - 1);
                            if (current == previous) {
                                continue;
                            }
                            violations += 1;
                            if (first_failure.is_empty()) {
                                first_failure = "Kachel %d, Block %d, Frame %d->%d, Quadrant %s, Pixelzeile %d"_s
                                                % array({tile_id, block, frame, frame + 1, quadrant, y});
                            }
                        }
                    }
                }
            }
        }
    }
    assert_gt(comparisons, 3000, "die Prüfung hat wirklich alle Frames gesehen"_s);
    assert_eq(
        violations, 0,
        ("die Zeichensatzrotation des Originals ist verletzt (%d von %d Vergleichen), "_s
         + "zuerst bei %s -- siehe CHARSET_HEADER_SIZE in "_s + "tools/extract_city_water_lava_animation.py"_s)
            % array({violations, comparisons, first_failure}));
}

// Das bewegliche Gegenstück: die OBERSTE Pixelzeile bewegt sich. Ohne das
// wäre der Test oben auch bei einem Atlas grün, in dem alle Frames
// identisch sind -- dort ist "Zeile y gleich Zeile y-1 des Vorframes"
// ebenfalls erfüllt, sobald die Kachel waagerecht gestreift ist.
//
// Und es ist genau die Zeile, die der alte Atlas stillstehen ließ: die
// Gegenprobe mit dem Stand vor dem 2026-09-07 meldet hier "die
// Wasserkachel muss sich zwischen den Frames bewegen".
void TestCityWaterAnimationAtlas::test_the_water_tile_really_changes_between_frames() {
    Ref<Image> image = _atlas_image();
    assert_true(image != nullptr);
    if (image == nullptr) {
        return;
    }
    Int frame_count = MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS()[0].to<Int>();
    Int moving = 0;
    for (Int block = 0; block < 8; ++block) {
        Int base = block * ROWS_PER_BLOCK;
        for (Int frame = 0, frame_end = frame_count - 1; frame < frame_end; ++frame) {
            PackedInt32Array a = _row_bytes(image, 0, base + frame, Vector2i::ZERO, 0);
            PackedInt32Array b = _row_bytes(image, 0, base + frame + 1, Vector2i::ZERO, 0);
            if (a != b) {
                moving += 1;
            }
        }
    }
    assert_gt(moving, 0, "die Wasserkachel muss sich zwischen den Frames bewegen"_s);
}

// Und der Bestand: Frame 0 jeder animierten Kachel ist unverändert das
// Standbild aus `draw_tile()`. Es ist die einzige Zeile, die auch vor der
// Korrektur richtig war -- und die einzige, die ein Prüfmaß auf das
// Standbild je berührt hätte.
void TestCityWaterAnimationAtlas::test_the_base_frame_is_not_empty() {
    Ref<Image> image = _atlas_image();
    assert_true(image != nullptr);
    if (image == nullptr) {
        return;
    }
    for (Int tile_id : each<Int>(MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS().keys())) {
        for (Int block = 0; block < 8; ++block) {
            Int lit = 0;
            Int base_y = block * ROWS_PER_BLOCK * TILE_SIZE;
            for (Int y = 0; y < TILE_SIZE; ++y) {
                for (Int x = 0; x < TILE_SIZE; ++x) {
                    if (image->get_pixel(tile_id * TILE_SIZE + x, base_y + y).a > 0.0) {
                        if (image->get_pixel(tile_id * TILE_SIZE + x, base_y + y).get_v() > 0.1) {
                            lit += 1;
                        }
                    }
                }
            }
            assert_gt(lit, 0, "Kachel %d, Block %d: Frame 0 ist leer"_s % array({tile_id, block}));
        }
    }
}

static const ClassBinder<TestCityWaterAnimationAtlas> binder_TestCityWaterAnimationAtlas(
    "TestCityWaterAnimationAtlas", "res://tests/test_city_water_animation_atlas.gd", [](ClassInfo& c) {
        c.test(
            "test_every_animation_frame_is_the_previous_one_scrolled_by_one_row",
            &TestCityWaterAnimationAtlas::test_every_animation_frame_is_the_previous_one_scrolled_by_one_row);
        c.test(
            "test_the_water_tile_really_changes_between_frames",
            &TestCityWaterAnimationAtlas::test_the_water_tile_really_changes_between_frames);
        c.test("test_the_base_frame_is_not_empty", &TestCityWaterAnimationAtlas::test_the_base_frame_is_not_empty);
    });

}  // namespace ddd
