// Uebersetzt aus tests/test_dungeon_equipment_change.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/items/armor_data.h"
#include "game/items/equipment_catalog.h"
#include "game/items/equipment_change_lines.h"
#include "game/items/equipment_result.h"
#include "game/items/equipment_service.h"
#include "game/items/shield_data.h"
#include "game/items/weapon_data.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Waffen- und Ruestungswechsel in der Dungeonerkundung
// (`ddd.twnm.prg`/`ddd.twnp.prg` Z. 136 `W` -> GOSUB3000, Z. 138 `R` ->
// GOSUB3100). Analyse: docs/dungeon_equipment_change_analysis.md.
//
// Der wichtigste Befund steckt in der EINEN Zeile, die die Dungeonfassung
// gegenueber der Weltkartenfassung NICHT hat:
//
//   twna 251 IFU$="G"ANDSR>9GOTO254      Ausnahme fuer die MAG. RUESTUNG
//   twnm/twnp                            fehlt
//
// Auf der Weltkarte darf die Magische Ruestung ab Staerke > 9 angelegt
// werden, im Dungeon braucht sie ihre vollen 16 Punkte.
class TestDungeonEquipmentChange : public McpTestSuite {
    DDD_CLASS(TestDungeonEquipmentChange, McpTestSuite)
public:
    static constexpr Int MAGIC_ARMOR_INDEX = 6;
    static constexpr Int DEFAULT_ARMOR_INDEX = 0;
    static constexpr Int UNARMED_WEAPON_INDEX = 0;
    static constexpr Int NO_RANDOM_EVENT_DENOMINATOR = Int(1) << 30;
    // --- Nr. 201: die Schildrueckfrage aus Z. 3070 --------------------------------

    static constexpr Int SPELL_WING_WEAPON_INDEX = 18;
    static constexpr Int SWORD_WEAPON_INDEX = 5;
    static constexpr Int TWO_HANDED_WEAPON_INDEX = 7;
    static constexpr Int LARGE_SHIELD_INDEX = 1;

    Ref<GameStateData> _created_game_state;
    Ref<Node> _created_scene;

    String suite_name() override;
    Ref<CharacterData> _character(Int strength);
    void test_the_world_map_lets_the_magic_armor_through_at_strength_ten();
    void test_the_dungeon_refuses_the_magic_armor_at_strength_ten();
    void test_the_dungeon_allows_the_magic_armor_at_full_strength();
    void test_the_exception_does_not_leak_to_the_other_armors();
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<Node> _prepare();
    void teardown() override;
    void _send_key(Ref<Node> ctrl, Int keycode);
    PackedStringArray _screen_lines(Ref<Node> ctrl);
    Array _line_colors(Ref<Node> ctrl);
    void test_w_opens_the_weapon_prompt();
    void test_r_opens_the_armor_prompt();
    void test_w_then_a_equips_the_bare_hands();
    void test_r_then_a_equips_the_clothes();
    void test_r_then_g_is_refused_in_the_dungeon_at_strength_ten();
    void test_an_out_of_range_key_keeps_the_current_armor_and_closes_the_prompt();
    void test_the_movement_keys_are_the_arrow_keys_only();
    Ref<CharacterData> _shield_bearer(Ref<GameStateData> gs);
    void test_only_the_spell_wing_asks_for_a_shield();
    void test_declining_leaves_the_shield_off();
    void test_accepting_picks_the_large_shield_first();
    void test_the_lines_before_the_question_stop_at_ready();
    void test_the_shield_lines_are_the_two_of_line_3080();
    void _choose_spell_wing(Ref<Node> ctrl);
    void test_the_spell_wing_opens_the_shield_question();
    void test_a_one_handed_weapon_asks_nothing();
    void test_answering_no_keeps_the_shield_off();
    void test_answering_yes_attaches_the_shield();
    void test_any_other_key_keeps_waiting();
    void test_the_shield_question_has_no_round_timer();
    void test_the_shield_question_is_answered_in_combat_too();
};

String TestDungeonEquipmentChange::suite_name() {
    return "dungeon_equipment_change"_s;
}

// ----- Regelebene (ohne Szene) -----

Ref<CharacterData> TestDungeonEquipmentChange::_character(Int strength) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->strength = strength;
    character->dexterity = 20;
    character->vitality = 100;
    character->vitality_max = 100;
    character->food = 40;
    TypedArray<Int> owned = array_of<Int>({MAGIC_ARMOR_INDEX});
    character->owned_armor_ids = owned;
    return character;
}

// `twna` Z. 251: die Weltkarte laesst die Magische Ruestung ab Staerke > 9
// durch, obwohl die Tabelle 16 fordert.
void TestDungeonEquipmentChange::test_the_world_map_lets_the_magic_armor_through_at_strength_ten() {
    Ref<CharacterData> character = _character(10);
    Ref<EquipmentResult> result = EquipmentService::equip_armor(character, MAGIC_ARMOR_INDEX);
    assert_true(result->success, "Weltkarte: Staerke 10 muss reichen (Z. 251)"_s);
    assert_eq(character->equipped_armor_id, MAGIC_ARMOR_INDEX);
}

// `twnm`/`twnp` Z. 3100-3150 kennen die Zeile nicht -- hier gilt die
// Tabellenschwelle von 16.
void TestDungeonEquipmentChange::test_the_dungeon_refuses_the_magic_armor_at_strength_ten() {
    Ref<CharacterData> character = _character(10);
    Ref<EquipmentResult> result = EquipmentService::equip_armor(character, MAGIC_ARMOR_INDEX, false);
    assert_false(result->success, "Dungeon: Staerke 10 darf NICHT reichen"_s);
    assert_eq(result->blocked_reason, "insufficient_strength"_s);
    assert_eq(character->equipped_armor_id, DEFAULT_ARMOR_INDEX, "die alte Ruestung bleibt an"_s);
}

// Gegenprobe: mit den vollen 16 Punkten gelingt es auch im Dungeon.
void TestDungeonEquipmentChange::test_the_dungeon_allows_the_magic_armor_at_full_strength() {
    Ref<CharacterData> character = _character(16);
    Ref<EquipmentResult> result = EquipmentService::equip_armor(character, MAGIC_ARMOR_INDEX, false);
    assert_true(result->success);
    assert_eq(character->equipped_armor_id, MAGIC_ARMOR_INDEX);
}

// Die Ausnahme betrifft NUR die Magische Ruestung -- Z. 251 prueft
// ausdruecklich `U$="G"`.
void TestDungeonEquipmentChange::test_the_exception_does_not_leak_to_the_other_armors() {
    for (Int index = 0; index < MAGIC_ARMOR_INDEX; ++index) {
        Ref<ArmorData> armor = EquipmentCatalog::get_armor(index);
        assert_true(armor != nullptr, "Ruestung %d fehlt im Katalog"_s % index);
        assert_eq(armor->minimum_strength_override, -1, "nur Index %d traegt die Ausnahme, nicht %d"_s % array({MAGIC_ARMOR_INDEX, index}));
    }
}

// ----- Bildschirmebene (mit Szene) -----

Ref<SceneTree> TestDungeonEquipmentChange::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestDungeonEquipmentChange::_game_state() {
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

// Wie in test_dungeon_turn_per_keypress: `_ready()` ueberspringt
// `_load_and_start()` im Editor, deshalb explizit nachholen. Begegnungs- und
// Fallenwuerfel werden stillgelegt (siehe
// [[feedback_dungeon_suite_flake_in_full_run]]).
Ref<Node> TestDungeonEquipmentChange::_prepare() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    Ref<PackedScene> packed = cast<PackedScene>(load("res://scenes/dungeon3d/schatzhoehle.tscn"_s));
    assert_true(packed != nullptr, "schatzhoehle.tscn konnte nicht geladen werden"_s);
    Ref<Node> scene = packed->instantiate();
    set_prop(scene, "combat_flash_seconds"_s, 0.0);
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
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260811);
    set_prop(scene, "_rng"_s, rng);
    Ref<DungeonMapData> map_data = prop(scene, "_map_data"_s).to<DungeonMapData>();
    map_data->encounter_chance_denominator = NO_RANDOM_EVENT_DENOMINATOR;
    map_data->trap_chance_denominator = NO_RANDOM_EVENT_DENOMINATOR;
    // Ein satter, ungiftiger Charakter -- sonst schieben sich Gift-/
    // Hungerzeilen zwischen die geprueften Meldungen (siehe
    // [[feedback_the_default_character_starves]]).
    gs->character->food = 99;
    gs->character->poison_level = 0;
    gs->character->vitality = gs->character->vitality_max;
    gs->character->dexterity = 20;
    return scene;
}

void TestDungeonEquipmentChange::teardown() {
    if (_created_scene != nullptr) {
        _created_scene->queue_free();
        _created_scene = nullptr;
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

void TestDungeonEquipmentChange::_send_key(Ref<Node> ctrl, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->physical_keycode = keycode;
    event->pressed = true;
    ctrl->_unhandled_input(event);
}

PackedStringArray TestDungeonEquipmentChange::_screen_lines(Ref<Node> ctrl) {
    Ref<DddBitmapLabel> label =
        cast<DddBitmapLabel>(invoke(prop(ctrl, "_ingame_screen"_s), "get_node"_s, "ContentRoot/MessageArea/MessageLabel"_s));
    return label->text.split("\n"_s);
}

Array TestDungeonEquipmentChange::_line_colors(Ref<Node> ctrl) {
    Ref<DddBitmapLabel> label =
        cast<DddBitmapLabel>(invoke(prop(ctrl, "_ingame_screen"_s), "get_node"_s, "ContentRoot/MessageArea/MessageLabel"_s));
    return label->line_colors;
}

// Z. 3000: die Ueberschrift haengt an der stehenden Cursorzeile, die
// Eingabeaufforderung darunter traegt das Farbbyte $9E (gelb).
void TestDungeonEquipmentChange::test_w_opens_the_weapon_prompt() {
    Ref<Node> ctrl = _prepare();
    _send_key(ctrl, KEY_W);
    PackedStringArray lines = _screen_lines(ctrl);
    assert_true(lines.find("▶WAFFE BENUTZEN"_s) >= 0, "Ueberschrift muss an der Cursorzeile haengen"_s);
    Int prompt_index = -1;
    for (Int i = 0, i_end = lines.size(); i < i_end; ++i) {
        // Waehrend auf die Eingabe gewartet wird, haengt ein unsichtbares
        // Cursor-Folgeglyph an der Zeile -- deshalb begins_with().
        if (lines[i].begins_with("-WELCHE? (A-S) "_s)) {
            prompt_index = i;
            break;
        }
    }
    assert_true(prompt_index >= 0, "der Prompt braucht seinen Original-Leerraum am Ende"_s);
    assert_eq(_line_colors(ctrl)[prompt_index], IngameScreen::PROMPT_COLOR());
    teardown();
}

// Z. 3100 mit dem anderen Buchstabenbereich.
void TestDungeonEquipmentChange::test_r_opens_the_armor_prompt() {
    Ref<Node> ctrl = _prepare();
    _send_key(ctrl, KEY_R);
    PackedStringArray lines = _screen_lines(ctrl);
    assert_true(lines.find("▶RÜSTUNG ANLEGEN"_s) >= 0);
    Int prompt_index = -1;
    for (Int i = 0, i_end = lines.size(); i < i_end; ++i) {
        if (lines[i].begins_with("-WELCHE? (A-G) "_s)) {
            prompt_index = i;
            break;
        }
    }
    assert_true(prompt_index >= 0);
    assert_eq(_line_colors(ctrl)[prompt_index], IngameScreen::PROMPT_COLOR());
    teardown();
}

// Buchstabe `A` = Index 0 = HÄNDE, im Original immer verfuegbar (Z. 3040
// prueft den Besitz nur fuer `J<>0`).
void TestDungeonEquipmentChange::test_w_then_a_equips_the_bare_hands() {
    Ref<Node> ctrl = _prepare();
    Ref<GameStateData> gs = _game_state();
    gs->character->equipped_weapon_id = 12;  // KURZBOGEN, damit ein echter Wechsel stattfindet
    _send_key(ctrl, KEY_W);
    _send_key(ctrl, KEY_A);
    assert_eq(gs->character->equipped_weapon_id, UNARMED_WEAPON_INDEX);
    PackedStringArray lines = _screen_lines(ctrl);
    assert_true(lines.find("-WELCHE? (A-S) A"_s) >= 0, "Z. 3030 `PRINTU$;` echot den Buchstaben"_s);
    // Der Name kommt aus dem Katalog, nicht aus einem Literal -- seit der
    // Namenskorrektur (docs/port_vs_original_deviations.md Nr. 47) steht
    // dort die Originalschreibweise mit Umlaut.
    Int name_index = lines.find(EquipmentCatalog::get_weapon(0)->item_name);
    assert_true(name_index >= 0);
    assert_eq(_line_colors(ctrl)[name_index], IngameScreen::BLOCKED_MESSAGE_COLOR(), "Z. 3030 faerbt $96"_s);
    assert_true(lines.find("BEREIT."_s) >= 0);
    teardown();
}

// Z. 3120: `A` = Index 0 = KLEIDUNG, die Grundausstattung.
void TestDungeonEquipmentChange::test_r_then_a_equips_the_clothes() {
    Ref<Node> ctrl = _prepare();
    Ref<GameStateData> gs = _game_state();
    gs->character->strength = 20;
    TypedArray<Int> owned = array_of<Int>({2});
    gs->character->owned_armor_ids = owned;
    gs->character->equipped_armor_id = 2;
    _send_key(ctrl, KEY_R);
    _send_key(ctrl, KEY_A);
    assert_eq(gs->character->equipped_armor_id, DEFAULT_ARMOR_INDEX);
    PackedStringArray lines = _screen_lines(ctrl);
    assert_true(lines.find("-WELCHE? (A-G) A"_s) >= 0);
    assert_true(lines.find("ANGELEGT."_s) >= 0, "Z. 3150"_s);
    teardown();
}

// Der Kernbefund am Bildschirm: `G` mit Staerke 10 wird im Dungeon abgelehnt.
void TestDungeonEquipmentChange::test_r_then_g_is_refused_in_the_dungeon_at_strength_ten() {
    Ref<Node> ctrl = _prepare();
    Ref<GameStateData> gs = _game_state();
    gs->character->strength = 10;
    TypedArray<Int> owned = array_of<Int>({MAGIC_ARMOR_INDEX});
    gs->character->owned_armor_ids = owned;
    gs->character->equipped_armor_id = DEFAULT_ARMOR_INDEX;
    _send_key(ctrl, KEY_R);
    _send_key(ctrl, KEY_G);
    assert_eq(gs->character->equipped_armor_id, DEFAULT_ARMOR_INDEX, "twnm/twnp haben Z. 251 nicht"_s);
    PackedStringArray lines = _screen_lines(ctrl);
    assert_true(lines.find("DU BIST ZU"_s) >= 0, "Z. 3142"_s);
    assert_true(lines.find("SCHWACH, UM EINE"_s) >= 0, "Z. 3142"_s);
    assert_true(lines.find("SO SCHWERE RÜS-"_s) >= 0, "Z. 3144"_s);
    assert_true(lines.find("TUNG ZU TRAGEN."_s) >= 0, "Z. 3144"_s);
    teardown();
}

// Z. 3020/3120 `IFU$<"A"ORU$>"S"THENU$=CHR$(PEEK(49246)+65)` -- eine Taste
// ausserhalb des Bereichs waehlt die AKTUELL getragene Ausruestung und
// beendet das Unterprogramm trotzdem. Es wird also nicht weitergewartet.
void TestDungeonEquipmentChange::test_an_out_of_range_key_keeps_the_current_armor_and_closes_the_prompt() {
    Ref<Node> ctrl = _prepare();
    Ref<GameStateData> gs = _game_state();
    gs->character->strength = 20;
    TypedArray<Int> owned = array_of<Int>({2});
    gs->character->owned_armor_ids = owned;
    gs->character->equipped_armor_id = 2;
    _send_key(ctrl, KEY_R);
    _send_key(ctrl, KEY_X);  // ausserhalb A-G
    assert_eq(gs->character->equipped_armor_id, 2, "die getragene Ruestung bleibt"_s);
    PackedStringArray lines = _screen_lines(ctrl);
    assert_true(lines.find("-WELCHE? (A-G) C"_s) >= 0, "Z. 3120 echot den ERSATZbuchstaben"_s);
    assert_true(lines.find("ANGELEGT."_s) >= 0);
    teardown();
}

// `W`/`R` sind keine Bewegungstasten mehr (Z. 120-126 benutzt `@ / ; :`).
void TestDungeonEquipmentChange::test_the_movement_keys_are_the_arrow_keys_only() {
    Ref<Node> ctrl = _prepare();
    Ref<DungeonRuntimeState> state = _game_state()->dungeon_runtime_state;
    Int facing_before = state->facing;
    Int row_before = state->row;
    Int col_before = state->col;
    _send_key(ctrl, KEY_W);
    _send_key(ctrl, KEY_A);  // schliesst den Waffenprompt, dreht nicht
    assert_eq(state->facing, facing_before, "A darf im Dungeon nicht mehr drehen"_s);
    assert_eq(state->row, row_before);
    assert_eq(state->col, col_before);
    teardown();
}

// Ruestet den Charakter mit Zauberschwinge und beiden Schilden aus und
// setzt die Geschicklichkeit hoch genug, damit Z. 3042 nicht dazwischenkommt.
Ref<CharacterData> TestDungeonEquipmentChange::_shield_bearer(Ref<GameStateData> gs) {
    Ref<CharacterData> character = gs->character;
    TypedArray<Int> weapons = array_of<Int>({SWORD_WEAPON_INDEX, TWO_HANDED_WEAPON_INDEX, SPELL_WING_WEAPON_INDEX});
    character->owned_weapon_ids = weapons;
    TypedArray<Int> shields;
    for (Ref<ShieldData> shield : EquipmentCatalog::get_all_shields()) {
        shields.append(shield->index);
    }
    character->owned_shield_ids = shields;
    character->dexterity = 99;
    return character;
}

// Z. 3050 (`IFJ>6ANDJ<18THENRETURN`) und Z. 3060 (`IFJ<18THEN...GOTO3080`)
// zusammen lassen genau EINEN Index zur Frage durch: die 18.
void TestDungeonEquipmentChange::test_only_the_spell_wing_asks_for_a_shield() {
    assert_true(EquipmentService::weapon_asks_for_shield(SPELL_WING_WEAPON_INDEX), "Index 18 ist der einzige, der Z. 3070 erreicht"_s);
    for (Int index : array_of<Int>({0, 1, 5, 6})) {
        assert_false(EquipmentService::weapon_asks_for_shield(index), "Index %d faellt ueber Z. 3060 direkt auf Z. 3080"_s % index);
    }
    for (Int index : array_of<Int>({7, 10, 17})) {
        assert_false(EquipmentService::weapon_asks_for_shield(index), "Index %d kehrt schon in Z. 3050 zurueck"_s % index);
    }
}

// Z. 3072 "N" -> RETURN: Z. 3080 wird nie erreicht, das `SH=0` aus Z. 3050
// bleibt stehen.
void TestDungeonEquipmentChange::test_declining_leaves_the_shield_off() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    Ref<CharacterData> character = _shield_bearer(gs);
    Ref<EquipmentResult> result = EquipmentService::equip_weapon(character, SPELL_WING_WEAPON_INDEX, false);
    assert_true(result->success);
    assert_eq(character->equipped_shield_id, EquipmentCatalog::NO_SHIELD_INDEX, "nach \"N\" darf kein Schild angelegt sein"_s);
}

// Gegenprobe: mit `attach_shield` laeuft die Automatik aus Z. 3080/3082, und
// der GROSSE Schild gewinnt.
void TestDungeonEquipmentChange::test_accepting_picks_the_large_shield_first() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    Ref<CharacterData> character = _shield_bearer(gs);
    Ref<EquipmentResult> result = EquipmentService::equip_weapon(character, SPELL_WING_WEAPON_INDEX, true);
    assert_true(result->success);
    assert_eq(character->equipped_shield_id, LARGE_SHIELD_INDEX, "Z. 3080 steht vor Z. 3082 -- der grosse Schild gewinnt"_s);
}

// Die Zeilen vor der Frage enden bei "BEREIT." -- die Schildzeilen aus
// Z. 3080/3082 kommen erst nach der Antwort.
void TestDungeonEquipmentChange::test_the_lines_before_the_question_stop_at_ready() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    Ref<CharacterData> character = _shield_bearer(gs);
    Ref<EquipmentResult> result = EquipmentService::equip_weapon(character, SPELL_WING_WEAPON_INDEX, false);
    TypedArray<String> lines = EquipmentChangeLines::weapon_lines(character, SPELL_WING_WEAPON_INDEX, result, false);
    assert_eq(lines[lines.size() - 1], "BEREIT."_s, "vor der Frage ist Schluss"_s);
    assert_false(lines.has("DU BENUTZT DEN"_s), "die Schildzeile gehoert hinter die Antwort"_s);
}

// Und die abgetrennten Schildzeilen liefern genau die zwei aus Z. 3080.
void TestDungeonEquipmentChange::test_the_shield_lines_are_the_two_of_line_3080() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    Ref<CharacterData> character = _shield_bearer(gs);
    EquipmentService::equip_weapon(character, SPELL_WING_WEAPON_INDEX, true);
    TypedArray<String> lines = EquipmentChangeLines::shield_lines(character);
    assert_eq(lines.size(), 2);
    assert_eq(lines[0], "DU BENUTZT DEN"_s);
    assert_true(lines[1].ends_with("."_s), "Z. 3080 schliesst mit einem Punkt"_s);
    // Ohne Schildbesitz druckt das Original gar nichts (Z. 3080/3082 sind
    // beide an `IFPEEK(...)` gebunden, Z. 3084 kehrt wortlos zurueck).
    character->equipped_shield_id = EquipmentCatalog::NO_SHIELD_INDEX;
    assert_true(EquipmentChangeLines::shield_lines(character).is_empty());
}

// --- Nr. 201 an der laufenden Szene ------------------------------------------

// Waehlt im Dungeon die Zauberschwinge (Buchstabe `S` = Index 18).
void TestDungeonEquipmentChange::_choose_spell_wing(Ref<Node> ctrl) {
    _shield_bearer(_game_state());
    _send_key(ctrl, KEY_W);
    _send_key(ctrl, KEY_S);
}

// Z. 3070: die Frage steht nach "BEREIT.", in Gelb, mit dem Leerraum des
// Originals am Ende.
void TestDungeonEquipmentChange::test_the_spell_wing_opens_the_shield_question() {
    Ref<Node> ctrl = _prepare();
    _choose_spell_wing(ctrl);
    PackedStringArray lines = _screen_lines(ctrl);
    Int prompt_index = -1;
    for (Int i = 0, i_end = lines.size(); i < i_end; ++i) {
        if (lines[i].begins_with("-SCHILD? (J/N) "_s)) {
            prompt_index = i;
            break;
        }
    }
    assert_true(prompt_index >= 0, "Z. 3070 muss die Frage stellen"_s);
    assert_eq(_line_colors(ctrl)[prompt_index], IngameScreen::PROMPT_COLOR(), "Z. 3070 druckt {9E}"_s);
    Int ready_index = lines.find("BEREIT."_s);
    assert_true(ready_index >= 0 && ready_index < prompt_index, "die Frage steht NACH \"BEREIT.\" (Z. 3050 vor Z. 3070)"_s);
    assert_false(lines.has("DU BENUTZT DEN"_s), "die Schildzeilen duerfen vor der Antwort nicht stehen"_s);
    teardown();
}

// Gegenprobe: eine Einhandwaffe (Index 5) fragt NICHT -- Z. 3060 schickt
// sie direkt auf Z. 3080.
void TestDungeonEquipmentChange::test_a_one_handed_weapon_asks_nothing() {
    Ref<Node> ctrl = _prepare();
    _shield_bearer(_game_state());
    _send_key(ctrl, KEY_W);
    _send_key(ctrl, KEY_F);  // Buchstabe F = Index 5
    PackedStringArray lines = _screen_lines(ctrl);
    for (String line : lines) {
        assert_false(line.begins_with("-SCHILD? (J/N)"_s), "Index 5 darf die Frage nicht stellen"_s);
    }
    assert_true(lines.has("DU BENUTZT DEN"_s), "stattdessen legt Z. 3080 den Schild sofort an"_s);
    teardown();
}

// Z. 3072 "N": kein Schild, keine Schildzeilen -- und der Zug ist trotzdem
// vorbei (RETURN nach Z. 136 `GOTO100`).
void TestDungeonEquipmentChange::test_answering_no_keeps_the_shield_off() {
    Ref<Node> ctrl = _prepare();
    _choose_spell_wing(ctrl);
    _send_key(ctrl, KEY_N);
    Ref<CharacterData> character = _game_state()->character;
    assert_eq(character->equipped_shield_id, EquipmentCatalog::NO_SHIELD_INDEX);
    PackedStringArray lines = _screen_lines(ctrl);
    assert_false(lines.has("DU BENUTZT DEN"_s), "nach \"N\" bleibt Z. 3080 unerreicht"_s);
    assert_eq(prop(ctrl, "_equipment_prompt"_s), prop(prop(ctrl, "EquipmentPrompt"_s), "NONE"_s), "die Abfrage ist beendet"_s);
    teardown();
}

// Z. 3074 "J": Leerzeile (`SYS5681`), dann die Schildzeilen aus Z. 3080.
void TestDungeonEquipmentChange::test_answering_yes_attaches_the_shield() {
    Ref<Node> ctrl = _prepare();
    _choose_spell_wing(ctrl);
    _send_key(ctrl, KEY_J);
    Ref<CharacterData> character = _game_state()->character;
    assert_eq(character->equipped_shield_id, LARGE_SHIELD_INDEX);
    PackedStringArray lines = _screen_lines(ctrl);
    assert_true(lines.has("DU BENUTZT DEN"_s), "Z. 3080 muss jetzt drucken"_s);
    assert_eq(prop(ctrl, "_equipment_prompt"_s), prop(prop(ctrl, "EquipmentPrompt"_s), "NONE"_s));
    teardown();
}

// Z. 3076 `GOTO3072` -- jede andere Taste wartet weiter. Ohne diesen Test
// waere auch ein Port gruen, der beim ersten Tastendruck irgendetwas tut.
void TestDungeonEquipmentChange::test_any_other_key_keeps_waiting() {
    Ref<Node> ctrl = _prepare();
    _choose_spell_wing(ctrl);
    Ref<CharacterData> character = _game_state()->character;
    for (Int keycode : array_of<Int>({KEY_A, KEY_X, KEY_SPACE, KEY_5})) {
        _send_key(ctrl, keycode);
        assert_eq(
            prop(ctrl, "_equipment_prompt"_s), prop(prop(ctrl, "EquipmentPrompt"_s), "SHIELD"_s),
            "Taste %d darf die Frage nicht beenden (Z. 3076)"_s % keycode);
        assert_eq(character->equipped_shield_id, EquipmentCatalog::NO_SHIELD_INDEX);
    }
    // Und danach greift ein "J" immer noch.
    _send_key(ctrl, KEY_J);
    assert_eq(prop(ctrl, "_equipment_prompt"_s), prop(prop(ctrl, "EquipmentPrompt"_s), "NONE"_s));
    assert_eq(character->equipped_shield_id, LARGE_SHIELD_INDEX);
    teardown();
}

// Die Frage laeuft OHNE Zeitablauf: Z. 3072/3076 fuehren keinen `Z`-Zaehler,
// anders als die Buchstabenabfrage aus Z. 3010 (`IFZ<600...`).
void TestDungeonEquipmentChange::test_the_shield_question_has_no_round_timer() {
    Ref<Node> ctrl = _prepare();
    _choose_spell_wing(ctrl);
    assert_eq(
        invoke(ctrl, "_current_menu_timer_mode"_s), prop(prop(ctrl, "MenuTimer"_s), "NONE"_s), "Z. 3072 zaehlt nicht -- kein Menuetimer"_s);
    teardown();
}

// Nr. 457: auch mitten im Kampf ist `N` die Antwort auf Z. 3070 und kein
// Ruestungsbuchstabe.
void TestDungeonEquipmentChange::test_the_shield_question_is_answered_in_combat_too() {
    Ref<Node> ctrl = _prepare();
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("dungeon_shield_question"_s);
    encounter->dungeon_monster_index = 1;
    encounter->dungeon_level_number = 3;
    invoke(ctrl, "_begin_encounter"_s, encounter);
    Ref<CharacterData> character = _game_state()->character;
    _choose_spell_wing(ctrl);
    Int armor_before = character->equipped_armor_id;
    _send_key(ctrl, KEY_N);
    assert_eq(character->equipped_shield_id, EquipmentCatalog::NO_SHIELD_INDEX);
    assert_eq(character->equipped_armor_id, armor_before);
    assert_false(_screen_lines(ctrl).has("ANGELEGT."_s), "die Ruestung bleibt unberuehrt"_s);
    assert_true(_screen_lines(ctrl).has("-SCHILD? (J/N) N"_s));
    teardown();
}

static const ClassBinder<TestDungeonEquipmentChange> binder_TestDungeonEquipmentChange(
    "TestDungeonEquipmentChange", "res://tests/test_dungeon_equipment_change.gd", [](ClassInfo& c) {
        c.test(
            "test_the_world_map_lets_the_magic_armor_through_at_strength_ten",
            &TestDungeonEquipmentChange::test_the_world_map_lets_the_magic_armor_through_at_strength_ten);
        c.test(
            "test_the_dungeon_refuses_the_magic_armor_at_strength_ten",
            &TestDungeonEquipmentChange::test_the_dungeon_refuses_the_magic_armor_at_strength_ten);
        c.test(
            "test_the_dungeon_allows_the_magic_armor_at_full_strength",
            &TestDungeonEquipmentChange::test_the_dungeon_allows_the_magic_armor_at_full_strength);
        c.test(
            "test_the_exception_does_not_leak_to_the_other_armors",
            &TestDungeonEquipmentChange::test_the_exception_does_not_leak_to_the_other_armors);
        c.test("test_w_opens_the_weapon_prompt", &TestDungeonEquipmentChange::test_w_opens_the_weapon_prompt);
        c.test("test_r_opens_the_armor_prompt", &TestDungeonEquipmentChange::test_r_opens_the_armor_prompt);
        c.test("test_w_then_a_equips_the_bare_hands", &TestDungeonEquipmentChange::test_w_then_a_equips_the_bare_hands);
        c.test("test_r_then_a_equips_the_clothes", &TestDungeonEquipmentChange::test_r_then_a_equips_the_clothes);
        c.test(
            "test_r_then_g_is_refused_in_the_dungeon_at_strength_ten",
            &TestDungeonEquipmentChange::test_r_then_g_is_refused_in_the_dungeon_at_strength_ten);
        c.test(
            "test_an_out_of_range_key_keeps_the_current_armor_and_closes_the_prompt",
            &TestDungeonEquipmentChange::test_an_out_of_range_key_keeps_the_current_armor_and_closes_the_prompt);
        c.test(
            "test_the_movement_keys_are_the_arrow_keys_only", &TestDungeonEquipmentChange::test_the_movement_keys_are_the_arrow_keys_only);
        c.test("test_only_the_spell_wing_asks_for_a_shield", &TestDungeonEquipmentChange::test_only_the_spell_wing_asks_for_a_shield);
        c.test("test_declining_leaves_the_shield_off", &TestDungeonEquipmentChange::test_declining_leaves_the_shield_off);
        c.test("test_accepting_picks_the_large_shield_first", &TestDungeonEquipmentChange::test_accepting_picks_the_large_shield_first);
        c.test(
            "test_the_lines_before_the_question_stop_at_ready",
            &TestDungeonEquipmentChange::test_the_lines_before_the_question_stop_at_ready);
        c.test(
            "test_the_shield_lines_are_the_two_of_line_3080", &TestDungeonEquipmentChange::test_the_shield_lines_are_the_two_of_line_3080);
        c.test("test_the_spell_wing_opens_the_shield_question", &TestDungeonEquipmentChange::test_the_spell_wing_opens_the_shield_question);
        c.test("test_a_one_handed_weapon_asks_nothing", &TestDungeonEquipmentChange::test_a_one_handed_weapon_asks_nothing);
        c.test("test_answering_no_keeps_the_shield_off", &TestDungeonEquipmentChange::test_answering_no_keeps_the_shield_off);
        c.test("test_answering_yes_attaches_the_shield", &TestDungeonEquipmentChange::test_answering_yes_attaches_the_shield);
        c.test("test_any_other_key_keeps_waiting", &TestDungeonEquipmentChange::test_any_other_key_keeps_waiting);
        c.test("test_the_shield_question_has_no_round_timer", &TestDungeonEquipmentChange::test_the_shield_question_has_no_round_timer);
        c.test(
            "test_the_shield_question_is_answered_in_combat_too",
            &TestDungeonEquipmentChange::test_the_shield_question_is_answered_in_combat_too);
    });

}  // namespace ddd
