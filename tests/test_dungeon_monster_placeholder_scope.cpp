// Uebersetzt aus tests/test_dungeon_monster_placeholder_scope.gd
#include "tests/suite.h"

#include "game/dungeon3d/dungeon_monster_graphics.h"
#include "game/dungeon3d/dungeon_monster_stats.h"

namespace ddd {

// Wo der Debug-Platzhalter fuer Dungeonmonster noch gilt -- und wo laengst
// nicht mehr (Abweichung Nr. 122).
//
// `docs/dungeon_monster_to_combat_entry_mapping.md` Abschnitt 4 hielt 2026
// fest, die 64-Byte-Grafikbloecke aus `ddd.assm.prg` seien "bewusst NICHT
// in diesem Auftrag extrahiert" und Godot zeichne deshalb den
// `unresolved_placeholder`. Der Satz stand bis zum 2026-08-21 an vier
// Stellen weiter -- darunter im F3-Debugoverlay, wo ihn jeder Spieler
// sehen konnte ("graphics_id: 5 (Original, noch als Platzhalter
// gerendert)"), waehrend daneben die echte Grafik zu sehen war.
//
// Ein Negativbefund hat eine EBENE (siehe
// docs/port_vs_original_deviations.md Nr. 122). Diese Suite haelt beide
// Ebenen auseinander:
//
//   3D-Bildschirm  -> echte Grafik, seit der Extraktion der 26 Bloecke
//   Kampffeld      -> Platzhalter, weil ein 8x8-Zeichenblock fuer die
//                     feste Position $0610 kein Akteur im 11x11-Raster ist
class TestDungeonMonsterPlaceholderScope : public McpTestSuite {
    DDD_CLASS(TestDungeonMonsterPlaceholderScope, McpTestSuite)
public:
    String suite_name() override;
    void test_every_dungeon_monster_draws_a_real_extracted_graphic();
    void test_an_unknown_graphic_id_yields_nothing();
    void test_the_battlefield_has_no_dungeon_path_any_more();
    void test_the_battlefield_script_is_still_the_one_we_mean();
    void test_the_debug_overlay_no_longer_claims_a_placeholder();
};

String TestDungeonMonsterPlaceholderScope::suite_name() {
    return "dungeon_monster_placeholder_scope"_s;
}

// Die Regel: jedes der 32 Dungeonmonster loest im 3D-Bildschirm auf eine
// echte, aus dem Original extrahierte Grafik auf. Das ist die Aussage, die
// der alte Text bestritt.
void TestDungeonMonsterPlaceholderScope::test_every_dungeon_monster_draws_a_real_extracted_graphic() {
    TypedArray<String> without_graphic;
    for (Int index = 0; index < 32; ++index) {
        Dictionary stats = DungeonMonsterStats::get_stats(index);
        if (stats.is_empty()) {
            without_graphic.append("Index %d ohne Kampfwerte"_s % index);
            continue;
        }
        Int graphic_id = to_int(stats.get("graphic_id"_s, -1));
        Ref<AtlasTexture> texture = DungeonMonsterGraphics::build_texture(graphic_id);
        if (texture == nullptr) {
            without_graphic.append("Index %d -> graphic_id %d ohne Grafik"_s % array({index, graphic_id}));
        }
    }
    assert_eq(Array(without_graphic), Array(), "Monster ohne echte Grafik"_s);
}

// Bewegliches Pruefmass zum Test darueber. Waere `build_texture()`
// nachsichtig und lieferte fuer JEDE Zahl etwas, sagte der Test oben
// nichts. Eine unbekannte Grafik-ID muss `null` liefern.
void TestDungeonMonsterPlaceholderScope::test_an_unknown_graphic_id_yields_nothing() {
    assert_true(
        DungeonMonsterGraphics::build_texture(9999) == nullptr,
        "build_texture() liefert fuer jede beliebige ID etwas -- dann misst der Test daneben nichts"_s);
    assert_true(DungeonMonsterGraphics::build_texture(-1) == nullptr);
}

// Die andere Ebene gibt es nicht mehr. Als Nr. 122 geschrieben wurde, lebte
// im Kampffeld noch ein Dungeonzweig mit `is_debug_placeholder` -- er war
// unerreichbar und wurde am selben Tag entfernt (Nr. 127). Der Test bleibt
// als Waechter dagegen, dass jemand ihn wieder anlegt: ein Dungeonkampf
// gehoert in DungeonCombatState, nicht ins 11x11-Raster.
void TestDungeonMonsterPlaceholderScope::test_the_battlefield_has_no_dungeon_path_any_more() {
    String source = FileAccess::get_file_as_string("res://scripts/combat/combat_state.gd"_s);
    assert_false(
        source.contains("_build_dungeon_enemy_actors"_s), "der Dungeonzweig im Kampffeld ist zurueck -- siehe Abweichung Nr. 127"_s);
    assert_false(source.contains("\"is_debug_placeholder\": true"_s), "das Kampffeld setzt wieder einen Dungeon-Platzhalterakteur"_s);
}

// Bewegliches Pruefmass zum Test darueber: er darf nicht deshalb gruen
// sein, weil die Datei leer oder umbenannt ist.
void TestDungeonMonsterPlaceholderScope::test_the_battlefield_script_is_still_the_one_we_mean() {
    String source = FileAccess::get_file_as_string("res://scripts/combat/combat_state.gd"_s);
    assert_gt(source.length(), 20000, "combat_state.gd ist verdaechtig klein"_s);
    assert_true(source.contains("func _build_enemy_actors("_s), "die Aktorbildung fehlt"_s);
}

// Das sichtbare Etikett. Es darf die Grafik-ID weiterhin nennen -- nur
// nicht mehr behaupten, sie werde als Platzhalter gezeichnet.
void TestDungeonMonsterPlaceholderScope::test_the_debug_overlay_no_longer_claims_a_placeholder() {
    String source = FileAccess::get_file_as_string("res://scripts/dungeon3d/dungeon_3d_controller.gd"_s);
    TypedArray<String> overlay_lines;
    for (String line : source.split("\n"_s)) {
        String text = line;
        if (text.contains("lines.append(\"graphics_id:"_s)) {
            overlay_lines.append(text);
        }
    }
    assert_eq(overlay_lines.size(), 1, "genau eine graphics_id-Zeile erwartet"_s);
    String overlay = overlay_lines[0];
    assert_false(overlay.contains("Platzhalter"_s), overlay);
    // Bewegliches Pruefmass: die Zeile darf nicht einfach verschwinden --
    // dann waere der Test oben auch gruen und das Diagnosefeld weg.
    assert_true(overlay.contains("graphic_id"_s), "die Zeile nennt die ID nicht mehr"_s);
}

static const ClassBinder<TestDungeonMonsterPlaceholderScope> binder_TestDungeonMonsterPlaceholderScope(
    "TestDungeonMonsterPlaceholderScope", "res://tests/test_dungeon_monster_placeholder_scope.gd", [](ClassInfo& c) {
        c.test(
            "test_every_dungeon_monster_draws_a_real_extracted_graphic",
            &TestDungeonMonsterPlaceholderScope::test_every_dungeon_monster_draws_a_real_extracted_graphic);
        c.test("test_an_unknown_graphic_id_yields_nothing", &TestDungeonMonsterPlaceholderScope::test_an_unknown_graphic_id_yields_nothing);
        c.test(
            "test_the_battlefield_has_no_dungeon_path_any_more",
            &TestDungeonMonsterPlaceholderScope::test_the_battlefield_has_no_dungeon_path_any_more);
        c.test(
            "test_the_battlefield_script_is_still_the_one_we_mean",
            &TestDungeonMonsterPlaceholderScope::test_the_battlefield_script_is_still_the_one_we_mean);
        c.test(
            "test_the_debug_overlay_no_longer_claims_a_placeholder",
            &TestDungeonMonsterPlaceholderScope::test_the_debug_overlay_no_longer_claims_a_placeholder);
    });

}  // namespace ddd
