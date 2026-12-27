// Uebersetzt aus tests/test_city_unknown_key.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/cities/city_controller.h"
#include "game/core/game_state.h"
#include "game/merchant/merchant_conversation.h"
#include "game/quests/npc_keyword_conversation.h"
#include "game/quests/npc_keyword_conversation_state.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"
#include "game/world/turn_counter_state.h"

namespace ddd {

// Die Sammelantwort der Ortsschleife (`twnc`-`twnl` Z. 190):
//
//     190 PRINT"WIE BITTE..?{13}":GOTO100
//
// Wortgleich in allen zehn Treibern mit Stadtaufbau -- Schloss, die sieben
// Staedte und die beiden Magierorden. Der Port hat sie bis 2026-08-16 in
// keinem davon gebaut: eine unbekannte Taste blieb stumm.
//
// `GOTO100` ist der **Rundenkopf**: Z. 100 bewegt die NPCs (`GOSUB7`) und
// erhoeht den Zugzaehler (`SYS5440`), erst Z. 105 setzt den
// Leerlaufzaehler zurueck. Die Antwort kostet also einen Zug -- korrigiert
// 2026-08-17, siehe test_the_answer_costs_a_turn().
//
// Die Szene wird mit `CACHE_MODE_IGNORE_DEEP` geladen: der Editor haelt das
// Skript einer instanzierten Szene sonst ueber die ganze Sitzung fest, und
// der Test misst dann die Vorgaengerfassung (siehe
// docs/original_key_inventory.md, Abschnitt "Editor-Cache").
class TestCityUnknownKey : public McpTestSuite {
    DDD_CLASS(TestCityUnknownKey, McpTestSuite)
public:
    inline static const String CITY_SCENE_PATH = "res://scenes/cities/trisdic.tscn"_s;

    Ref<GameStateData> _created_game_state;
    Ref<Node> _created_scene;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<Node> _load_city();
    void teardown() override;
    void _press(Ref<Node> scene, Int keycode);
    String _message_text(Ref<Node> scene);
    void test_an_unknown_key_answers_wie_bitte();
    void test_the_answer_leaves_the_city_playable();
    void test_the_blocked_keys_keep_their_own_answer();
    void test_arrow_keys_still_move();
    void test_the_answer_costs_a_turn();
    void test_the_blocked_keys_cost_a_turn_too();
    void test_search_key_works_in_a_city();
    void test_search_key_is_unknown_in_the_castle();
    void test_a_wrong_key_in_the_talk_direction_answers_nein();
    void test_the_aborted_talk_direction_costs_a_turn();
    void test_the_equipment_keys_are_refused_in_a_city();
    void test_the_talk_direction_never_times_out_in_a_city();
    void test_a_direction_key_still_starts_the_talk();
    void test_an_invalid_item_key_reaches_the_merchants_refusal();
    void test_search_costs_a_turn();
    void test_opening_the_exit_question_does_not_cost_a_turn();
    void test_declining_the_exit_question_costs_a_turn();
    void test_the_exit_question_echoes_the_letter();
    void test_the_aborted_talk_direction_still_says_nein();
    void test_the_castle_trainer_refreshes_the_status_panel_without_a_confirmation();
    void test_a_lore_word_at_the_trainer_refreshes_nothing();
    void test_the_talk_key_prints_the_command_and_the_original_prompt();
    void test_the_chosen_talk_direction_is_appended_in_short_form();
    void test_no_answer_keeps_the_direction_line_above_it();
    void _walk_to_exit(Ref<Node> scene);
    void test_the_exit_question_sits_below_a_blank_line();
    void test_the_exit_answer_lands_behind_the_question();
    void test_no_answer_ends_with_the_cursor_and_costs_a_turn();
    void test_the_city_spell_menu_head_hangs_on_the_cursor();
    void test_nein_hangs_on_the_direction_prompt();
    void test_no_idle_turn_falls_into_the_search();
    void test_no_idle_turn_falls_into_the_open_hatch();
};

String TestCityUnknownKey::suite_name() {
    return "city_unknown_key"_s;
}

Ref<SceneTree> TestCityUnknownKey::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestCityUnknownKey::_game_state() {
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

Ref<Node> TestCityUnknownKey::_load_city() {
    Ref<PackedScene> packed = cast<PackedScene>(ResourceLoader::load(CITY_SCENE_PATH, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "trisdic.tscn konnte nicht geladen werden"_s);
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
    _created_scene = scene;
    return scene;
}

void TestCityUnknownKey::teardown() {
    if (_created_scene != nullptr) {
        _created_scene->queue_free();
        _created_scene = nullptr;
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

void TestCityUnknownKey::_press(Ref<Node> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    scene->_unhandled_input(event);
}

// Ohne Zeilenumbrueche des 16 Zeichen breiten Fensters.
String TestCityUnknownKey::_message_text(Ref<Node> scene) {
    Ref<IngameScreen> screen = invoke(scene, "get_ingame_screen"_s).to<IngameScreen>();
    assert_true(screen != nullptr, "IngameScreen fehlt"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    assert_true(label != nullptr, "MessageLabel fehlt"_s);
    return label->text.replace("\n"_s, ""_s);
}

void TestCityUnknownKey::test_an_unknown_key_answers_wie_bitte() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    _press(scene, KEY_X);
    assert_true(_message_text(scene).contains("WIE BITTE..?"_s));
}

// Die Antwort darf den Spieler nicht bewegen und keinen anderen
// Eingabemodus hinterlassen.
void TestCityUnknownKey::test_the_answer_leaves_the_city_playable() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    Vector2i start_position = prop(invoke(scene, "get_player"_s), "map_position"_s).to<Vector2i>();
    _press(scene, KEY_X);
    assert_eq(prop(invoke(scene, "get_player"_s), "map_position"_s), start_position);
    assert_eq(invoke(scene, "get_input_mode"_s), CityController::InputMode::MOVEMENT);
}

// Die belegten Tasten behalten ihre eigenen Antworten -- der neue Zweig
// steht hinter allen anderen und darf keine davon schlucken.
void TestCityUnknownKey::test_the_blocked_keys_keep_their_own_answer() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    _press(scene, KEY_I);
    String text = _message_text(scene);
    assert_true(text.contains("MACH DAS"_s), "Z. 131 -> 191 bleibt die Staedte-Absage"_s);
    assert_false(text.contains("WIE BITTE..?"_s));
}

// Und die Pfeiltasten bleiben Bewegung, nicht Sammelantwort.
void TestCityUnknownKey::test_arrow_keys_still_move() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    Vector2i start_position = prop(invoke(scene, "get_player"_s), "map_position"_s).to<Vector2i>();
    for (Int keycode : array_of<Int>({KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT})) {
        _press(scene, keycode);
        if (prop(invoke(scene, "get_player"_s), "map_position"_s) != start_position) {
            assert_false(_message_text(scene).contains("WIE BITTE..?"_s));
            return;
        }
    }
    assert_true(false, "keine der vier Richtungen war vom Startfeld aus begehbar"_s);
}

// Z. 190 endet auf `GOTO100` -- und Z. 100 IST der Rundenkopf:
//
//     100 POKE2,X:POKE182,Y:SYS6052:SYS4482:SYS4537:GOSUB7:SYS4361:SYS5440:SYS5681
//
// `GOSUB7` bewegt die vier NPCs, `SYS5440` (`$1540`, "inc $C038") erhoeht
// den einen Zugzaehler des Spiels. Erst Z. 105 setzt den Leerlaufzaehler
// zurueck.
//
// Dieser Test behauptete bis 2026-08-17 das Gegenteil -- und war trotzdem
// gruen, weil die Stadt den Zaehler damals ueberhaupt nicht anfasste. Ein
// Pruefmass, das an einer Stelle misst, die niemand beschreibt, bestaetigt
// jede Behauptung.
void TestCityUnknownKey::test_the_answer_costs_a_turn() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    Int turn_before = state->turn_counter_state->turns;
    _press(scene, KEY_X);
    assert_eq(state->turn_counter_state->turns, turn_before + 1, "Z. 190 springt auf den Rundenkopf"_s);
}

// Und die Absage aus Z. 191 (`W`/`R`/`I`) endet auf demselben `GOTO100`.
void TestCityUnknownKey::test_the_blocked_keys_cost_a_turn_too() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    Int turn_before = state->turn_counter_state->turns;
    _press(scene, KEY_I);
    assert_eq(state->turn_counter_state->turns, turn_before + 1, "Z. 191 springt auf denselben Rundenkopf"_s);
}

// --- Die Taste `S` gibt es im Schloss nicht (Z. 132) ---------------------

// `twnd`-`twnj` haben `132 IFU$="S"GOTO3200`. `twnc` hat **keine** Zeile
// 132: im Schloss faellt `S` in Z. 190. Der Port hat sie dort bis
// 2026-08-16 angeboten.
void TestCityUnknownKey::test_search_key_works_in_a_city() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    // Ohne das bleibt `_perform_search()` in seinem `await` haengen, und der
    // naechste `CACHE_MODE_IGNORE_DEEP`-Ladevorgang bricht die Coroutine mit
    // "Canceling suspended execution ... due to a script reload" ab -- eine
    // Warnung im Editor-Log, obwohl der Test gruen ist. Die Punktkadenz
    // selbst prueft die Suite `search_dot_cadence`.
    set_prop(scene, "search_dot_delay_seconds"_s, 0.0);
    _press(scene, KEY_S);
    String text = _message_text(scene);
    assert_true(text.contains("SUCHEN"_s), "Z. 132 -> 3200"_s);
    assert_false(text.contains("WIE BITTE..?"_s));
}

void TestCityUnknownKey::test_search_key_is_unknown_in_the_castle() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<PackedScene> packed =
        cast<PackedScene>(ResourceLoader::load("res://scenes/cities/castle.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "castle.tscn konnte nicht geladen werden"_s);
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
    _created_scene = scene;
    _press(scene, KEY_S);
    String text = _message_text(scene);
    assert_true(text.contains("WIE BITTE..?"_s), "twnc hat keine Zeile 132"_s);
    assert_false(text.contains("SUCHEN"_s));
}

// --- Die Richtungsabfrage hinter `K` (Z. 250-258) ------------------------

// `240 PRINT"KOMMUNIZIERE";...:Z=0` / `252 GETU$:IFU$=""GOTO252` /
// `254-257` die vier Richtungen / `258 PRINT"NEIN{13}":SYS5681:Z=0:GOTO100`.
//
// Z. 258 hat keinen Zeitablauf -- Z. 250 zaehlt genau einmal hoch, weil
// Z. 252 auf sich selbst zurueckspringt. Die Zeile gehoert damit
// ausschliesslich einer Taste, die keine der vier Richtungen ist. Der Port
// hatte `_abort_talk_direction()` gebaut, aber seit dem Entfernen des
// Zeitablaufs (2026-08-12) rief sie niemand mehr auf.
void TestCityUnknownKey::test_a_wrong_key_in_the_talk_direction_answers_nein() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    _press(scene, KEY_K);
    assert_eq(invoke(scene, "get_input_mode"_s), CityController::InputMode::AWAITING_TALK_DIRECTION);
    _press(scene, KEY_X);
    assert_true(_message_text(scene).contains("NEIN"_s));
    assert_eq(invoke(scene, "get_input_mode"_s), CityController::InputMode::MOVEMENT);
}

// Auch dieser Abbruch endet auf `GOTO100`.
void TestCityUnknownKey::test_the_aborted_talk_direction_costs_a_turn() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    _press(scene, KEY_K);
    Int turn_before = state->turn_counter_state->turns;
    _press(scene, KEY_X);
    assert_eq(state->turn_counter_state->turns, turn_before + 1);
}

// `W` und `R` sind in einer Stadt keine Ausruestungstasten, sondern zwei
// weitere Absagen -- Z. 129/130 nennen die Aktion, Z. 191 lehnt sie ab:
//
//   129 IFU$="W"THENPRINT"WAFFE{13}":GOTO191
//   130 IFU$="R"THENPRINT"RÜSTUNG{13}":GOTO191
//
// Bis 2026-08-19 oeffneten beide im Port das interaktive Inventarmenue. `I`
// war seit dem 2026-08-12 richtig verdrahtet -- die beiden daneben nicht.
void TestCityUnknownKey::test_the_equipment_keys_are_refused_in_a_city() {
    Dictionary expected = dict({{KEY_W, "WAFFE"_s}, {KEY_R, "RÜSTUNG"_s}, {KEY_I, "INVENTUR"_s}});
    for (Variant keycode : expected.keys()) {
        Ref<GameStateData> state = _game_state();
        state->reset_for_tests();
        state->begin_new_game();
        Ref<Node> scene = _load_city();
        Int turn_before = state->turn_counter_state->turns;
        _press(scene, to_int(keycode));
        String text = _message_text(scene);
        assert_true(text.contains(to_string(expected[keycode])), "Z. 129-131 nennen zuerst die Aktion (%s)"_s % expected[keycode]);
        assert_true(text.contains("MACH DAS"_s), "Z. 191 lehnt sie ab"_s);
        assert_false(text.contains("WIE BITTE..?"_s), "die drei Tasten sind belegt, sie fallen nicht in Z. 190"_s);
        assert_eq(invoke(scene, "get_input_mode"_s), CityController::InputMode::MOVEMENT, "kein Menue oeffnet sich"_s);
        assert_eq(state->turn_counter_state->turns, turn_before + 1, "Z. 191 endet auf GOTO100 -- die Absage kostet einen Zug"_s);
        scene->queue_free();
        _created_scene = nullptr;
    }
}

// Die Gegenprobe zum Abbruch: OHNE Taste steht die Abfrage unbegrenzt.
//
// Nr. 59 der Sperrliste ("Originalfehler nachbauen: `twnb`-`twnl` und `twno`
// Z. 250/252 warten unbegrenzt, weil ihr Zaehler nie hochlaeuft") war beim
// Eintragen bereits erledigt -- korrigiert am 2026-08-12, siehe
// CityController._advance_round_timer(). Festgehalten war das bisher nur in
// der Druidenhuette (test_druid_cottage_controller.gd), einem anderen
// Controller. Hier fehlte es, und genau hier stand der Fehler.
void TestCityUnknownKey::test_the_talk_direction_never_times_out_in_a_city() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    _press(scene, KEY_K);
    assert_eq(invoke(scene, "get_input_mode"_s), CityController::InputMode::AWAITING_TALK_DIRECTION);
    Int turn_before = state->turn_counter_state->turns;
    // Weit ueber jede Leerlaufschranke hinaus laufen lassen.
    invoke(scene, "_advance_round_timer"_s, 0.0);
    for (Int _i = 0; _i < 20; ++_i) {
        invoke(scene, "_advance_round_timer"_s, CityController::IDLE_WAIT_SECONDS);
    }
    assert_eq(invoke(scene, "get_input_mode"_s), CityController::InputMode::AWAITING_TALK_DIRECTION, "die Abfrage steht weiterhin"_s);
    assert_false(_message_text(scene).contains("NEIN"_s), "kein NEIN ohne Tastendruck"_s);
    assert_eq(state->turn_counter_state->turns, turn_before, "ohne Taste vergeht auch kein Zug"_s);
}

// Die vier Richtungstasten selbst duerfen nicht in Z. 258 fallen.
void TestCityUnknownKey::test_a_direction_key_still_starts_the_talk() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    _press(scene, KEY_K);
    _press(scene, KEY_UP);
    assert_false(_message_text(scene).contains("NEIN"_s));
}

// --- Die Warenauswahl des Haendlers (Z. 2002-2025) -----------------------

// Der Befund war hier die **Verdrahtung**, nicht der Text: der Controller
// reichte nur Tasten aus der Warenspanne an die Gespraechsklasse weiter
// (`_step_renderer.accepted_letter()`), und die fertig ausformulierte
// Absage aus Z. 2004/2025 war damit unerreichbar.
//
// Im Original nimmt Z. 2002 JEDE Taste an; erst Z. 2003 prueft die Spanne.
void TestCityUnknownKey::test_an_invalid_item_key_reaches_the_merchants_refusal() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    // Z. 404/405: der Handel ist ein Zweig des Schluesselwortverteilers --
    // der Weg dorthin fuehrt ueber das getippte WAFF, nicht ueber einen
    // eigenen Gespraechsstart.
    invoke(scene, "_begin_npc_keyword_conversation"_s, invoke(scene, "_npc_by_id"_s, "trisdic_weaponsmith"_s));
    Ref<NpcKeywordConversation> conversation = prop(scene, "_npc_keyword_conversation"_s).to<NpcKeywordConversation>();
    assert_true(conversation != nullptr, "Haendlergespraech nicht gestartet"_s);
    // Z. 400 wuerfelt bei JEDEM fertigen Schluesselwort mit 5 % auf Abbruch.
    // Ohne Stilllegung waere dieser Test in einem von zwanzig Laeufen rot --
    // und zwar an einer Stelle, die mit dem Befund nichts zu tun hat.
    set_prop(invoke(scene, "get_keyword_abort"_s), "chance"_s, 0.0);
    for (Int keycode : array_of<Int>({KEY_W, KEY_A, KEY_F, KEY_F})) {
        _press(scene, keycode);
    }
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::MERCHANT_TRADE);
    // V (Verkaufen), weil die Kaufliste des Waffenschmieds zwei
    // Seitenumbrueche hat (Z. 2051) -- Z. 2001 zeigt keine Liste.
    _press(scene, KEY_V);
    assert_eq(conversation->merchant_conversation->state, MerchantConversation::State::AWAITING_ITEM_LETTER);
    _press(scene, KEY_Z);
    assert_true(_message_text(scene).contains("TUT MIR LEID"_s));
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::KEYWORD_INPUT);
}

// Abweichung Nr. 137. `132 IFU$="S"GOTO3200` und alle drei Ausgaenge des
// Suchblocks enden auf `GOTO100` -- dem Rundenkopf, nicht dem Schleifenkopf:
//
//     100 POKE2,X:POKE182,Y:SYS6052:SYS4482:SYS4537:GOSUB7:SYS4361:SYS5440:SYS5681
//
// `GOSUB7` bewegt die vier Statisten, `SYS5440` erhoeht den Zugzaehler.
// SUCHEN kostet also einen Zug -- wie auf der Weltkarte, wo dieselbe
// Fehllesung am 2026-08-20 mit Abweichung Nr. 95 aufgeloest wurde
// (`test_world_map_search.test_s_key_costs_a_turn_but_does_not_move`).
//
// Der Klassenkommentar von `_perform_search()` behauptete bis zum
// 2026-08-21 das Gegenteil -- und berief sich dabei ausgerechnet auf die
// Weltkarte, die es laengst richtig machte.
void TestCityUnknownKey::test_search_costs_a_turn() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    // Ohne diese Null haengt `_perform_search()` in seinem `await`, und der
    // Zug faellt erst dahinter -- gemessen wuerde der Zustand DAVOR
    // (dieselbe Falle wie bei Nr. 95).
    set_prop(scene, "search_dot_delay_seconds"_s, 0.0);
    Int turn_before = state->turn_counter_state->turns;
    _press(scene, KEY_S);
    assert_eq(state->turn_counter_state->turns, turn_before + 1, "Z. 3202 endet auf GOTO100, und Z. 100 ist der Rundenkopf"_s);
}

// Das bewegliche Pruefmass: **nicht** jede Taste kostet einen Zug. Die
// Ausgangsfrage selbst (Z. 105 -> 3300) laeuft, ohne den Rundenkopf zu
// beruehren -- erst die Antwort tut es. Ohne diesen Gegenfall waere der
// Test darueber auch dann gruen, wenn `_process_city_turn()` bei jedem
// Tastendruck liefe.
void TestCityUnknownKey::test_opening_the_exit_question_does_not_cost_a_turn() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    set_prop(scene, "_input_mode"_s, CityController::InputMode::EXIT_CONFIRMATION);
    Int turn_before = state->turn_counter_state->turns;
    // Eine Taste, die die Frage NICHT beantwortet.
    _press(scene, KEY_X);
    assert_eq(state->turn_counter_state->turns, turn_before, "die offene Frage zaehlt nicht mit"_s);
}

// Abweichung Nr. 137, zweiter Teil. `3301 ... IFU$="N"THENY=Y-1:GOTO100`
// -- wer die Stadt doch nicht verlaesst, geht ein Feld zurueck und laeuft
// in den vollen Rundenkopf. Das ist ein ZWEITER Zug: der erste fiel schon
// beim Betreten des Ausgangsfelds an (Z. 222 -> 6100 -> 100), und erst
// danach prueft Z. 105 `IFY=37GOTO3300` und stellt die Frage.
void TestCityUnknownKey::test_declining_the_exit_question_costs_a_turn() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    set_prop(scene, "_input_mode"_s, CityController::InputMode::EXIT_CONFIRMATION);
    Int turn_before = state->turn_counter_state->turns;
    _press(scene, KEY_N);
    assert_eq(state->turn_counter_state->turns, turn_before + 1, "Z. 3301 springt auf GOTO100"_s);
    assert_eq(invoke(scene, "get_input_mode"_s), CityController::InputMode::MOVEMENT, "die Frage ist danach beendet"_s);
}

// Abweichung Nr. 140. Die J/N-Abfrage quittiert mit dem **Buchstaben**:
//
//     970 PRINT" {05}{C7}{9D}";:POKE198,0
//     971 GETU$:IFU$="J"ORU$="N"THENPRINTU$"{99}{13}":GOTO999
//
// `GOTO999` ist `SYS5681:SYS5681` -- die Leerzeile dahinter. Der Port
// schrieb stattdessen "NEIN", den Text von Z. 258. Das ist der Abbruch der
// RICHTUNGSabfrage: die richtige Antwort auf die falsche Frage.
void TestCityUnknownKey::test_the_exit_question_echoes_the_letter() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    set_prop(scene, "_input_mode"_s, CityController::InputMode::EXIT_CONFIRMATION);
    _press(scene, KEY_N);
    String text = _message_text(scene);
    assert_true(text.contains("N"_s), "Z. 971 druckt den Buchstaben: %s"_s % text);
    assert_false(text.contains("NEIN"_s), "NEIN gehoert zu Z. 258, nicht zu Z. 971"_s);
}

// Das bewegliche Pruefmass: "NEIN" gibt es sehr wohl -- an der Stelle, an
// die es gehoert. Ohne diesen Gegenfall waere der Test darueber auch dann
// gruen, wenn der Port das Wort ueberhaupt nicht mehr kennte.
void TestCityUnknownKey::test_the_aborted_talk_direction_still_says_nein() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    _press(scene, KEY_K);
    assert_eq(invoke(scene, "get_input_mode"_s), CityController::InputMode::AWAITING_TALK_DIRECTION);
    _press(scene, KEY_X);
    assert_true(_message_text(scene).contains("NEIN"_s), "Z. 258"_s);
}

// Abweichung Nr. 152. ATOR im Schloss ist der einzige Trainer OHNE
// Bestaetigungsfrage -- `twnc` Z. 417/418 steigern sofort:
//
//     417 IFH=7ANDN$="ANGR"GOTO1084   (Referenzauflage: "ATTA")
//     418 IFH=7ANDN$="VERT"GOTO1086   (Referenzauflage: "PARA")
//    1081 …:GOSUB10000:GOTO400
//
// `GOSUB10000` schreibt den Statuskasten neu (Z. 10008/10009 tragen
// ANG./VER.). Im Port haengt der Kasten am Signal `character_updated`, und
// das wurde bis zum 2026-08-21 nur im J/N-Zweig ausgeloest -- den die vier
// ANDEREN Trainer nehmen. ATORs neuer Wert erschien deshalb erst beim
// naechsten beliebigen Signal.
void TestCityUnknownKey::test_the_castle_trainer_refreshes_the_status_panel_without_a_confirmation() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    state->character->pending_combat_training_points = 3;
    state->character->attack = 10;
    Ref<PackedScene> packed =
        cast<PackedScene>(ResourceLoader::load("res://scenes/cities/castle.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "castle.tscn konnte nicht geladen werden"_s);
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
    _created_scene = scene;
    Dictionary emits = dict({{"count"_s, 0}});
    state->character_updated.connect(
        lambda(this, [=, this](Ref<CharacterData> _c) mutable -> void { emits.set("count"_s, to_int(emits["count"_s]) + 1); }));
    invoke(scene, "_begin_training_conversation"_s, "ator"_s, "castle_fighter_01"_s);
    Int before = to_int(emits["count"_s]);
    // Z. 400 wuerfelt bei JEDEM fertigen Schluesselwort mit 5 % auf Abbruch
    // -- ohne Stilllegung waere dieser Test in einem von zwanzig Laeufen rot,
    // und zwar an einer Stelle, die mit dem Befund nichts zu tun hat
    // (dieselbe Falle wie in Abweichung Nr. 114).
    set_prop(invoke(scene, "get_keyword_abort"_s), "chance"_s, 0.0);
    // Seit Abweichung Nr. 171 heisst das Wort ANGR, nicht mehr ATTA.
    for (Int letter : array_of<Int>({KEY_A, KEY_N, KEY_G, KEY_R})) {
        _press(scene, letter);
    }
    assert_gt(state->character->attack, 10, "Z. 1077: der Wert steigt sofort"_s);
    assert_gt(to_int(emits["count"_s]), before, "Z. 1081 GOSUB10000 -- der Statuskasten muss neu geschrieben werden"_s);
}

// Das bewegliche Pruefmass: der Statuskasten wird NICHT bei jedem
// Tastendruck neu geschrieben. `GOSUB10000` steht in Z. 1081 hinter der
// Steigerung, nicht im Verteiler -- ein Lorewort aendert nichts und loest
// deshalb auch nichts aus. Ohne diesen Gegenfall waere der Test darueber
// auch dann gruen, wenn der Port nach jedem Buchstaben emittierte.
void TestCityUnknownKey::test_a_lore_word_at_the_trainer_refreshes_nothing() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<PackedScene> packed =
        cast<PackedScene>(ResourceLoader::load("res://scenes/cities/castle.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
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
    _created_scene = scene;
    invoke(scene, "_begin_training_conversation"_s, "ator"_s, "castle_fighter_01"_s);
    Dictionary emits = dict({{"count"_s, 0}});
    state->character_updated.connect(
        lambda(this, [=, this](Ref<CharacterData> _c) mutable -> void { emits.set("count"_s, to_int(emits["count"_s]) + 1); }));
    for (Int letter : array_of<Int>({KEY_G, KEY_O, KEY_L, KEY_D})) {
        _press(scene, letter);
    }
    assert_eq(to_int(emits["count"_s]), 0, "GOLD aendert nichts am Charakter"_s);
}

// --- Abweichung Nr. 266: der Gespraechseinstieg (Z. 240/254-257) ---

// `240 PRINT"KOMMUNIZIERE";:SYS5681:PRINT"{9E} - RICHT.? {05}{C7}{9D}";`
// -- wortgleich in allen zehn Ortstreibern. Bis zum 2026-09-06 stand in den
// sieben Staedten und beiden Magierorden nur "RICHTUNG?", ohne Befehlszeile.
void TestCityUnknownKey::test_the_talk_key_prints_the_command_and_the_original_prompt() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    _press(scene, KEY_K);
    Array lines = prop(invoke(scene, "get_ingame_screen"_s), "_message_lines"_s).to<Array>();
    // Die Befehlszeile haengt hinter dem Zugkopf-Dreieck (Z. 105 druckt den
    // Cursor, Z. 240 haengt das Wort an).
    bool has_command = false;
    for (Variant line : lines) {
        if (to_string(line).ends_with(CityController::TALK_COMMAND_TEXT)) {
            has_command = true;
        }
    }
    assert_true(has_command, "die Befehlszeile KOMMUNIZIERE fehlt: %s"_s % str(lines));
    assert_eq(
        to_string(lines[lines.size() - 1]), CityController::TALK_DIRECTION_PROMPT, "die Richtungsabfrage lautet nicht wie im Original"_s);
}

// Z. 254-257 haengen den ABGEKUERZTEN Namen an ("NORD", nicht "NORDEN").
void TestCityUnknownKey::test_the_chosen_talk_direction_is_appended_in_short_form() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    _press(scene, KEY_K);
    _press(scene, KEY_UP);
    Array lines = prop(invoke(scene, "get_ingame_screen"_s), "_message_lines"_s).to<Array>();
    String joined = "\n"_s.join(PackedStringArray(lines));
    assert_true(
        joined.contains(CityController::TALK_DIRECTION_PROMPT + "NORD"_s), "die Richtung haengt nicht an der Abfrage: %s"_s % joined);
    assert_true(!joined.contains("NORDEN"_s), "die Gespraechsrichtung nutzt den vollen Bewegungsnamen: %s"_s % joined);
}

// Z. 279 `IFH=.THENPRINT"{96}KEINE ANTWORT!{13}":SYS5681` -- eigene Zeile
// unter der Richtung, nicht an deren Stelle.
void TestCityUnknownKey::test_no_answer_keeps_the_direction_line_above_it() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    _press(scene, KEY_K);
    _press(scene, KEY_UP);
    Array lines = prop(invoke(scene, "get_ingame_screen"_s), "_message_lines"_s).to<Array>();
    Int direction_index = -1;
    Int answer_index = -1;
    for (Int i = 0, i_end = lines.size(); i < i_end; ++i) {
        String line = to_string(lines[i]);
        if (line.contains("RICHT.?"_s)) {
            direction_index = i;
        }
        if (line == "KEINE ANTWORT!"_s) {
            answer_index = i;
        }
    }
    assert_true(direction_index >= 0, "die Richtungszeile wurde ueberschrieben: %s"_s % str(lines));
    assert_true(answer_index >= 0, "KEINE ANTWORT! fehlt: %s"_s % str(lines));
    assert_eq(answer_index, direction_index + 1, "die Antwort steht nicht unter der Richtung"_s);
}

// --- Abweichung Nr. 265: die Ausgangsfrage (Z. 3300/3301/970) ---

void TestCityUnknownKey::_walk_to_exit(Ref<Node> scene) {
    // `twnd` Z. 25 setzt (17|36); der Ausgang liegt eine Zeile tiefer
    // (Z. 105 `IFY=37GOTO3300`).
    _press(scene, KEY_DOWN);
}

// `3300 PRINT"{9D}  {13}"` macht aus der Cursorzeile eine LEERZEILE -- die
// Frage beginnt eine Zeile tiefer.
void TestCityUnknownKey::test_the_exit_question_sits_below_a_blank_line() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    _walk_to_exit(scene);
    Array lines = prop(invoke(scene, "get_ingame_screen"_s), "_message_lines"_s).to<Array>();
    Int question_index = -1;
    for (Int i = 0, i_end = lines.size(); i < i_end; ++i) {
        if (to_string(lines[i]) == "MÖCHTEST DU"_s) {
            question_index = i;
        }
    }
    assert_true(question_index > 0, "die Ausgangsfrage fehlt: %s"_s % str(lines));
    assert_eq(to_string(lines[question_index - 1]), ""_s, "die Leerzeile vor der Frage fehlt"_s);
    assert_true(
        to_string(lines[question_index - 2]).contains("SÜDEN"_s), "die Bewegungszeile darueber wurde ueberschrieben: %s"_s % str(lines));
}

// Z. 970 `PRINT" {05}{C7}{9D}"` -- der Cursor steht INLINE hinter der Frage,
// und die Antwort erscheint dort, nicht in einer eigenen Zeile mit Dreieck.
void TestCityUnknownKey::test_the_exit_answer_lands_behind_the_question() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    _walk_to_exit(scene);
    Array before = prop(invoke(scene, "get_ingame_screen"_s), "_message_lines"_s).to<Array>();
    assert_eq(to_string(before[before.size() - 1]), "VERLASSEN? "_s, "die Frage traegt keinen Inline-Cursor: %s"_s % str(before));
    _press(scene, KEY_N);
    Array lines = prop(invoke(scene, "get_ingame_screen"_s), "_message_lines"_s).to<Array>();
    String joined = "\n"_s.join(PackedStringArray(lines));
    assert_true(joined.contains("VERLASSEN? N"_s), "die Antwort steht nicht hinter der Frage: %s"_s % joined);
    assert_true(!joined.contains("▶N"_s), "die Antwort steht in einer eigenen Cursorzeile: %s"_s % joined);
    assert_eq(prop(invoke(scene, "get_player"_s), "map_position"_s), Vector2i(17, 36), "der Rueckschritt fehlt"_s);
}

// Nr. 310, am G64-Original in Trisdic gemessen: Z. 279 endet auf
// `GOTO100` -- `KEINE ANTWORT!` / leer / `▶`, und der Rundenkopf zieht einen
// Zug. Danach haengt die naechste Antwort am Cursor (`▶WIE BITTE..?`).
void TestCityUnknownKey::test_no_answer_ends_with_the_cursor_and_costs_a_turn() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    _press(scene, KEY_K);
    Int turns_before = state->turn_counter_state->turns;
    _press(scene, KEY_RIGHT);
    TypedArray<String> lines = prop(invoke(scene, "get_ingame_screen"_s), "_message_lines"_s).to<TypedArray<String>>();
    Int n = lines.size();
    assert_eq(
        lines.slice(n - 3), array_of<String>({"KEINE ANTWORT!"_s, ""_s, IngameScreen::MOVEMENT_CURSOR}), "war: %s"_s % array({lines}));
    assert_eq(state->turn_counter_state->turns, turns_before + 1, "GOTO100 ist ein Zug"_s);
    _press(scene, KEY_X);
    lines = prop(invoke(scene, "get_ingame_screen"_s), "_message_lines"_s).to<TypedArray<String>>();
    assert_true(lines.has(IngameScreen::MOVEMENT_CURSOR + "WIE BITTE..?"_s), "war: %s"_s % array({lines}));
}

// Nr. 314: das Stadt-Zaubermenue (bewusste Abweichung vom 2026-08-09, die
// Staedte kennen `Z` im Original nicht) folgt der Weltkarte, und dort haengt
// der Kopf an der Cursorzeile (`twna` Z. 291 ohne `SYS5681` davor).
void TestCityUnknownKey::test_the_city_spell_menu_head_hangs_on_the_cursor() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    _press(scene, KEY_Z);
    TypedArray<String> lines = prop(invoke(scene, "get_ingame_screen"_s), "_message_lines"_s).to<TypedArray<String>>();
    assert_true(lines.has(IngameScreen::MOVEMENT_CURSOR + "ZAUBERSPRUCH"_s), "war: %s"_s % array({lines}));
}

// Nr. 316, am G64-Original in Trisdic gemessen: `twnd` Z. 258
// `PRINT"NEIN":SYS5681:Z=0:GOTO100` -- ` - RICHT.? NEIN` / leer / `▶`.
// Der Port ersetzte die Abfragezeile durch `NEIN`.
void TestCityUnknownKey::test_nein_hangs_on_the_direction_prompt() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    _press(scene, KEY_K);
    _press(scene, KEY_X);
    TypedArray<String> lines = prop(invoke(scene, "get_ingame_screen"_s), "_message_lines"_s).to<TypedArray<String>>();
    Int n = lines.size();
    assert_eq(
        lines.slice(n - 3), array_of<String>({CityController::TALK_DIRECTION_PROMPT + "NEIN"_s, ""_s, IngameScreen::MOVEMENT_CURSOR}),
        "war: %s"_s % array({lines}));
}

// Nr. 445: die Suche dauert 4,7 s, der Leerlaufzaehler 5 s. Im Original steht
// er waehrend der Punkte (Z. 3200 `FORJ=.TO400:NEXTJ,I`).
void TestCityUnknownKey::test_no_idle_turn_falls_into_the_search() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    invoke(scene, "_advance_round_timer"_s, 0.1);
    invoke(scene, "_advance_round_timer"_s, 3.0);
    set_prop(scene, "_is_searching"_s, true);
    invoke(scene, "_advance_round_timer"_s, 3.0);
    [&] {
        const bool part1 = _message_text(scene).contains("WARTEN"_s);
        const String part2 = _message_text(scene);
        return assert_false(part1, part2);
    }();
    set_prop(scene, "_is_searching"_s, false);
}

// Nr. 524: die offene Luke in Mubrak steht 6,6 s (Z. 1114), der Leerlauf laeuft nach 5 s ab.
void TestCityUnknownKey::test_no_idle_turn_falls_into_the_open_hatch() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<Node> scene = _load_city();
    invoke(scene, "_advance_round_timer"_s, 0.1);
    invoke(scene, "_advance_round_timer"_s, 3.0);
    set_prop(scene, "_is_showing_peep_show"_s, true);
    invoke(scene, "_advance_round_timer"_s, 3.0);
    [&] {
        const bool part1 = _message_text(scene).contains("WARTEN"_s);
        const String part2 = _message_text(scene);
        return assert_false(part1, part2);
    }();
    set_prop(scene, "_is_showing_peep_show"_s, false);
    scene->queue_free();
}

static const ClassBinder<TestCityUnknownKey> binder_TestCityUnknownKey(
    "TestCityUnknownKey", "res://tests/test_city_unknown_key.gd", [](ClassInfo& c) {
        c.test("test_an_unknown_key_answers_wie_bitte", &TestCityUnknownKey::test_an_unknown_key_answers_wie_bitte);
        c.test("test_the_answer_leaves_the_city_playable", &TestCityUnknownKey::test_the_answer_leaves_the_city_playable);
        c.test("test_the_blocked_keys_keep_their_own_answer", &TestCityUnknownKey::test_the_blocked_keys_keep_their_own_answer);
        c.test("test_arrow_keys_still_move", &TestCityUnknownKey::test_arrow_keys_still_move);
        c.test("test_the_answer_costs_a_turn", &TestCityUnknownKey::test_the_answer_costs_a_turn);
        c.test("test_the_blocked_keys_cost_a_turn_too", &TestCityUnknownKey::test_the_blocked_keys_cost_a_turn_too);
        c.test("test_search_key_works_in_a_city", &TestCityUnknownKey::test_search_key_works_in_a_city);
        c.test("test_search_key_is_unknown_in_the_castle", &TestCityUnknownKey::test_search_key_is_unknown_in_the_castle);
        c.test(
            "test_a_wrong_key_in_the_talk_direction_answers_nein",
            &TestCityUnknownKey::test_a_wrong_key_in_the_talk_direction_answers_nein);
        c.test("test_the_aborted_talk_direction_costs_a_turn", &TestCityUnknownKey::test_the_aborted_talk_direction_costs_a_turn);
        c.test("test_the_equipment_keys_are_refused_in_a_city", &TestCityUnknownKey::test_the_equipment_keys_are_refused_in_a_city);
        c.test("test_the_talk_direction_never_times_out_in_a_city", &TestCityUnknownKey::test_the_talk_direction_never_times_out_in_a_city);
        c.test("test_a_direction_key_still_starts_the_talk", &TestCityUnknownKey::test_a_direction_key_still_starts_the_talk);
        c.test(
            "test_an_invalid_item_key_reaches_the_merchants_refusal",
            &TestCityUnknownKey::test_an_invalid_item_key_reaches_the_merchants_refusal);
        c.test("test_search_costs_a_turn", &TestCityUnknownKey::test_search_costs_a_turn);
        c.test(
            "test_opening_the_exit_question_does_not_cost_a_turn",
            &TestCityUnknownKey::test_opening_the_exit_question_does_not_cost_a_turn);
        c.test("test_declining_the_exit_question_costs_a_turn", &TestCityUnknownKey::test_declining_the_exit_question_costs_a_turn);
        c.test("test_the_exit_question_echoes_the_letter", &TestCityUnknownKey::test_the_exit_question_echoes_the_letter);
        c.test("test_the_aborted_talk_direction_still_says_nein", &TestCityUnknownKey::test_the_aborted_talk_direction_still_says_nein);
        c.test(
            "test_the_castle_trainer_refreshes_the_status_panel_without_a_confirmation",
            &TestCityUnknownKey::test_the_castle_trainer_refreshes_the_status_panel_without_a_confirmation);
        c.test("test_a_lore_word_at_the_trainer_refreshes_nothing", &TestCityUnknownKey::test_a_lore_word_at_the_trainer_refreshes_nothing);
        c.test(
            "test_the_talk_key_prints_the_command_and_the_original_prompt",
            &TestCityUnknownKey::test_the_talk_key_prints_the_command_and_the_original_prompt);
        c.test(
            "test_the_chosen_talk_direction_is_appended_in_short_form",
            &TestCityUnknownKey::test_the_chosen_talk_direction_is_appended_in_short_form);
        c.test("test_no_answer_keeps_the_direction_line_above_it", &TestCityUnknownKey::test_no_answer_keeps_the_direction_line_above_it);
        c.test("test_the_exit_question_sits_below_a_blank_line", &TestCityUnknownKey::test_the_exit_question_sits_below_a_blank_line);
        c.test("test_the_exit_answer_lands_behind_the_question", &TestCityUnknownKey::test_the_exit_answer_lands_behind_the_question);
        c.test(
            "test_no_answer_ends_with_the_cursor_and_costs_a_turn",
            &TestCityUnknownKey::test_no_answer_ends_with_the_cursor_and_costs_a_turn);
        c.test("test_the_city_spell_menu_head_hangs_on_the_cursor", &TestCityUnknownKey::test_the_city_spell_menu_head_hangs_on_the_cursor);
        c.test("test_nein_hangs_on_the_direction_prompt", &TestCityUnknownKey::test_nein_hangs_on_the_direction_prompt);
        c.test("test_no_idle_turn_falls_into_the_search", &TestCityUnknownKey::test_no_idle_turn_falls_into_the_search);
        c.test("test_no_idle_turn_falls_into_the_open_hatch", &TestCityUnknownKey::test_no_idle_turn_falls_into_the_open_hatch);
    });

}  // namespace ddd
