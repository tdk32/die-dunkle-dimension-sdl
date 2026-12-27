// Uebersetzt aus tests/test_crystal_shard_descent.gd
#include "tests/suite.h"

#include "game/audio/original_audio_controller.h"
#include "game/audio/original_sound_effect_state.h"
#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/core/original_timing.h"
#include "game/dragon_lair/sheila_rescue_sequence.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_door_service.h"
#include "game/dungeon3d/dungeon_item_use_service.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/dungeon_stamp_renderer.h"
#include "game/dungeon3d/dungeon_turn_processor.h"
#include "game/dungeon3d/dungeon_turn_result.h"
#include "game/dungeon3d/kroloc_crypt_combat_service.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/quest_item_state.h"
#include "game/quests/world_flag_catalog.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Abweichung Nr. 241.5: die Splitter-Szene der Schatzhoehle (`twnm`
// Z. 5510-5552) gab im Port alle vier Saetze auf einmal aus -- ohne die
// drei Bilder, ohne die Fallbewegung und ohne die zwei Wartepaare.
//
//   5510 SYS5681:PRINT"{9C}DU SPIELST EINEN{13}":SYS5681:PRINT"TON AN.{13}
//   5520 SYS6041:...:POKES+4,17
//   5522 FORI=0TO444:NEXT:POKES+4,16:FORI=0TO500:NEXT
//   5524 SYS5681:PRINT"{9E}DER SPLITTER{13}":SYS5681:PRINT"REAGIERT!{13}
//        {11}{11}{11}"SPC(11)"{05}{12}*+{11}{9D}{9D},-
//   5530 SYS6041:...:POKES+4,13
//   5532 FORI=0TO444:NEXT:POKES+4,32:FORI=0TO500:NEXT
//   5534 SYS5681:PRINT"{9F}ER SCHWEBT{13}":SYS5681:PRINT"HERAB!{13}
//   5540 FORI=3TO13:PRINTLEFT$(D$,I)SPC(11)"  ";:IFI>7THEN
//        PRINT"{98}{9D}{9D}{D1}{D2}";:IFI/2>INT(I/2)THENPRINT"{9D}{9D}{D3}{D4}";
//   5542 PRINT"{11}{9D}{9D}{9F}{12}&'{11}{9D}{9D}()":FORJ=0TO444:NEXTJ,I
//   5550 SYS5681:SYS5681:PRINT"{9E}DU NIMMST DEN{13}":SYS5681:PRINT"SPLITTER!{13}
//   5552 PRINTLEFT$(D$,14)SPC(11)"{98}{D1}{D2}{11}{9D}{9D}{D3}{D4}":POKE49351,1:...
//
// **Die Geometrie steht in den Zeilen selbst.** `D$` (Z. 20) ist `{13}`
// plus 24x `{11}` -- HOME und Cursor-ab. `LEFT$(D$,N)` setzt den Cursor
// damit auf die absolute Bildschirmzeile `N-1`, `SPC(11)` auf Spalte 11.
// Das Sichtfenster beginnt bei Bildschirmzeile 1, eine Fensterzeile `row`
// ist also die Bildschirmzeile `row+1`.
//
// Geprueft wird ueber das ZEICHENRASTER (`get_last_char_grid()`) wie in
// test_dungeon_ladder_overlays: es haelt die Zeichenentscheidung fest,
// unabhaengig vom Zustand des statischen Glyphen-Caches. Der einzige
// Pixeltest ist der auf die Durchsichtigkeit -- und genau der wuerde
// auffallen, wenn die Ueberlagerung den Dungeonblick zudeckte.
class TestCrystalShardDescent : public McpTestSuite {
    DDD_CLASS(TestCrystalShardDescent, McpTestSuite)
public:
    static constexpr Int NO_RANDOM_EVENT_DENOMINATOR = Int(1) << 30;
    inline static const String STAMP_TABLE_PATH = "res://data/dungeon3d/wall_stamp_table.json"_s;
    // Rasterspalten der Splittergrafik: `SPC(11)` ist die absolute
    // Bildschirmspalte 11, das Raster zaehlt ab 0 (SCREEN_COL_TO_TEXTURE_OFFSET).
    static constexpr Int LEFT_COL = DungeonStampRenderer::SHARD_SCREEN_COLUMN + DungeonStampRenderer::SCREEN_COL_TO_TEXTURE_OFFSET;
    static constexpr Int RIGHT_COL = LEFT_COL + 1;

    Ref<GameStateData> _created_game_state;
    Ref<Node> _created_scene;

    String suite_name() override;
    Array _grid_after(Ref<ImageTexture> texture);
    Array _reveal_grid();
    Array _descent_grid(Int step);
    Array _taken_grid();
    Array _pair(Array grid, Int row);
    void test_the_reveal_draws_its_block_on_screen_lines_three_and_four();
    void test_the_first_descent_step_lands_on_the_reveal_position();
    void test_the_last_descent_step_ends_on_screen_lines_thirteen_and_fourteen();
    void test_the_step_count_is_the_same_on_both_sides();
    void test_every_step_clears_the_row_it_came_from();
    void test_the_wall_returns_exactly_from_original_line_eight_on();
    void test_the_restored_wall_matches_the_ring2_stamp_mask();
    void test_the_closing_line_replaces_the_shard_with_wall();
    void test_the_closing_wall_continues_the_brick_pattern();
    void test_the_overlay_is_transparent_outside_its_own_cells();
    Array _ceiling_grid();
    void test_the_ceiling_shard_uses_the_falling_glyphs();
    void test_ceiling_reveal_and_first_step_share_one_position();
    void test_the_ceiling_shard_clears_nothing();
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<Node> _prepare();
    void _place_on_locked_cell(Ref<Node> scene, Ref<GameStateData> gs);
    void teardown() override;
    PackedStringArray _screen_lines(Ref<Node> ctrl);
    bool _contains(PackedStringArray lines, String needle);
    void test_the_turn_reports_the_sequence();
    void test_the_hunger_of_the_turn_head_sounds_after_the_sequence();
    void test_all_four_sentences_arrive_and_the_lock_opens_again();
    void test_the_sentences_do_not_arrive_all_at_once();
    void test_no_input_is_taken_while_the_sequence_runs();
    void test_the_three_sounds_stay_in_the_result();
    void test_the_two_wait_loops_carry_their_measured_values();
    void test_the_release_loop_confirms_the_control_line_of_the_step_measurement();
    void test_the_wait_loops_are_not_linear_enough_to_extrapolate();
    Color _line_colour(Ref<Node> ctrl, String text);
    void test_each_of_the_four_sentences_carries_its_own_colour();
    void test_the_scene_is_not_one_colour();
    void test_the_ambiguous_lines_are_not_in_the_global_table();
    void test_the_room_exit_stays_white_because_it_is_a_jump_target();
    void test_multi_line_messages_are_coloured_as_a_whole();
    Ref<DungeonTurnResult> _room_result(bool gold_already_found, bool shard_taken = false);
    void test_the_first_entry_has_both_key_pauses();
    void test_the_second_entry_skips_the_first_pause();
    void test_no_pauses_once_the_shard_is_taken();
    void _enter_treasure_room(Ref<Node> ctrl);
    void test_the_room_text_stops_at_the_first_key_pause();
    void test_any_key_releases_the_pause();
    void test_the_releasing_key_does_not_also_move();
    void test_the_pauses_can_be_switched_off();
    void test_the_jump_target_lines_of_kroloc_stay_white();
    void test_the_shard_is_taken_after_a_blank_line();
};

String TestCrystalShardDescent::suite_name() {
    return "crystal_shard_descent"_s;
}

// ----- Die Geometrie der drei Bilder -----

// Zeichenraster nach einer Ueberlagerung. Erst ein leeres Sichtfenster
// zeichnen, damit das Raster die richtige Groesse hat -- danach traegt es
// genau die Zellen, die die Ueberlagerung selbst gesetzt hat.
Array TestCrystalShardDescent::_grid_after(Ref<ImageTexture> texture) {
    assert_true(texture != nullptr, "Renderer lieferte keine Textur"_s);
    return DungeonStampRenderer::get_last_char_grid().duplicate(true);
}

Array TestCrystalShardDescent::_reveal_grid() {
    DungeonStampRenderer::render_viewport(Dictionary(), true);
    return _grid_after(DungeonStampRenderer::render_shard_reveal_overlay());
}

Array TestCrystalShardDescent::_descent_grid(Int step) {
    DungeonStampRenderer::render_viewport(Dictionary(), true);
    return _grid_after(DungeonStampRenderer::render_shard_descent_overlay(step));
}

Array TestCrystalShardDescent::_taken_grid() {
    DungeonStampRenderer::render_viewport(Dictionary(), true);
    return _grid_after(DungeonStampRenderer::render_shard_taken_overlay());
}

Array TestCrystalShardDescent::_pair(Array grid, Int row) {
    return array({to_int(grid[row][LEFT_COL]), to_int(grid[row][RIGHT_COL])});
}

// Z. 5524: `{05}{12}*+` / `,-` sind die Bildschirmcodes `0xAA`-`0xAD`
// (PETSCII `*+,-` plus `0x80` aus dem `{12}`), gedruckt nach drei `{11}`
// ab HOME -- also in den Bildschirmzeilen 3 und 4.
void TestCrystalShardDescent::test_the_reveal_draws_its_block_on_screen_lines_three_and_four() {
    Array grid = _reveal_grid();
    assert_eq(_pair(grid, 2), array({0xAA, 0xAB}), "obere Haelfte, Bildschirmzeile 3"_s);
    assert_eq(_pair(grid, 3), array({0xAC, 0xAD}), "untere Haelfte, Bildschirmzeile 4"_s);
}

// Z. 5540 beginnt mit `I=3`, und Z. 5542 zeichnet den Splitter in den
// Zeilen `I` und `I+1` -- der erste Fallschritt steht also genau auf dem
// Erscheinungsbild und ersetzt es.
void TestCrystalShardDescent::test_the_first_descent_step_lands_on_the_reveal_position() {
    Array reveal = _reveal_grid();
    Array descent = _descent_grid(0);
    assert_eq(
        array({_pair(reveal, 2)[0] != _pair(descent, 2)[0], _pair(descent, 2)}), array({true, array({0xA6, 0xA7})}),
        "derselbe Platz, anderes Bild"_s);
    assert_eq(_pair(descent, 3), array({0xA8, 0xA9}), "untere Haelfte"_s);
}

// `FORI=3TO13`: der letzte Schritt setzt den Splitter in die
// Bildschirmzeilen 13 und 14.
void TestCrystalShardDescent::test_the_last_descent_step_ends_on_screen_lines_thirteen_and_fourteen() {
    Array grid = _descent_grid(DungeonStampRenderer::SHARD_DESCENT_STEPS - 1);
    assert_eq(_pair(grid, 12), array({0xA6, 0xA7}));
    assert_eq(_pair(grid, 13), array({0xA8, 0xA9}));
}

// Bewegliches Pruefmass: die Schrittzahl kommt aus der Geometrie
// (erste bis letzte Zeile) und nicht aus einer im Test wiederholten Elf.
// Der Dienst fuehrt dieselbe Zahl fuer den gemessenen Takt -- laufen die
// beiden auseinander, faellt es hier auf.
void TestCrystalShardDescent::test_the_step_count_is_the_same_on_both_sides() {
    assert_eq(DungeonStampRenderer::SHARD_DESCENT_STEPS, 11, "FORI=3TO13"_s);
    assert_eq(
        DungeonStampRenderer::SHARD_DESCENT_STEPS, DungeonItemUseService::SHARD_DESCENT_STEPS,
        "Renderer und Dienst zaehlen dieselbe Schleife"_s);
}

// `SPC(11)"  "` raeumt in JEDEM Schritt die Zeile ueber dem neuen Platz --
// dort stand im Schritt davor die obere Splitterhaelfte.
void TestCrystalShardDescent::test_every_step_clears_the_row_it_came_from() {
    for (Int step = 1; step < DungeonStampRenderer::SHARD_DESCENT_STEPS; ++step) {
        Array grid = _descent_grid(step);
        Int cleared = DungeonStampRenderer::SHARD_FIRST_TOP_ROW + step - 1;
        Array codes = _pair(grid, cleared);
        assert_true(codes[0] != 0xA6 && codes[1] != 0xA7, "Schritt %d laesst die alte obere Haelfte stehen: %s"_s % array({step, codes}));
    }
}

// `IFI>7THEN...`: erst ab `I=8` kommt der Wandhintergrund zurueck. Bis
// dahin bleibt die geraeumte Zeile leer -- sie liegt ueber der Wand.
// Geprueft wird die GRENZE, nicht nur eine Seite davon.
void TestCrystalShardDescent::test_the_wall_returns_exactly_from_original_line_eight_on() {
    // `I=7` -> geraeumt wird Bildschirmzeile 6, also Rasterzeile 5.
    Array before = _descent_grid(4);
    assert_eq(_pair(before, 5), array({0x20, 0x20}), "I=7 raeumt nur, ohne Wand"_s);
    // `I=8` -> geraeumt wird Bildschirmzeile 7, also Rasterzeile 6.
    Array after = _descent_grid(5);
    assert_eq(_pair(after, 6), array({0x51, 0x52}), "I=8 stellt den Ziegelverband her"_s);
}

// **Der Test, der die Zuordnung traegt.** Was Z. 5540/5552 "wiederherstellt",
// ist genau der Hintergrund, den die Stempelmaske `0342` (Ring 2 FRONT,
// Wand) ohnehin zeichnet: dieselben vier Codes, dieselben Spalten,
// dieselbe zeilenweise Alternanz. Stimmten die Codes der Ueberlagerung
// nicht, saesse mitten in der Wand ein versetzter Ziegel.
//
// Zugleich ist das die unabhaengige Gegenprobe auf die Zeilenzuordnung
// "Fensterzeile = Bildschirmzeile - 1": sie stammt aus `LEFT$(D$,N)`, und
// die Stempeltabelle weiss nichts davon.
void TestCrystalShardDescent::test_the_restored_wall_matches_the_ring2_stamp_mask() {
    Ref<FileAccess> file = FileAccess::open(STAMP_TABLE_PATH, FileAccess::READ);
    assert_true(file != nullptr, "Stempeltabelle nicht lesbar"_s);
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    Dictionary mask = parsed.to<Dictionary>()["masks"_s]["0342"_s].to<Dictionary>();
    Dictionary expected;
    for (Variant op : each<Variant>(mask.get("ops"_s, Array()))) {
        if (to_int(invoke(op, "get"_s, "col"_s, -1)) == DungeonStampRenderer::SHARD_SCREEN_COLUMN) {
            expected.set(to_int(op["row"_s]), to_int(op["char"_s]));
        }
    }
    assert_true(expected.size() >= 8, "Maske 0342 deckt die Splitterspalte nicht ab"_s);
    for (Variant row : expected.keys()) {
        assert_eq(
            DungeonStampRenderer::shard_wall_codes(to_int(row))[0], to_int(expected[row]),
            "Rasterzeile %d weicht von der Stempelmaske ab"_s % row);
    }
}

// Z. 5552 zeichnet KEIN liegendes Bild: `{98}{D1}{D2}` / `{D3}{D4}` ist
// der graue Ziegelverband, gelegt ueber die letzte Splitterposition. Der
// Splitter verschwindet damit -- was der Satz darueber auch sagt.
void TestCrystalShardDescent::test_the_closing_line_replaces_the_shard_with_wall() {
    Array grid = _taken_grid();
    assert_eq(_pair(grid, 12), array({0x51, 0x52}), "Bildschirmzeile 13"_s);
    assert_eq(_pair(grid, 13), array({0x53, 0x54}), "Bildschirmzeile 14"_s);
    for (Int code : array_of<Int>({0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xAB, 0xAC, 0xAD})) {
        assert_true(_pair(grid, 12).find(code) < 0 && _pair(grid, 13).find(code) < 0, "kein Kristallglyph mehr im Bild (%s)"_s % code);
    }
}

// Und der Abschluss fuegt sich in denselben Verband ein wie die Schritte
// davor -- Bildschirmzeile 12 traegt `{D3}{D4}`, 13 wieder `{D1}{D2}`.
void TestCrystalShardDescent::test_the_closing_wall_continues_the_brick_pattern() {
    Array last_step = _descent_grid(DungeonStampRenderer::SHARD_DESCENT_STEPS - 1);
    Array closing = _taken_grid();
    assert_eq(_pair(last_step, 11), array({0x53, 0x54}), "I=13 raeumt Bildschirmzeile 12"_s);
    assert_eq(_pair(closing, 12), array({0x51, 0x52}), "und Zeile 13 setzt den Verband fort"_s);
}

// Die Ueberlagerung darf den Dungeonblick nicht zudecken: ausserhalb der
// beschriebenen Zellen ist sie vollstaendig durchsichtig. Ohne diese
// Zusicherung waere die ganze Bauart falsch -- das Original schreibt in
// den fertigen Bildschirm und loescht ihn nicht.
void TestCrystalShardDescent::test_the_overlay_is_transparent_outside_its_own_cells() {
    Ref<Image> image = DungeonStampRenderer::render_shard_descent_overlay(5)->get_image();
    Dictionary opaque_cells;
    for (Int row = 0; row < 22; ++row) {
        for (Int col = 0; col < 22; ++col) {
            Color pixel = image->get_pixel(col * 8 + 4, row * 8 + 4);
            if (pixel.a > 0.5) {
                opaque_cells.set("%d,%d"_s % array({row, col}), true);
            }
        }
    }
    // Drei Zeilen mal zwei Spalten: die geraeumte Zeile und der 2x2-Block.
    assert_eq(opaque_cells.size(), 6, "beschrieben sind genau sechs Zellen: %s"_s % array({opaque_cells.keys()}));
}

// ----- Der Splitter an der Decke (Abweichung Nr. 242) -----

// `twnm` Z. 5621 `PRINT"{13}{11}{11}{11}"SPC(11)"{12}{9F}&'{11}{9D}{9D}()"`
// -- beim Betreten des Schatzlagers haengt der Splitter noch an der Decke.
// Dieselben vier Bildschirmcodes und dieselbe Stelle wie der erste
// Fallschritt; im Port fehlte das Bild, obwohl der Text daneben
// ("ES IST DER KRISTALLSPLITTER") darauf zeigt.
Array TestCrystalShardDescent::_ceiling_grid() {
    DungeonStampRenderer::render_viewport(Dictionary(), true);
    return _grid_after(DungeonStampRenderer::render_shard_ceiling_overlay());
}

void TestCrystalShardDescent::test_the_ceiling_shard_uses_the_falling_glyphs() {
    Array grid = _ceiling_grid();
    assert_eq(_pair(grid, 2), array({0xA6, 0xA7}), "obere Haelfte, Bildschirmzeile 3"_s);
    assert_eq(_pair(grid, 3), array({0xA8, 0xA9}), "untere Haelfte, Bildschirmzeile 4"_s);
}

// Die Bildfolge haengt zusammen: der Splitter haengt genau dort, wo er
// spaeter auf den Ton antwortet (Z. 5524) und von wo er losfaellt
// (Z. 5540, `I=3`). Ein bewegliches Pruefmass -- wer eine der drei Stellen
// verschiebt, sieht es hier.
void TestCrystalShardDescent::test_ceiling_reveal_and_first_step_share_one_position() {
    Array ceiling = _ceiling_grid();
    Array reveal = _reveal_grid();
    Array first = _descent_grid(0);
    assert_eq(_pair(ceiling, 2), _pair(first, 2), "Decke und erster Fallschritt"_s);
    assert_eq(_pair(ceiling, 3), _pair(first, 3));
    assert_true(_pair(reveal, 2) != _pair(ceiling, 2), "das Erscheinungsbild ist ein anderes Bild an derselben Stelle"_s);
}

// Anders als der Fallschritt raeumt Z. 5621 nichts -- es faellt ja noch
// nichts. Genau zwei Zeilen sind beschrieben, nicht drei.
void TestCrystalShardDescent::test_the_ceiling_shard_clears_nothing() {
    Ref<Image> image = DungeonStampRenderer::render_shard_ceiling_overlay()->get_image();
    Int opaque = 0;
    for (Int row = 0; row < 22; ++row) {
        for (Int col = 0; col < 22; ++col) {
            if (image->get_pixel(col * 8 + 4, row * 8 + 4).a > 0.5) {
                opaque += 1;
            }
        }
    }
    assert_eq(opaque, 4, "nur der 2x2-Block, keine geraeumte Zeile"_s);
}

// ----- Der Ablauf im Spiel -----

Ref<SceneTree> TestCrystalShardDescent::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestCrystalShardDescent::_game_state() {
    Ref<SceneTree> tree = _scene_tree();
    Ref<GameStateData> existing = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        return existing;
    }
    _created_game_state = make<GameStateData>();
    _created_game_state->name = "GameState"_s;
    tree->root->add_child(_created_game_state);
    return _created_game_state;
}

// Aufbau wie in test_dungeon_input_cursor: Szene laden, Wuerfel stilllegen,
// Charakter satt setzen. Zusaetzlich der Ausgangszustand der Szene -- die
// Glasfloete im Gepaeck und der Spieler auf der Tile-5-Zelle, die Z. 5505
// verlangt.
Ref<Node> TestCrystalShardDescent::_prepare() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    Ref<PackedScene> packed =
        cast<PackedScene>(ResourceLoader::load("res://scenes/dungeon3d/schatzhoehle.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "schatzhoehle.tscn konnte nicht geladen werden"_s);
    Ref<Node> scene = packed->instantiate();
    _scene_tree()->root->add_child(scene);
    // NOTIFICATION_READY von Hand: `add_child()` stellt sie nicht selbst zu.
    // Godot tut das im naechsten Frame, und der headless-Ersatzlaeufer
    // arbeitet alle Suiten in `_initialize()` ab, ohne einen einzigen
    // Frame -- jedes `@onready`-Feld der Szene bliebe null (2026-09-07
    // gemessen). Im EDITOR stellt `add_child()` READY dagegen SOFORT zu --
    // dort liefe `_ready()` sonst ein zweites Mal (am 2026-09-07 gemessen:
    // `is_node_ready()` ist direkt hinter `add_child()` schon wahr). Daher
    // die Abfrage davor.
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    _scene_tree()->current_scene = scene;
    _created_scene = scene;
    invoke(scene, "_load_and_start"_s);
    // **Wachposten.** Ohne ihn sind die Controller-Tests dieser Suite im
    // headless-Ersatzlaeufer GRUEN, ohne etwas zu pruefen: dort bricht
    // `_load_and_start()` mit "Schatzhoehle-Szene ist unvollstaendig
    // (IngameScreen/Dungeon3DView fehlt)" ab, `_map_data` bleibt null, jeder
    // weitere Zugriff wirft still -- und Negativpruefungen (`assert_false`,
    // der Vergleich zweier leerer Listen) halten trotzdem.
    //
    // Aufgefallen ist das erst an
    // test_the_room_text_stops_at_the_first_key_pause, dem einzigen Test der
    // Suite, der POSITIV auf Bildschirmtext prueft. Im Editor laufen alle
    // richtig; headless melden sie sich jetzt ehrlich ab, wie die 79 anderen
    // Suiten dort auch (siehe [[feedback_a_green_suite_is_not_a_clean_run]]).
    assert_true(
        prop(scene, "_map_data"_s) != nullptr, "die Szene ist nicht hochgekommen -- ohne Editor fehlen IngameScreen/Dungeon3DView"_s);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260901);
    set_prop(scene, "_rng"_s, rng);
    Ref<DungeonMapData> map_data = prop(scene, "_map_data"_s).to<DungeonMapData>();
    map_data->encounter_chance_denominator = NO_RANDOM_EVENT_DENOMINATOR;
    map_data->trap_chance_denominator = NO_RANDOM_EVENT_DENOMINATOR;
    gs->character->food = 99;
    gs->character->poison_level = 0;
    gs->character->vitality = gs->character->vitality_max;
    gs->quest_item_state->grant_quest_item(DungeonItemUseService::GLASS_FLUTE_ITEM);
    _place_on_locked_cell(scene, gs);
    return scene;
}

// Z. 5505 `IFPEEK(P)<>5ORPEEK(49351)=1GOTO5360` -- der Spieler muss SELBST
// auf der Tile-5-Zelle stehen.
//
// Die Schatzhoehle hat davon genau EINE, in Gewoelbe 9, und sie traegt
// beide Rollen: Z. 5405 verlangt sie VOR dem Spieler (die Tuer, die die
// Drachenklaue oeffnet), Z. 5505 UNTER ihm (der Splitterplatz dahinter).
// Die Suche laeuft deshalb ueber alle Ebenen und schreibt keine Koordinate
// fest, die sich mit der Karte aendern koennte.
void TestCrystalShardDescent::_place_on_locked_cell(Ref<Node> scene, Ref<GameStateData> gs) {
    Ref<DungeonRuntimeState> state = gs->dungeon_runtime_state;
    Ref<DungeonMapData> map_data = prop(scene, "_map_data"_s).to<DungeonMapData>();
    for (Int level_index = 0, level_index_end = map_data->level_count(); level_index < level_index_end; ++level_index) {
        Ref<DungeonLevelData> level = map_data->get_level(level_index);
        if (level == nullptr) {
            continue;
        }
        for (Int row = 0, row_end = level->height; row < row_end; ++row) {
            for (Int col = 0, col_end = level->width; col < col_end; ++col) {
                if (level->get_tile_code(row, col) == DungeonCellData::LOCKED) {
                    state->level_index = level_index;
                    state->row = row;
                    state->col = col;
                    return;
                }
            }
        }
    }
    assert_true(false, "keine LOCKED-Zelle in der ganzen Schatzhoehle"_s);
}

void TestCrystalShardDescent::teardown() {
    if (_created_scene != nullptr) {
        _created_scene->queue_free();
        _created_scene = nullptr;
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

PackedStringArray TestCrystalShardDescent::_screen_lines(Ref<Node> ctrl) {
    Ref<DddBitmapLabel> label =
        cast<DddBitmapLabel>(invoke(prop(ctrl, "_ingame_screen"_s), "get_node"_s, "ContentRoot/MessageArea/MessageLabel"_s));
    return label->text.split("\n"_s);
}

bool TestCrystalShardDescent::_contains(PackedStringArray lines, String needle) {
    for (String line : lines) {
        if (line.find(needle) >= 0) {
            return true;
        }
    }
    return false;
}

// Der Zug loest die Szene aus -- und sagt das im Ergebnis, statt es dem
// Controller als Textpruefung zu ueberlassen.
void TestCrystalShardDescent::test_the_turn_reports_the_sequence() {
    Ref<Node> ctrl = _prepare();
    set_prop(ctrl, "shard_sequence_time_scale"_s, 0.0);
    invoke(ctrl, "_run_use_item"_s, "GLAS"_s);
    assert_true(prop(prop(ctrl, "_last_result"_s), "crystal_shard_sequence"_s).to<bool>(), "Z. 5510-5552 sind gelaufen"_s);
    assert_eq(prop(prop(ctrl, "_last_result"_s), "item_granted"_s), DungeonItemUseService::CRYSTAL_SHARD_ITEM);
    teardown();
}

// Nr. 530: hinter Z. 5552 kommt der Rundenkopf. Sein Hunger klingt nach dem
// Splitterklang und geht nicht mit der Szene verloren.
void TestCrystalShardDescent::test_the_hunger_of_the_turn_head_sounds_after_the_sequence() {
    Ref<Node> ctrl = _prepare();
    Ref<GameStateData> state = cast<GameStateData>(invoke(ctrl, "_get_game_state"_s));
    state->character->food = 0;
    state->character->vitality = 500;
    set_prop(ctrl, "shard_sequence_time_scale"_s, 0.0);
    invoke(ctrl, "_run_use_item"_s, "GLAS"_s);
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    assert_eq(audio->effect_state->last_audio_id, "twnm_l30052"_s, "zuerst der Splitter"_s);
    assert_true(audio->is_chaining(), "der Hunger wartet dahinter"_s);
    audio->reset_event_chain();
    teardown();
}

// Mit `shard_sequence_time_scale = 0` laeuft die Szene synchron durch --
// am Ende stehen alle vier Saetze, und die Sperre ist wieder offen.
void TestCrystalShardDescent::test_all_four_sentences_arrive_and_the_lock_opens_again() {
    Ref<Node> ctrl = _prepare();
    set_prop(ctrl, "shard_sequence_time_scale"_s, 0.0);
    invoke(ctrl, "_run_use_item"_s, "GLAS"_s);
    PackedStringArray lines = _screen_lines(ctrl);
    for (String sentence : array_of<String>(
             {DungeonItemUseService::MSG_PLAYS_TONE_LINES()[0], DungeonItemUseService::MSG_SHARD_REACTS_LINES()[0],
              DungeonItemUseService::MSG_SHARD_DESCENDS_LINES()[0], DungeonItemUseService::MSG_SHARD_TAKEN_LINES()[0]})) {
        assert_true(_contains(lines, sentence), "'%s' fehlt: %s"_s % array({sentence, lines}));
    }
    assert_false(prop(ctrl, "_is_playing_shard_sequence"_s).to<bool>(), "nach der Szene ist die Sperre offen"_s);
    teardown();
}

// **Das eigentliche Pruefmass der Abweichung.** Vorher standen die vier
// Saetze auf einen Schlag da. Mit laufender Wartezeit darf nach dem ersten
// `await` nur der erste angekommen sein.
void TestCrystalShardDescent::test_the_sentences_do_not_arrive_all_at_once() {
    Ref<Node> ctrl = _prepare();
    set_prop(ctrl, "shard_sequence_time_scale"_s, 100.0);
    invoke(ctrl, "_run_use_item"_s, "GLAS"_s);
    PackedStringArray lines = _screen_lines(ctrl);
    assert_true(_contains(lines, DungeonItemUseService::MSG_PLAYS_TONE_LINES()[0]), "der erste Satz steht sofort: %s"_s % array({lines}));
    for (String later : array_of<String>(
             {DungeonItemUseService::MSG_SHARD_REACTS_LINES()[0], DungeonItemUseService::MSG_SHARD_DESCENDS_LINES()[0],
              DungeonItemUseService::MSG_SHARD_TAKEN_LINES()[0]})) {
        assert_false(_contains(lines, later), "'%s' kommt zu frueh: %s"_s % array({later, lines}));
    }
    teardown();
}

// Z. 5510-5552 fragen kein `GETU$` ab: waehrend der Szene nimmt das
// Original keine Taste an. Dieselbe Sperre wie beim Suchzug (Nr. 239).
void TestCrystalShardDescent::test_no_input_is_taken_while_the_sequence_runs() {
    Ref<Node> ctrl = _prepare();
    set_prop(ctrl, "shard_sequence_time_scale"_s, 100.0);
    invoke(ctrl, "_run_use_item"_s, "GLAS"_s);
    assert_true(prop(ctrl, "_is_playing_shard_sequence"_s).to<bool>(), "waehrend der Szene ist die Eingabe gesperrt"_s);
    PackedStringArray before = _screen_lines(ctrl);
    Ref<InputEventKey> event = make<InputEventKey>();
    event->physical_keycode = KEY_UP;
    event->pressed = true;
    ctrl->_unhandled_input(event);
    assert_eq(_screen_lines(ctrl), before, "die Taste faellt ersatzlos weg: %s"_s % array({_screen_lines(ctrl)}));
    teardown();
}

// Die drei Klaenge stehen im Original hinter IHREM Satz (Z. 5520/5530/5552)
// und nicht als Kette am Zugende. Das Ergebnis fuehrt sie weiterhin -- die
// Szene spielt sie, nicht die Sammelausgabe.
void TestCrystalShardDescent::test_the_three_sounds_stay_in_the_result() {
    Ref<Node> ctrl = _prepare();
    set_prop(ctrl, "shard_sequence_time_scale"_s, 0.0);
    invoke(ctrl, "_run_use_item"_s, "GLAS"_s);
    assert_eq(
        prop(prop(ctrl, "_last_result"_s), "sound_event_ids"_s),
        array(
            {DungeonItemUseService::SOUND_TONE_PLAYED, DungeonItemUseService::SOUND_SHARD_ANSWERS,
             DungeonItemUseService::SOUND_SHARD_TAKEN}));
    teardown();
}

// ----- Die gemessenen Wartezeiten -----

// Z. 5522/5532, zwei Laeufe zu je 50 Durchlaeufen im laufenden `twnm`:
// 1452/1453 und 1634/1633 Jiffies. Beide `NEXT` sind unbenannt und damit
// von der Variablenposition unabhaengig (Nr. 238).
void TestCrystalShardDescent::test_the_two_wait_loops_carry_their_measured_values() {
    assert_true(
        absf(DungeonItemUseService::SHARD_TONE_HOLD_SECONDS - 0.4842) < 0.001, "war %f"_s % DungeonItemUseService::SHARD_TONE_HOLD_SECONDS);
    assert_true(
        absf(DungeonItemUseService::SHARD_TONE_RELEASE_SECONDS - 0.5445) < 0.001,
        "war %f"_s % DungeonItemUseService::SHARD_TONE_RELEASE_SECONDS);
}

// Die 501er-Schleife ist zugleich die Kontrollzeile der Falltaktmessung aus
// Nr. 241.4 (653 Jiffies auf 20 Durchlaeufe = 32,65). Zwei unabhaengig
// erhobene Werte fuer dieselbe Schleife -- sie muessen sich treffen.
void TestCrystalShardDescent::test_the_release_loop_confirms_the_control_line_of_the_step_measurement() {
    double control_line_jiffies = 653.0 / 20.0;
    double deviation = absf(DungeonItemUseService::SHARD_TONE_RELEASE_MEASURED_JIFFIES - control_line_jiffies) / control_line_jiffies;
    assert_true(deviation < 0.005, "Abweichung %f"_s % deviation);
}

// Nicht aus dem Sheila-Takt ableitbar (Nr. 240): eine Gerade durch die hier
// gemessenen 445 und 501 Iterationen gaebe fuer 301 rund 19,7 Jiffies statt
// der dort gemessenen 20,73 -- 5 % daneben. Ein bewegliches Pruefmass gegen
// die Versuchung, die naechste Wartezeit zu schaetzen.
void TestCrystalShardDescent::test_the_wait_loops_are_not_linear_enough_to_extrapolate() {
    double hold = DungeonItemUseService::SHARD_TONE_HOLD_MEASURED_JIFFIES;
    double release = DungeonItemUseService::SHARD_TONE_RELEASE_MEASURED_JIFFIES;
    double per_iteration = (release - hold) / (501.0 - 445.0);
    double extrapolated = hold + (301.0 - 445.0) * per_iteration;
    double measured = SheilaRescueSequence::ANIMATION_STEP_DELAY_SECONDS / OriginalTiming::JIFFY_SECONDS;
    assert_true(absf(extrapolated - measured) / measured > 0.02, "Hochrechnung %f gegen Messung %f"_s % array({extrapolated, measured}));
}

// ----- Die Farben der Szene (Abweichung Nr. 243) -----

// `twnm` gibt jedem der vier Saetze eine eigene Farbe. Der Port zeigte sie
// bis 2026-09-01 einfarbig weiss:
//
//   5510 {9C} purpur   DU SPIELST EINEN / TON AN.
//   5524 {9E} gelb     DER SPLITTER / REAGIERT!
//   5534 {9F} cyan     ER SCHWEBT / HERAB!
//   5550 {9E} gelb     DU NIMMST DEN / SPLITTER!
Color TestCrystalShardDescent::_line_colour(Ref<Node> ctrl, String text) {
    Ref<DddBitmapLabel> label =
        cast<DddBitmapLabel>(invoke(prop(ctrl, "_ingame_screen"_s), "get_node"_s, "ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    for (Int i = 0, i_end = lines.size(); i < i_end; ++i) {
        if (lines[i] == text) {
            return label->line_colors[i];
        }
    }
    return Color::TRANSPARENT;
}

void TestCrystalShardDescent::test_each_of_the_four_sentences_carries_its_own_colour() {
    Ref<Node> ctrl = _prepare();
    set_prop(ctrl, "shard_sequence_time_scale"_s, 0.0);
    invoke(ctrl, "_run_use_item"_s, "GLAS"_s);
    Dictionary expected = dict(
        {{"DU SPIELST EINEN"_s, IngameScreen::PURPLE_MESSAGE_COLOR()},
         {"TON AN."_s, IngameScreen::PURPLE_MESSAGE_COLOR()},
         {"DER SPLITTER"_s, IngameScreen::YELLOW_MESSAGE_COLOR()},
         {"REAGIERT!"_s, IngameScreen::YELLOW_MESSAGE_COLOR()},
         {"ER SCHWEBT"_s, IngameScreen::CYAN_MESSAGE_COLOR()},
         {"HERAB!"_s, IngameScreen::CYAN_MESSAGE_COLOR()},
         {"DU NIMMST DEN"_s, IngameScreen::YELLOW_MESSAGE_COLOR()},
         {"SPLITTER!"_s, IngameScreen::YELLOW_MESSAGE_COLOR()}});
    for (Variant text : expected.keys()) {
        assert_eq(_line_colour(ctrl, text.to<String>()), expected[text], "'%s' hat die falsche Farbe"_s % text);
    }
    teardown();
}

// Und sie sind NICHT alle gleich -- ein Pruefmass, das sich bewegt. Waere
// die Szene wieder einfarbig, faellt es hier auf, auch wenn jemand die
// Erwartungswerte oben mit anpasst.
void TestCrystalShardDescent::test_the_scene_is_not_one_colour() {
    Ref<Node> ctrl = _prepare();
    set_prop(ctrl, "shard_sequence_time_scale"_s, 0.0);
    invoke(ctrl, "_run_use_item"_s, "GLAS"_s);
    Dictionary seen;
    for (String text : array_of<String>({"DU SPIELST EINEN"_s, "DER SPLITTER"_s, "ER SCHWEBT"_s, "DU NIMMST DEN"_s})) {
        seen.set(_line_colour(ctrl, text), true);
    }
    assert_eq(seen.size(), 3, "purpur, gelb und cyan -- drei verschiedene Farben"_s);
    teardown();
}

// Die zwei Zeilen, die global NICHT eintragbar sind, bekommen ihre Farbe
// vom Aufrufer. Der Test haelt fest, WARUM: dieselbe Zeichenkette traegt
// anderswo eine andere Farbe, ein Eintrag in _LINE_COLOR_OVERRIDES waere
// dort falsch.
//
//   "DER SPLITTER"  twnb Z. 520 / twnq Z. 2300 cyan, twnq Z. 2322/2332 hellgruen
//   "HERAB!"        twnm/twnp Z. 5241 (Saeurefalle) hellgrau
void TestCrystalShardDescent::test_the_ambiguous_lines_are_not_in_the_global_table() {
    for (String line : array_of<String>({"DER SPLITTER"_s, "HERAB!"_s, "HAST DU NICHT!"_s})) {
        assert_false(
            IngameScreen::_LINE_COLOR_OVERRIDES().has(line),
            "'%s' traegt im Original mehr als eine Farbe und darf nicht global stehen"_s % line);
    }
}

// Die Gegenprobe zur Ererbungsregel: "DU VERLÄSST" / "DEN RAUM." (Z. 5700)
// hat kein Farbbyte und steht hinter `{9F}ZERBRECHLICH!` -- ist aber WEISS,
// weil Z. 5700 ein Sprungziel ist und der einzige Weg dorthin (Z. 121) aus
// der Hauptschleife kommt, deren Z. 106 `{05}` setzt. Ein Eintrag in der
// Farbtabelle waere hier ein Fehler.
void TestCrystalShardDescent::test_the_room_exit_stays_white_because_it_is_a_jump_target() {
    for (String line : DungeonTurnProcessor::MSG_LEAVE_ROOM_LINES()) {
        assert_false(IngameScreen::_LINE_COLOR_OVERRIDES().has(line), "'%s' erbt Weiss aus Z. 106, nicht Cyan aus Z. 5626"_s % line);
    }
}

// Die Tabelle wirkt GLOBAL. Eine mehrzeilige Meldung, von der nur ein Teil
// darin steht, erscheint halb gefaerbt -- schlechter als ganz weiss.
//
// Genau das waere beim Bau von Nr. 243 passiert: `RIESENLINDWURMS.` steht
// im Raumtext (Z. 5611) UND in der Reaktion der magischen Tuer (Z. 6210),
// und nur der Raumtext war im Blick. Der Test haelt die zwei Bloecke
// zusammen, die daraufhin vollstaendig eingetragen wurden.
//
// Die zwei bekannten Luecken stehen als Ausnahme drin, mit ihrem Grund --
// wer sie schliesst, streicht sie hier (siehe Nr. 243.5).
void TestCrystalShardDescent::test_multi_line_messages_are_coloured_as_a_whole() {
    Dictionary known_gaps = dict(
        {// twnn Z. 6090 zeigt dieselbe Zeile hellgruen.

         {"AUS DRACHEN-"_s, true},  // Ruestungsname aus W$(25), kein PRINT-Literal.

         {"MAG. RÜSTUNG"_s, true}});
    Dictionary blocks = dict(
        {{"Raumtext Z. 5610/5611"_s, DungeonTurnProcessor::MSG_TREASURE_ROOM_ENTER.split("\n"_s)},
         {"Goldfund Z. 5615"_s, DungeonTurnProcessor::MSG_TREASURE_ROOM_GOLD.split("\n"_s)},
         {"Deckenhinweis Z. 5618/5619"_s, DungeonTurnProcessor::MSG_TREASURE_ROOM_SHARD_HINT_1.split("\n"_s)},
         {"Splitterbeschreibung Z. 5621-5626"_s, DungeonTurnProcessor::MSG_TREASURE_ROOM_SHARD_HINT_2.split("\n"_s)},
         {"Tuer Z. 5420"_s, DungeonItemUseService::MSG_DOOR_OPENS_LINES()},
         {"Ruestungsreaktion Z. 6207-6210"_s, DungeonDoorService::MSG_MAGIC_ARMOR_REACTION_1_LINES()},
         {"Schluesselloch Z. 6210-6212"_s,
          DungeonDoorService::MSG_MAGIC_ARMOR_REACTION_2_LINES()},  // Burg Kroloc: `DU BETRITTST` / `EINEN GRÖSSEREN` teilen sich die
                                                                    // Zeile mit dem Schatzlager (`twnp` Z. 5610 gegen `twnm` Z. 5610).

         {"Grufteintritt twnp Z. 5610/5611"_s, KrolocCryptCombatService::MSG_ENTER_1.split("\n"_s)},
         {"Grafenangriff twnp Z. 5616"_s,
          KrolocCryptCombatService::MSG_ENTER_2.split("\n"_s)},  // `DER GRAF GREIFT` steht auch hier (twnp Z. 5631).

         {"Rundenangriff twnp Z. 5631"_s,
          KrolocCryptCombatService::MSG_COUNT_ATTACKS.split("\n"_s)},  // Nr. 243.6, zweiter Durchgang: die vollstaendig belegten
                                                                       // Kroloc-Bloecke.

         {"Dolchstoss twnp Z. 5380-5382"_s, KrolocCryptCombatService::MSG_KILL_1.split("\n"_s)},
         {"Kroloc-Tuer twnp Z. 6207/6208"_s, DungeonDoorService::MSG_KROLOC_ARMOR_REACTION_1_LINES()},
         {"Kroloc-Tuer twnp Z. 6211/6212"_s, DungeonDoorService::MSG_KROLOC_ARMOR_REACTION_2_LINES()}});
    for (Variant name : blocks.keys()) {
        TypedArray<String> missing;
        for (Variant line : each<Variant>(blocks[name])) {
            if (!IngameScreen::_LINE_COLOR_OVERRIDES().has(line) && !known_gaps.has(line)) {
                missing.append(line.to<String>());
            }
        }
        assert_true(missing.is_empty(), "'%s' waere halb gefaerbt -- ohne Farbe: %s"_s % array({name, missing}));
    }
}

// ----- Die Tastendruck-Pausen des Raumtexts (Abweichung Nr. 242.3) -----

// `twnm` Z. 5614/5620 halten den Raumtext an, bis eine beliebige Taste
// kommt. Die erste steht VOR der Goldmeldung, und Z. 5613
// (`IFPEEK(49357)GOTO5618`) springt an ihr vorbei, sobald das Gold geholt
// ist -- sie haengt am Goldzweig, nicht am Raumtext.
//
// Aufbau wie in test_dungeon_3d_turn_processor: eine dreizellige Ebene mit
// der Tile-5-Zelle in der Mitte, Passierschein aus der Drachenklaue.
// `GameFlagState` braucht sein `configure()` und `QuestItemState` sein
// `load_default()` -- ohne beides nehmen sie keine Werte an, und der Test
// haette gemeldet, es gebe keine Pausen.
Ref<DungeonTurnResult> TestCrystalShardDescent::_room_result(bool gold_already_found, bool shard_taken) {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 9, 3, 1);
    level->cells = array_of<Ref<DungeonCellData>>(
        {make<DungeonCellData>(DungeonCellData::FREE, 0, 0), make<DungeonCellData>(DungeonCellData::LOCKED, 0, 1),
         make<DungeonCellData>(DungeonCellData::WALL, 0, 2)});
    Ref<DungeonMapData> map_data = make<DungeonMapData>();
    map_data->id = "test_treasure_room"_s;
    map_data->levels = array_of<Ref<DungeonLevelData>>({level});
    map_data->encounter_chance_denominator = NO_RANDOM_EVENT_DENOMINATOR;
    map_data->trap_chance_denominator = NO_RANDOM_EVENT_DENOMINATOR;
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::EAST;
    state->door_pass_flag = true;
    state->door_pass_from_claw = true;
    Ref<CharacterData> character = make<CharacterData>();
    character->vitality = 100;
    character->vitality_max = 100;
    character->food = 99;
    Ref<QuestItemState> quest = make<QuestItemState>();
    quest->load_default();
    if (shard_taken) {
        quest->grant_quest_item(DungeonItemUseService::CRYSTAL_SHARD_ITEM);
    }
    Ref<WorldFlagCatalog> catalog = make<WorldFlagCatalog>();
    catalog->load_default();
    Ref<GameFlagState> flags = make<GameFlagState>();
    flags->configure(catalog);
    if (gold_already_found) {
        flags->set_flag(DungeonTurnProcessor::TREASURE_ROOM_GOLD_FLAG, true);
    }
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260901);
    return make<DungeonTurnProcessor>()->process_action(
        map_data, state, character, DungeonTurnProcessor::Action::MOVE_FORWARD, rng, quest, flags);
}

// Beim ersten Betreten stehen ZWEI Pausen: vor der Goldmeldung (Z. 5614)
// und vor der Splitterbeschreibung (Z. 5620).
void TestCrystalShardDescent::test_the_first_entry_has_both_key_pauses() {
    Ref<DungeonTurnResult> result = _room_result(false);
    assert_eq(result->key_pause_before_message.size(), 2, "Z. 5614 und Z. 5620"_s);
    Int gold_index = result->messages.find(DungeonTurnProcessor::MSG_TREASURE_ROOM_GOLD);
    assert_true(gold_index > 0, "die Goldmeldung fehlt: %s"_s % array({result->messages}));
    assert_true(result->key_pause_before_message.has(gold_index), "Z. 5614 steht VOR der Goldmeldung, nicht dahinter"_s);
}

// Und beim zweiten nur noch eine: Z. 5613 springt an der ersten vorbei.
// Das ist der Grund, warum die Pausen als Indexliste im Ergebnis stehen
// und nicht als feste Zahl im Controller.
void TestCrystalShardDescent::test_the_second_entry_skips_the_first_pause() {
    Ref<DungeonTurnResult> result = _room_result(true);
    assert_false(result->messages.has(DungeonTurnProcessor::MSG_TREASURE_ROOM_GOLD), "beim zweiten Mal gibt es kein Gold"_s);
    assert_eq(result->key_pause_before_message.size(), 1, "nur noch Z. 5620"_s);
    // Nr. 325: vor der Leerzeile, die der Splitterbeschreibung vorangeht.
    Int hint_index = result->messages.find(DungeonTurnProcessor::MSG_TREASURE_ROOM_SHARD_HINT_2);
    assert_eq(result->key_pause_before_message, array_of<Int>({hint_index - 1}), "und sie steht vor der Splitterbeschreibung"_s);
}

// Ist der Splitter genommen, bleibt nur der Eintrittssatz (Z. 5610/5611 stehen
// vor Z. 5612, Nr. 376) -- beide Pausen entfallen.
void TestCrystalShardDescent::test_no_pauses_once_the_shard_is_taken() {
    Ref<DungeonTurnResult> result = _room_result(false, true);
    assert_true(result->key_pause_before_message.is_empty());
    assert_true(result->messages.has(DungeonTurnProcessor::MSG_TREASURE_ROOM_ENTER));
    assert_false(result->messages.has(DungeonTurnProcessor::MSG_TREASURE_ROOM_SHARD_HINT_1));
}

// **Das Pruefmass der Abweichung.** Vorher stand der ganze Raumtext auf
// einen Schlag da. Jetzt haelt er an, und zwar so, dass die Zeilen HINTER
// der Pause noch fehlen -- bis eine beliebige Taste kommt.
//
// Der Zug laeuft ueber `_run_action()`, also den echten Bewegungspfad.
void TestCrystalShardDescent::_enter_treasure_room(Ref<Node> ctrl) {
    Ref<GameStateData> gs = _game_state();
    Ref<DungeonRuntimeState> state = gs->dungeon_runtime_state;
    Ref<DungeonMapData> map_data = prop(ctrl, "_map_data"_s).to<DungeonMapData>();
    // Der Spieler steht auf der Nachbarzelle und schaut auf die Tile-5-Zelle.
    for (Int level_index = 0, level_index_end = map_data->level_count(); level_index < level_index_end; ++level_index) {
        Ref<DungeonLevelData> level = map_data->get_level(level_index);
        if (level == nullptr) {
            continue;
        }
        for (Int row = 0, row_end = level->height; row < row_end; ++row) {
            for (Int col = 0, col_end = level->width; col < col_end; ++col) {
                if (level->get_tile_code(row, col) != DungeonCellData::LOCKED) {
                    continue;
                }
                for (Int facing : array_of<Int>(
                         {DungeonRuntimeState::Facing::NORTH, DungeonRuntimeState::Facing::EAST, DungeonRuntimeState::Facing::SOUTH,
                          DungeonRuntimeState::Facing::WEST})) {
                    Int from_row = row - DungeonRuntimeState::row_offset(facing);
                    Int from_col = col - DungeonRuntimeState::col_offset(facing);
                    if (level->get_tile_code(from_row, from_col) == DungeonCellData::WALL) {
                        continue;
                    }
                    state->level_index = level_index;
                    state->row = from_row;
                    state->col = from_col;
                    state->facing = facing;
                    state->door_pass_flag = true;
                    state->door_pass_from_claw = true;
                    invoke(ctrl, "_run_action"_s, DungeonTurnProcessor::Action::MOVE_FORWARD);
                    return;
                }
            }
        }
    }
    assert_true(false, "keine begehbare Nachbarzelle der LOCKED-Zelle"_s);
}

void TestCrystalShardDescent::test_the_room_text_stops_at_the_first_key_pause() {
    Ref<Node> ctrl = _prepare();
    _enter_treasure_room(ctrl);
    PackedStringArray lines = _screen_lines(ctrl);
    assert_true(_contains(lines, "SCHATZLAGER DES"_s), "der Raumtext beginnt: %s"_s % array({lines}));
    assert_true(prop(ctrl, "_awaiting_key_pause"_s).to<bool>(), "Z. 5614 wartet auf eine Taste"_s);
    assert_false(_contains(lines, "ZERBRECHLICH!"_s), "die Zeilen hinter der Pause kommen noch nicht: %s"_s % array({lines}));
    teardown();
}

// Eine BELIEBIGE Taste loest sie -- `WAIT198,1` prueft nur, dass etwas im
// Puffer liegt. Geprueft mit einer Taste, die im Dungeon sonst nichts tut.
//
// Danach steht `_awaiting_key_pause` sofort wieder auf `true`: Z. 5620 ist
// die zweite Pause, und zwischen ihr und der ersten liegen nur die vier
// Zeilen von Z. 5615/5618/5619. Der Fortschritt ist deshalb am TEXT zu
// messen, nicht am Flag -- ein erster Anlauf dieses Tests prüfte das Flag
// und war rot, obwohl der Port sich richtig verhielt.
void TestCrystalShardDescent::test_any_key_releases_the_pause() {
    Ref<Node> ctrl = _prepare();
    _enter_treasure_room(ctrl);
    assert_false(_contains(_screen_lines(ctrl), "GOLDSTÜCKE!"_s), "vor der Taste steht die Goldmeldung noch nicht"_s);
    Ref<InputEventKey> event = make<InputEventKey>();
    event->physical_keycode = KEY_X;
    event->pressed = true;
    ctrl->_unhandled_input(event);
    assert_true(_contains(_screen_lines(ctrl), "GOLDSTÜCKE!"_s), "nach der Taste laeuft der Text bis zur naechsten Pause weiter"_s);
    teardown();
}

// Waehrend der Pause bewegt sich nichts. Die Taste, die sie beendet,
// verfaellt danach (`POKE198,0` hinter dem `WAIT198,1`) -- ein
// Vorwaertsschritt darf also NICHT ausgeloest werden. Geprueft an der
// Spielerposition, nicht am Text: die Meldungen laufen ja weiter.
void TestCrystalShardDescent::test_the_releasing_key_does_not_also_move() {
    Ref<Node> ctrl = _prepare();
    _enter_treasure_room(ctrl);
    assert_true(prop(ctrl, "_awaiting_key_pause"_s).to<bool>());
    Ref<DungeonRuntimeState> state = _game_state()->dungeon_runtime_state;
    Vector2i before = Vector2i(state->row, state->col);
    Ref<InputEventKey> event = make<InputEventKey>();
    event->physical_keycode = KEY_UP;
    event->pressed = true;
    ctrl->_unhandled_input(event);
    assert_eq(Vector2i(state->row, state->col), before, "die Taste loest nur die Pause, sie zieht keinen Zug"_s);
    teardown();
}

// Der Schalter fuer Tests, die den Raum nur durchqueren.
void TestCrystalShardDescent::test_the_pauses_can_be_switched_off() {
    Ref<Node> ctrl = _prepare();
    set_prop(ctrl, "key_pauses_enabled"_s, false);
    _enter_treasure_room(ctrl);
    assert_false(prop(ctrl, "_awaiting_key_pause"_s).to<bool>());
    assert_true(_contains(_screen_lines(ctrl), "ZERBRECHLICH!"_s), "ohne Pausen laeuft der ganze Text durch"_s);
    teardown();
}

// Die Gegenprobe zu den Eintraegen: vier Bloecke bleiben WEISS, und zwei
// davon nur, weil der Sprungweg der Zeilenreihenfolge widerspricht.
//
// `ATTACKIERE` (twnp Z. 5640) meldet der Sweep als hellrot, weil Z. 5634
// davorsteht -- die Zeile ist aber Sprungziel aus Z. 5623, und der Weg
// fuehrt ueber den Schleifenkopf Z. 5620 (`PRINT"{05}@{C7}{9D}";`).
// Dasselbe bei `DU VERLÄSST`/`DIE GRUFT.` (Z. 5700, zwei Eingaenge).
//
// Ein Eintrag hier waere ein sichtbarer Fehler: Aktionswoerter sind weiss.
void TestCrystalShardDescent::test_the_jump_target_lines_of_kroloc_stay_white() {
    for (String line : array_of<String>(
             {"ATTACKIERE"_s, "GRAF KROLOC"_s, "DU VERLÄSST"_s,
              "DIE GRUFT."_s,  // Zwei Farben im Original (Z. 5642 purpur, Z. 5644 hellblau).

              "DER VAMPIRGRAF"_s})) {
        assert_false(
            IngameScreen::_LINE_COLOR_OVERRIDES().has(line), "'%s' erbt Weiss aus dem Schleifenkopf bzw. traegt zwei Farben"_s % line);
    }
}

// Abweichung Nr. 325: `twnm` Z. 5550 `SYS5681:SYS5681:PRINT"{9E}DU NIMMST
// DEN"` -- zwischen `HERAB!` und dem letzten Satz steht eine Leerzeile.
void TestCrystalShardDescent::test_the_shard_is_taken_after_a_blank_line() {
    Ref<Node> ctrl = _prepare();
    set_prop(ctrl, "shard_sequence_time_scale"_s, 0.0);
    invoke(ctrl, "_run_use_item"_s, "GLAS"_s);
    PackedStringArray lines = _screen_lines(ctrl);
    Int taken = -1;
    for (Int index = 0, index_end = lines.size(); index < index_end; ++index) {
        if (lines[index].find(DungeonItemUseService::MSG_SHARD_TAKEN_LINES()[0]) >= 0) {
            taken = index;
        }
    }
    assert_true(taken >= 2, "DU NIMMST DEN fehlt: %s"_s % array({lines}));
    assert_eq(lines[taken - 1].strip_edges(), ""_s, "Leerzeile vor DU NIMMST DEN: %s"_s % array({lines}));
    assert_true(lines[taken - 2].find("HERAB!"_s) >= 0, "davor HERAB!: %s"_s % array({lines}));
    teardown();
}

static const ClassBinder<TestCrystalShardDescent> binder_TestCrystalShardDescent(
    "TestCrystalShardDescent", "res://tests/test_crystal_shard_descent.gd", [](ClassInfo& c) {
        c.test(
            "test_the_reveal_draws_its_block_on_screen_lines_three_and_four",
            &TestCrystalShardDescent::test_the_reveal_draws_its_block_on_screen_lines_three_and_four);
        c.test(
            "test_the_first_descent_step_lands_on_the_reveal_position",
            &TestCrystalShardDescent::test_the_first_descent_step_lands_on_the_reveal_position);
        c.test(
            "test_the_last_descent_step_ends_on_screen_lines_thirteen_and_fourteen",
            &TestCrystalShardDescent::test_the_last_descent_step_ends_on_screen_lines_thirteen_and_fourteen);
        c.test("test_the_step_count_is_the_same_on_both_sides", &TestCrystalShardDescent::test_the_step_count_is_the_same_on_both_sides);
        c.test("test_every_step_clears_the_row_it_came_from", &TestCrystalShardDescent::test_every_step_clears_the_row_it_came_from);
        c.test(
            "test_the_wall_returns_exactly_from_original_line_eight_on",
            &TestCrystalShardDescent::test_the_wall_returns_exactly_from_original_line_eight_on);
        c.test(
            "test_the_restored_wall_matches_the_ring2_stamp_mask",
            &TestCrystalShardDescent::test_the_restored_wall_matches_the_ring2_stamp_mask);
        c.test(
            "test_the_closing_line_replaces_the_shard_with_wall",
            &TestCrystalShardDescent::test_the_closing_line_replaces_the_shard_with_wall);
        c.test(
            "test_the_closing_wall_continues_the_brick_pattern",
            &TestCrystalShardDescent::test_the_closing_wall_continues_the_brick_pattern);
        c.test(
            "test_the_overlay_is_transparent_outside_its_own_cells",
            &TestCrystalShardDescent::test_the_overlay_is_transparent_outside_its_own_cells);
        c.test("test_the_ceiling_shard_uses_the_falling_glyphs", &TestCrystalShardDescent::test_the_ceiling_shard_uses_the_falling_glyphs);
        c.test(
            "test_ceiling_reveal_and_first_step_share_one_position",
            &TestCrystalShardDescent::test_ceiling_reveal_and_first_step_share_one_position);
        c.test("test_the_ceiling_shard_clears_nothing", &TestCrystalShardDescent::test_the_ceiling_shard_clears_nothing);
        c.test("test_the_turn_reports_the_sequence", &TestCrystalShardDescent::test_the_turn_reports_the_sequence);
        c.test(
            "test_the_hunger_of_the_turn_head_sounds_after_the_sequence",
            &TestCrystalShardDescent::test_the_hunger_of_the_turn_head_sounds_after_the_sequence);
        c.test(
            "test_all_four_sentences_arrive_and_the_lock_opens_again",
            &TestCrystalShardDescent::test_all_four_sentences_arrive_and_the_lock_opens_again);
        c.test("test_the_sentences_do_not_arrive_all_at_once", &TestCrystalShardDescent::test_the_sentences_do_not_arrive_all_at_once);
        c.test("test_no_input_is_taken_while_the_sequence_runs", &TestCrystalShardDescent::test_no_input_is_taken_while_the_sequence_runs);
        c.test("test_the_three_sounds_stay_in_the_result", &TestCrystalShardDescent::test_the_three_sounds_stay_in_the_result);
        c.test(
            "test_the_two_wait_loops_carry_their_measured_values",
            &TestCrystalShardDescent::test_the_two_wait_loops_carry_their_measured_values);
        c.test(
            "test_the_release_loop_confirms_the_control_line_of_the_step_measurement",
            &TestCrystalShardDescent::test_the_release_loop_confirms_the_control_line_of_the_step_measurement);
        c.test(
            "test_the_wait_loops_are_not_linear_enough_to_extrapolate",
            &TestCrystalShardDescent::test_the_wait_loops_are_not_linear_enough_to_extrapolate);
        c.test(
            "test_each_of_the_four_sentences_carries_its_own_colour",
            &TestCrystalShardDescent::test_each_of_the_four_sentences_carries_its_own_colour);
        c.test("test_the_scene_is_not_one_colour", &TestCrystalShardDescent::test_the_scene_is_not_one_colour);
        c.test(
            "test_the_ambiguous_lines_are_not_in_the_global_table",
            &TestCrystalShardDescent::test_the_ambiguous_lines_are_not_in_the_global_table);
        c.test(
            "test_the_room_exit_stays_white_because_it_is_a_jump_target",
            &TestCrystalShardDescent::test_the_room_exit_stays_white_because_it_is_a_jump_target);
        c.test(
            "test_multi_line_messages_are_coloured_as_a_whole", &TestCrystalShardDescent::test_multi_line_messages_are_coloured_as_a_whole);
        c.test("test_the_first_entry_has_both_key_pauses", &TestCrystalShardDescent::test_the_first_entry_has_both_key_pauses);
        c.test("test_the_second_entry_skips_the_first_pause", &TestCrystalShardDescent::test_the_second_entry_skips_the_first_pause);
        c.test("test_no_pauses_once_the_shard_is_taken", &TestCrystalShardDescent::test_no_pauses_once_the_shard_is_taken);
        c.test(
            "test_the_room_text_stops_at_the_first_key_pause", &TestCrystalShardDescent::test_the_room_text_stops_at_the_first_key_pause);
        c.test("test_any_key_releases_the_pause", &TestCrystalShardDescent::test_any_key_releases_the_pause);
        c.test("test_the_releasing_key_does_not_also_move", &TestCrystalShardDescent::test_the_releasing_key_does_not_also_move);
        c.test("test_the_pauses_can_be_switched_off", &TestCrystalShardDescent::test_the_pauses_can_be_switched_off);
        c.test(
            "test_the_jump_target_lines_of_kroloc_stay_white", &TestCrystalShardDescent::test_the_jump_target_lines_of_kroloc_stay_white);
        c.test("test_the_shard_is_taken_after_a_blank_line", &TestCrystalShardDescent::test_the_shard_is_taken_after_a_blank_line);
    });

}  // namespace ddd
