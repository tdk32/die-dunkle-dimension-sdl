// Uebersetzt aus tests/test_world_equipment_prompt.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/items/equipment_catalog.h"
#include "game/items/equipment_result.h"
#include "game/items/equipment_service.h"
#include "game/items/shield_data.h"
#include "game/map/world_map_view.h"
#include "game/turns/round_timer_service.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"
#include "game/world/world_encounter_roller.h"
#include "game/world/world_turn_processor.h"

namespace ddd {

// Die Ausruestungsabfrage der Weltkarte (Abweichung Nr. 101).
//
//   232 PRINT"WAFFE BENUTZEN{13}":SYS5681:PRINT"{9E}-WELCHE? (A-S) {05}{C7}{9D}";:Z=0
//   233 Z=Z+1:GETU$:IFZ<600ANDU$=""GOTO233
//   234 IFU$<"A"ORU$>"S"THENU$=CHR$(PEEK(49246)+65)
//
//   247/248/249  dasselbe fuer die Ruestung, Spanne A-G, `PEEK(49247)`
//
// Der Port hatte hier bis zum 2026-08-21 ein blaetterbares Inventarmenue.
// Es fehlten dadurch genau die beiden Eigenschaften, die diese Suite
// prueft und die ein Menue nicht haben kann:
//
//   * der **Zeitablauf** nach 600 Durchlaeufen (20,6 s, an genau dieser
//     Zeile gemessen -- RoundTimerService.LETTER_PROMPT_DURATION_JIFFIES)
//   * die **Vorgabe**: eine Taste ausserhalb der Spanne ODER der Ablauf
//     waehlt den GETRAGENEN Gegenstand, das Original legt ihn erneut an
//
// Die uebrigen Eigenschaften (welche Taste oeffnet, Zugkosten, gesperrte
// Bewegung) stehen in `test_inventory_integration.gd`.
class TestWorldEquipmentPrompt : public McpTestSuite {
    DDD_CLASS(TestWorldEquipmentPrompt, McpTestSuite)
public:
    inline static const String WORLD_SCENE_PATH = "res://scenes/map/world_map.tscn"_s;
    // --- Nr. 202: die Schildrueckfrage aus `twna` Z. 240 --------------------------

    static constexpr Int SPELL_WING_WEAPON_INDEX = 18;
    static constexpr Int LARGE_SHIELD_INDEX = 1;

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _reset_state();
    void _cleanup();
    Ref<WorldMapView> _load_world_scene();
    void _press_key(Ref<WorldMapView> scene, Int keycode);
    String _message_text(Ref<WorldMapView> scene);
    void test_the_prompt_times_out_and_re_equips_the_carried_weapon();
    void test_the_prompt_counts_slower_than_the_exploration_loop();
    void test_an_out_of_range_key_re_equips_the_carried_armor();
    void test_a_key_inside_the_range_actually_changes_the_armor();
    void test_the_world_map_grants_the_magic_armor_exception();
    Ref<CharacterData> _shield_bearer(Ref<GameStateData> state);
    void test_the_spell_wing_opens_the_shield_question();
    void test_q_picks_the_magic_axe_instead_of_saving();
    void test_q_answers_the_spell_prompt_with_none();
    void test_the_spell_prompt_restarts_the_idle_timer_twice();
    void test_a_one_handed_weapon_asks_nothing_on_the_world_map();
    void test_answering_no_keeps_the_shield_off_and_costs_the_turn();
    void test_answering_yes_attaches_the_shield_on_the_world_map();
    void test_the_shield_question_waits_without_a_timeout();
};

String TestWorldEquipmentPrompt::suite_name() {
    return "world_equipment_prompt"_s;
}

Ref<SceneTree> TestWorldEquipmentPrompt::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

// Die Szene holt ihren Zustand ueber den Autoload-Knoten `GameState` --
// eine lose Instanz sieht sie nicht. Deshalb den vorhandenen Knoten
// benutzen und nur zuruecksetzen, oder einen unter genau diesem Namen
// anlegen.
Ref<GameStateData> TestWorldEquipmentPrompt::_reset_state() {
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

void TestWorldEquipmentPrompt::_cleanup() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<WorldMapView> TestWorldEquipmentPrompt::_load_world_scene() {
    Ref<PackedScene> packed = cast<PackedScene>(ResourceLoader::load(WORLD_SCENE_PATH, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "world_map.tscn konnte nicht geladen werden"_s);
    Ref<WorldMapView> scene = cast<WorldMapView>(packed->instantiate());
    assert_true(scene != nullptr, "world_map.tscn hat kein WorldMapView-Skript"_s);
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
    // Jeder Tastendruck zieht eine Runde, und eine Runde wuerfelt Begegnung
    // und Gegnerbewegung. Ungeseedet haengt die Suite am Zufall -- und eine
    // laufende Begegnung sperrt `W`/`R` (siehe
    // [[feedback_a_random_roll_in_ready_makes_every_suite_flaky]]).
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

void TestWorldEquipmentPrompt::_press_key(Ref<WorldMapView> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

String TestWorldEquipmentPrompt::_message_text(Ref<WorldMapView> scene) {
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    return label != nullptr ? label->text : ""_s;
}

// Z. 233: der Zaehler laeuft, waehrend die Abfrage offen steht -- und faellt
// nach 20,6 s in Z. 234 mit leerem `U$`, was dieselbe Vorgabe zieht wie
// eine ungueltige Taste. Kein "WARTEN...", die Abfrage hat ihren eigenen
// Ausgang.
void TestWorldEquipmentPrompt::test_the_prompt_times_out_and_re_equips_the_carried_weapon() {
    Ref<GameStateData> state = _reset_state();
    state->debug_grant_item(EquipmentService::SLOT_WEAPON, 1);
    EquipmentService::equip_weapon(state->character, 1);
    Ref<WorldMapView> scene = _load_world_scene();
    Int turns_before = scene->get_turn_processor()->get_turn_count();
    _press_key(scene, KEY_W);
    assert_true(scene->is_equipment_prompt_open(), "W muss die Abfrage oeffnen"_s);
    // Erster Aufruf startet den Zaehler nur (IDLE -> RUNNING).
    scene->_advance_round_timer(0.0);
    scene->_advance_round_timer(RoundTimerService::LETTER_PROMPT_DURATION_SECONDS - 0.5);
    assert_true(scene->is_equipment_prompt_open(), "vor Ablauf passiert nichts"_s);
    scene->_advance_round_timer(1.0);
    assert_false(scene->is_equipment_prompt_open(), "nach 20,6 s ist die Abfrage vorbei"_s);
    assert_eq(state->character->equipped_weapon_id, 1, "Z. 234 setzt die getragene Waffe ein"_s);
    assert_eq(scene->get_turn_processor()->get_turn_count(), turns_before + 1, "der Ablauf kostet den Zug"_s);
    assert_false(_message_text(scene).contains("WARTEN..."_s), "die Abfrage druckt kein WARTEN..."_s);
    scene->queue_free();
    _cleanup();
}

// Bewegliches Pruefmass zum Test darueber: die Abfrage laeuft NICHT mit der
// Geschwindigkeit der Hauptschleife. Z. 233 zaehlt langsamer, weil ihr
// Sprungziel 233 Zeilen hinter dem Programmanfang liegt -- gemessen 2,056
// Jiffies je Schritt gegen 1,28 in der Erkundungsschleife. Waere hier der
// Erkundungswert eingesetzt, liefe die Abfrage 8 Sekunden zu frueh ab.
void TestWorldEquipmentPrompt::test_the_prompt_counts_slower_than_the_exploration_loop() {
    Ref<GameStateData> state = _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_W);
    scene->_advance_round_timer(0.0);
    scene->_advance_round_timer(RoundTimerService::DEFAULT_DURATION_SECONDS + 0.5);
    assert_true(
        scene->is_equipment_prompt_open(),
        "nach der Erkundungsdauer (%.1f s) darf die Abfrage noch nicht abgelaufen sein"_s % RoundTimerService::DEFAULT_DURATION_SECONDS);
    assert_gt(RoundTimerService::LETTER_PROMPT_DURATION_SECONDS, RoundTimerService::DEFAULT_DURATION_SECONDS);
    scene->queue_free();
    _cleanup();
}

// Z. 249 fuer die Ruestung, mit `PEEK(49247)` statt `PEEK(49246)`.
void TestWorldEquipmentPrompt::test_an_out_of_range_key_re_equips_the_carried_armor() {
    Ref<GameStateData> state = _reset_state();
    state->debug_grant_item(EquipmentService::SLOT_ARMOR, 2);
    assert_true(EquipmentService::equip_armor(state->character, 2, true)->success, "Aufbau: Lederruestung muss anlegbar sein"_s);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_R);
    _press_key(scene, KEY_X);  // ausserhalb A-G
    assert_eq(state->character->equipped_armor_id, 2);
    assert_contains(_message_text(scene), "ANGELEGT."_s);
    scene->queue_free();
    _cleanup();
}

// Bewegliches Pruefmass zu den beiden Vorgabetests: eine Taste INNERHALB
// der Spanne muss sehr wohl wechseln. Sonst pruefte "der getragene bleibt"
// nur, dass gar nichts passiert.
void TestWorldEquipmentPrompt::test_a_key_inside_the_range_actually_changes_the_armor() {
    Ref<GameStateData> state = _reset_state();
    state->debug_grant_item(EquipmentService::SLOT_ARMOR, 1);
    state->debug_grant_item(EquipmentService::SLOT_ARMOR, 2);
    assert_true(EquipmentService::equip_armor(state->character, 2, true)->success, "Aufbau"_s);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_R);
    _press_key(scene, KEY_B);  // Ruestungsindex 1
    assert_eq(state->character->equipped_armor_id, 1, "B waehlt Index 1"_s);
    scene->queue_free();
    _cleanup();
}

// Z. 251 `IFU$="G"ANDSR>9GOTO254` -- die Magische Ruestung darf ab Staerke
// 10 auch dann angelegt werden, wenn die Staerkepruefung sie sonst
// abwiese. Diese Ausnahme gibt es NUR auf der Weltkarte; der Dungeon ruft
// dieselbe Funktion mit `allow_magic_armor_exception = false`.
void TestWorldEquipmentPrompt::test_the_world_map_grants_the_magic_armor_exception() {
    Ref<GameStateData> state = _reset_state();
    state->debug_grant_item(EquipmentService::SLOT_ARMOR, 6);
    state->character->strength = 10;  // Z. 251 verlangt SR>9
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_R);
    _press_key(scene, KEY_G);  // Index 6 = Magische Ruestung
    assert_eq(state->character->equipped_armor_id, 6, "Z. 251 laesst sie ab Staerke 10 zu"_s);
    assert_contains(_message_text(scene), "ANGELEGT."_s);
    scene->queue_free();
    _cleanup();
}

// Ein Charakter mit Zauberschwinge und beiden Schilden.
Ref<CharacterData> TestWorldEquipmentPrompt::_shield_bearer(Ref<GameStateData> state) {
    Ref<CharacterData> character = state->character;
    state->debug_grant_item(EquipmentService::SLOT_WEAPON, SPELL_WING_WEAPON_INDEX);
    for (Ref<ShieldData> shield : EquipmentCatalog::get_all_shields()) {
        state->debug_grant_item(EquipmentService::SLOT_SHIELD, shield->index);
    }
    character->dexterity = 99;
    return character;
}

// Z. 238-240: nach "BEREIT." fragt das Original bei der Zauberschwinge nach
// dem Schild, statt ihn selbst zu waehlen. Der Zug ist dabei noch NICHT
// verbraucht -- Z. 23 `GOSUB232:GOTO4` kommt erst nach dem RETURN.
void TestWorldEquipmentPrompt::test_the_spell_wing_opens_the_shield_question() {
    Ref<GameStateData> state = _reset_state();
    Ref<CharacterData> character = _shield_bearer(state);
    Ref<WorldMapView> scene = _load_world_scene();
    Int turns_before = scene->get_turn_processor()->get_turn_count();
    _press_key(scene, KEY_W);
    _press_key(scene, KEY_S);  // Buchstabe S = Index 18
    assert_true(scene->is_shield_prompt_open(), "Z. 240 muss die Frage stellen"_s);
    assert_false(scene->is_equipment_prompt_open(), "die Buchstabenabfrage ist vorbei -- die Schildfrage ist eine andere"_s);
    assert_true(_message_text(scene).contains("-SCHILD? (J/N) "_s));
    assert_eq(
        character->equipped_shield_id, EquipmentCatalog::NO_SHIELD_INDEX,
        "Z. 238 hat den Schild abgelegt, Z. 244 ist noch nicht erreicht"_s);
    assert_eq(scene->get_turn_processor()->get_turn_count(), turns_before, "der Zug haengt am RETURN, nicht an der Waffenwahl"_s);
    scene->queue_free();
    _cleanup();
}

// Nr. 355: `Q` ist in der offenen Waffenabfrage der Buchstabe 16, nicht der
// Befehl ABSPEICHERN (Z. 32 wird erst in der Hauptschleife gefragt). Der
// Port pruefte das Speichern zuerst -- die MAGISCHE AXT war unwaehlbar.
void TestWorldEquipmentPrompt::test_q_picks_the_magic_axe_instead_of_saving() {
    Ref<GameStateData> state = _reset_state();
    state->character->dexterity = 18;
    state->character->owned_weapon_ids.append(16);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_W);
    _press_key(scene, KEY_Q);
    assert_eq(state->character->equipped_weapon_id, 16, "Buchstabe Q = MAGISCHE AXT"_s);
    assert_false(scene->_awaiting_save_confirmation, "kein Speicherdialog"_s);
    scene->queue_free();
    _cleanup();
}

// Nr. 355, dieselbe Stelle bei Z. 293/294: ausserhalb A-P antwortet die
// Zauberabfrage mit KEINER -- auch auf `Q`.
void TestWorldEquipmentPrompt::test_q_answers_the_spell_prompt_with_none() {
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_Z);
    _press_key(scene, KEY_Q);
    assert_false(scene->_awaiting_save_confirmation, "kein Speicherdialog"_s);
    assert_contains(_message_text(scene), "-WELCHER? KEINER"_s);
    scene->queue_free();
    _cleanup();
}

// Nr. 356: Z. 291 und Z. 9 setzen `Z=0`. Ohne das lief die Leerlaufuhr der
// Karte durch die Abfrage hindurch, und gleich nach dem Zauber kam ein
// `WARTEN...`, das es im Original nicht gibt.
void TestWorldEquipmentPrompt::test_the_spell_prompt_restarts_the_idle_timer_twice() {
    _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    scene->_round_timer->start();
    scene->_round_timer->elapsed_seconds = 7.0;
    _press_key(scene, KEY_Z);
    assert_eq(scene->_round_timer->elapsed_seconds, 0.0, "Z. 291 `Z=0`"_s);
    scene->_round_timer->elapsed_seconds = 15.0;
    _press_key(scene, KEY_A);
    assert_eq(scene->_round_timer->elapsed_seconds, 0.0, "Z. 9 `Z=0`"_s);
    scene->queue_free();
    _cleanup();
}

// Gegenprobe: eine Einhandwaffe fragt nicht, Z. 239 schickt sie direkt auf
// Z. 244 -- und der Zug ist sofort verbraucht.
void TestWorldEquipmentPrompt::test_a_one_handed_weapon_asks_nothing_on_the_world_map() {
    Ref<GameStateData> state = _reset_state();
    state->debug_grant_item(EquipmentService::SLOT_WEAPON, 5);
    for (Ref<ShieldData> shield : EquipmentCatalog::get_all_shields()) {
        state->debug_grant_item(EquipmentService::SLOT_SHIELD, shield->index);
    }
    Ref<WorldMapView> scene = _load_world_scene();
    Int turns_before = scene->get_turn_processor()->get_turn_count();
    _press_key(scene, KEY_W);
    _press_key(scene, KEY_F);  // Buchstabe F = Index 5
    assert_false(scene->is_shield_prompt_open(), "Index 5 darf nicht fragen"_s);
    assert_eq(state->character->equipped_shield_id, LARGE_SHIELD_INDEX, "Z. 244 legt den grossen Schild sofort an"_s);
    assert_eq(scene->get_turn_processor()->get_turn_count(), turns_before + 1, "ohne Rueckfrage kostet der Wechsel sofort seinen Zug"_s);
    scene->queue_free();
    _cleanup();
}

// Z. 241 "N": kein Schild -- und JETZT kostet Z. 23 seinen Zug.
void TestWorldEquipmentPrompt::test_answering_no_keeps_the_shield_off_and_costs_the_turn() {
    Ref<GameStateData> state = _reset_state();
    Ref<CharacterData> character = _shield_bearer(state);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_W);
    _press_key(scene, KEY_S);
    Int turns_before = scene->get_turn_processor()->get_turn_count();
    _press_key(scene, KEY_N);
    assert_false(scene->is_shield_prompt_open());
    assert_eq(character->equipped_shield_id, EquipmentCatalog::NO_SHIELD_INDEX);
    assert_false(_message_text(scene).contains("DU BENUTZT DEN"_s));
    assert_eq(scene->get_turn_processor()->get_turn_count(), turns_before + 1, "das RETURN aus Z. 241 landet auf dem GOTO4 der Z. 23"_s);
    scene->queue_free();
    _cleanup();
}

// Z. 242 "J": der grosse Schild kommt, Z. 244 vor Z. 245.
void TestWorldEquipmentPrompt::test_answering_yes_attaches_the_shield_on_the_world_map() {
    Ref<GameStateData> state = _reset_state();
    Ref<CharacterData> character = _shield_bearer(state);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_W);
    _press_key(scene, KEY_S);
    _press_key(scene, KEY_J);
    assert_false(scene->is_shield_prompt_open());
    assert_eq(character->equipped_shield_id, LARGE_SHIELD_INDEX);
    assert_true(_message_text(scene).contains("DU BENUTZT DEN"_s));
    scene->queue_free();
    _cleanup();
}

// Z. 243 `GOTO241` -- jede andere Taste wartet weiter. UND: die Frage kennt
// keinen Zeitablauf, anders als die Buchstabenabfrage aus Z. 233. Beides in
// einem Test, weil beides dieselbe Zeile belegt.
void TestWorldEquipmentPrompt::test_the_shield_question_waits_without_a_timeout() {
    Ref<GameStateData> state = _reset_state();
    Ref<CharacterData> character = _shield_bearer(state);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_W);
    _press_key(scene, KEY_S);
    for (Int keycode : array_of<Int>({KEY_A, KEY_X, KEY_SPACE, KEY_5})) {
        _press_key(scene, keycode);
        assert_true(scene->is_shield_prompt_open(), "Taste %d darf die Frage nicht beenden (Z. 243)"_s % keycode);
    }
    // Und der Zaehler der Z. 233 greift hier nicht: das Doppelte seiner
    // Laufzeit aendert nichts.
    scene->_advance_round_timer(0.0);
    scene->_advance_round_timer(RoundTimerService::LETTER_PROMPT_DURATION_SECONDS * 2.0);
    assert_true(scene->is_shield_prompt_open(), "Z. 241/243 fuehren keinen Z-Zaehler -- kein Zeitablauf"_s);
    assert_eq(character->equipped_shield_id, EquipmentCatalog::NO_SHIELD_INDEX);
    // Danach greift ein "J" immer noch.
    _press_key(scene, KEY_J);
    assert_false(scene->is_shield_prompt_open());
    assert_eq(character->equipped_shield_id, LARGE_SHIELD_INDEX);
    scene->queue_free();
    _cleanup();
}

static const ClassBinder<TestWorldEquipmentPrompt> binder_TestWorldEquipmentPrompt(
    "TestWorldEquipmentPrompt", "res://tests/test_world_equipment_prompt.gd", [](ClassInfo& c) {
        c.test(
            "test_the_prompt_times_out_and_re_equips_the_carried_weapon",
            &TestWorldEquipmentPrompt::test_the_prompt_times_out_and_re_equips_the_carried_weapon);
        c.test(
            "test_the_prompt_counts_slower_than_the_exploration_loop",
            &TestWorldEquipmentPrompt::test_the_prompt_counts_slower_than_the_exploration_loop);
        c.test(
            "test_an_out_of_range_key_re_equips_the_carried_armor",
            &TestWorldEquipmentPrompt::test_an_out_of_range_key_re_equips_the_carried_armor);
        c.test(
            "test_a_key_inside_the_range_actually_changes_the_armor",
            &TestWorldEquipmentPrompt::test_a_key_inside_the_range_actually_changes_the_armor);
        c.test(
            "test_the_world_map_grants_the_magic_armor_exception",
            &TestWorldEquipmentPrompt::test_the_world_map_grants_the_magic_armor_exception);
        c.test("test_the_spell_wing_opens_the_shield_question", &TestWorldEquipmentPrompt::test_the_spell_wing_opens_the_shield_question);
        c.test("test_q_picks_the_magic_axe_instead_of_saving", &TestWorldEquipmentPrompt::test_q_picks_the_magic_axe_instead_of_saving);
        c.test("test_q_answers_the_spell_prompt_with_none", &TestWorldEquipmentPrompt::test_q_answers_the_spell_prompt_with_none);
        c.test(
            "test_the_spell_prompt_restarts_the_idle_timer_twice",
            &TestWorldEquipmentPrompt::test_the_spell_prompt_restarts_the_idle_timer_twice);
        c.test(
            "test_a_one_handed_weapon_asks_nothing_on_the_world_map",
            &TestWorldEquipmentPrompt::test_a_one_handed_weapon_asks_nothing_on_the_world_map);
        c.test(
            "test_answering_no_keeps_the_shield_off_and_costs_the_turn",
            &TestWorldEquipmentPrompt::test_answering_no_keeps_the_shield_off_and_costs_the_turn);
        c.test(
            "test_answering_yes_attaches_the_shield_on_the_world_map",
            &TestWorldEquipmentPrompt::test_answering_yes_attaches_the_shield_on_the_world_map);
        c.test(
            "test_the_shield_question_waits_without_a_timeout",
            &TestWorldEquipmentPrompt::test_the_shield_question_waits_without_a_timeout);
    });

}  // namespace ddd
