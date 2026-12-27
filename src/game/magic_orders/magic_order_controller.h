// Uebersetzt aus scripts/magic_orders/magic_order_controller.gd
#pragma once

#include "engine/engine.h"
#include "game/cities/city_controller.h"

namespace ddd {

class CityKeywordAbort;
class CityMapData;
class CityMapRenderer;
class CityNPCMovementService;
class CityNPCRuntimeState;
class CityPlayerController;
class CityTurnProcessor;
class CityTurnResult;
class GameStateData;
class HeldStepPacer;
class IngameScreen;
class LocationDialogueRenderer;
class LocationDialogueStep;
class MagicOrderTileCatalog;
class NonCombatSpellConversation;
class NpcKeywordConversation;
class RoundTimerService;
class SpellLearningConversation;
class SpellLearningResult;

// Duenner Controller fuer die beiden Magierorden-Sonderbereiche (Tempel des
// Weissen Zirkels / Turm des Schwarzen Zirkels), siehe
// docs/magic_orders_and_spell_learning_analysis.md Abschnitt 15
// (Stufe-3-Architekturentscheidung).
//
// Bewusst KEIN zweiter CityController: die Magierorden brauchen (noch)
// keine Haendler-/Koenigs-/Trainer-/Heiler-/Gastwirt-Dialoge und kein
// Inventarmenue -- ein duenner, eigener Controller haelt diese Klasse
// uebersichtlich, waehrend er dieselbe generische Karten-/Spieler-/
// NPC-Architektur wiederverwendet wie CityController:
// CityMapData/CityMapLoader (Kartenformat 35x43 ist identisch, siehe
// Analyse Abschnitt 2 -- "city_id" im JSON ist bewusst mit der
// Magierorden-ID belegt, kein Stadtsystem-Bezug), CityMapRenderer
// (generalisiert um austauschbare Atlanten, siehe TileAtlasCatalog),
// CityPlayerController, CityNPCRuntimeState/CityNPCMovementService/
// CityTurnProcessor (alle Magierorden-NPCs sind original "static", die
// Bewegungslogik ist dadurch faktisch inaktiv, bleibt aber architektonisch
// konsistent zum Stadtsystem).
//
// Gespraeche laufen seit 2026-08-21 wie in den Staedten ueber
// NpcKeywordConversation und den LocationDialogueRenderer: JEDER NPC
// beantwortet den gemeinsamen Vierbuchstaben-Verteiler (Z. 400-449) --
// `NAME`/`BERU`/`GESU`/`WIED`, die Loreworte des Ordens und, bei einem
// Lehrer, sein Themenwort (Z. 405-412), das in den Zauberlernzweig
// fuehrt. Davor hing dieser Ort als einziger noch am alten Anzeigeweg
// (`show_message()` mit "\n"-verbundenen Fliesstextzeilen und
// `show_prompt("DEIN BEGEHR? ...")`), und der Zaubermeister GARTHIM
// antwortete mit dem Platzhalter "NICHT IMPLEMENTIERT.".
class MagicOrderController : public Node2D {
    DDD_CLASS(MagicOrderController, Node2D)
public:
    inline static const String WORLD_MAP_SCENE_PATH = "res://scenes/map/world_map.tscn"_s;
    // Z. 6000, hellrot. Beide Orden haben denselben Zweizeiler mit eigenem
    // zweitem Satz -- siehe _leave_message_lines(). Die technische ID des
    // Turms ist "black_tower" (data/magic_orders/black_tower.json), nicht
    // "black_circle" -- der Displayname bleibt "Turm des Schwarzen Zirkels".
    inline static const String BLACK_CIRCLE_LOCATION_ID = "black_tower"_s;
    // Die Mauerkachel, die der gelungene BANNBRECHER wegnimmt (Z. 3020 setzt
    // jede Kachel 0 des Bereichs auf die Gangkachel 11).
    static constexpr Int WALL_TILE_ID = 0;
    // `twnk`/`twnl` Z. 3026-3028 blenden die Mauer danach in vier Stufen aus:
    //
    //   3026 FORI=0TO500:NEXT:POKE51200,15:SYS4361:FORI=0TO500:NEXT:POKE51200,12:SYS4361
    //   3028 FORI=0TO500:NEXT:POKE51200,11:SYS4361:FORI=0TO500:NEXT:POKE51200,0:SYS4361:GOTO100
    //
    // Weiss -> hellgrau -> mittelgrau -> dunkelgrau -> schwarz, jede Stufe mit
    // einem Bildneuaufbau, und die Pause steht VOR der Farbe.
    //
    // **Und hier endet es -- anders als in der Schaedelfeste** (Abweichung
    // Nr. 257). `twnq` haengt eine Zeile 3030 `POKE51200,1` an und stellt den
    // Fels auf Weiss zurueck; `twnk` und `twnl` haben sie NICHT, ihr `GOTO100`
    // steht am Ende der Z. 3028. Die Mauerkachel bleibt also **schwarz**. Wer
    // die Schaedelfeste-Fassung uebertraegt, baut eine Rueckstellung ein, die
    // es hier nicht gibt.
    static const TypedArray<Int>& BANNBRECHER_FADE_COLOR_INDICES();
    // Ein Schritt ist `FORI=0TO500:NEXT` **plus** der Neuaufbau `SYS4361`
    // dahinter -- die Zeit von einer sichtbaren Farbe bis zur naechsten.
    //
    // Am 2026-09-05 in **beiden Ordenstreibern** gemessen, im laufenden
    // Programm und mit abgezogenem Overhead der Zaehlschleife (Nr. 257):
    //
    //            FORI=0TO500:NEXT   SYS4361   ein Schritt
    //   twnk           32,15          1,50      34,05 J = 0,5675 s
    //   twnl           32,20          1,50      34,10 J = 0,5683 s
    //
    // **0,15 % auseinander** -- und beide innerhalb 0,1 % des Werts, den die
    // Schaedelfeste seit Nr. 233 traegt (34,09 J). Der Wert ist damit fuer die
    // Orden gemessen und nicht aus einem anderen Treiber uebernommen; die
    // Projektregel dazu steht in Nr. 241.6.
    static constexpr double BANNBRECHER_FADE_STEP_SECONDS = 0.568;
    // Z. 3020-3022: so lange sucht die Schleife die Karte ab, bevor es blitzt.
    static constexpr double BANNBRECHER_LEAD_SECONDS_TEMPLE = 0.78;
    static constexpr double BANNBRECHER_LEAD_SECONDS_TOWER = 0.44;
    static const TypedArray<String>& LEAVE_MESSAGE_LINES_TEMPLE();
    static const TypedArray<String>& LEAVE_MESSAGE_LINES_TOWER();
    // Z. 122 -> 200 und Z. 190/191 -- die drei Antworten, die `twnk`/`twnl` mit
    // Schloss, Staedten, Feuerburg und Schaedelfeste teilen.
    //
    // KORRIGIERT 2026-08-20 (Abweichung Nr. 97): hier stand "sie kosten keinen
    // Zug". `GOTO100` IST der Zug -- Z. 100 endet auf `SYS5440`, und genau
    // daraus leitet `CityTurnProcessor.ACTION_NON_MOVING_KEY` seine Existenz
    // her. Alle drei ziehen jetzt einen.
    inline static const String WAIT_MESSAGE = "WARTEN..."_s;
    inline static const String UNKNOWN_KEY_TEXT = "WIE BITTE..?"_s;
    // Textbausteine des Original-Gespraechseinstiegs, Z. 240 -- wortgleich in
    // allen zehn Ortstreibern und in beiden Auflagen zeichengleich
    // (Abweichung Nr. 266):
    //
    //   240 PRINT"KOMMUNIZIERE";:SYS5681:PRINT"{9E} - RICHT.? {05}{C7}{9D}";:Z=0
    //   254 IFU$="@"THENPRINT"NORD{13}":J=-11:GOTO260
    //
    // Bis zum 2026-09-06 stand hier nur `_last_message = "RICHTUNG?"`.
    inline static const String TALK_COMMAND_TEXT = "KOMMUNIZIERE"_s;
    inline static const String TALK_DIRECTION_PROMPT = " - RICHT.? "_s;
    // Z. 254-257: die ABGEKUERZTEN Namen, anders als bei der Bewegung.
    static const Dictionary& TALK_DIRECTION_NAMES();
    static const TypedArray<String>& OUTSIDE_ONLY_LINES();
    // Z. 129-131: die Aktion wird erst benannt, dann abgelehnt.
    static const Dictionary& OUTSIDE_ONLY_ACTION_TEXTS();
    struct InputMode {
        static constexpr Int MOVEMENT = 0;
        static constexpr Int AWAITING_TALK_DIRECTION = 1;
        static constexpr Int EXIT_CONFIRMATION = 2;
        // Der gemeinsame Schluesselwortverteiler (Z. 400-449) samt seiner
        // Unterzustaende -- der Zauberlernzweig laeuft darin.
        static constexpr Int NPC_KEYWORD_CONVERSATION = 3;
        static constexpr Int NON_COMBAT_MAGIC = 4;
        // `GOSUB960`: Seitenumbruch, wartet auf eine beliebige Taste.
        static constexpr Int AWAITING_PAGE_KEY = 5;
        static const Dictionary& dictionary();
    };
    // Leerlauf der Hauptschleife (`twnk`/`twnl` Z. 110 `Z=Z+1:IFZ>299GOTO200`)
    // -- dieselbe Zeile, dieselbe Schwelle und dasselbe Sprungziel wie in den
    // Staedten und der Druidenhuette. Im Port fehlte sie hier ganz: der
    // Magierorden war der einzige begehbare Ort ohne Zeitablauf (Nr. 97).
    //
    // **Die Dauer ist NICHT fuer `twnk`/`twnl` gemessen**, sondern von `twnb`
    // uebernommen (dort live am BASIC-Zaehler bestimmt, siehe
    // docs/original_idle_timer_and_conversation_extras.md Abschnitt 2). Das
    // widerspricht der Hausregel "jede Schleife traegt ihren eigenen gemessenen
    // Wert" (RoundTimerService-Klassendoku) und steht deshalb hier ausdruecklich
    // als offener Punkt. Der Grund, warum die Uebernahme hier vertretbar ist:
    // das Sprungziel `110` ist in beiden Treibern die **dritte Zeile hinter dem
    // Programmanfang** -- genau die Lage, aus der das gemessene Positionsgesetz
    // rund 1,0 Jiffies je Durchlauf erwarten laesst, und genau die, die `twnb`
    // und die 3D-Dungeons (0,985) unabhaengig voneinander gemessen haben.
    static constexpr double IDLE_WAIT_SECONDS = CityController::IDLE_WAIT_SECONDS;
    inline static const String WAIT_ORIGIN_IDLE_TIMER = "idle_timer"_s;
    inline static const String WAIT_ORIGIN_MANUAL = "manual_wait"_s;
    inline static const String WAIT_ORIGIN_RESUMED_FROM_MODAL = "resumed_from_modal"_s;
    inline static const String WAIT_PAUSE_MODAL = "modal_open"_s;
    // Die Richtungsnamen der Bewegungszeilen (`twnk`/`twnl` Z. 210/220/230/234):
    //
    //     210 PRINT"NORDEN{13}":...
    //
    // Der Name steht VOR der Kollisionspruefung -- er erscheint also auch dann,
    // wenn der Schritt gleich an Z. 214 scheitert. Ergaenzt 2026-08-22, siehe
    // Abweichung Nr. 165; dieselbe Tabelle wie in CityController.
    static const Dictionary& MOVEMENT_DIRECTION_NAMES();

    String location_id = "white_circle"_s;
    // Wie in SkullKeepController: die Suite setzt sie auf 0, damit hinter
    // keinem Zauber eine Coroutine offen bleibt, die das naechste
    // Skript-Neuladen abbricht.
    double bannbrecher_fade_step_seconds = BANNBRECHER_FADE_STEP_SECONDS;
    Ref<IngameScreen> _ingame_screen;
    Ref<TileMapLayer> _tile_layer;
    Ref<TileMapLayer> _actor_layer;
    Ref<CityMapData> _map_data;
    Ref<MagicOrderTileCatalog> _catalog;
    Ref<CityMapRenderer> _renderer;
    Ref<CityPlayerController> _player;
    TypedArray<Ref<CityNPCRuntimeState>> _npc_states;
    Ref<CityNPCMovementService> _movement_service;
    Ref<CityTurnProcessor> _turn_processor;
    Ref<CityTurnResult> _last_turn_result;
    Int _input_mode = InputMode::MOVEMENT;
    String _last_error;
    String _last_message;
    Dictionary _last_interacted_npc;
    String _active_interaction_npc_id;
    Ref<NpcKeywordConversation> _npc_keyword_conversation;
    Ref<NonCombatSpellConversation> _non_combat_spell_conversation;
    Ref<LocationDialogueRenderer> _step_renderer;
    TypedArray<Ref<LocationDialogueStep>> _pending_steps;
    Int _step_conversation_mode = InputMode::NPC_KEYWORD_CONVERSATION;
    // Z. 400 `IFRND(TI)<.05THEN...GOTO880`: der Fuenf-Prozent-Abbruch des
    // gemeinsamen Rahmens, wortgleich mit den Staedten.
    Ref<CityKeywordAbort> _keyword_abort;
    bool _is_transitioning = false;
    // Die Taste, die waehrend einer Bildfolge kam. Sie gilt danach (Nr. 511).
    Ref<InputEventKey> _held_key;
    Ref<GameStateData> _editor_preview_state;
    Ref<RoundTimerService> _round_timer;
    // Gehaltene Richtungstaste laeuft im Tempo des Originals weiter (Nr. 536).
    Ref<HeldStepPacer> _held_step;

    MagicOrderController();
    void _ready() override;
    Ref<CityMapData> get_map_data();
    Ref<CityPlayerController> get_player();
    Int get_input_mode();
    String get_last_error();
    Dictionary get_last_interacted_npc();
    Ref<NpcKeywordConversation> get_npc_keyword_conversation();
    Ref<CityKeywordAbort> get_keyword_abort();
    Ref<SpellLearningConversation> get_spell_conversation();
    TypedArray<Ref<CityNPCRuntimeState>> get_npc_runtime_states();
    Ref<CityTurnResult> get_last_turn_result();
    Ref<IngameScreen> get_ingame_screen();
    Ref<RoundTimerService> get_round_timer();
    void _process(double delta) override;
    void _advance_round_timer(double delta);
    void _perform_wait(String origin);
    void _unhandled_input(Ref<InputEvent> event) override;
    void _load_and_render();
    void _initialize_npc_runtime_states();
    Vector2i _resolve_start_position();
    void _draw() override;
    void _play_step_sound();
    void _handle_movement_input(Ref<InputEvent> event);
    void _process_turn(String action_type);
    void _start_exit_confirmation();
    void _handle_exit_confirmation(Ref<InputEvent> event);
    void _abort_talk_direction();
    void _start_awaiting_talk_direction();
    void _handle_talk_direction_input(Ref<InputEvent> event);
    void _begin_npc_keyword_conversation(Dictionary npc);
    void _handle_npc_keyword_conversation_input(Ref<InputEvent> event);
    void _handle_page_key_input(Ref<InputEvent> event);
    void _redraw_npc_keyword_input(String extra_letter = ""_s);
    void _render_npc_keyword_steps(TypedArray<Ref<LocationDialogueStep>> steps);
    void _render_steps(TypedArray<Ref<LocationDialogueStep>> steps, Int conversation_mode);
    void _after_npc_keyword_conversation_step();
    void _emit_character_updated_if_new_success(Ref<SpellLearningResult> previous_result);
    void _set_active_interaction(String npc_id, bool active);
    void _clear_active_interaction();
    String _letter_from_key_event(Ref<InputEventKey> key_event);
    Vector2i _direction_from_input(Ref<InputEvent> event);
    bool _is_wait_input(Ref<InputEvent> event);
    Int _keycode_of(Ref<InputEvent> event);
    void _show_lines(TypedArray<String> lines);
    void _show_lines_at_cursor(TypedArray<String> lines);
    bool _is_talk_input(Ref<InputEvent> event);
    bool _is_spell_input(Ref<InputEvent> event);
    Task<void> _handle_non_combat_spell_input(Ref<InputEvent> event);
    Task<bool> _hold_for_concentration(TypedArray<String> messages);
    void _start_bannbrecher_conversation();
    Ref<TileData> _wall_tile_data();
    Task<bool> _play_bannbrecher_wall_fade(String sound_event_id = ""_s);
    bool _is_debug_toggle_input(Ref<InputEvent> event);
    void _toggle_debug_overlay();
    void _update_game_state_local_position();
    void _leave_to_overworld();
    Array _leave_message_lines();
    void _bind_status_panel(Ref<GameStateData> game_state);
    void _update_status(bool movement_line_written = false);
    void _update_debug_text();
    String _format_spell_learning_result_debug();
    Ref<GameStateData> _get_game_state();
    void _consume_input();
    void _show_error(String message);
};

}  // namespace ddd
