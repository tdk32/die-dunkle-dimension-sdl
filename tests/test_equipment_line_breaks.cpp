// Uebersetzt aus tests/test_equipment_line_breaks.gd
#include "tests/suite.h"

#include "game/character/character_creation_rules.h"
#include "game/character/character_data.h"
#include "game/combat/combat_field_controller.h"
#include "game/core/game_state.h"
#include "game/items/equipment_change_lines.h"
#include "game/items/equipment_service.h"
#include "game/map/world_map_view.h"
#include "game/map/world_tile_types.h"
#include "game/ui/ingame_screen.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_encounter_roller.h"

namespace ddd {

// Abweichung Nr. 306 — **Waffe benutzen / Ruestung anlegen: Zeilenbild und
// Schildtext** (Ablaufvergleich K).
//
// Am laufenden Original gemessen (2026-09-15, `ddd.twnm`, Schatzhoehle),
// Bildschirmspeicher nach jedem Ausgang. Die Regel dahinter: **jedes
// `SYS5681` beginnt eine neue Zeile**, das `{13}` davor spielt keine Rolle.
// Endet ein Ausgang auf `...{13}":SYS5681:RETURN`, bleibt die neue Zeile
// leer, denn die Hauptschleife druckt ihren Cursor mit `SYS5681:PRINT"▶"`.
//
// | Fall | Original |
// |---|---|
// | Einhandwaffe + Schild | BEREIT. / leer / DU BENUTZT DEN / GROSSEN SCHILD. / ▶ |
// | Einhandwaffe, kein Schild | BEREIT. / leer / leer / ▶ |
// | Waffenindex 7-17 | BEREIT. / leer / ▶ |
// | Index 18, `J` | -SCHILD? (J/N) J / DU BENUTZT DEN / GROSSEN SCHILD. / ▶ |
// | Index 18, `N` | -SCHILD? (J/N) N / ▶ |
// | HAST DU NICHT!, ANGELEGT. | ... / leer / ▶ |
// | die zwei vierzeiligen Absagen | ... / ▶ |
//
// Dazu die Dungeon-Zauberausgaenge mit abschliessendem `SYS5681`
// (Z. 4042/4045/4060/4091) — auch dort eine Leerzeile vor dem Cursor.
//
// Der Port hatte: keine dieser Leerzeilen, dafuer eine erfundene nach `J`,
// und `GROSSER SCHILD.` statt des Akkusativs aus Z. 244/3080.
class TestEquipmentLineBreaks : public McpTestSuite {
    DDD_CLASS(TestEquipmentLineBreaks, McpTestSuite)
public:
    class NoEncounterRoller : public WorldEncounterRoller {
        DDD_CLASS(TestEquipmentLineBreaks::NoEncounterRoller, WorldEncounterRoller)
    public:
        Ref<WorldEncounterData> roll(Vector2i _world_position, Int _terrain_id, Ref<CharacterData> _character, Int _travel_mode) override;
    };

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _tree();
    Ref<GameStateData> _game_state();
    void teardown() override;
    void _press(Ref<Node> scene, Int keycode);
    TypedArray<String> _since_header(Ref<IngameScreen> screen);
    Ref<CharacterData> _prepared_character(bool owns_shields = true);
    Ref<Node> _dungeon();
    Ref<WorldMapView> _world();
    void test_the_shield_is_named_in_the_accusative();
    void test_a_one_handed_weapon_puts_a_blank_line_before_the_shield();
    void test_the_shield_answer_leaves_a_line_open_only_without_a_shield();
    void test_the_dungeon_matches_the_measured_screen();
    void test_the_dungeon_spell_exits_leave_their_line_open();
    void test_the_world_map_matches_the_measured_screen();
    void test_the_combat_screen_keeps_the_open_line_too();
};

String TestEquipmentLineBreaks::suite_name() {
    return "equipment_line_breaks"_s;
}

Ref<SceneTree> TestEquipmentLineBreaks::_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestEquipmentLineBreaks::_game_state() {
    Ref<GameStateData> existing = cast<GameStateData>(_tree()->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        return existing;
    }
    _created_game_state = make<GameStateData>();
    _created_game_state->name = "GameState"_s;
    _tree()->root->add_child(_created_game_state);
    return _created_game_state;
}

void TestEquipmentLineBreaks::teardown() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

void TestEquipmentLineBreaks::_press(Ref<Node> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    scene->_unhandled_input(event);
}

// Die Zeilen ab der letzten Kopfzeile (`▶WAFFE BENUTZEN`, `▶RUESTUNG
// ANLEGEN`, `▶ZAUBERSPRUCH`) bis zum Fensterende.
TypedArray<String> TestEquipmentLineBreaks::_since_header(Ref<IngameScreen> screen) {
    Array lines = screen->_message_lines;
    Int start = 0;
    for (Int index = lines.size() - 1; index > -1; --index) {
        String line = to_string(lines[index]);
        if (line.begins_with(IngameScreen::MOVEMENT_CURSOR) && line.length() > 1) {
            start = index;
            break;
        }
    }
    TypedArray<String> out;
    for (Int index = start, index_end = lines.size(); index < index_end; ++index) {
        out.append(to_string(lines[index]));
    }
    return out;
}

Ref<CharacterData> TestEquipmentLineBreaks::_prepared_character(bool owns_shields) {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<CharacterData> c = state->character;
    c->food = CharacterCreationRules::START_FOOD;
    c->dexterity = 20;
    c->strength = 20;
    TypedArray<Int> weapons;
    for (Int index = 1; index < 19; ++index) {
        weapons.append(index);
    }
    c->owned_weapon_ids = weapons;
    c->owned_armor_ids = array_of<Int>({2, 3, 4, 5, 6});
    c->owned_shield_ids = owns_shields ? array_of<Int>({0, 1}) : TypedArray<Int>();
    return c;
}

Ref<Node> TestEquipmentLineBreaks::_dungeon() {
    Ref<PackedScene> packed = cast<PackedScene>(load("res://scenes/dungeon3d/schatzhoehle.tscn"_s));
    Ref<Node> scene = packed->instantiate();
    _tree()->root->add_child(scene);
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    _tree()->current_scene = scene;
    invoke(scene, "_load_and_start"_s);
    return scene;
}

Ref<WorldMapView> TestEquipmentLineBreaks::_world() {
    Ref<PackedScene> packed =
        cast<PackedScene>(ResourceLoader::load("res://scenes/map/world_map.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    Ref<WorldMapView> scene = cast<WorldMapView>(packed->instantiate());
    scene->set_encounter_roller(make<TestEquipmentLineBreaks::NoEncounterRoller>());
    _tree()->root->add_child(scene);
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    return scene;
}

// --- Die Zeilen selbst ----------------------------------------------------------

// Z. 244/245 bzw. 3080/3082: der Akkusativ steht als Literal da.
void TestEquipmentLineBreaks::test_the_shield_is_named_in_the_accusative() {
    Ref<CharacterData> c = make<CharacterData>();
    c->equipped_shield_id = 1;
    assert_eq(EquipmentChangeLines::shield_lines(c), array_of<String>({"DU BENUTZT DEN"_s, "GROSSEN SCHILD."_s}));
    c->equipped_shield_id = 0;
    assert_eq(EquipmentChangeLines::shield_lines(c), array_of<String>({"DU BENUTZT DEN"_s, "KLEINEN SCHILD."_s}));
}

// Z. 239/3060 `IFJ<18THENSYS5681`: die Leerzeile steht vor den Schildzeilen
// — und bleibt, wenn keine folgen.
void TestEquipmentLineBreaks::test_a_one_handed_weapon_puts_a_blank_line_before_the_shield() {
    Ref<CharacterData> c = make<CharacterData>();
    c->dexterity = 20;
    c->owned_shield_ids = array_of<Int>({1});
    Ref<EquipmentResult> result = EquipmentService::equip_weapon(c, 0);
    TypedArray<String> lines = EquipmentChangeLines::weapon_lines(c, 0, result);
    assert_eq(lines, array_of<String>({"HÄNDE"_s, "BEREIT."_s, ""_s, "DU BENUTZT DEN"_s, "GROSSEN SCHILD."_s}));
    assert_eq(EquipmentChangeLines::open_line_breaks(lines, result), 0);
    c->owned_shield_ids = TypedArray<Int>();
    result = EquipmentService::equip_weapon(c, 0);
    lines = EquipmentChangeLines::weapon_lines(c, 0, result);
    assert_eq(lines, array_of<String>({"HÄNDE"_s, "BEREIT."_s, ""_s}));
    assert_eq(EquipmentChangeLines::open_line_breaks(lines, result), 1);
}

// `J{13}":SYS5681:GOTO3080` — ein Umbruch, keine Leerzeile; ohne Schild
// bleibt er offen.
void TestEquipmentLineBreaks::test_the_shield_answer_leaves_a_line_open_only_without_a_shield() {
    assert_eq(EquipmentChangeLines::shield_answer_open_line_breaks(false, TypedArray<String>()), 0);
    assert_eq(EquipmentChangeLines::shield_answer_open_line_breaks(true, array_of<String>({"DU BENUTZT DEN"_s, "GROSSEN SCHILD."_s})), 0);
    assert_eq(EquipmentChangeLines::shield_answer_open_line_breaks(true, TypedArray<String>()), 1);
}

// --- Der Dungeon, gegen die Messung ---------------------------------------------

void TestEquipmentLineBreaks::test_the_dungeon_matches_the_measured_screen() {
    Ref<CharacterData> c = _prepared_character();
    Ref<Node> scene = _dungeon();
    Ref<IngameScreen> screen = prop(scene, "_ingame_screen"_s).to<IngameScreen>();
    if (screen == nullptr) {
        skip("ohne aufgebauten Bildschirm ist nichts zu messen -- braucht den Editor"_s);
        scene->queue_free();
        return;
    }
    Array cases = array(
        {array(
             {array({KEY_W, KEY_A}), true, 20, 20,
              array(
                  {"▶WAFFE BENUTZEN"_s, "-WELCHE? (A-S) A"_s, "HÄNDE"_s, "BEREIT."_s, ""_s, "DU BENUTZT DEN"_s, "GROSSEN SCHILD."_s,
                   "▶"_s})}),
         array(
             {array({KEY_W, KEY_H}), true, 20, 20,
              array({"▶WAFFE BENUTZEN"_s, "-WELCHE? (A-S) H"_s, "KAMPFSTAB"_s, "BEREIT."_s, ""_s, "▶"_s})}),
         array(
             {array({KEY_W, KEY_A}), false, 20, 20,
              array({"▶WAFFE BENUTZEN"_s, "-WELCHE? (A-S) A"_s, "HÄNDE"_s, "BEREIT."_s, ""_s, ""_s, "▶"_s})}),
         array(
             {array({KEY_W, KEY_S, KEY_J}), true, 20, 20,
              array(
                  {"▶WAFFE BENUTZEN"_s, "-WELCHE? (A-S) S"_s, "ZAUBERSCHWIN."_s, "BEREIT."_s, "-SCHILD? (J/N) J"_s, "DU BENUTZT DEN"_s,
                   "GROSSEN SCHILD."_s, "▶"_s})}),
         array(
             {array({KEY_W, KEY_S, KEY_N}), true, 20, 20,
              array({"▶WAFFE BENUTZEN"_s, "-WELCHE? (A-S) S"_s, "ZAUBERSCHWIN."_s, "BEREIT."_s, "-SCHILD? (J/N) N"_s, "▶"_s})}),
         array(
             {array({KEY_R, KEY_B}), true, 20, 20,
              array({"▶RÜSTUNG ANLEGEN"_s, "-WELCHE? (A-G) B"_s, "WAFFENROCK"_s, "HAST DU NICHT!"_s, ""_s, "▶"_s})}),
         array(
             {array({KEY_R, KEY_C}), true, 20, 20,
              array({"▶RÜSTUNG ANLEGEN"_s, "-WELCHE? (A-G) C"_s, "LEDERRÜSTUNG"_s, "ANGELEGT."_s, ""_s, "▶"_s})}),
         array(
             {array({KEY_W, KEY_I}), true, 1, 20,
              array(
                  {"▶WAFFE BENUTZEN"_s, "-WELCHE? (A-S) I"_s, "BASTARDSCHW."_s, "DU BIST NICHT"_s, "GESCHICKT GENUG,"_s, "EINE SOLCHE"_s,
                   "WAFFE ZU FÜHREN."_s, "▶"_s})}),
         array(
             {array({KEY_R, KEY_F}), true, 20, 1,
              array(
                  {"▶RÜSTUNG ANLEGEN"_s, "-WELCHE? (A-G) F"_s, "RITTERRÜSTUNG"_s, "DU BIST ZU"_s, "SCHWACH, UM EINE"_s, "SO SCHWERE RÜS-"_s,
                   "TUNG ZU TRAGEN."_s, "▶"_s})})});
    for (Variant case_ : cases) {
        c->owned_shield_ids = truthy(case_[1]) ? array_of<Int>({0, 1}) : TypedArray<Int>();
        c->dexterity = case_[2].to<Int>();
        c->strength = case_[3].to<Int>();
        for (Variant key : each<Variant>(case_[0])) {
            _press(scene, key.to<Int>());
        }
        TypedArray<String> expected;
        expected.assign(case_[4].to<Array>());
        assert_eq(_since_header(screen), expected, "Tasten %s"_s % str(case_[0]));
    }
    scene->queue_free();
}

// Die vier Zauberausgaenge mit abschliessendem `SYS5681` — zwei davon hier,
// die anderen zwei folgen demselben Weg.
void TestEquipmentLineBreaks::test_the_dungeon_spell_exits_leave_their_line_open() {
    Ref<CharacterData> c = _prepared_character();
    c->known_spell_ids = array_of<Int>({2, 5});
    Ref<Node> scene = _dungeon();
    Ref<IngameScreen> screen = prop(scene, "_ingame_screen"_s).to<IngameScreen>();
    if (screen == nullptr) {
        skip("ohne aufgebauten Bildschirm ist nichts zu messen -- braucht den Editor"_s);
        scene->queue_free();
        return;
    }
    _press(scene, KEY_Z);
    _press(scene, KEY_D);
    assert_eq(
        _since_header(screen),
        array_of<String>({"▶ZAUBERSPRUCH"_s, "-WELCHER? D"_s, "WUNDERHEILUNG"_s, "KANNST DU NICHT!"_s, ""_s, "▶"_s}));
    _press(scene, KEY_Z);
    _press(scene, KEY_E);
    assert_eq(
        _since_header(screen), array_of<String>({"▶ZAUBERSPRUCH"_s, "-WELCHER? E"_s, "BANNBRECHER"_s, ""_s, "WOZU JETZT?"_s, ""_s, "▶"_s}));
    // Die Gegenprobe: ES GELINGT! (Z. 4110) hat kein abschliessendes SYS5681.
    c->charisma = 20;
    c->astral_energy = 99;
    for (Int ingredient_id = 0; ingredient_id < 8; ++ingredient_id) {
        c->set_ingredient_quantity(ingredient_id, 9);
    }
    screen->spell_concentration_seconds = 0.0;
    _press(scene, KEY_Z);
    _press(scene, KEY_B);
    TypedArray<String> tail = _since_header(screen);
    assert_eq(tail[tail.size() - 2], "ES GELINGT!"_s, "war: %s"_s % str(tail));
    scene->queue_free();
}

// --- Die Weltkarte: dasselbe Unterprogramm, dieselbe Hauptschleife ---------------

// Je Fall eine frische Szene: sonst greift nach ein paar Zuegen ein
// wandernder Weltgegner ein und schiebt seine Meldung dazwischen.
void TestEquipmentLineBreaks::test_the_world_map_matches_the_measured_screen() {
    Array cases = array(
        {array(
             {array({KEY_W, KEY_A}), array(
                                         {"▶WAFFE BENUTZEN"_s, "-WELCHE? (A-S) A"_s, "HÄNDE"_s, "BEREIT."_s, ""_s, "DU BENUTZT DEN"_s,
                                          "GROSSEN SCHILD."_s, "▶"_s})}),
         array({array({KEY_W, KEY_H}), array({"▶WAFFE BENUTZEN"_s, "-WELCHE? (A-S) H"_s, "KAMPFSTAB"_s, "BEREIT."_s, ""_s, "▶"_s})}),
         array(
             {array({KEY_W, KEY_S, KEY_J}), array(
                                                {"▶WAFFE BENUTZEN"_s, "-WELCHE? (A-S) S"_s, "ZAUBERSCHWIN."_s, "BEREIT."_s,
                                                 "-SCHILD? (J/N) J"_s, "DU BENUTZT DEN"_s, "GROSSEN SCHILD."_s, "▶"_s})}),
         array(
             {array({KEY_R, KEY_B}),
              array({"▶RÜSTUNG ANLEGEN"_s, "-WELCHE? (A-G) B"_s, "WAFFENROCK"_s, "HAST DU NICHT!"_s, ""_s, "▶"_s})})});
    for (Variant case_ : cases) {
        _prepared_character();
        Ref<WorldMapView> scene = _world();
        for (Variant key : each<Variant>(case_[0])) {
            _press(scene, key.to<Int>());
        }
        TypedArray<String> expected;
        expected.assign(case_[1].to<Array>());
        assert_eq(_since_header(scene->get_ingame_screen()), expected, "Tasten %s"_s % str(case_[0]));
        scene->queue_free();
    }
}

// --- Der Kampf: dasselbe Unterprogramm, eine andere Schleife ---------------------

// `twna` Z. 82 `IFU$="W"THENGOSUB232:GOTO153` -- der Ruecksprung ist der
// Gegnerzug, nicht der Rundenkopf. Am 2026-09-18 im DUNGEONkampf gemessen
// (`twnm` Z. 1136, gleich gebaut): die offene Zeile bleibt auch dort
// stehen, und zwar in beiden Faellen --
//
//   ohne Gegneraktion:  BEREIT. / (leer) / ▶
//   mit Gegneraktion:   BEREIT. / (leer) / ORK / HAT DICH / SCHWACH /
//                       GETROFFEN! / ▶
//
// Der Gegnerzug bringt sein eigenes `SYS5681` mit und rueckt darunter.
void TestEquipmentLineBreaks::test_the_combat_screen_keeps_the_open_line_too() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<CharacterData> c = state->character;
    c->dexterity = 20;
    c->strength = 20;
    TypedArray<Int> weapons;
    for (Int index = 1; index < 19; ++index) {
        weapons.append(index);
    }
    c->owned_weapon_ids = weapons;
    c->owned_shield_ids = TypedArray<Int>();
    state->player_map_position = Vector2i(58, 84);
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("test_encounter"_s);
    encounter->enemy_name = "Moorleichen"_s;
    encounter->enemy_count = 2;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_SWAMP;
    encounter->world_position = Vector2i(58, 84);
    encounter->player_level = 1;
    encounter->is_special_encounter = true;
    encounter->special_encounter_type = "MOORLEICHEN"_s;
    encounter->return_scene = "res://scenes/combat/combat_field.tscn"_s;
    state->begin_encounter(encounter);
    Ref<PackedScene> packed = cast<PackedScene>(load("res://scenes/combat/combat_field.tscn"_s));
    Ref<CombatFieldController> scene = cast<CombatFieldController>(packed->instantiate());
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    scene->set_rng(rng);
    _tree()->root->add_child(scene);
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    _press(scene, KEY_W);
    _press(scene, KEY_H);
    // Die Zeilen des Unterprogramms, ohne alles, was der Gegnerzug danach
    // noch druckt: gesucht wird die Stelle KAMPFSTAB / BEREIT. / (leer).
    Array lines = screen->_message_lines;
    Int index = -1;
    for (Int i = 0, i_end = lines.size(); i < i_end; ++i) {
        if (to_string(lines[i]) == "KAMPFSTAB"_s) {
            index = i;
            break;
        }
    }
    assert_true(index >= 0, "kein Waffenname im Fenster: %s"_s % str(lines));
    if (index < 0) {
        scene->queue_free();
        return;
    }
    assert_eq(to_string(lines[index + 1]), "BEREIT."_s);
    assert_eq(to_string(lines[index + 2]), ""_s, "die offene Zeile bleibt auch im Kampf stehen"_s);
    scene->queue_free();
}

static const ClassBinder<TestEquipmentLineBreaks> binder_TestEquipmentLineBreaks(
    "TestEquipmentLineBreaks", "res://tests/test_equipment_line_breaks.gd", [](ClassInfo& c) {
        c.test("test_the_shield_is_named_in_the_accusative", &TestEquipmentLineBreaks::test_the_shield_is_named_in_the_accusative);
        c.test(
            "test_a_one_handed_weapon_puts_a_blank_line_before_the_shield",
            &TestEquipmentLineBreaks::test_a_one_handed_weapon_puts_a_blank_line_before_the_shield);
        c.test(
            "test_the_shield_answer_leaves_a_line_open_only_without_a_shield",
            &TestEquipmentLineBreaks::test_the_shield_answer_leaves_a_line_open_only_without_a_shield);
        c.test("test_the_dungeon_matches_the_measured_screen", &TestEquipmentLineBreaks::test_the_dungeon_matches_the_measured_screen);
        c.test(
            "test_the_dungeon_spell_exits_leave_their_line_open",
            &TestEquipmentLineBreaks::test_the_dungeon_spell_exits_leave_their_line_open);
        c.test("test_the_world_map_matches_the_measured_screen", &TestEquipmentLineBreaks::test_the_world_map_matches_the_measured_screen);
        c.test("test_the_combat_screen_keeps_the_open_line_too", &TestEquipmentLineBreaks::test_the_combat_screen_keeps_the_open_line_too);
    });

Ref<WorldEncounterData> TestEquipmentLineBreaks::NoEncounterRoller::roll(
    Vector2i _world_position, Int _terrain_id, Ref<CharacterData> _character, Int _travel_mode) {
    return nullptr;
}

static const ClassBinder<TestEquipmentLineBreaks::NoEncounterRoller> binder_TestEquipmentLineBreaks_NoEncounterRoller(
    "TestEquipmentLineBreaks::NoEncounterRoller", "", [](ClassInfo&) {

    });

}  // namespace ddd
