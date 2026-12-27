// Uebersetzt aus tests/test_dungeon_message_colours.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_door_service.h"
#include "game/dungeon3d/dungeon_item_use_service.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/dungeon_turn_processor.h"
#include "game/dungeon3d/dungeon_turn_result.h"
#include "game/dungeon3d/kroloc_crypt_combat_service.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/quest_item_state.h"
#include "game/ui/c64_palette.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Abweichung Nr. 243.7: der Farbkanal AN DER MELDUNG.
//
// `IngameScreen._LINE_COLOR_OVERRIDES` schlaegt ueber die vollstaendige
// Zeichenkette nach und gilt spielweit. Ein Eintrag ist deshalb nur
// zulaessig, wenn dieselbe Zeile im ganzen Spiel nur EINE Farbe traegt
// (Regel aus Nr. 43). Vier Bloecke der beiden Gewoelbe erfuellen das nicht
// -- mit `tools/find_message_colours.py` ueber alle achtzehn Treiber erhoben:
//
//     HAST DU NICHT!    twnm/twnp 5370 hellrot  ·  twnj 4129 hellgruen
//     DER VAMPIRGRAF    twnp 5642 purpur        ·  twnp 5644 hellblau
//     AUS DRACHEN-      twnm 6208 cyan          ·  twnn 6090 hellgruen
//     NICHTS.           acht Stellen gelb       ·  twnq 2330 hellgruen
//
// Dazu `DU FINDEST EINEN`/`DU FINDEST EINE`, die es im Original gar nicht
// als PRINT-Literal gibt: Z. 6000 endet auf `PRINT"{9E}DU FINDEST";` --
// mit Semikolon --, und Z. 6020/6030 haengen `" EINEN"`/`" EINE"` an. Auf
// dem Schirm steht damit genau eine Zeile `DU FINDEST EINEN`, und der Port
// bricht sie richtig um; nur der SWEEP kann sie nicht pruefen.
//
// Die Farben stehen alle in einer Zeile und werden von den folgenden
// geerbt. Keine der erbenden Programmzeilen ist Sprungziel -- gegengeprueft
// mit `grep -oE "(GOTO|GOSUB|THEN) ?<nr>"` (Werkzeug 14 verlangt genau
// das, weil ein Sweep an jedem Sprungziel falsch liegt).
//
// **Zwei Ebenen, mit Absicht.** Die Dienstetests unten pruefen, dass der
// richtige Index an der richtigen Meldung haengt; die Anzeigetests pruefen
// das FERTIGE Bild. Ein Prüfmass, das eine Stufe vor dem Ergebnis endet,
// saehe nicht, ob der Controller den Kanal ueberhaupt anwendet.
class TestDungeonMessageColours : public McpTestSuite {
    DDD_CLASS(TestDungeonMessageColours, McpTestSuite)
public:
    static constexpr Int NO_RANDOM_EVENT_DENOMINATOR = Int(1) << 30;
    static const String& CURSOR();

    Ref<GameStateData> _created_game_state;
    Ref<Node> _created_scene;

    String suite_name() override;
    Ref<DungeonLevelData> _level_with(Int tile_ahead);
    Ref<DungeonRuntimeState> _state_facing_north();
    void test_the_search_result_is_yellow_and_the_word_before_it_is_not();
    void test_the_empty_search_is_yellow_too();
    void test_the_magic_armor_reaction_is_cyan_in_all_of_its_lines();
    void test_the_missing_item_answer_is_light_red();
    void test_the_vampire_count_carries_two_different_colours();
    void test_the_crypt_action_words_keep_the_loop_colour();
    void test_the_missing_dagger_in_the_crypt_is_light_red();
    void test_merging_shifts_the_colour_indices();
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<Node> _prepare();
    void teardown() override;
    Ref<DddBitmapLabel> _label(Ref<Node> ctrl);
    bool _face_tile(Ref<Node> scene, Ref<GameStateData> gs, Int tile_code);
    void _send_key(Ref<Node> ctrl, Int keycode);
    void test_a_found_secret_passage_is_yellow_on_screen();
    void test_an_empty_search_is_yellow_on_screen_too();
    void test_the_colour_table_and_the_channel_never_contradict_each_other();
    Array _alle_gefaerbten_meldungen();
};

const String& TestDungeonMessageColours::CURSOR() {
    static const String value = IngameScreen::MOVEMENT_CURSOR;
    return value;
}

String TestDungeonMessageColours::suite_name() {
    return "dungeon_message_colours"_s;
}

// ----- Ebene 1: der Index haengt an der richtigen Meldung -----

// Baut ein Gewoelbe mit einer einzigen Zelle vor dem Spieler.
Ref<DungeonLevelData> TestDungeonMessageColours::_level_with(Int tile_ahead) {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 1, 3, 3);
    for (Int row = 0; row < 3; ++row) {
        for (Int col = 0; col < 3; ++col) {
            Ref<DungeonCellData> cell = make<DungeonCellData>();
            cell->row = row;
            cell->col = col;
            cell->tile_code = row == 0 && col == 1 ? tile_ahead : DungeonCellData::FREE;
            level->cells.append(cell);
        }
    }
    return level;
}

Ref<DungeonRuntimeState> TestDungeonMessageColours::_state_facing_north() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 1;
    state->col = 1;
    state->facing = DungeonRuntimeState::Facing::NORTH;
    return state;
}

// Z. 6000 `{9E}` gilt bis Z. 6090: Fundtext und Fehlanzeige sind gelb, das
// Wort `SUCHEN` davor nicht -- es steht VOR dem Farbbyte.
void TestDungeonMessageColours::test_the_search_result_is_yellow_and_the_word_before_it_is_not() {
    Dictionary colors;
    TypedArray<String> messages = [&] {
        const Ref<DungeonLevelData> part1 = _level_with(DungeonCellData::DOOR);
        const Ref<DungeonRuntimeState> part2 = _state_facing_north();
        const Dictionary part7 = colors;
        return DungeonDoorService::search(part1, part2, nullptr, true, ""_s, TypedArray<String>(), part7);
    }();
    assert_eq(messages[0], DungeonDoorService::MSG_SEARCHING);
    assert_false(colors.has(0), "Z. 6000 druckt SUCHEN vor dem Farbbyte"_s);
    for (Int index = 1, index_end = messages.size(); index < index_end; ++index) {
        assert_eq(to_int(colors.get(index, -1)), DungeonTurnResult::COLOR_YELLOW, "'%s' muss gelb sein"_s % messages[index]);
    }
}

// Z. 6090 erbt dasselbe `{9E}` -- obwohl `NICHTS.` spielweit mehrdeutig ist
// (`twnq` Z. 2330 hellgruen) und deshalb nicht in die Tabelle darf.
void TestDungeonMessageColours::test_the_empty_search_is_yellow_too() {
    Dictionary colors;
    TypedArray<String> messages = [&] {
        const Ref<DungeonLevelData> part1 = _level_with(DungeonCellData::FREE);
        const Ref<DungeonRuntimeState> part2 = _state_facing_north();
        const Dictionary part7 = colors;
        return DungeonDoorService::search(part1, part2, nullptr, true, ""_s, TypedArray<String>(), part7);
    }();
    assert_true(messages.has(DungeonDoorService::MSG_NOTHING));
    Int index = messages.find(DungeonDoorService::MSG_NOTHING);
    assert_eq(to_int(colors.get(index, -1)), DungeonTurnResult::COLOR_YELLOW);
}

// Z. 6207 setzt `{9F}` und faerbt damit den ganzen Ruestungsblock bis
// Z. 6212 -- auch die zwei Zeilen, die global nicht eintragbar sind
// (`AUS DRACHEN-` und `MAG. RÜSTUNG`).
void TestDungeonMessageColours::test_the_magic_armor_reaction_is_cyan_in_all_of_its_lines() {
    Ref<CharacterData> character = make<CharacterData>();
    character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    Dictionary colors;
    TypedArray<String> messages = [&] {
        const Ref<DungeonLevelData> part1 = _level_with(DungeonCellData::LOCKED);
        const Ref<DungeonRuntimeState> part2 = _state_facing_north();
        const Ref<CharacterData> part3 = character;
        const Dictionary part7 = colors;
        return DungeonDoorService::search(part1, part2, part3, true, ""_s, TypedArray<String>(), part7);
    }();
    Int geprueft = 0;
    for (Int index = 0, index_end = messages.size(); index < index_end; ++index) {
        String text = messages[index];
        if (!(DungeonDoorService::MSG_MAGIC_ARMOR_REACTION_1_LINES().has(text)
              || DungeonDoorService::MSG_MAGIC_ARMOR_REACTION_2_LINES().has(text))) {
            continue;
        }
        assert_eq(to_int(colors.get(index, -1)), DungeonTurnResult::COLOR_CYAN, "'%s'"_s % text);
        geprueft += 1;
    }
    assert_eq(
        geprueft,
        DungeonDoorService::MSG_MAGIC_ARMOR_REACTION_1_LINES().size() + DungeonDoorService::MSG_MAGIC_ARMOR_REACTION_2_LINES().size(),
        "jede Zeile des Blocks muss geprueft sein"_s);
    // Und die zwei Zeilen, um die es ueberhaupt ging, sind dabei.
    assert_true(messages.has("AUS DRACHEN-"_s));
    assert_true(messages.has("MAG. RÜSTUNG"_s));
}

// Z. 5370 `PRINT"{96}HAST DU NICHT!{13}"` -- hellrot, aber `twnj` Z. 4129
// zeigt dieselbe Zeile hellgruen.
void TestDungeonMessageColours::test_the_missing_item_answer_is_light_red() {
    Dictionary colors;
    TypedArray<String> messages = [&] {
        const Ref<DungeonLevelData> part1 = _level_with(DungeonCellData::LOCKED);
        const Ref<DungeonRuntimeState> part2 = _state_facing_north();
        const Ref<QuestItemState> part3 = make<QuestItemState>();
        const Dictionary part7 = colors;
        return DungeonItemUseService::use_word(part1, part2, part3, "DRAC"_s, TypedArray<String>(), nullptr, part7);
    }();
    assert_eq(messages, array_of<String>({DungeonItemUseService::MSG_DONT_HAVE}));
    assert_eq(to_int(colors.get(0, -1)), DungeonTurnResult::COLOR_LIGHT_RED);
}

// Z. 5642 purpur gegen Z. 5644 hellblau -- dieselbe erste Zeile, zwei
// Farben. Genau daran scheitert eine zeilenweise Tabelle.
void TestDungeonMessageColours::test_the_vampire_count_carries_two_different_colours() {
    Ref<CharacterData> character = make<CharacterData>();
    character->attack = 20;
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260903);
    Dictionary parry_colors;
    TypedArray<String> parry = KrolocCryptCombatService::resolve_player_attack(character, rng, TypedArray<Dictionary>(), parry_colors);
    Int parry_index = parry.find(KrolocCryptCombatService::MSG_ATTACK_PARRIED);
    assert_true(parry_index >= 0, "mit AT=20 pariert der Graf immer: %s"_s % array({parry}));
    assert_eq(to_int(parry_colors.get(parry_index, -1)), DungeonTurnResult::COLOR_PURPLE);
    Dictionary spell_colors;
    TypedArray<String> spell = KrolocCryptCombatService::resolve_player_spell(TypedArray<Dictionary>(), spell_colors);
    Int spell_index = spell.find(KrolocCryptCombatService::MSG_SPELL_ABSORBED);
    assert_true(spell_index >= 0);
    assert_eq(to_int(spell_colors.get(spell_index, -1)), DungeonTurnResult::COLOR_LIGHT_BLUE);
    // Bewegliches Pruefmass: beide Bloecke beginnen mit derselben Zeile.
    assert_true(KrolocCryptCombatService::MSG_ATTACK_PARRIED.begins_with("DER VAMPIRGRAF"_s));
    assert_true(KrolocCryptCombatService::MSG_SPELL_ABSORBED.begins_with("DER VAMPIRGRAF"_s));
    assert_true(
        parry_colors[parry_index] != spell_colors[spell_index],
        "dieselbe Zeile, zwei Farben -- sonst waere ein Tabelleneintrag moeglich"_s);
}

// Und die Aktionswoerter davor bleiben ohne Eintrag: `ATTACKIERE` (Z. 5640)
// und `ZAUBERSPRUCH` (Z. 5644) stehen VOR dem Farbbyte und erben das `{05}`
// des Schleifenkopfs Z. 5620.
void TestDungeonMessageColours::test_the_crypt_action_words_keep_the_loop_colour() {
    Ref<CharacterData> character = make<CharacterData>();
    character->attack = 20;
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260903);
    Dictionary parry_colors;
    KrolocCryptCombatService::resolve_player_attack(character, rng, TypedArray<Dictionary>(), parry_colors);
    assert_false(parry_colors.has(0), "ATTACKIERE traegt keine eigene Farbe"_s);
    Dictionary spell_colors;
    KrolocCryptCombatService::resolve_player_spell(TypedArray<Dictionary>(), spell_colors);
    assert_false(spell_colors.has(0), "ZAUBERSPRUCH traegt keine eigene Farbe"_s);
}

// Abweichung Nr. 473, `twnp` Z. 5370: auch in der Gruft ist die Absage
// hellrot; der Gegenangriff dahinter behaelt seine Farben.
void TestDungeonMessageColours::test_the_missing_dagger_in_the_crypt_is_light_red() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<DungeonTurnResult> result = [&] {
        const Ref<DungeonRuntimeState> part1 = make<DungeonRuntimeState>();
        const Ref<CharacterData> part2 = make<CharacterData>();
        const Ref<QuestItemState> part3 = make<QuestItemState>();
        const Ref<GameFlagState> part4 = make<GameFlagState>();
        const Ref<RandomNumberGenerator> part6 = rng;
        return make<DungeonTurnProcessor>()->process_crypt_use_item(part1, part2, part3, part4, "DOLC"_s, part6);
    }();
    assert_eq(result->messages[0], "HAST DU NICHT!"_s);
    assert_eq(result->message_color_indices.get(0, -1), DungeonTurnResult::COLOR_LIGHT_RED);
    assert_ne(result->message_color_indices.get(1, -1), DungeonTurnResult::COLOR_LIGHT_RED);
}

// Die Dienste zaehlen ab 0 IHRER Liste. `merge_messages()` verschiebt die
// Indizes um den bereits vorhandenen Bestand -- ohne das faerbte eine
// zweite Meldungsquelle im selben Zug die falschen Zeilen.
void TestDungeonMessageColours::test_merging_shifts_the_colour_indices() {
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    result->messages.append("SCHON DA"_s);
    result->merge_messages(array({"ROT"_s}), dict({{0, DungeonTurnResult::COLOR_LIGHT_RED}}));
    result->merge_messages(array({"CYAN"_s}), dict({{0, DungeonTurnResult::COLOR_CYAN}}));
    assert_eq(result->messages, array_of<String>({"SCHON DA"_s, "ROT"_s, "CYAN"_s}));
    assert_false(result->message_color_indices.has(0));
    assert_eq(to_int(result->message_color_indices[1]), DungeonTurnResult::COLOR_LIGHT_RED);
    assert_eq(to_int(result->message_color_indices[2]), DungeonTurnResult::COLOR_CYAN);
}

// ----- Ebene 2: das fertige Bild -----

Ref<SceneTree> TestDungeonMessageColours::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestDungeonMessageColours::_game_state() {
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

// Aufbau wie in `test_dungeon_input_cursor`, plus der Wachposten aus
// Nr. 4a der 76. Sitzung: ohne ihn ist jede Negativpruefung dieser Suite im
// headless-Ersatzlaeufer gruen, ohne etwas geprueft zu haben.
Ref<Node> TestDungeonMessageColours::_prepare() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    // CACHE_MODE_IGNORE_DEEP: sonst misst die Suite die Vorgaengerfassung
    // des Controllers.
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
    assert_true(
        prop(scene, "_map_data"_s) != nullptr, "die Szene ist nicht hochgekommen -- ohne Editor fehlen IngameScreen/Dungeon3DView"_s);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260903);
    set_prop(scene, "_rng"_s, rng);
    Ref<DungeonMapData> map_data = prop(scene, "_map_data"_s).to<DungeonMapData>();
    map_data->encounter_chance_denominator = NO_RANDOM_EVENT_DENOMINATOR;
    map_data->trap_chance_denominator = NO_RANDOM_EVENT_DENOMINATOR;
    gs->character->food = 99;
    gs->character->poison_level = 0;
    gs->character->vitality = gs->character->vitality_max;
    set_prop(scene, "search_dot_delay_seconds"_s, 0.0);
    return scene;
}

void TestDungeonMessageColours::teardown() {
    if (_created_scene != nullptr) {
        _created_scene->queue_free();
        _created_scene = nullptr;
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<DddBitmapLabel> TestDungeonMessageColours::_label(Ref<Node> ctrl) {
    return cast<DddBitmapLabel>(invoke(prop(ctrl, "_ingame_screen"_s), "get_node"_s, "ContentRoot/MessageArea/MessageLabel"_s));
}

// Stellt den Spieler vor eine Zelle des gesuchten Typs. Keine feste
// Koordinate -- die Karte darf sich aendern, ohne den Test zu brechen.
bool TestDungeonMessageColours::_face_tile(Ref<Node> scene, Ref<GameStateData> gs, Int tile_code) {
    Ref<DungeonRuntimeState> state = gs->dungeon_runtime_state;
    Ref<DungeonMapData> map_data = prop(scene, "_map_data"_s).to<DungeonMapData>();
    for (Int level_index = 0, level_index_end = map_data->level_count(); level_index < level_index_end; ++level_index) {
        Ref<DungeonLevelData> level = map_data->get_level(level_index);
        if (level == nullptr) {
            continue;
        }
        for (Int row = 0, row_end = level->height; row < row_end; ++row) {
            for (Int col = 0, col_end = level->width; col < col_end; ++col) {
                if (level->get_tile_code(row, col) != tile_code) {
                    continue;
                }
                for (Int facing = 0; facing < 4; ++facing) {
                    Int back_row = row - DungeonRuntimeState::row_offset(facing);
                    Int back_col = col - DungeonRuntimeState::col_offset(facing);
                    if (level->get_tile_code(back_row, back_col) != DungeonCellData::FREE) {
                        continue;
                    }
                    state->level_index = level_index;
                    state->row = back_row;
                    state->col = back_col;
                    state->facing = facing;
                    return true;
                }
            }
        }
    }
    return false;
}

void TestDungeonMessageColours::_send_key(Ref<Node> ctrl, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->physical_keycode = keycode;
    event->pressed = true;
    ctrl->_unhandled_input(event);
}

// **Der eigentliche Befund am Bild.** Nach einem SUCHEN, das einen
// Geheimgang findet, muss `DU FINDEST EINEN` / `GEHEIMGANG!` gelb stehen --
// und die Zeile mit den fuenf Punkten darueber weiss.
//
// Genau das konnte die Tabelle nicht: `DU FINDEST EINEN` gibt es im
// Original nicht als Literal, und `GEHEIMGANG!` allein einzutragen haette
// den Satz halb gefaerbt.
void TestDungeonMessageColours::test_a_found_secret_passage_is_yellow_on_screen() {
    Ref<Node> ctrl = _prepare();
    Ref<GameStateData> gs = _game_state();
    assert_true(_face_tile(ctrl, gs, DungeonCellData::DOOR), "die Schatzhoehle hat keine DOOR-Zelle mit begehbarem Feld davor"_s);
    _send_key(ctrl, KEY_S);
    Ref<DddBitmapLabel> label = _label(ctrl);
    PackedStringArray lines = label->text.split("\n"_s);
    Int such_index = -1;
    Int fund_index = -1;
    Int gang_index = -1;
    for (Int i = 0, i_end = lines.size(); i < i_end; ++i) {
        String line = lines[i];
        if (line.begins_with(CURSOR() + DungeonDoorService::MSG_SEARCHING)) {
            such_index = i;
        } else if (line == "DU FINDEST EINEN"_s) {
            fund_index = i;
        } else if (line == "GEHEIMGANG!"_s) {
            gang_index = i;
        }
    }
    assert_true(such_index >= 0, "SUCHEN-Zeile fehlt: %s"_s % array({lines}));
    assert_true(fund_index >= 0, "Fundzeile fehlt: %s"_s % array({lines}));
    assert_true(gang_index >= 0, "zweite Fundzeile fehlt: %s"_s % array({lines}));
    assert_eq(label->line_colors[fund_index], IngameScreen::YELLOW_MESSAGE_COLOR(), "DU FINDEST EINEN"_s);
    assert_eq(label->line_colors[gang_index], IngameScreen::YELLOW_MESSAGE_COLOR(), "GEHEIMGANG!"_s);
    assert_eq(label->line_colors[such_index], IngameScreen::DEFAULT_MESSAGE_COLOR, "SUCHEN steht in Z. 6000 VOR dem Farbbyte"_s);
    teardown();
}

// Und die Gegenprobe im selben Bild: findet die Suche nichts, ist die
// Fehlanzeige ebenfalls gelb -- obwohl `NICHTS.` global nicht eintragbar
// ist. Ohne diesen Fall bewiese der Test oben nur, dass IRGENDETWAS gelb
// wird.
void TestDungeonMessageColours::test_an_empty_search_is_yellow_on_screen_too() {
    Ref<Node> ctrl = _prepare();
    Ref<GameStateData> gs = _game_state();
    assert_true(_face_tile(ctrl, gs, DungeonCellData::WALL), "keine Wandzelle mit begehbarem Feld davor gefunden"_s);
    _send_key(ctrl, KEY_S);
    Ref<DddBitmapLabel> label = _label(ctrl);
    PackedStringArray lines = label->text.split("\n"_s);
    Int index = -1;
    for (Int i = 0, i_end = lines.size(); i < i_end; ++i) {
        if (lines[i] == DungeonDoorService::MSG_NOTHING) {
            index = i;
        }
    }
    assert_true(index >= 0, "Fehlanzeige fehlt: %s"_s % array({lines}));
    assert_eq(label->line_colors[index], IngameScreen::YELLOW_MESSAGE_COLOR());
    teardown();
}

// **Zwei unabhaengige Quellen derselben Farbe muessen sich einig sein.**
// Wo eine vom Farbkanal gefaerbte Zeile ZUSAETZLICH in
// `IngameScreen._LINE_COLOR_OVERRIDES` steht, gewinnt die Tabelle beim
// Zeichnen (`_color_for_line()` benutzt den Kanalwert nur als Vorgabe).
// Sagen beide Verschiedenes, sieht man auf dem Schirm die Tabelle und im
// Test den Kanal -- ein Widerspruch, der sonst niemandem auffiele.
//
// Betroffen sind heute `NICHT JETZT` (hellrot) und `DIE TÜR ÖFFNET`/`SICH!`
// (cyan); die vier Bloecke aus Nr. 243.7 stehen bewusst NICHT in der
// Tabelle.
void TestDungeonMessageColours::test_the_colour_table_and_the_channel_never_contradict_each_other() {
    Int geprueft = 0;
    for (Variant fall : _alle_gefaerbten_meldungen()) {
        Array messages = fall[0].to<Array>();
        Dictionary colors = fall[1].to<Dictionary>();
        for (Int index = 0, index_end = messages.size(); index < index_end; ++index) {
            if (!colors.has(index)) {
                continue;
            }
            String text = to_string(messages[index]);
            if (!IngameScreen::_LINE_COLOR_OVERRIDES().has(text)) {
                continue;
            }
            assert_eq(
                C64Palette::color(to_int(colors[index])), IngameScreen::_LINE_COLOR_OVERRIDES()[text].to<Color>(),
                "'%s': Tabelle und Farbkanal widersprechen sich"_s % text);
            geprueft += 1;
        }
    }
    assert_true(geprueft > 0, "kein einziger Ueberschneidungsfall -- prueft der Test noch etwas?"_s);
}

// Jede Meldungsquelle dieses Kanals einmal, als [messages, colors]-Paar.
Array TestDungeonMessageColours::_alle_gefaerbten_meldungen() {
    Array faelle;
    for (Int tile : array_of<Int>({DungeonCellData::DOOR, DungeonCellData::LOCKED, DungeonCellData::FREE})) {
        Ref<CharacterData> character = make<CharacterData>();
        character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
        Dictionary colors;
        TypedArray<String> messages = [&] {
            const Ref<DungeonLevelData> part1 = _level_with(tile);
            const Ref<DungeonRuntimeState> part2 = _state_facing_north();
            const Ref<CharacterData> part3 = character;
            const Dictionary part7 = colors;
            return DungeonDoorService::search(part1, part2, part3, true, ""_s, TypedArray<String>(), part7);
        }();
        faelle.append(array({messages, colors}));
    }
    // BENUTZE ohne Gegenstand und mit -- die Tuer, die aufgeht, steht in der
    // Tabelle und ist damit der eigentliche Ueberschneidungsfall.
    Dictionary leer_colors;
    faelle.append(array(
        {[&] {
             const Ref<DungeonLevelData> part1 = _level_with(DungeonCellData::LOCKED);
             const Ref<DungeonRuntimeState> part2 = _state_facing_north();
             const Ref<QuestItemState> part3 = make<QuestItemState>();
             const Dictionary part7 = leer_colors;
             return DungeonItemUseService::use_word(part1, part2, part3, "DRAC"_s, TypedArray<String>(), nullptr, part7);
         }(),
         leer_colors}));
    Ref<QuestItemState> mit_klaue = make<QuestItemState>();
    mit_klaue->grant_quest_item(DungeonItemUseService::DRAGON_CLAW_ITEM);
    Ref<CharacterData> geruestet = make<CharacterData>();
    geruestet->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    Dictionary tuer_colors;
    faelle.append(array(
        {[&] {
             const Ref<DungeonLevelData> part1 = _level_with(DungeonCellData::LOCKED);
             const Ref<DungeonRuntimeState> part2 = _state_facing_north();
             const Ref<QuestItemState> part3 = mit_klaue;
             const Ref<CharacterData> part6 = geruestet;
             const Dictionary part7 = tuer_colors;
             return DungeonItemUseService::use_word(part1, part2, part3, "DRAC"_s, TypedArray<String>(), part6, part7);
         }(),
         tuer_colors}));
    return faelle;
}

static const ClassBinder<TestDungeonMessageColours> binder_TestDungeonMessageColours(
    "TestDungeonMessageColours", "res://tests/test_dungeon_message_colours.gd", [](ClassInfo& c) {
        c.test(
            "test_the_search_result_is_yellow_and_the_word_before_it_is_not",
            &TestDungeonMessageColours::test_the_search_result_is_yellow_and_the_word_before_it_is_not);
        c.test("test_the_empty_search_is_yellow_too", &TestDungeonMessageColours::test_the_empty_search_is_yellow_too);
        c.test(
            "test_the_magic_armor_reaction_is_cyan_in_all_of_its_lines",
            &TestDungeonMessageColours::test_the_magic_armor_reaction_is_cyan_in_all_of_its_lines);
        c.test("test_the_missing_item_answer_is_light_red", &TestDungeonMessageColours::test_the_missing_item_answer_is_light_red);
        c.test(
            "test_the_vampire_count_carries_two_different_colours",
            &TestDungeonMessageColours::test_the_vampire_count_carries_two_different_colours);
        c.test(
            "test_the_crypt_action_words_keep_the_loop_colour",
            &TestDungeonMessageColours::test_the_crypt_action_words_keep_the_loop_colour);
        c.test(
            "test_the_missing_dagger_in_the_crypt_is_light_red",
            &TestDungeonMessageColours::test_the_missing_dagger_in_the_crypt_is_light_red);
        c.test("test_merging_shifts_the_colour_indices", &TestDungeonMessageColours::test_merging_shifts_the_colour_indices);
        c.test(
            "test_a_found_secret_passage_is_yellow_on_screen", &TestDungeonMessageColours::test_a_found_secret_passage_is_yellow_on_screen);
        c.test("test_an_empty_search_is_yellow_on_screen_too", &TestDungeonMessageColours::test_an_empty_search_is_yellow_on_screen_too);
        c.test(
            "test_the_colour_table_and_the_channel_never_contradict_each_other",
            &TestDungeonMessageColours::test_the_colour_table_and_the_channel_never_contradict_each_other);
    });

}  // namespace ddd
