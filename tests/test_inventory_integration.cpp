// Uebersetzt aus tests/test_inventory_integration.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/items/equipment_service.h"
#include "game/locations/druid_cottage_controller.h"
#include "game/locations/location_map_data.h"
#include "game/locations/location_player.h"
#include "game/map/world_map_view.h"
#include "game/map/world_player.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"
#include "game/world/world_encounter_roller.h"
#include "game/world/world_turn_processor.h"

namespace ddd {

// Integrationstests fuer das Inventarmenue in Aussenwelt/Innenraum/Dialog
// (Auftrag Stufe 2.10 "Integration", Stufe 3.9 "Zuglogik"/"Regression",
// siehe docs/inventory_system_analysis.md Abschnitt 3/10.2/10.3,
// docs/inventory_actions_implementation.md).
class TestInventoryIntegration : public McpTestSuite {
    DDD_CLASS(TestInventoryIntegration, McpTestSuite)
public:
    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _reset_state();
    void _cleanup_created_state();
    Ref<WorldMapView> _load_world_scene();
    Ref<DruidCottageController> _load_cottage_scene();
    void _press_key(Ref<Node> scene, Int keycode);
    void test_i_key_opens_inventory_overview_in_world_map();
    void test_w_key_opens_the_letter_prompt_for_weapons();
    void test_r_key_opens_the_letter_prompt_for_armor();
    void test_the_two_prompts_use_different_letter_ranges();
    void test_movement_is_blocked_while_the_letter_prompt_is_open();
    void test_the_letter_prompt_costs_exactly_one_turn();
    void test_a_key_outside_the_range_re_equips_the_carried_weapon();
    void test_the_inventory_overview_costs_exactly_one_turn_however_long_it_was_open();
    void test_closing_the_inventory_and_moving_are_two_turns();
    void test_closing_inventory_restores_idle_cursor_in_message_log();
    void test_i_key_answers_unknown_key_in_druid_cottage();
    void test_rejected_inventory_key_leaves_druid_cottage_playable();
    void test_w_and_r_answer_unknown_key_in_druid_cottage();
    Ref<DruidCottageController> _load_fresh_cottage_scene();
    void test_wasd_does_not_move_in_druid_cottage();
    void test_inventory_key_is_ignored_during_cerfax_conversation();
    void test_combat_field_controller_has_no_inventory_handling();
    void test_enter_location_still_works_when_inventory_never_opened();
};

String TestInventoryIntegration::suite_name() {
    return "inventory_integration"_s;
}

Ref<SceneTree> TestInventoryIntegration::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestInventoryIntegration::_reset_state() {
    Ref<SceneTree> tree = _scene_tree();
    Ref<GameStateData> existing = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    Ref<GameStateData> state;
    if (existing != nullptr) {
        _created_game_state = nullptr;
        state = existing;
    } else {
        _created_game_state = make<GameStateData>();
        _created_game_state->name = "GameState"_s;
        tree->root->add_child(_created_game_state);
        state = _created_game_state;
    }
    state->reset_for_tests();
    state->character->strength = 15;
    state->character->dexterity = 15;
    return state;
}

void TestInventoryIntegration::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<WorldMapView> TestInventoryIntegration::_load_world_scene() {
    Ref<PackedScene> packed_scene =
        cast<PackedScene>(ResourceLoader::load("res://scenes/map/world_map.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed_scene != nullptr, "world_map.tscn konnte nicht geladen werden"_s);
    Ref<WorldMapView> scene = cast<WorldMapView>(packed_scene->instantiate());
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
    // Seit jeder Tastendruck eine Runde zieht (siehe
    // test_world_turn_per_keypress), wuerfeln auch Menuetasten Begegnungen
    // und Gegnerbewegungen. Beide Wuerfel werden hier stillgelegt, sonst
    // haengt die Suite am Zufall (siehe
    // [[feedback_dungeon_suite_flake_in_full_run]]).
    Ref<WorldEncounterRoller> roller = make<WorldEncounterRoller>();
    Ref<RandomNumberGenerator> roller_rng = make<RandomNumberGenerator>();
    roller_rng->set_seed(7);
    roller->rng = roller_rng;
    scene->set_encounter_roller(roller);
    Ref<RandomNumberGenerator> monster_rng = make<RandomNumberGenerator>();
    monster_rng->set_seed(1);
    scene->set_monster_rng(monster_rng);
    return scene;
}

Ref<DruidCottageController> TestInventoryIntegration::_load_cottage_scene() {
    Ref<PackedScene> packed_scene = cast<PackedScene>(
        ResourceLoader::load("res://scenes/locations/druid_cottage.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed_scene != nullptr, "druid_cottage.tscn konnte nicht geladen werden"_s);
    Ref<DruidCottageController> scene = cast<DruidCottageController>(packed_scene->instantiate());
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
    return scene;
}

void TestInventoryIntegration::_press_key(Ref<Node> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

// --- Aussenwelt oeffnet Inventar / Bewegungssperre ---

// Korrekturauftrag: `I` oeffnet jetzt die schreibgeschuetzte
// Original-Inventuranzeige (InventoryOverviewMenu), nicht mehr das
// interaktive Ausruesten-Menue -- siehe world_map_view.gd Klassendoku.
void TestInventoryIntegration::test_i_key_opens_inventory_overview_in_world_map() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_I);
    assert_true(scene->is_inventory_overview_open());
    assert_false(scene->is_equipment_prompt_open(), "I oeffnet keine Ausruestungsabfrage"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// `W`/`R` oeffnen die Original-Buchstabenabfrage (Z. 232-234 / 247-249),
// nicht mehr das Menue -- siehe Abweichung Nr. 101.
void TestInventoryIntegration::test_w_key_opens_the_letter_prompt_for_weapons() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_W);
    assert_eq(scene->get_equipment_prompt(), WorldMapView::EquipmentPrompt::WEAPON);
    assert_false(scene->is_inventory_overview_open());
    // show_input_prompt() schreibt ins MELDUNGSfenster, nicht in die
    // Promptzeile -- Z. 232 druckt beide Zeilen dorthin.
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    assert_contains(label->text, WorldMapView::MSG_WEAPON_HEADER);
    assert_contains(label->text, WorldMapView::WEAPON_LETTER_PROMPT);
    scene->queue_free();
    _cleanup_created_state();
}

void TestInventoryIntegration::test_r_key_opens_the_letter_prompt_for_armor() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_R);
    assert_eq(scene->get_equipment_prompt(), WorldMapView::EquipmentPrompt::ARMOR);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    assert_contains(label->text, WorldMapView::MSG_ARMOR_HEADER);
    assert_contains(label->text, WorldMapView::ARMOR_LETTER_PROMPT);
    scene->queue_free();
    _cleanup_created_state();
}

// Bewegliches Pruefmass zu den beiden Tests darueber: die Abfrage darf die
// Spanne nicht verwechseln. Waffen gehen bis `S`, Ruestungen nur bis `G`.
void TestInventoryIntegration::test_the_two_prompts_use_different_letter_ranges() {
    assert_ne(WorldMapView::WEAPON_LETTER_PROMPT, WorldMapView::ARMOR_LETTER_PROMPT);
    assert_eq(WorldMapView::WEAPON_LETTER_MAX, KEY_S);
    assert_eq(WorldMapView::ARMOR_LETTER_MAX, KEY_G);
}

// Z. 233/248 `GETU$`: waehrend die Abfrage laeuft, geht keine Taste an die
// Hauptschleife -- eine Richtungstaste bewegt also nicht, sie waehlt (und
// liegt ausserhalb A-S, zieht also die Vorgabe).
void TestInventoryIntegration::test_movement_is_blocked_while_the_letter_prompt_is_open() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<WorldMapView> scene = _load_world_scene();
    Vector2i start_position = scene->get_player()->map_position;
    _press_key(scene, KEY_W);
    _press_key(scene, KEY_RIGHT);
    assert_eq(scene->get_player()->map_position, start_position, "keine unabsichtliche Aussenweltbewegung"_s);
    assert_false(scene->is_equipment_prompt_open(), "die Taste beendet die Abfrage trotzdem"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// --- keine Begegnung im Menue / kein Zug bei Menueaktionen (Auftrag 3.7) ---

// Z. 23 `IFU$="W"THENGOSUB232:GOTO4`: der Zug haengt an der TASTE. Das
// Oeffnen der Abfrage zieht ihn noch nicht -- das `GOTO4` wird erst nach
// dem `RETURN` des Unterprogramms erreicht, also nach der Buchstabenwahl.
void TestInventoryIntegration::test_the_letter_prompt_costs_exactly_one_turn() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->debug_grant_item(EquipmentService::SLOT_WEAPON, 1);
    Ref<WorldMapView> scene = _load_world_scene();
    Int turns_before = scene->get_turn_processor()->get_turn_count();
    _press_key(scene, KEY_W);
    assert_eq(scene->get_turn_processor()->get_turn_count(), turns_before, "die offene Abfrage hat den Zug noch nicht gezogen"_s);
    _press_key(scene, KEY_B);  // Waffenindex 1
    assert_eq(scene->get_turn_processor()->get_turn_count(), turns_before + 1, "die Buchstabenwahl zieht genau eine Runde"_s);
    assert_false(state->has_pending_encounter(), "keine Begegnung waehrend der Abfrage"_s);
    assert_eq(state->character->equipped_weapon_id, 1);
    scene->queue_free();
    _cleanup_created_state();
}

// Z. 234 `IFU$<"A"ORU$>"S"THENU$=CHR$(PEEK(49246)+65)`: eine Taste
// ausserhalb der Spanne waehlt die GETRAGENE Waffe -- das Original legt sie
// erneut an und meldet das ganz normal. Der Zug faellt trotzdem.
void TestInventoryIntegration::test_a_key_outside_the_range_re_equips_the_carried_weapon() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->debug_grant_item(EquipmentService::SLOT_WEAPON, 1);
    EquipmentService::equip_weapon(state->character, 1);
    Ref<WorldMapView> scene = _load_world_scene();
    Int turns_before = scene->get_turn_processor()->get_turn_count();
    _press_key(scene, KEY_W);
    _press_key(scene, KEY_Z);  // ausserhalb A-S
    assert_eq(state->character->equipped_weapon_id, 1, "die getragene Waffe bleibt"_s);
    assert_eq(scene->get_turn_processor()->get_turn_count(), turns_before + 1, "der Zug faellt trotzdem"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    assert_contains(label->text, "BEREIT."_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Dasselbe fuer die reine Anzeige (`I`, Z. 26 `GOSUB540:GOTO4`):
// Durchblaettern kostet nichts, das Schliessen genau eine Runde -- egal wie
// viele Seiten dazwischen lagen.
void TestInventoryIntegration::test_the_inventory_overview_costs_exactly_one_turn_however_long_it_was_open() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<WorldMapView> scene = _load_world_scene();
    Int turns_before = scene->get_turn_processor()->get_turn_count();
    _press_key(scene, KEY_I);
    Int pages = 0;
    while (scene->is_inventory_overview_open()) {
        assert_eq(scene->get_turn_processor()->get_turn_count(), turns_before, "das offene Inventar zieht keine Runde"_s);
        _press_key(scene, KEY_I);
        pages += 1;
    }
    assert_true(pages > 1, "der Test muss wirklich mehrere Seiten durchblaettern"_s);
    assert_eq(scene->get_turn_processor()->get_turn_count(), turns_before + 1);
    assert_false(state->has_pending_encounter());
    scene->queue_free();
    _cleanup_created_state();
}

// --- Begegnungspruefung erst nach belegter Aktion (kein doppelter Zug) ---

// Zwei Tastendruecke, die auf der Weltkarte bleiben, sind zwei Runden --
// das Schliessen des Inventars und der Schritt danach. Frueher stand hier
// `+1`, weil das Schliessen als zugfrei galt.
void TestInventoryIntegration::test_closing_the_inventory_and_moving_are_two_turns() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<WorldMapView> scene = _load_world_scene();
    Int turns_before = scene->get_turn_processor()->get_turn_count();
    _press_key(scene, KEY_I);
    while (scene->is_inventory_overview_open()) {
        _press_key(scene, KEY_I);
    }
    _press_key(scene, KEY_RIGHT);
    assert_eq(scene->get_turn_processor()->get_turn_count(), turns_before + 2);
    scene->queue_free();
    _cleanup_created_state();
}

// --- Schliessen stellt Kontext wieder her ---

void TestInventoryIntegration::test_closing_inventory_restores_idle_cursor_in_message_log() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_I);
    _press_key(scene, KEY_I);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    assert_contains(label->text, IngameScreen::MOVEMENT_CURSOR);
    assert_false(
        invoke(prop(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/PromptLabel"_s), "text"_s), "contains"_s, "SCHLIESSEN"_s)
            .to<bool>(),
        "kein doppeltes Promptzeichen/alter Menuetext"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// --- Druidenhuette kennt weder `I` noch `W` noch `R` ---

// KORRIGIERT 2026-08-12: hier stand frueher das Gegenteil ("oeffnet die
// Inventuranzeige"), begruendet mit einem angeblich ungeklaerten
// Originalbeleg. `ddd.twnb.prg` ist eindeutig: die Tastenkette Z. 122-128
// endet bei `K`, jede andere Taste faellt in Z. 190 "WIE BITTE..?".
void TestInventoryIntegration::test_i_key_answers_unknown_key_in_druid_cottage() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<DruidCottageController> scene = _load_cottage_scene();
    _press_key(scene, KEY_I);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    assert_contains(label->text, DruidCottageController::UNKNOWN_KEY_TEXT);
    assert_eq(scene->get_input_mode(), DruidCottageController::InputMode::MOVEMENT);
    scene->queue_free();
    _cleanup_created_state();
}

// Die abgelehnte Taste darf den Spieler nicht bewegen und keinen anderen
// Eingabemodus hinterlassen -- danach ist die Huette wieder normal bedienbar.
void TestInventoryIntegration::test_rejected_inventory_key_leaves_druid_cottage_playable() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<DruidCottageController> scene = _load_cottage_scene();
    Vector2i start_position = scene->get_player()->map_position;
    _press_key(scene, KEY_I);
    assert_eq(scene->get_player()->map_position, start_position);
    // Danach nimmt die Huette wieder Tasten an -- eine echte Richtungstaste
    // bewegt weiterhin.
    //
    // STILLGELEGTER ZUFALL 2026-08-19: der Test war selten rot, weil `I` als
    // abgewiesene Taste trotzdem einen Zug kostet (Nr. 79) und Cerfax dabei
    // zufaellig zieht. Steht die Katze danach im Norden, blockiert sie den
    // Schritt -- `LocationMapData.is_position_blocked()` zaehlt NPCs mit.
    // Der Test prueft die Tastenannahme, nicht die NPC-Bewegung, also
    // kommen die NPCs hier aus dem Weg.
    Ref<LocationMapData> map_data = scene->get_map_data();
    map_data->npcs.clear();
    map_data->reset_npc_positions();
    _press_key(scene, KEY_UP);
    assert_true(scene->get_player()->map_position != start_position);
    scene->queue_free();
    _cleanup_created_state();
}

// KORRIGIERT 2026-08-16: hier stand "W oeffnet das interaktive Menue". Der
// Beleg dafuer war ein Portkommentar, der sich auf ein "GOSUB232" berief --
// in `ddd.twnb.prg` ist Z. 232 eine Bewegungszeile. Der Treiber hat weder
// eine Waffen- noch eine Ruestungsroutine; `W` und `R` fallen wie `I` in
// Z. 190.
//
// CACHE_MODE_IGNORE_DEEP laedt die
// Szene samt ihres Skripts neu -- ohne das misst der Test die
// Vorgaengerfassung aus dem Editor-Cache.
void TestInventoryIntegration::test_w_and_r_answer_unknown_key_in_druid_cottage() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<DruidCottageController> scene = _load_fresh_cottage_scene();
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    _press_key(scene, KEY_W);
    assert_contains(label->text, DruidCottageController::UNKNOWN_KEY_TEXT);
    assert_eq(scene->get_input_mode(), DruidCottageController::InputMode::MOVEMENT);
    _press_key(scene, KEY_R);
    assert_contains(label->text, DruidCottageController::UNKNOWN_KEY_TEXT);
    assert_eq(scene->get_input_mode(), DruidCottageController::InputMode::MOVEMENT);
    scene->queue_free();
    _cleanup_created_state();
}

Ref<DruidCottageController> TestInventoryIntegration::_load_fresh_cottage_scene() {
    Ref<Resource> packed_scene =
        ResourceLoader::load("res://scenes/locations/druid_cottage.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP);
    assert_true(packed_scene != nullptr, "druid_cottage.tscn konnte nicht geladen werden"_s);
    Ref<DruidCottageController> scene = cast<DruidCottageController>(cast<PackedScene>(packed_scene)->instantiate());
    assert_true(scene != nullptr, "druid_cottage.tscn hat kein DruidCottageController-Skript"_s);
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(scene);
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
    return scene;
}

// Die WASD-Zweitbelegung ist am 2026-08-16 entfallen: keine dieser vier
// Tasten steht in Z. 122-128, sie muessen also in Z. 190 fallen.
void TestInventoryIntegration::test_wasd_does_not_move_in_druid_cottage() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<DruidCottageController> scene = _load_fresh_cottage_scene();
    Vector2i start_position = scene->get_player()->map_position;
    for (Int keycode : array_of<Int>({KEY_W, KEY_A, KEY_S, KEY_D})) {
        _press_key(scene, keycode);
        assert_eq(scene->get_player()->map_position, start_position);
    }
    scene->queue_free();
    _cleanup_created_state();
}

// --- Cerfax-Dialog blockiert Inventar ---

void TestInventoryIntegration::test_inventory_key_is_ignored_during_cerfax_conversation() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    // Cerfax steht bei (5,4); Spieler bei (5,3) positionieren, damit "S" ihn
    // erreicht (siehe tests/test_druid_cottage_controller.gd::test_k_then_direction_towards_cerfax_starts_conversation).
    state->enter_location(GameStateData::AREA_DRUID_COTTAGE, Vector2i(5, 3));
    Ref<DruidCottageController> scene = _load_cottage_scene();
    _press_key(scene, KEY_K);
    _press_key(scene, KEY_DOWN);
    assert_eq(scene->get_input_mode(), DruidCottageController::InputMode::CONVERSATION);
    _press_key(scene, KEY_I);
    assert_eq(scene->get_input_mode(), DruidCottageController::InputMode::CONVERSATION);
    scene->queue_free();
    _cleanup_created_state();
}

// --- Kampf blockiert Inventar (dokumentierte Abweichung, siehe Analyse
// Abschnitt 10.3: Original erlaubt nur-Anzeige im Kampf, hier vollstaendig
// gesperrt, da Ausruestungswechsel im Kampf explizit ausserhalb dieses
// Auftrags liegt) ---

void TestInventoryIntegration::test_combat_field_controller_has_no_inventory_handling() {
    // CombatFieldController kennt "I" nicht -- das Inventarmenue ist im
    // Kampf technisch nicht erreichbar (keine Methode, kein Input-Pfad,
    // dokumentierte Abweichung siehe docs/inventory_system_analysis.md
    // Abschnitt 10.3).
    Ref<Script> script = cast<Script>(load("res://scripts/combat/combat_field_controller.gd"_s));
    Array method_names;
    for (Dictionary method_info : script->get_script_method_list()) {
        method_names.append(method_info.get("name"_s, ""_s));
    }
    assert_false(method_names.has("get_inventory_menu"_s));
    assert_false(method_names.has("is_inventory_open"_s));
}

// Seit dem 2026-08-21 gibt es die beiden Methoden nirgends mehr -- das
// Inventarmenue ist entfernt (Abweichung Nr. 101). Der Test bleibt als
// Waechter: er wird rot, wenn jemand den Kampf wieder daran haengt.
// --- Regression: bestehende Systeme unveraendert ---

void TestInventoryIntegration::test_enter_location_still_works_when_inventory_never_opened() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    // Startfeld ist seit 2026-08-09 der See westlich der Druidenhuette (siehe
    // docs/new_game_start_analysis.md) -- fuer einen Ortseintritt muss der
    // Spieler auf die Huettenkachel (64|89).
    state->player_map_position = Vector2i(64, 89);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_B);
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_ENTERED);
    scene->queue_free();
    _cleanup_created_state();
}

static const ClassBinder<TestInventoryIntegration> binder_TestInventoryIntegration(
    "TestInventoryIntegration", "res://tests/test_inventory_integration.gd", [](ClassInfo& c) {
        c.test(
            "test_i_key_opens_inventory_overview_in_world_map",
            &TestInventoryIntegration::test_i_key_opens_inventory_overview_in_world_map);
        c.test("test_w_key_opens_the_letter_prompt_for_weapons", &TestInventoryIntegration::test_w_key_opens_the_letter_prompt_for_weapons);
        c.test("test_r_key_opens_the_letter_prompt_for_armor", &TestInventoryIntegration::test_r_key_opens_the_letter_prompt_for_armor);
        c.test(
            "test_the_two_prompts_use_different_letter_ranges",
            &TestInventoryIntegration::test_the_two_prompts_use_different_letter_ranges);
        c.test(
            "test_movement_is_blocked_while_the_letter_prompt_is_open",
            &TestInventoryIntegration::test_movement_is_blocked_while_the_letter_prompt_is_open);
        c.test("test_the_letter_prompt_costs_exactly_one_turn", &TestInventoryIntegration::test_the_letter_prompt_costs_exactly_one_turn);
        c.test(
            "test_a_key_outside_the_range_re_equips_the_carried_weapon",
            &TestInventoryIntegration::test_a_key_outside_the_range_re_equips_the_carried_weapon);
        c.test(
            "test_the_inventory_overview_costs_exactly_one_turn_however_long_it_was_open",
            &TestInventoryIntegration::test_the_inventory_overview_costs_exactly_one_turn_however_long_it_was_open);
        c.test(
            "test_closing_the_inventory_and_moving_are_two_turns",
            &TestInventoryIntegration::test_closing_the_inventory_and_moving_are_two_turns);
        c.test(
            "test_closing_inventory_restores_idle_cursor_in_message_log",
            &TestInventoryIntegration::test_closing_inventory_restores_idle_cursor_in_message_log);
        c.test(
            "test_i_key_answers_unknown_key_in_druid_cottage", &TestInventoryIntegration::test_i_key_answers_unknown_key_in_druid_cottage);
        c.test(
            "test_rejected_inventory_key_leaves_druid_cottage_playable",
            &TestInventoryIntegration::test_rejected_inventory_key_leaves_druid_cottage_playable);
        c.test(
            "test_w_and_r_answer_unknown_key_in_druid_cottage",
            &TestInventoryIntegration::test_w_and_r_answer_unknown_key_in_druid_cottage);
        c.test("test_wasd_does_not_move_in_druid_cottage", &TestInventoryIntegration::test_wasd_does_not_move_in_druid_cottage);
        c.test(
            "test_inventory_key_is_ignored_during_cerfax_conversation",
            &TestInventoryIntegration::test_inventory_key_is_ignored_during_cerfax_conversation);
        c.test(
            "test_combat_field_controller_has_no_inventory_handling",
            &TestInventoryIntegration::test_combat_field_controller_has_no_inventory_handling);
        c.test(
            "test_enter_location_still_works_when_inventory_never_opened",
            &TestInventoryIntegration::test_enter_location_still_works_when_inventory_never_opened);
    });

}  // namespace ddd
