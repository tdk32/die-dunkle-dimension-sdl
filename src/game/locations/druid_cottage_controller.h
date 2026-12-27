// Uebersetzt aus scripts/locations/druid_cottage_controller.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CerfaxConversation;
class CerfaxDialogueData;
class GameStateData;
class HeldStepPacer;
class IngameScreen;
class LocationDialogueRenderer;
class LocationDialogueStep;
class LocationMapData;
class LocationNPCMovementService;
class LocationPlayer;
class RoundTimerService;

// Originalgetreue Innenkarte der Druidenhuette (Area 1) mit Rasterbewegung
// und Cerfax als ansprechbarem, unbeweglichem NPC (Original-Taste K,
// docs/location_entry_analysis.md Abschnitt 3/9.8/9.9). Die beiden Katzen
// wandern zufaellig (siehe LocationNPCMovementService). Nutzt IngameScreen
// als zentrale Layoutkomponente (siehe docs/ingame_screen_implementation.md);
// kennt selbst keine konkreten Pixelpositionen.
class DruidCottageController : public Node2D {
    DDD_CLASS(DruidCottageController, Node2D)
public:
    inline static const String MAP_PATH = "res://data/locations/druid_cottage_map.json"_s;
    inline static const String DIALOGUE_PATH = "res://data/locations/cerfax_dialogue.json"_s;
    inline static const String WORLD_MAP_SCENE_PATH = "res://scenes/map/world_map.tscn"_s;
    static constexpr Int TILE_SIZE = 16;
    static constexpr Vector2i SCREEN_ORIGIN = Vector2i(8, 8);
    // Der Heilungsblitz (`twnb` Z. 510-516, `K=5-K`): Schwarz und Gruen im
    // Wechsel -- dieselbe Klangzeile wie beim Heiler der Staedte mit `Z=5`.
    static const Dictionary& HEAL_FLASH_VARIABLES();
    // Inventarmenue (Auftrag "Inventar- und Ausruestungssystem", siehe
    // docs/inventory_system_analysis.md Abschnitt 10.2: Original-Beleg fuer
    // Innenraeume ungeklaert, hier bewusst als originalnahe Erweiterung mit
    // angeboten -- dieselbe Taste `I` wie in der Aussenwelt). Bewusst `load()`
    // statt `preload()`, siehe world_map_view.gd fuer die Begruendung.

    // Original-Richtungsnamen. Die Bewegung nennt die lange Form (ddd.twnb.prg
    // Z. 210-234), die Ansprache-Richtung dagegen die kurze (Z. 254-257).
    static const Dictionary& MOVEMENT_DIRECTION_NAMES();
    static const Dictionary& TALK_DIRECTION_NAMES();
    // Textbausteine des Original-Gespraechs (ddd.twnb.prg Z. 240/900).
    inline static const String TALK_COMMAND_TEXT = "KOMMUNIZIERE"_s;
    inline static const String TALK_DIRECTION_PROMPT = " - RICHT.? "_s;
    // Wartezeile eines Seitenumbruchs (ddd.twnb.prg Z. 960:
    // `PRINTSPC(15)"{WHITE}{C7}{LEFT}"`) -- eine leere Zeile, deren blinkender
    // Cursor ganz rechts im 16 Zeichen breiten Textfenster steht.

    // Verlassen der Huette (ddd.twnb.prg Z. 600), hellrot wie "BLOCKIERT!".
    static const TypedArray<String>& LEAVE_MESSAGE_LINES();
    // Leerlauf (ddd.twnb.prg Z. 110/122/200): zaehlt das Original in der
    // Hauptschleife ~300 Durchlaeufe ohne Tastendruck, druckt es "WARTEN..." und
    // beginnt einen neuen Zyklus -- die Katzen ziehen also auch ohne Eingabe
    // weiter. Die Leertaste loest dieselbe Zeile sofort aus. Dauer live in VICE
    // am BASIC-Zaehler gemessen (siehe
    // docs/original_idle_timer_and_conversation_extras.md Abschnitt 2), nicht
    // geschaetzt.
    static constexpr double IDLE_WAIT_SECONDS = 5.0;
    inline static const String WAIT_MESSAGE = "WARTEN..."_s;
    // Die Richtungsabfrage nach "K" hat einen eigenen, laengeren Zaehler
    // (Z. 250: `Z>499`) und antwortet bei Ablauf mit "NEIN" (Z. 258).
    // KORRIGIERT 2026-08-12: hier stand eine aus 500/300 hochgerechnete
    // Zeitschranke fuer die Richtungsabfrage nach `K`. Die gibt es im Original
    // nicht -- Z. 252 springt auf sich selbst und laesst `Z` stehen, die Abfrage
    // wartet unbegrenzt (Belege in _advance_round_timer()). Der Text bleibt: er
    // ist die Antwort auf eine FALSCHE Taste (Z. 258), nicht auf einen Ablauf.
    inline static const String TALK_DIRECTION_TIMEOUT_TEXT = "NEIN"_s;
    inline static const String WAIT_ORIGIN_MANUAL = "manual_wait"_s;
    inline static const String WAIT_ORIGIN_IDLE_TIMER = "idle_timer"_s;
    inline static const String WAIT_ORIGIN_ACTION = "action"_s;
    inline static const String WAIT_ORIGIN_RESUMED_FROM_MODAL = "resumed_from_modal"_s;
    inline static const String WAIT_PAUSE_MODAL = "modal"_s;
    // `ddd.twnb.prg` Z. 190 -- die Antwort auf jede Taste, die die Huette nicht
    // kennt. Ohne Farbcode also weiss.
    inline static const String UNKNOWN_KEY_TEXT = "WIE BITTE..?"_s;
    // INVENTORY_OVERVIEW wird seit 2026-08-12 nie mehr betreten (siehe
    // _reject_inventory_overview()). Der Wert bleibt stehen -- ein geloeschter
    // Wert in der Mitte verschiebt alle folgenden.
    // KEIN INVENTORY-Modus: das interaktive Ausruestungsmenue war ueber `W`
    // und `R` erreichbar, und beide Tasten kennt dieser Treiber nicht
    // (siehe _answer_unknown_key(), Bereinigung 2026-08-16).
    struct InputMode {
        static constexpr Int MOVEMENT = 0;
        static constexpr Int AWAITING_TALK_DIRECTION = 1;
        static constexpr Int CONVERSATION = 2;
        static constexpr Int AWAITING_PAGE_KEY = 3;
        static constexpr Int INVENTORY_OVERVIEW = 4;
        static constexpr Int AWAITING_DELAY = 5;
        static const Dictionary& dictionary();
    };

    Ref<IngameScreen> _ingame_screen;
    Ref<TileMapLayer> _tile_layer;
    Ref<TileMapLayer> _actor_layer;
    Ref<LocationMapData> _map_data;
    Ref<LocationPlayer> _player;
    Ref<CerfaxDialogueData> _dialogue_data;
    Ref<CerfaxConversation> _conversation;
    Ref<GameStateData> _editor_preview_state;
    bool _is_transitioning = false;
    String _last_error;
    Int _input_mode = InputMode::MOVEMENT;
    // Noch nicht dargestellte Ausgabeschritte des laufenden Gespraechs (siehe
    // LocationDialogueStep). Das Original gibt seinen Text nicht in einem Rutsch
    // aus, sondern haelt an Wartepunkten und Eingabeaufforderungen an -- deshalb
    // bleibt der Rest hier liegen, bis der Spieler weiterdrueckt.
    TypedArray<Ref<LocationDialogueStep>> _pending_steps;
    // Schritt -> Farbe und Schritt -> Wartezustand stehen gemeinsam in
    // LocationDialogueRenderer; die beiden Bildschirmeffekte und der
    // Katzen-Zyklus haengen als Callables daran.
    Ref<LocationDialogueRenderer> _step_renderer;
    // Zufallsbewegung der Katzen (Original ddd.twnb.prg Z. 300-390).
    Ref<LocationNPCMovementService> _npc_movement;
    // Auswahl des Katzenlauts (Original ddd.twnb.prg Z. 290: `J=INT(4*RND(1))`).
    Ref<RandomNumberGenerator> _cat_rng;
    // Leerlaufzaehler der Hauptschleife (siehe IDLE_WAIT_SECONDS).
    Ref<RoundTimerService> _round_timer;
    // Gehaltene Richtungstaste laeuft im Tempo des Originals weiter (Nr. 536).
    Ref<HeldStepPacer> _held_step;

    DruidCottageController();
    void _ready() override;
    void _process(double delta) override;
    void _advance_round_timer(double delta);
    void _perform_wait(String origin);
    void _abort_talk_direction();
    Ref<LocationPlayer> get_player();
    Ref<LocationMapData> get_map_data();
    String get_last_error();
    bool is_transitioning_to_overworld();
    Int get_input_mode();
    Ref<CerfaxConversation> get_conversation();
    Ref<CerfaxDialogueData> get_dialogue_data();
    Ref<LocationNPCMovementService> get_npc_movement_service();
    Ref<RandomNumberGenerator> get_cat_rng();
    Ref<RoundTimerService> get_round_timer();
    Ref<TileMapLayer> get_tile_layer();
    Ref<TileMapLayer> get_actor_layer();
    Ref<IngameScreen> get_ingame_screen();
    void _unhandled_input(Ref<InputEvent> event) override;
    bool _is_debug_toggle_input(Ref<InputEvent> event);
    void _toggle_debug_overlay();
    void _play_step_sound();
    void _handle_movement_input(Ref<InputEvent> event);
    void _consume_input();
    void _start_awaiting_talk_direction();
    void _handle_talk_direction_input(Ref<InputEvent> event);
    void _begin_conversation();
    void _handle_conversation_input(Ref<InputEvent> event);
    void _handle_page_key_input(Ref<InputEvent> event);
    void _redraw_keyword_input(String extra_letter = ""_s);
    Task<void> _render_pending_steps();
    void _play_dialogue_effect(String effect_id);
    String _letter_from_key_event(Ref<InputEventKey> key_event);
    void _on_heal_triggered();
    void _load_and_render();
    void _bind_status_panel(Ref<GameStateData> game_state);
    Vector2i _resolve_start_position();
    bool _draw_terrain();
    void _draw_actors();
    void _answer_unknown_key();
    bool _is_wait_input(Ref<InputEvent> event);
    bool _is_talk_input(Ref<InputEvent> event);
    Vector2i _direction_from_input(Ref<InputEvent> event);
    void _update_game_state_local_position();
    void _leave_to_overworld();
    Ref<GameStateData> _get_game_state();
    void _show_idle_cursor();
    void _process_npc_turn();
    void _process_conversation_npc_cycle();
    void _update_debug_text();
    void _show_error(String message);
};

}  // namespace ddd
