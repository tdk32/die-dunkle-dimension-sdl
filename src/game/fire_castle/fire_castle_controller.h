// Uebersetzt aus scripts/fire_castle/fire_castle_controller.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CityMapData;
class CityMapRenderer;
class CityNPCMovementService;
class CityNPCRuntimeState;
class CityPlayerController;
class CityTurnProcessor;
class CityTurnResult;
class FireCastleConversation;
class FireCastleDialogueData;
class FireCastleTileCatalog;
class GameStateData;
class HeldStepPacer;
class IngameScreen;
class LavaHazardResult;
class LavaHazardService;
class LocationDialogueRenderer;
class LocationDialogueStep;
class RoundTimerService;
class TypedAheadKeys;

// Burg Fulgar (Area 14, `ddd.twno.prg`/`ddd.mapo.prg`) -- siehe
// docs/fire_castle_analysis.md.
//
// Bewusst ein eigener, duenner Controller statt eines zweiten
// CityController: die Burg hat kein einziges Dienstleistungssystem (kein
// Haendler/Heiler/Trainer/Gastwirt/Zauberlehrer, Analyse Abschnitt 8) und
// beantwortet `W`/`R`/`I` mit "MACH DAS DRAUSSEN!" (Z. 129-131/191).
// Wiederverwendet werden dagegen die generischen Kartenbausteine, weil das
// Kartenformat mit Staedten und Magierorden identisch ist (35x43, `$1800`):
// CityMapData/CityMapLoader, CityMapRenderer (mit eigenem Atlas, siehe
// FireCastleTileCatalog), CityPlayerController, CityNPCRuntimeState/
// CityNPCMovementService/CityTurnProcessor -- dasselbe Vorgehen wie beim
// Magierorden (Skill-Abschnitt 5.1).
//
// Textausgabe laeuft ueber das Zeilenprotokoll von IngameScreen
// (append_movement_result/append_message_line/push_blank_line/
// show_idle_cursor) wie in der Druidenhuette, nicht ueber das aeltere
// show_message() der Staedte -- das ist die originalgetreue Darstellung des
// 16 Zeichen breiten Textfensters.
class FireCastleController : public Node2D {
    DDD_CLASS(FireCastleController, Node2D)
public:
    inline static const String LOCATION_ID = "fire_castle"_s;
    inline static const String MAP_PATH = "res://data/locations/fire_castle.json"_s;
    inline static const String WORLD_MAP_SCENE_PATH = "res://scenes/map/world_map.tscn"_s;
    // Original-Richtungsnamen: die Bewegung nennt die lange Form (Z. 210-236),
    // die Ansprache-Richtung die kurze (Z. 254-257) -- wie in Stadt und
    // Druidenhuette.
    static const Dictionary& MOVEMENT_DIRECTION_NAMES();
    static const Dictionary& TALK_DIRECTION_NAMES();
    // Z. 240.
    inline static const String TALK_COMMAND_TEXT = "KOMMUNIZIERE"_s;
    inline static const String TALK_DIRECTION_PROMPT = " - RICHT.? "_s;
    // Z. 258: bleibt die Richtungsangabe aus, antwortet das Original "NEIN".
    inline static const String TALK_DIRECTION_TIMEOUT_TEXT = "NEIN"_s;
    // Z. 279.
    inline static const String NO_ANSWER_TEXT = "KEINE ANTWORT!"_s;
    // Z. 190 -- unbekannte Taste, ohne Farbcode also weiss.
    inline static const String UNKNOWN_KEY_TEXT = "WIE BITTE..?"_s;
    // Z. 129-131 nennen zuerst die gewaehlte Aktion, Z. 191 lehnt sie ab.
    static const Dictionary& OUTSIDE_ONLY_ACTION_TEXTS();
    static const TypedArray<String>& OUTSIDE_ONLY_LINES();
    // Z. 200.
    inline static const String WAIT_MESSAGE = "WARTEN..."_s;
    // Z. 6000, hellrot wie "BLOCKIERT!".
    static const TypedArray<String>& LEAVE_MESSAGE_LINES();
    // Feuerring ($C0C4 = 49348, Z. 102/2222) -- ohne ihn verbrennt Lava den
    // Spieler. Vergeben wird er von Fulgar als Belohnung (Schritt 4).
    static const String& FIRE_RING_FLAG();
    // Feuerechse (Z. 2500: `POKE49157,5`). Der Transportmodus des Projekts
    // kennt dafuer bereits TravelMode.FLIGHT; `$C009` (Z. 2/2290, "Echse ist
    // fort") entspricht der bestehenden Flagge.
    inline static const String FLIGHT_MOUNT_FLAG = "flight_mount_available"_s;
    // Z. 210: `IFJ=18GOTO2500` -- nur der Schritt nach NORDEN auf die Kachel
    // der weissen Feuerechse sitzt auf; es gibt weder Gespraech noch Nachfrage.
    static constexpr Int FIRE_LIZARD_TILE_VALUE = 18;
    static constexpr Vector2i FIRE_LIZARD_MOUNT_DIRECTION = Vector2i::UP;
    // Z. 2502-2504, gelb.
    static const TypedArray<String>& FIRE_LIZARD_MOUNT_LINES();
    // Z. 2504-2506: `FORI=0TO8 … IFI/4=INT(I/4)THEN…` -- der Klang faellt auf
    // jeden VIERTEN Durchlauf, also bei I=0, 4 und 8. Dreimal, nicht neunmal
    // und nicht einmal.
    inline static const String SOUND_MOUNT_LIZARD = "fire_castle_mount_lizard"_s;
    static constexpr Int MOUNT_LIZARD_SOUND_EVERY = 4;
    // Z. 2504-2520 `FORI=0TO8 … Y=Y+1 … POKE892,18:SYS4361`: neun Bilder, die
    // Echse fliegt in der Bildmitte nach Sueden aus der Burg (Abweichung Nr. 381,
    // am laufenden `twno` gemessen: 18 Jiffies je Feld).
    static constexpr Int LIZARD_FLIGHT_FRAMES = 9;
    static constexpr double LIZARD_FLIGHT_STEP_SECONDS = 18.0 / 60.0;
    // Z. 6210: der Lavaschaden. NICHT die Weltkartenlava (twna Z. 285) -- hier
    // toetet sie nicht, Z. 6300 ff. faengt den Tod ab.
    inline static const String SOUND_LAVA_BURNS = "fire_castle_lava_burns"_s;
    // Z. 6314/6316: die Rettung durch den Feuerdaemon, mit Farbwechsel aus dem
    // Effekt heraus (`POKE53281,K` steht auf derselben Zeile wie die
    // SID-Zugriffe).
    inline static const String SOUND_DEMON_REVIVES = "fire_castle_demon_revives_player"_s;
    // Leerlauf: Z. 110 zaehlt `Z>299` in der Bewegungsschleife, Z. 250 `Z>499`
    // in der Richtungsabfrage -- wortgleich zur Druidenhuette, deren Dauer live
    // in VICE am BASIC-Zaehler gemessen wurde (siehe
    // docs/original_idle_timer_and_conversation_extras.md Abschnitt 2).
    static constexpr double IDLE_WAIT_SECONDS = 5.0;
    // KORRIGIERT 2026-08-12: hier stand eine aus 500/300 hochgerechnete
    // Zeitschranke fuer die Richtungsabfrage nach `K`. Die gibt es im Original
    // nicht -- Z. 252 springt auf sich selbst und laesst `Z` stehen, die Abfrage
    // wartet unbegrenzt (Belege in _advance_round_timer()). Der Text bleibt: er
    // ist die Antwort auf eine FALSCHE Taste (Z. 258), nicht auf einen Ablauf.

    inline static const String WAIT_ORIGIN_MANUAL = "manual_wait"_s;
    inline static const String WAIT_ORIGIN_IDLE_TIMER = "idle_timer"_s;
    inline static const String WAIT_ORIGIN_ACTION = "action"_s;
    inline static const String WAIT_ORIGIN_RESUMED_FROM_MODAL = "resumed_from_modal"_s;
    inline static const String WAIT_PAUSE_MODAL = "modal"_s;
    // Rollenwert `H` aus Z. 260-262. Die beiden Feuerteufel teilen sich Kachel
    // 16 und werden im Original ueber die SPIELERposition getrennt
    // (`IFX>19THENH=3`); in der Kartendatei ist diese Zuordnung bereits fest
    // aufgeloest (siehe tools/extract_fire_castle_map.py), hier steht sie nur
    // noch fuer die Anrede zur Verfuegung.
    inline static const String ROLE_GUARD = "guard"_s;
    inline static const String ROLE_CASTELLAN = "castellan"_s;
    inline static const String ROLE_STABLE_HAND = "stable_hand"_s;
    inline static const String ROLE_FIRE_DEMON = "fire_demon"_s;
    // Z. 280-297: "DU SPRICHST" (cyan), dann die Anrede, dann "AN.".
    inline static const String TALK_INTRO_TEXT = "DU SPRICHST"_s;
    static const Dictionary& TALK_TARGET_LINES();
    inline static const String TALK_INTRO_SUFFIX = "AN."_s;
    // Z. 405 liest `PEEK(49359)`: solange Graf Kroloc lebt, erklaeren alle drei
    // Diener auf FEUE/FULG die lange Geschichte.
    inline static const String KROLOC_DEFEATED_FLAG = "original_49359_graf_kroloc_defeated"_s;
    // Z. 408 prueft `PEEK(7153)=18` -- die Zelle der weissen Feuerechse.
    static constexpr Vector2i FIRE_LIZARD_CELL = Vector2i(29, 28);
    struct InputMode {
        static constexpr Int MOVEMENT = 0;
        static constexpr Int AWAITING_TALK_DIRECTION = 1;
        static constexpr Int EXIT_CONFIRMATION = 2;
        static constexpr Int CONVERSATION = 3;
        static constexpr Int AWAITING_PAGE_KEY = 4;
        static constexpr Int LAVA_BURN = 5;
        static constexpr Int LAVA_DEATH = 6;
        static constexpr Int LIZARD_FLIGHT = 7;
        static const Dictionary& dictionary();
    };
    // Nr. 538: vom Zischen bis zum zweiten Schrittklang 1,78 Mio. Takte, im
    // laufenden `twno` gemessen; so lange steht die Figur brennend auf dem Feld.
    static constexpr double LAVA_BURN_SECONDS = 1.8;
    // Toetet die Lava, folgt der Todesrahmen gleich auf die Klangschleife
    // (Z. 6220 `FORI=0TO60`).
    static constexpr double LAVA_BURN_LOOP_SECONDS = 1.01;
    // Z. 6200 `POKE892,22`: das Brandzeichen an der Stelle der Figur.
    static constexpr Int BURNING_PLAYER_TILE = 22;
    // **Der Lavatod laeuft in der Zeit des Originals** (Abweichung Nr. 339, im
    // laufenden `twno` gemessen, Programmmodus, zwei Laeufe gleich):
    //
    //   6304 FORI=0TO3E3:NEXT                         192 J
    //   6304 FORI=0TO150:POKE832+121*RND(TI),20:SYS4361:NEXT   386 J (151 Zellen)
    //   6306 FORI=0TO3E3:NEXT                         192 J
    //   6310 FORI=1TO3E3:NEXT                         192 J
    //   6314/6316 Blitz und Klang des Feuerdaemons     64 J
    //
    // Bis dahin stand alles im selben Augenblick da.
    static constexpr double LAVA_DEATH_PAUSE_SECONDS = 192.0 / 60.0;
    static constexpr Int LAVA_SPREAD_CELLS = 151;
    static constexpr double LAVA_SPREAD_STEP_SECONDS = 386.0 / 151.0 / 60.0;
    static constexpr double DEMON_FLASH_SECONDS = 64.0 / 60.0;
    // Z. 6304 `POKE832+121*RND(TI),20`: eine zufaellige Zelle des 11x11-
    // Kachelpuffers wird Kachel 20 -- das Feuer breitet sich aus.
    static constexpr Int LAVA_SPREAD_TILE = 20;
    // Z. 6300 `POKE892,10`: die Mitte des Puffers, also das Spielerfeld, wird
    // Lava -- die Figur verbrennt.
    static constexpr Int BURNED_PLAYER_TILE = 10;

    Ref<IngameScreen> _ingame_screen;
    Ref<TileMapLayer> _tile_layer;
    Ref<TileMapLayer> _actor_layer;
    Ref<CityMapData> _map_data;
    Ref<FireCastleTileCatalog> _catalog;
    Ref<CityMapRenderer> _renderer;
    Ref<CityPlayerController> _player;
    TypedArray<Ref<CityNPCRuntimeState>> _npc_states;
    Ref<CityNPCMovementService> _movement_service;
    Ref<CityTurnProcessor> _turn_processor;
    Ref<CityTurnResult> _last_turn_result;
    Ref<RoundTimerService> _round_timer;
    // Gehaltene Richtungstaste laeuft im Tempo des Originals weiter (Nr. 536).
    Ref<HeldStepPacer> _held_step;
    // Tasten, die waehrend des Brennens getippt werden (Nr. 537/538).
    Ref<TypedAheadKeys> _typed_keys;
    Ref<LavaHazardService> _lava_service;
    Ref<LavaHazardResult> _last_lava_result;
    // Entspricht `U$` im Original: die zuletzt gelesene Taste. Nur wenn das
    // eine Richtungstaste war, schiebt Lava den Spieler zurueck (Z. 6230-6236)
    // -- Leertaste/Buchstaben lassen ihn stehen.
    Vector2i _last_key_direction = Vector2i::ZERO;
    Ref<FireCastleDialogueData> _dialogue;
    Ref<FireCastleConversation> _conversation;
    // Noch nicht dargestellte Ausgabeschritte des laufenden Gespraechs. Das
    // Original gibt seinen Text nicht in einem Rutsch aus, sondern haelt an
    // Wartepunkten und Eingabeaufforderungen an -- deshalb bleibt der Rest hier
    // liegen, bis der Spieler weiterdrueckt.
    TypedArray<Ref<LocationDialogueStep>> _pending_steps;
    Ref<LocationDialogueRenderer> _step_renderer;
    Int _input_mode = InputMode::MOVEMENT;
    Dictionary _last_interacted_npc;
    bool _is_transitioning = false;
    // Nr. 339: der zeitgesteuerte Lavatod. Ein `Timer` als Kindknoten, die
    // Schritte als Liste aus Wartezeit und Aktion.
    Ref<Timer> _step_timer;
    TypedArray<Dictionary> _timed_steps;
    Ref<LavaHazardResult> _lava_result;
    Ref<RandomNumberGenerator> _lava_rng;
    String _last_error;
    Ref<GameStateData> _editor_preview_state;

    FireCastleController();
    void _ready() override;
    Ref<CityMapData> get_map_data();
    Ref<CityPlayerController> get_player();
    Int get_input_mode();
    String get_last_error();
    Dictionary get_last_interacted_npc();
    TypedArray<Ref<CityNPCRuntimeState>> get_npc_runtime_states();
    Ref<CityTurnResult> get_last_turn_result();
    Ref<RoundTimerService> get_round_timer();
    Ref<LavaHazardResult> get_last_lava_result();
    Ref<FireCastleDialogueData> get_dialogue_data();
    Ref<FireCastleConversation> get_conversation();
    Ref<IngameScreen> get_ingame_screen();
    bool is_transitioning_to_overworld();
    void _process(double delta) override;
    void _advance_round_timer(double delta);
    void _load_and_render();
    void _initialize_npc_runtime_states();
    Vector2i _resolve_start_position();
    void _draw() override;
    void _unhandled_input(Ref<InputEvent> event) override;
    void _handle_movement_mode_input(Ref<InputEvent> event);
    bool _is_blocked_by_map_edge(Vector2i direction);
    void _reject_outside_only_action(String action_text);
    void _handle_movement_input(Ref<InputEvent> event);
    void _run_main_loop_round(String action_type);
    void _finish_main_loop_round();
    bool _apply_lava_cycles();
    void _begin_lava_burn(Ref<LavaHazardResult> result);
    void _end_lava_round();
    void _replay_typed_keys();
    bool _is_burning();
    Int _first_death_line(Ref<LavaHazardResult> result);
    bool _push_back_from_lava(Ref<LavaHazardResult> result);
    void _begin_lava_death();
    void _queue_lava_stage(Int stage);
    void _queue_timed_step(double wait_seconds, Callable action);
    void _run_next_timed_step();
    void _start_step_timer(double seconds);
    void finish_timed_steps_for_test();
    void skip_timed_wait_for_test();
    Int get_pending_timed_steps();
    void _mark_player_cell(Int tile);
    void _spread_fire();
    void _redraw_without_player();
    void _show_lava_line_entries(Array entries);
    Color _color_for_lava_role(String role);
    bool _has_fire_ring();
    void _mount_fire_lizard(Vector2i lizard_position);
    void _show_lizard_flight_frame(Int frame, Vector2i position);
    void _clear_fire_lizard_tile(Vector2i lizard_position);
    void _remove_fire_lizard_if_already_taken();
    void _show_idle_cursor();
    void _perform_wait(String origin);
    void _process_turn(String action_type);
    void _start_awaiting_talk_direction();
    void _abort_talk_direction();
    void _handle_talk_direction_input(Ref<InputEvent> event);
    void _show_talk_intro(String role);
    void _begin_conversation(String role);
    Dictionary _dialogue_conditions();
    void _on_character_state_changed();
    void _handle_conversation_input(Ref<InputEvent> event);
    void _handle_page_key_input(Ref<InputEvent> event);
    void _process_conversation_npc_turn();
    void _redraw_keyword_input(String extra_letter = ""_s);
    void _render_pending_steps();
    String _letter_from_key_event(Ref<InputEventKey> key_event);
    void _start_exit_confirmation();
    void _handle_exit_confirmation(Ref<InputEvent> event);
    void _leave_to_overworld();
    void _update_game_state_local_position();
    void _bind_status_panel(Ref<GameStateData> game_state);
    Vector2i _direction_from_input(Ref<InputEvent> event);
    bool _is_debug_toggle_input(Ref<InputEvent> event);
    void _toggle_debug_overlay();
    void _consume_input();
    Ref<GameStateData> _get_game_state();
    void _update_debug_text();
    String _format_conversation_debug();
    String _format_lava_debug();
    void _show_error(String message);
};

}  // namespace ddd
