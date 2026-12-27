// Uebersetzt aus tests/test_dungeon_compass.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/dungeon3d/dungeon_compass.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/keyword_catalog.h"
#include "game/quests/npc_keyword_conversation.h"
#include "game/savegame/save_game_operation_result.h"
#include "game/savegame/save_game_repository.h"
#include "game/savegame/save_load_controller.h"
#include "game/ui/ddd_map_name_banner.h"

namespace ddd {

// Der Kompass der Ego-3D-Dungeons (`ddd.twnm.prg`/`ddd.twnp.prg` jeweils
// Z. 300) und sein Kauf in Mubrak (`ddd.twnj.prg` Z. 435, 1162-1171).
//
// ```
// 300 IFPEEK(49354)THENPRINTD$SPC(7)"{hellblau}▏ {weiss}"
//     MID$("NORDENOSTEN SÜDEN WESTEN",1+6*A,6)" {hellblau}$"
// ```
//
// Nicht mit dem Sextanten verwechseln (49347, Taste `P`, Weltkarte) --
// siehe docs/navigation_aids_sextant_and_compass.md.
class TestDungeonCompass : public McpTestSuite {
    DDD_CLASS(TestDungeonCompass, McpTestSuite)
public:
    static const String& COMPASS_FLAG();
    inline static const String GREG = "mubrak_player_03"_s;
    // Der Originalblock aus Z. 300, aus dem `MID$(...,1+6*A,6)` seine sechs
    // Zeichen schneidet. "OSTEN" und "SÜDEN" sind darin auf sechs Zeichen
    // aufgefuellt.
    inline static const String ORIGINAL_DIRECTION_BLOCKS = "NORDENOSTEN SÜDEN WESTEN"_s;

    String suite_name() override;
    Ref<GameStateData> _state(Int gold = 1000);
    TypedArray<String> _texts(TypedArray<Ref<LocationDialogueStep>> steps);
    TypedArray<String> _type_keyword(Ref<NpcKeywordConversation> conversation, String keyword);
    Ref<NpcKeywordConversation> _conversation(Ref<GameStateData> state);
    void test_direction_texts_follow_the_facing_order();
    void test_unknown_facing_yields_no_text();
    void test_compass_flag_gates_the_display();
    void test_direction_texts_fit_the_banner_field();
    String _original_field(Int facing);
    void test_the_banner_padding_matches_the_original_fixed_layout();
    void test_direction_texts_come_from_the_original_block_string();
    void test_plei_offers_the_magnet_iron();
    void test_declining_the_offer_changes_nothing();
    void test_buying_the_compass_costs_150_gold_and_sets_the_flag();
    void test_keyword_stops_working_once_the_compass_is_owned();
    void test_the_neighbouring_keyword_still_tells_the_bankruptcy();
    void test_greg_is_talkable_and_has_both_rules();
    void test_compass_flag_survives_a_save_load_cycle();
    Ref<Node> _load_dungeon(Ref<GameStateData> state);
    Ref<SceneTree> _scene_tree();
    String _compass_text(Ref<Node> scene);
    void test_dungeon_screen_shows_the_direction_only_with_the_compass();
};

const String& TestDungeonCompass::COMPASS_FLAG() {
    static const String value = DungeonCompass::COMPASS_FLAG;
    return value;
}

String TestDungeonCompass::suite_name() {
    return "dungeon_compass"_s;
}

Ref<GameStateData> TestDungeonCompass::_state(Int gold) {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    state->character->gold = gold;
    return state;
}

TypedArray<String> TestDungeonCompass::_texts(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            out.append(step->text);
        }
    }
    return out;
}

TypedArray<String> TestDungeonCompass::_type_keyword(Ref<NpcKeywordConversation> conversation, String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : keyword) {
        steps = conversation->handle_letter(letter);
    }
    return _texts(steps);
}

Ref<NpcKeywordConversation> TestDungeonCompass::_conversation(Ref<GameStateData> state) {
    Ref<NpcKeywordConversation> conversation = make<NpcKeywordConversation>(GREG, "mubrak"_s, "GREG"_s, state->character, state);
    conversation->start();
    return conversation;
}

// Z. 300 `MID$(...,1+6*A,6)`: die vier Sechserbloecke in der Reihenfolge
// der Blickrichtung `A` = 0..3.
void TestDungeonCompass::test_direction_texts_follow_the_facing_order() {
    assert_eq(DungeonCompass::direction_text(DungeonRuntimeState::Facing::NORTH), "NORDEN"_s);
    assert_eq(DungeonCompass::direction_text(DungeonRuntimeState::Facing::EAST), "OSTEN"_s);
    assert_eq(DungeonCompass::direction_text(DungeonRuntimeState::Facing::SOUTH), "SÜDEN"_s);
    assert_eq(DungeonCompass::direction_text(DungeonRuntimeState::Facing::WEST), "WESTEN"_s);
}

void TestDungeonCompass::test_unknown_facing_yields_no_text() {
    assert_eq(DungeonCompass::direction_text(-1), ""_s);
    assert_eq(DungeonCompass::direction_text(99), ""_s);
}

// Z. 300 druckt ohne Flag 49354 gar nichts.
void TestDungeonCompass::test_compass_flag_gates_the_display() {
    Ref<GameStateData> state = _state();
    assert_false(DungeonCompass::has_compass(state->game_flag_state));
    state->game_flag_state->set_flag(COMPASS_FLAG(), true);
    assert_true(DungeonCompass::has_compass(state->game_flag_state));
    state->free();
}

// Der Richtungstext passt in das schmale Textfeld der unteren Kante
// (8 Spalten, je ein Leerzeichen Rand um sechs Zeichen).
void TestDungeonCompass::test_direction_texts_fit_the_banner_field() {
    for (Int facing : array_of<Int>({0, 1, 2, 3})) {
        String text = DungeonCompass::direction_text(facing);
        assert_true(text.length() <= 6, "%s ist zu lang fuer das Kompassfeld"_s % text);
    }
}

// Das Feld, das Z. 300 tatsaechlich druckt: `" "` + sechs Zeichen +
// `" "`, also acht Spalten mit FESTER Ausrichtung -- `SPC(7)` setzt
// links an, und der rechte Rahmen steht dadurch bei jeder Richtung in
// derselben Spalte.
String TestDungeonCompass::_original_field(Int facing) {
    return " %s "_s % ORIGINAL_DIRECTION_BLOCKS.substr(facing * 6, 6);
}

// **Die Uebereinstimmung ist eine Eigenschaft der Zahlen, keine Regel.**
//
// Das Original richtet fest links aus (Z. 300, siehe `_original_field()`),
// der Port zentriert (`DddMapNameBanner._center_in_field()`). Bei acht
// Spalten und fuenf bis sechs Zeichen Text liefert die Abrundung der
// Ganzzahldivision -- `leading = total_padding / 2` -- genau dasselbe
// Ergebnis. Wer die Rundung auf Aufrunden umstellt, verschiebt "OSTEN"
// und "SÜDEN" um eine Spalte, ohne dass ein anderer Test es merkt: der
// Nachbartest oben prueft nur die LAENGE.
//
// Die Klassendoku von DungeonCompass begruendete das Abschneiden des
// angehaengten Leerzeichens mit "weil das Textfeld ohnehin zentriert" --
// das ist der Grund, warum es gutgeht, aber kein Beleg dafuer, dass es
// gutgehen MUSS. Dieser Test ist der Beleg.
void TestDungeonCompass::test_the_banner_padding_matches_the_original_fixed_layout() {
    Ref<DddMapNameBanner> banner = make<DddMapNameBanner>();
    Int width = 8;
    for (Int facing : array_of<Int>({0, 1, 2, 3})) {
        String padded = banner->_center_in_field(DungeonCompass::direction_text(facing), width);
        assert_eq(
            padded, _original_field(facing), "Richtung %d: Port %s, Original %s"_s % array({facing, padded, _original_field(facing)}));
        assert_eq(padded.length(), width, "das Feld ist immer acht Spalten breit"_s);
    }
    banner->free();
}

// Und die Quelle selbst: die vier Sechserbloecke muessen genau der
// Originalzeichenkette entsprechen -- ein bewegliches Pruefmass, das
// bricht, sobald jemand DIRECTION_TEXTS umsortiert oder umbenennt.
void TestDungeonCompass::test_direction_texts_come_from_the_original_block_string() {
    assert_eq(ORIGINAL_DIRECTION_BLOCKS.length(), 24, "vier Bloecke zu sechs Zeichen"_s);
    for (Int facing : array_of<Int>({0, 1, 2, 3})) {
        assert_eq(
            DungeonCompass::direction_text(facing), ORIGINAL_DIRECTION_BLOCKS.substr(facing * 6, 6).strip_edges(), "Block %d"_s % facing);
    }
}

// Z. 1162-1169: ein J/N-Gate, danach die Preisfrage.
void TestDungeonCompass::test_plei_offers_the_magnet_iron() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation(state);
    TypedArray<String> lines = _type_keyword(conversation, "PLEI"_s);
    String joined = " "_s.join(PackedStringArray(lines));
    assert_contains(joined, "STÜCK EISEN, DAS"_s);
    assert_contains(joined, "NACH NORDEN"_s);
    assert_contains(joined, "DU ES HABEN?"_s);
    assert_eq(state->character->gold, 1000);
    state->free();
}

// Z. 1170: "SCHADE." und keine Zustandsaenderung.
void TestDungeonCompass::test_declining_the_offer_changes_nothing() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _conversation(state);
    _type_keyword(conversation, "PLEI"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(false));
    assert_contains(" "_s.join(PackedStringArray(lines)), "SCHADE."_s);
    assert_eq(state->character->gold, 1000);
    assert_false(DungeonCompass::has_compass(state->game_flag_state));
    state->free();
}

// Z. 1171: 150 Gold, "BITTE SEHR.", Flag gesetzt.
void TestDungeonCompass::test_buying_the_compass_costs_150_gold_and_sets_the_flag() {
    Ref<GameStateData> state = _state(200);
    Ref<NpcKeywordConversation> conversation = _conversation(state);
    _type_keyword(conversation, "PLEI"_s);
    TypedArray<String> price_lines = _texts(conversation->handle_yes_no(true));
    assert_contains(" "_s.join(PackedStringArray(price_lines)), "150 GOLD-"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
    assert_contains(" "_s.join(PackedStringArray(lines)), "BITTE SEHR."_s);
    assert_eq(state->character->gold, 50);
    assert_true(DungeonCompass::has_compass(state->game_flag_state));
    state->free();
}

// Z. 435 `IFH=8.1ANDN$="PLEI"ANDPEEK(49354)=.GOTO1162`: die Flagbedingung
// steht in der SPRUNGzeile. Nach dem Kauf trifft fuer H=8.1 keine weitere
// Verteilerzeile zu, und `PLEI` faellt in die Sammelabsage Z. 497/498.
//
// KORRIGIERT 2026-08-21 (Abweichung Nr. 142): hier stand "der NPC erzaehlt
// dann nur noch seine Pleite" mit `assert_contains(..., "PLEITE.")`. Dieser
// Text gehoert zu Z. 1160/1161 und damit zu einem ANDEREN Schluesselwort
// (`SPIE`, Z. 434) -- der Port hat die Antwort des Nachbarzweigs geliehen.
void TestDungeonCompass::test_keyword_stops_working_once_the_compass_is_owned() {
    Ref<GameStateData> state = _state(200);
    state->game_flag_state->set_flag(COMPASS_FLAG(), true);
    Ref<NpcKeywordConversation> conversation = _conversation(state);
    TypedArray<String> lines = _type_keyword(conversation, "PLEI"_s);
    assert_contains(" "_s.join(PackedStringArray(lines)), "DAZU KANN"_s, "Z. 497/498"_s);
    assert_false(" "_s.join(PackedStringArray(lines)).contains("PLEITE."_s), "das ist die Antwort auf SPIE (Z. 434), nicht auf PLEI"_s);
    assert_false(" "_s.join(PackedStringArray(lines)).contains("DU ES HABEN?"_s));
    assert_eq(state->character->gold, 200);
    state->free();
}

// Das bewegliche Pruefmass: `SPIE` sagt sehr wohl weiterhin "PLEITE." --
// es ist ein eigener Verteilerzweig ohne Flagbedingung (Z. 434). Ohne
// diesen Gegenfall waere der Test darueber auch dann gruen, wenn der Text
// aus dem Port verschwunden waere.
void TestDungeonCompass::test_the_neighbouring_keyword_still_tells_the_bankruptcy() {
    Ref<GameStateData> state = _state(200);
    state->game_flag_state->set_flag(COMPASS_FLAG(), true);
    Ref<NpcKeywordConversation> conversation = _conversation(state);
    TypedArray<String> lines = _type_keyword(conversation, "SPIE"_s);
    assert_contains(" "_s.join(PackedStringArray(lines)), "PLEITE."_s, "Z. 434 -> 1160/1161"_s);
    state->free();
}

// Datenkonsistenz: ohne ansprechbaren NPC waere der Kompass im Spiel
// nicht zu bekommen.
void TestDungeonCompass::test_greg_is_talkable_and_has_both_rules() {
    Ref<FileAccess> file = FileAccess::open("res://data/cities/mubrak.json"_s, FileAccess::READ);
    Variant city = JSON::parse_string(file->get_as_text());
    file->close();
    assert_true(is<Dictionary>(city));
    bool found = false;
    for (Variant npc : each<Variant>(city.to<Dictionary>().get("npc_spawns"_s, Array()))) {
        if (to_string(invoke(npc, "get"_s, "npc_id"_s, ""_s)) != GREG) {
            continue;
        }
        found = true;
        assert_true(truthy(invoke(npc, "get"_s, "interaction_supported"_s, false)), "GREG ist nicht ansprechbar"_s);
        assert_eq(to_string(invoke(npc, "get"_s, "display_name"_s, ""_s)), "GREG"_s);
    }
    assert_true(found, "mubrak_player_03 fehlt in den Stadtdaten"_s);
    Ref<KeywordCatalog> catalog = make<KeywordCatalog>();
    assert_true(catalog->load_default(), catalog->last_error);
    assert_true(catalog->has_binding("mubrak"_s, GREG, "PLEI"_s));
    assert_true(catalog->has_binding("mubrak"_s, GREG, "SPIE"_s));
}

// Der Kompass gehoert in den Spielstand.
void TestDungeonCompass::test_compass_flag_survives_a_save_load_cycle() {
    Ref<SaveLoadController> controller = make<SaveLoadController>();
    controller->repository = make<SaveGameRepository>("user://savegames_compass_test"_s);
    Ref<GameStateData> state = _state();
    state->game_flag_state->set_flag(COMPASS_FLAG(), true);
    assert_true(controller->save_game(state, "world"_s)->success);
    Ref<GameStateData> fresh_state = make<GameStateData>();
    fresh_state->begin_new_game();
    Ref<SaveLoadController> fresh_controller = make<SaveLoadController>();
    fresh_controller->repository = make<SaveGameRepository>("user://savegames_compass_test"_s);
    assert_true(fresh_controller->load_game_into(fresh_state)->success);
    assert_true(DungeonCompass::has_compass(fresh_state->game_flag_state));
    state->free();
    fresh_state->free();
}

// Verdrahtungsnachweis am ECHTEN Dungeon-Bildschirm: mit Kompass steht die
// Richtung in der unteren Kartenkante, ohne bleibt sie leer (Z. 300 druckt
// dann gar nichts). Aufbau wie in tests/test_dungeon_3d_controller.gd,
// inklusive Stilllegung der Zufallsereignisse.
Ref<Node> TestDungeonCompass::_load_dungeon(Ref<GameStateData> state) {
    Ref<PackedScene> packed = cast<PackedScene>(load("res://scenes/dungeon3d/schatzhoehle.tscn"_s));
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
    invoke(scene, "_load_and_start"_s);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260808);
    set_prop(scene, "_rng"_s, rng);
    Ref<DungeonMapData> map_data = prop(scene, "_map_data"_s).to<DungeonMapData>();
    map_data->encounter_chance_denominator = Int(1) << 30;
    map_data->trap_chance_denominator = Int(1) << 30;
    return scene;
}

Ref<SceneTree> TestDungeonCompass::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

String TestDungeonCompass::_compass_text(Ref<Node> scene) {
    Ref<DddMapNameBanner> banner = cast<DddMapNameBanner>(scene->get_node("IngameScreen/BorderLayer/CompassBanner"_s));
    assert_true(banner != nullptr, "CompassBanner fehlt in der Dungeonszene"_s);
    return banner->text;
}

void TestDungeonCompass::test_dungeon_screen_shows_the_direction_only_with_the_compass() {
    Ref<SceneTree> tree = _scene_tree();
    Ref<GameStateData> game_state = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    bool created = false;
    if (game_state == nullptr) {
        game_state = make<GameStateData>();
        game_state->name = "GameState"_s;
        tree->root->add_child(game_state);
        created = true;
    }
    game_state->reset_for_tests();
    game_state->begin_new_game();
    Ref<Node> without_compass = _load_dungeon(game_state);
    assert_eq(_compass_text(without_compass), ""_s, "Ohne Kompass bleibt die Kante durchgehend"_s);
    without_compass->queue_free();
    game_state->game_flag_state->set_flag(COMPASS_FLAG(), true);
    Ref<Node> with_compass = _load_dungeon(game_state);
    Int facing = game_state->dungeon_runtime_state->facing;
    assert_eq(_compass_text(with_compass), DungeonCompass::direction_text(facing));
    with_compass->queue_free();
    if (created) {
        game_state->queue_free();
    }
}

static const ClassBinder<TestDungeonCompass> binder_TestDungeonCompass(
    "TestDungeonCompass", "res://tests/test_dungeon_compass.gd", [](ClassInfo& c) {
        c.test("test_direction_texts_follow_the_facing_order", &TestDungeonCompass::test_direction_texts_follow_the_facing_order);
        c.test("test_unknown_facing_yields_no_text", &TestDungeonCompass::test_unknown_facing_yields_no_text);
        c.test("test_compass_flag_gates_the_display", &TestDungeonCompass::test_compass_flag_gates_the_display);
        c.test("test_direction_texts_fit_the_banner_field", &TestDungeonCompass::test_direction_texts_fit_the_banner_field);
        c.test(
            "test_the_banner_padding_matches_the_original_fixed_layout",
            &TestDungeonCompass::test_the_banner_padding_matches_the_original_fixed_layout);
        c.test(
            "test_direction_texts_come_from_the_original_block_string",
            &TestDungeonCompass::test_direction_texts_come_from_the_original_block_string);
        c.test("test_plei_offers_the_magnet_iron", &TestDungeonCompass::test_plei_offers_the_magnet_iron);
        c.test("test_declining_the_offer_changes_nothing", &TestDungeonCompass::test_declining_the_offer_changes_nothing);
        c.test(
            "test_buying_the_compass_costs_150_gold_and_sets_the_flag",
            &TestDungeonCompass::test_buying_the_compass_costs_150_gold_and_sets_the_flag);
        c.test(
            "test_keyword_stops_working_once_the_compass_is_owned",
            &TestDungeonCompass::test_keyword_stops_working_once_the_compass_is_owned);
        c.test(
            "test_the_neighbouring_keyword_still_tells_the_bankruptcy",
            &TestDungeonCompass::test_the_neighbouring_keyword_still_tells_the_bankruptcy);
        c.test("test_greg_is_talkable_and_has_both_rules", &TestDungeonCompass::test_greg_is_talkable_and_has_both_rules);
        c.test("test_compass_flag_survives_a_save_load_cycle", &TestDungeonCompass::test_compass_flag_survives_a_save_load_cycle);
        c.test(
            "test_dungeon_screen_shows_the_direction_only_with_the_compass",
            &TestDungeonCompass::test_dungeon_screen_shows_the_direction_only_with_the_compass);
    });

}  // namespace ddd
