// Uebersetzt aus tests/test_dungeon_locked_arch_colour.gd
#include "tests/suite.h"

#include "game/dungeon3d/dungeon_catalog.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_stamp_renderer.h"
#include "game/ui/c64_palette.h"

namespace ddd {

// Abweichung Nr. 104: das Mittelband der Tuergrafik (Original Z. 6202)
// traegt in den beiden 3D-Dungeons VERSCHIEDENE Farbbytes:
//
//   twnm 6202 FORI=1TO9:PRINT…"{C9}{C9}{9E}{C9}…{97}{C9}{C9}":NEXT   {9E} gelb
//   twnp 6202 FORI=1TO9:PRINT…"{C9}{C9}{95}{C9}…{97}{C9}{C9}":NEXT   {95} braun
//
// Der Port malte in beiden Faellen dasselbe, fest verdrahtete Gelb.
//
// Geprueft wird die REGEL ("die Bogenfarbe kommt aus den Kartendaten des
// jeweiligen Dungeons"), nicht ein RGB-Wert. Das bewegliche Pruefmass ist
// `test_two_dungeons_do_not_share_one_arch_colour()`: solange beide
// Kartendateien denselben Index tragen, ist jede Behauptung ueber die
// Herkunft der Farbe wertlos.
class TestDungeonLockedArchColour : public McpTestSuite {
    DDD_CLASS(TestDungeonLockedArchColour, McpTestSuite)
public:
    static constexpr Int COLOUR_INDEX_YELLOW = 7;
    static constexpr Int COLOUR_INDEX_BROWN = 9;

    String suite_name() override;
    Ref<DungeonMapData> _map(String dungeon_id);
    void test_the_treasure_cave_arch_is_yellow_like_line_6202();
    void test_the_kroloc_arch_is_brown_like_line_6202();
    void test_two_dungeons_do_not_share_one_arch_colour();
    void test_the_arch_colour_comes_from_the_project_palette();
    void test_the_renderer_actually_uses_the_index();
    void test_without_a_door_the_index_changes_nothing();
};

String TestDungeonLockedArchColour::suite_name() {
    return "dungeon_locked_arch_colour"_s;
}

Ref<DungeonMapData> TestDungeonLockedArchColour::_map(String dungeon_id) {
    Ref<DungeonMapData> map = make<DungeonCatalog>()->load_by_id(dungeon_id);
    assert_true(map != nullptr, "Karte %s nicht ladbar"_s % dungeon_id);
    return map;
}

void TestDungeonLockedArchColour::test_the_treasure_cave_arch_is_yellow_like_line_6202() {
    assert_eq(_map("schatzhoehle"_s)->locked_arch_color_index, COLOUR_INDEX_YELLOW);
}

void TestDungeonLockedArchColour::test_the_kroloc_arch_is_brown_like_line_6202() {
    assert_eq(_map("kroloc_castle"_s)->locked_arch_color_index, COLOUR_INDEX_BROWN);
}

// Bewegliches Pruefmass: die beiden Werte muessen sich unterscheiden. Ein
// gemeinsamer Standardwert wuerde beide Tests oben erfuellen, sobald
// jemand den Default aendert -- dieser hier wird dann rot.
void TestDungeonLockedArchColour::test_two_dungeons_do_not_share_one_arch_colour() {
    assert_true(
        [&] {
            const Int part1 = _map("schatzhoehle"_s)->locked_arch_color_index;
            const Int part2 = _map("kroloc_castle"_s)->locked_arch_color_index;
            return part1 != part2;
        }(),
        "Beide Dungeons haetten dieselbe Bogenfarbe -- im Original nicht (Z. 6202)"_s);
}

// Die Farbe wird ueber C64Palette aufgeloest, nicht ueber eine eigene
// Tabelle -- das verbindliche Profil des Projekts ist dschwen (Nr. 65).
void TestDungeonLockedArchColour::test_the_arch_colour_comes_from_the_project_palette() {
    assert_eq(C64Palette::color(COLOUR_INDEX_YELLOW), Color8(184, 199, 111), "dschwen $07"_s);
    assert_eq(C64Palette::color(COLOUR_INDEX_BROWN), Color8(67, 57, 0), "dschwen $09"_s);
}

// Der Renderer darf die Farbe nicht ignorieren: derselbe Bogen, zweimal
// gezeichnet, muss sich bei verschiedenem Index UNTERSCHEIDEN. Ohne diesen
// Test waere ein durchgereichter, aber ungenutzter Parameter gruen.
void TestDungeonLockedArchColour::test_the_renderer_actually_uses_the_index() {
    Dictionary ladder_tiles = dict({{1, DungeonCellData::LOCKED}});
    Ref<ImageTexture> yellow =
        DungeonStampRenderer::render_viewport(Dictionary(), true, ladder_tiles, COLOUR_INDEX_YELLOW, DungeonStampRenderer::ARCH_CLOSED);
    Ref<ImageTexture> brown =
        DungeonStampRenderer::render_viewport(Dictionary(), true, ladder_tiles, COLOUR_INDEX_BROWN, DungeonStampRenderer::ARCH_CLOSED);
    assert_true(yellow != nullptr && brown != nullptr, "Renderer lieferte keine Textur"_s);
    assert_false(
        yellow->get_image()->get_data() == brown->get_image()->get_data(),
        "Gelber und brauner Bogen ergeben dasselbe Bild -- der Index wird nicht benutzt"_s);
}

// Gegenprobe zum vorigen Test: OHNE Tuerbogen (kein LOCKED vor dem Spieler)
// darf der Index gar nichts aendern. Sonst faerbte er versehentlich mehr als
// das Mittelband.
void TestDungeonLockedArchColour::test_without_a_door_the_index_changes_nothing() {
    Ref<ImageTexture> yellow = DungeonStampRenderer::render_viewport(Dictionary(), true, Dictionary(), COLOUR_INDEX_YELLOW);
    Ref<ImageTexture> brown = DungeonStampRenderer::render_viewport(Dictionary(), true, Dictionary(), COLOUR_INDEX_BROWN);
    assert_true(
        yellow->get_image()->get_data() == brown->get_image()->get_data(),
        "Der Bogenindex faerbt auch ohne Tuer -- er wirkt auf zu viel"_s);
}

static const ClassBinder<TestDungeonLockedArchColour> binder_TestDungeonLockedArchColour(
    "TestDungeonLockedArchColour", "res://tests/test_dungeon_locked_arch_colour.gd", [](ClassInfo& c) {
        c.test(
            "test_the_treasure_cave_arch_is_yellow_like_line_6202",
            &TestDungeonLockedArchColour::test_the_treasure_cave_arch_is_yellow_like_line_6202);
        c.test("test_the_kroloc_arch_is_brown_like_line_6202", &TestDungeonLockedArchColour::test_the_kroloc_arch_is_brown_like_line_6202);
        c.test(
            "test_two_dungeons_do_not_share_one_arch_colour", &TestDungeonLockedArchColour::test_two_dungeons_do_not_share_one_arch_colour);
        c.test(
            "test_the_arch_colour_comes_from_the_project_palette",
            &TestDungeonLockedArchColour::test_the_arch_colour_comes_from_the_project_palette);
        c.test("test_the_renderer_actually_uses_the_index", &TestDungeonLockedArchColour::test_the_renderer_actually_uses_the_index);
        c.test(
            "test_without_a_door_the_index_changes_nothing", &TestDungeonLockedArchColour::test_without_a_door_the_index_changes_nothing);
    });

}  // namespace ddd
