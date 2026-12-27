#include "game/magic_orders/magic_order_controller.h"

#include "game/audio/original_audio_controller.h"
#include "game/boot/boot_debug_formatter.h"
#include "game/character/character_data.h"
#include "game/cities/city_keyword_abort.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/cities/city_map_renderer.h"
#include "game/cities/city_npc_movement_service.h"
#include "game/cities/city_npc_runtime_state.h"
#include "game/cities/city_player_controller.h"
#include "game/cities/city_turn_processor.h"
#include "game/core/game_state.h"
#include "game/core/held_step_pacer.h"
#include "game/core/keyboard_layout.h"
#include "game/dialogue/location_dialogue_renderer.h"
#include "game/locations/location_farewell_pause.h"
#include "game/locations/tile_atlas_catalog.h"
#include "game/magic/bannbrecher_animation.h"
#include "game/magic/concentration_pause.h"
#include "game/magic/non_combat_spell_controller.h"
#include "game/magic/non_combat_spell_conversation.h"
#include "game/magic/non_combat_spell_conversation_state.h"
#include "game/magic/spell_cast_quote.h"
#include "game/magic/spell_cast_result.h"
#include "game/magic/spell_learning_conversation.h"
#include "game/magic/spell_learning_quote.h"
#include "game/magic/spell_learning_result.h"
#include "game/magic_orders/magic_order_catalog.h"
#include "game/magic_orders/magic_order_tile_catalog.h"
#include "game/magic_orders/spell_teacher_catalog.h"
#include "game/map/map_tileset_builder.h"
#include "game/quests/npc_keyword_conversation.h"
#include "game/quests/npc_keyword_conversation_state.h"
#include "game/turns/round_timer_result.h"
#include "game/turns/round_timer_service.h"
#include "game/turns/round_timer_state.h"
#include "game/ui/ddd_player_status_panel.h"
#include "game/ui/held_key.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

const Dictionary& MagicOrderController::InputMode::dictionary() {
    static const Dictionary value = dict(
        {{"MOVEMENT"_s, MOVEMENT},
         {"AWAITING_TALK_DIRECTION"_s, AWAITING_TALK_DIRECTION},
         {"EXIT_CONFIRMATION"_s, EXIT_CONFIRMATION},
         {"NPC_KEYWORD_CONVERSATION"_s, NPC_KEYWORD_CONVERSATION},
         {"NON_COMBAT_MAGIC"_s, NON_COMBAT_MAGIC},
         {"AWAITING_PAGE_KEY"_s, AWAITING_PAGE_KEY}});
    return value;
}

MagicOrderController::MagicOrderController() {
    _catalog = make<MagicOrderTileCatalog>();
    _renderer = make<CityMapRenderer>();
    _player = make<CityPlayerController>();
    _movement_service = make<CityNPCMovementService>();
    _turn_processor = make<CityTurnProcessor>();
    _step_renderer = make<LocationDialogueRenderer>();
    _keyword_abort = make<CityKeywordAbort>();
    _round_timer = make<RoundTimerService>(IDLE_WAIT_SECONDS);
    _held_step = make<HeldStepPacer>();
}

const TypedArray<Int>& MagicOrderController::BANNBRECHER_FADE_COLOR_INDICES() {
    static const TypedArray<Int> value = BannbrecherAnimation::FADE_COLOR_INDICES();
    return value;
}

const TypedArray<String>& MagicOrderController::LEAVE_MESSAGE_LINES_TEMPLE() {
    static const TypedArray<String> value = array_of<String>({"DU VERLÄSST"_s, "DEN TEMPEL."_s});
    return value;
}

const TypedArray<String>& MagicOrderController::LEAVE_MESSAGE_LINES_TOWER() {
    static const TypedArray<String> value = array_of<String>({"DU VERLÄSST"_s, "DEN TURM."_s});
    return value;
}

const Dictionary& MagicOrderController::TALK_DIRECTION_NAMES() {
    static const Dictionary value =
        dict({{Vector2i::UP, "NORD"_s}, {Vector2i::DOWN, "SÜD"_s}, {Vector2i::LEFT, "WEST"_s}, {Vector2i::RIGHT, "OST"_s}});
    return value;
}

const TypedArray<String>& MagicOrderController::OUTSIDE_ONLY_LINES() {
    static const TypedArray<String> value = array_of<String>({"MACH DAS"_s, "DRAUSSEN!"_s});
    return value;
}

const Dictionary& MagicOrderController::OUTSIDE_ONLY_ACTION_TEXTS() {
    static const Dictionary value = dict({{KEY_W, "WAFFE"_s}, {KEY_R, "RÜSTUNG"_s}, {KEY_I, "INVENTUR"_s}});
    return value;
}

void MagicOrderController::_ready() {
    _ingame_screen = cast<IngameScreen>(get_node_or_null("IngameScreen"_s));
    if (_ingame_screen != nullptr) {
        Ref<Node2D> container = _ingame_screen->get_game_viewport_container();
        _tile_layer = cast<TileMapLayer>(container->get_node_or_null("TileLayer"_s));
        _actor_layer = cast<TileMapLayer>(container->get_node_or_null("ActorLayer"_s));
    }
    _load_and_render();
}

Ref<CityMapData> MagicOrderController::get_map_data() {
    return _map_data;
}

Ref<CityPlayerController> MagicOrderController::get_player() {
    return _player;
}

Int MagicOrderController::get_input_mode() {
    return _input_mode;
}

String MagicOrderController::get_last_error() {
    return _last_error;
}

Dictionary MagicOrderController::get_last_interacted_npc() {
    return _last_interacted_npc;
}

Ref<NpcKeywordConversation> MagicOrderController::get_npc_keyword_conversation() {
    return _npc_keyword_conversation;
}

// Z. 400: der Fuenf-Prozent-Abbruch. Oeffentlich, damit Tests ihn
// stilllegen koennen -- sonst waere jeder Gespraechstest ein Muenzwurf.
Ref<CityKeywordAbort> MagicOrderController::get_keyword_abort() {
    return _keyword_abort;
}

// Der Zauberlernzweig des gerade angesprochenen NPC, sofern er ein Lehrer
// ist -- sonst null.
Ref<SpellLearningConversation> MagicOrderController::get_spell_conversation() {
    if (_npc_keyword_conversation == nullptr) {
        return nullptr;
    }
    return _npc_keyword_conversation->spell_conversation;
}

TypedArray<Ref<CityNPCRuntimeState>> MagicOrderController::get_npc_runtime_states() {
    return _npc_states;
}

Ref<CityTurnResult> MagicOrderController::get_last_turn_result() {
    return _last_turn_result;
}

Ref<IngameScreen> MagicOrderController::get_ingame_screen() {
    return _ingame_screen;
}

Ref<RoundTimerService> MagicOrderController::get_round_timer() {
    return _round_timer;
}

// Wie bei CityController/DruidCottageController lebt hier nur der
// Editor-Hint-Schutz; die Logik steht in _advance_round_timer(), damit Tests
// sie ohne echten Engine-Frame aufrufen koennen.
void MagicOrderController::_process(double delta) {
    if (Engine::is_editor_hint()) {
        return;
    }
    _advance_round_timer(delta);
}

// Der Zaehler laeuft NUR in der Bewegungsschleife.
//
// Die Richtungsabfrage nach `K` zaehlt NICHT mit: Z. 252 (`GETU$:IFU$=""
// GOTO252`) springt auf sich selbst, `Z` wird dort genau einmal erhoeht und
// `Z>499` ist unerreichbar -- dieselbe Bauform wie in den Staedten (siehe
// CityController._advance_round_timer(), dort byteweise geprueft; `twnk`/
// `twnl` tragen die Zeile wortgleich).
void MagicOrderController::_advance_round_timer(double delta) {
    bool counting = !_is_transitioning && _input_mode == InputMode::MOVEMENT;
    if (!counting) {
        _round_timer->pause(WAIT_PAUSE_MODAL);
        return;
    }
    if (_round_timer->pause_reasons.has(WAIT_PAUSE_MODAL)) {
        _round_timer->resume(WAIT_PAUSE_MODAL);
        _round_timer->reset(WAIT_ORIGIN_RESUMED_FROM_MODAL);
        return;
    }
    _round_timer->duration_seconds = IDLE_WAIT_SECONDS;
    if (_round_timer->state == RoundTimerState::State::IDLE) {
        _round_timer->start();
        return;
    }
    Ref<RoundTimerResult> result = _round_timer->advance(delta);
    if (!result->auto_wait_requested) {
        return;
    }
    _round_timer->acknowledge_auto_wait();
    _perform_wait(WAIT_ORIGIN_IDLE_TIMER);
}

// Z. 122/200: Leertaste und Zeitablauf fuehren beide auf dieselbe Zeile --
// "WARTEN..." anzeigen, dann `GOTO100`, also ein regulaerer Zug.
void MagicOrderController::_perform_wait(String origin) {
    // Z. 200 `PRINT"WARTEN...{13}"` -- ohne eigenes `SYS5681`, also auf der
    // Cursorzeile (Nr. 280).
    _show_lines_at_cursor(array_of<String>({WAIT_MESSAGE}));
    _process_turn(CityTurnProcessor::ACTION_WAIT);
    _draw();
    _update_status();
    _round_timer->reset(origin);
}

void MagicOrderController::_unhandled_input(Ref<InputEvent> event) {
    if (_is_transitioning) {
        _held_key = HeldKey::newest(event, _held_key);
        return;
    }
    // Das Original liest mit `GETU$` (Z. 120) einen TASTATURPUFFER -- es
    // gibt dort nur den Druck. `_unhandled_input()` bekommt dagegen zu
    // jedem Druck ZWEI Ereignisse, und dazu Maus- und Fensterereignisse.
    //
    // Ohne diesen Waechter fiel jedes Loslassen durch alle Zweige und
    // landete in der Sammelantwort von Z. 190 ("WIE BITTE..?") -- die
    // einzelnen Pruefungen verwerfen es korrekt, der Verteiler tat es
    // nicht. Vom Auftraggeber live gemeldet (Abweichung Nr. 225), und der
    // Schaden war groesser als die Meldung: Z. 190 endet auf `GOTO100`,
    // dem Rundenkopf, also kostete JEDER Tastendruck zwei Zuege.
    //
    // `WorldMapView` hatte den Waechter von Anfang an. Suite:
    // `key_release_is_not_a_keypress`.
    if (_input_mode == InputMode::MOVEMENT) {
        event = _held_step->filter(event);
    }
    Ref<InputEventKey> pressed_key = cast<InputEventKey>(event);
    if (pressed_key == nullptr || !pressed_key->pressed || pressed_key->echo) {
        return;
    }
    if (_is_debug_toggle_input(event)) {
        _toggle_debug_overlay();
        _consume_input();
        return;
    }
    switch (_input_mode) {
        case InputMode::EXIT_CONFIRMATION: {
            _handle_exit_confirmation(event);
            _consume_input();
            break;
        }
        case InputMode::NPC_KEYWORD_CONVERSATION: {
            _handle_npc_keyword_conversation_input(event);
            _consume_input();
            break;
        }
        case InputMode::AWAITING_PAGE_KEY: {
            _handle_page_key_input(event);
            _consume_input();
            break;
        }
        case InputMode::NON_COMBAT_MAGIC: {
            _handle_non_combat_spell_input(event);
            _consume_input();
            break;
        }
        case InputMode::AWAITING_TALK_DIRECTION: {
            _handle_talk_direction_input(event);
            _consume_input();
            break;
        }
        case InputMode::MOVEMENT: {
            if (_is_spell_input(event)) {
                _start_bannbrecher_conversation();
                _consume_input();
                return;
            }
            if (_is_talk_input(event)) {
                _start_awaiting_talk_direction();
                _consume_input();
                return;
            }
            // Z. 122 -> 200: bewusstes Abwarten. Endet wie der Zeitablauf
            // auf `GOTO100` und zieht deshalb einen Zug.
            if (_is_wait_input(event)) {
                _perform_wait(WAIT_ORIGIN_MANUAL);
                _consume_input();
                return;
            }
            // Z. 129-131 -> 191: Waffe, Ruestung und Inventur sind hier
            // gesperrt -- wortgleich mit Schloss, Staedten, Feuerburg und
            // Schaedelfeste.
            if (OUTSIDE_ONLY_ACTION_TEXTS().has(_keycode_of(event))) {
                TypedArray<String> lines = array_of<String>({OUTSIDE_ONLY_ACTION_TEXTS()[_keycode_of(event)].to<String>()});
                for (String line : OUTSIDE_ONLY_LINES()) {
                    lines.append(line);
                }
                // Z. 129-131 nennen die Aktion auf der CURSORZEILE, erst
                // Z. 191 beginnt mit `SYS5681` (Nr. 280).
                _show_lines_at_cursor(lines);
                // Z. 191 endet auf `GOTO100`.
                _process_turn(CityTurnProcessor::ACTION_NON_MOVING_KEY);
                _round_timer->reset(WAIT_ORIGIN_MANUAL);
                _consume_input();
                return;
            }
            // Z. 190: die Sammelantwort auf jede uebrige Taste, ebenfalls
            // mit `GOTO100`.
            if (_direction_from_input(event) == Vector2i::ZERO) {
                // Z. 190 `PRINT"WIE BITTE..?{13}"` (Nr. 280).
                _show_lines_at_cursor(array_of<String>({UNKNOWN_KEY_TEXT}));
                _process_turn(CityTurnProcessor::ACTION_NON_MOVING_KEY);
                _round_timer->reset(WAIT_ORIGIN_MANUAL);
                _consume_input();
                return;
            }
            _handle_movement_input(event);
            break;
        }
    }
}

void MagicOrderController::_load_and_render() {
    if (_tile_layer == nullptr || _actor_layer == nullptr) {
        _show_error("MagicOrderController: TileLayer oder ActorLayer fehlt."_s);
        return;
    }
    if (!_catalog->load_default()) {
        _show_error(_catalog->last_error);
        return;
    }
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    _map_data = loader->load_path("%s/%s.json"_s % array({MagicOrderCatalog::LOCATION_ROOT, location_id}));
    _held_step->load_place(location_id);
    if (_map_data == nullptr) {
        _show_error(loader->last_error);
        return;
    }
    Ref<TileSet> tile_set = _renderer->build_tileset(
        _map_data->tile_size, MagicOrderTileCatalog::ATLAS_PATH, MagicOrderTileCatalog::TILE_COUNT,
        TileAtlasCatalog::ANIMATED_ROWS_PER_BLOCK, MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS());
    if (tile_set == nullptr) {
        _show_error(_renderer->last_error);
        return;
    }
    // Abweichung Nr. 256: Kachel 0 liegt weiss im Atlas, weil `twnk`/`twnl`
    // Z. 3026-3028 sie zur Laufzeit ausblenden. Ihre Grundfarbe ist hier
    // ebenfalls Weiss -- der Aufruf aendert am Bild also nichts und steht
    // trotzdem hier, damit die Regel nicht von diesem Zufall abhaengt.
    _catalog->apply_base_colors(tile_set, location_id, CityMapRenderer::SOURCE_ID);
    _tile_layer->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    _actor_layer->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    _tile_layer->tile_set = tile_set;
    _actor_layer->tile_set = tile_set;
    _tile_layer->position = Vector2(CityMapRenderer::SCREEN_ORIGIN);
    _actor_layer->position = Vector2(CityMapRenderer::SCREEN_ORIGIN);
    _actor_layer->z_index = 10;
    _player->configure(_map_data, _resolve_start_position());
    _initialize_npc_runtime_states();
    _bind_status_panel(_get_game_state());
    // `twnk`/`twnl` Z. 25 faellt auf Z. 100 durch. Hier steht kein `GOSUB7`
    // (die Orden haben keine wandernden Bewohner), aber `SYS5440` laeuft --
    // das Betreten kostet auch hier einen Zug.
    _process_turn(CityTurnProcessor::ACTION_LOCATION_ENTERED);
    _draw();
    _update_status();
}

void MagicOrderController::_initialize_npc_runtime_states() {
    _npc_states.clear();
    for (Dictionary npc : _map_data->get_npc_spawns()) {
        Ref<CityNPCRuntimeState> state = make<CityNPCRuntimeState>();
        state->configure_from_spawn(_map_data->city_id, npc);
        _npc_states.append(state);
    }
    _map_data->set_npc_runtime_states(_npc_states);
}

Vector2i MagicOrderController::_resolve_start_position() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr && game_state->is_in_location() && game_state->current_area_id == _map_data->area_id) {
        if (_map_data->is_inside(game_state->player_local_position)) {
            return game_state->player_local_position;
        }
    }
    return _map_data->get_entry_position();
}

void MagicOrderController::_draw() {
    _renderer->draw(_tile_layer, _actor_layer, _map_data, _player->map_position, _catalog);
}

// Der Schrittklang am Ort (`twnk/twnl Z. 6100`, wortgleich in zwoelf Treibern):
//
//   6100 POKES+4,0:POKES+5,16:POKES+1,12:POKES+4,129:GOTO100
//
// Dasselbe Rauschen wie der Weltkartenschritt zu Fuss (`twna` Z. 584), nur
// ohne `SYS6041` davor. Ausgeloest wird er vom AUSGEFUEHRTEN Schritt, nicht
// von der Zugverarbeitung: ein blockierter Schritt geht im Original direkt
// zur Hauptschleife zurueck und ist stumm.
void MagicOrderController::_play_step_sound() {
    OriginalAudioController::play_shared_event("location_step"_s);
}

const Dictionary& MagicOrderController::MOVEMENT_DIRECTION_NAMES() {
    static const Dictionary value =
        dict({{Vector2i::UP, "NORDEN"_s}, {Vector2i::DOWN, "SÜDEN"_s}, {Vector2i::LEFT, "WESTEN"_s}, {Vector2i::RIGHT, "OSTEN"_s}});
    return value;
}

void MagicOrderController::_handle_movement_input(Ref<InputEvent> event) {
    Vector2i direction = _direction_from_input(event);
    if (direction == Vector2i::ZERO) {
        return;
    }
    // Z. 210/220/230/234: der Name wird IMMER zuerst an die Cursorzeile
    // angehaengt ("▶NORDEN"), noch vor der Kollisionspruefung.
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(MOVEMENT_DIRECTION_NAMES()[direction].to<String>());
    }
    String result = _player->try_move(direction);
    if (result == CityPlayerController::RESULT_MOVED) {
        _play_step_sound();
        _update_game_state_local_position();
        _process_turn(CityTurnProcessor::ACTION_PLAYER_MOVED);
        _draw();
    } else if (result == CityPlayerController::RESULT_EXIT_REACHED) {
        _play_step_sound();
        _update_game_state_local_position();
        _process_turn(CityTurnProcessor::ACTION_EXIT_REACHED);
        _draw();
        // Z. 105 setzt den Cursor auf eine frische Zeile, bevor die
        // Ausgangsfrage dessen Dreieck loescht und darunter schreibt --
        // sonst wuerde `show_message()` den Richtungsnamen ersetzen.
        if (_ingame_screen != nullptr) {
            _ingame_screen->show_idle_cursor();
        }
        _start_exit_confirmation();
    } else if (result == CityPlayerController::RESULT_BLOCKED) {
        _process_turn(CityTurnProcessor::ACTION_PLAYER_BLOCKED);
        _draw();
        // Z. 214 `SYS5681:PRINT"{96}BLOCKIERT!{13}":SYS5681` -- eine eigene
        // hellrote Zeile und eine Leerzeile dahinter. Der Richtungsname
        // darueber bleibt stehen.
        if (_ingame_screen != nullptr) {
            _ingame_screen->append_message_line(IngameScreen::BLOCKED_MESSAGE_TEXT, IngameScreen::BLOCKED_MESSAGE_COLOR());
            _ingame_screen->push_blank_line();
        }
    }
    _update_status(true);
    _consume_input();
}

// `twnk`/`twnl` Z. 100 hat kein `GOSUB7` (die Orden haben keine wandernden
// Bewohner), aber dasselbe `SYS5440` wie jeder andere Ortstreiber -- der
// Zugzaehler laeuft hier seit 2026-08-17 mit (siehe CityTurnProcessor).
void MagicOrderController::_process_turn(String action_type) {
    if (_map_data == nullptr) {
        return;
    }
    Ref<GameStateData> counter_owner = _get_game_state();
    if (counter_owner != nullptr) {
        _turn_processor->use_shared_counter(counter_owner->turn_counter_state);
    }
    bool locked = _input_mode != InputMode::MOVEMENT;
    _last_turn_result =
        _turn_processor->process_turn(action_type, _map_data, _player->map_position, _npc_states, _movement_service, locked);
    _map_data->set_npc_runtime_states(_npc_states);
}

// Abweichung Nr. 279: dieselben zwei Zeilen wie in den Staedten. `Z. 3300`
// und `Z. 3301` stehen in FUENF Treibern zeichengleich -- nur der Ortsname
// wechselt:
//
//   3300 PRINT"{9D}  {13}":SYS5681:PRINT"{9E}MOECHTEST DU…{13}":SYS5681:PRINT"<ORT>{13}
//   3301 SYS5681:PRINT"VERLASSEN?";:GOSUB970:IFU$="N"THENY=Y-1:GOTO100
//    970 PRINT" {05}{C7}{9D}";:POKE198,0
//
// `{9D}  {13}` macht aus der frischen Cursorzeile (Z. 105) eine LEERZEILE,
// und `GOSUB970` setzt den Cursor INLINE hinter "VERLASSEN? ".
//
// Bis zum 2026-09-07 lief die Frage hier ueber `_last_message`/
// `show_message()`: die erste Zeile ersetzte den Cursor in-place (keine
// Leerzeile), und die Antwort landete in einer eigenen Zeile mit Dreieck
// statt hinter der Frage. Nr. 265 hatte das am 2026-09-06 nur in
// `city_controller` gebaut.
void MagicOrderController::_start_exit_confirmation() {
    _input_mode = InputMode::EXIT_CONFIRMATION;
    TypedArray<String> lines = _map_data->get_exit_prompt_lines(_player->map_position);
    if (lines.is_empty()) {
        lines = array_of<String>({"VERLASSEN?"_s});
    }
    if (_ingame_screen == nullptr) {
        return;
    }
    _ingame_screen->set_message_log_line(IngameScreen::MESSAGE_LOG_LINE_COUNT - 1, ""_s);
    _ingame_screen->append_new_lines(lines, IngameScreen::PROMPT_COLOR());
    _ingame_screen->begin_inline_input(IngameScreen::DEFAULT_MESSAGE_COLOR, true);
}

void MagicOrderController::_handle_exit_confirmation(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    if (!KeyboardLayout::matches(key_event, KEY_J) && !KeyboardLayout::matches(key_event, KEY_N)) {
        return;
    }
    bool confirmed = KeyboardLayout::matches(key_event, KEY_J);
    // Z. 971 `GETU$:IFU$="J"ORU$="N"THENPRINTU$"{99}{13}":GOTO999` --
    // die Abfrage quittiert mit dem BUCHSTABEN, und `GOTO999`
    // (`SYS5681:SYS5681`) laesst eine Leerzeile stehen. Bis zum
    // 2026-08-21 stand hier "NEIN" -- der Text von Z. 258, dem Abbruch
    // der Richtungsabfrage, also die richtige Antwort auf die falsche
    // Frage (Abweichung Nr. 140).
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(confirmed ? "J"_s : "N"_s);
        _ingame_screen->push_blank_line();
    }
    if (confirmed) {
        _leave_to_overworld();
        return;
    }
    // Z. 3301: `IFU$="N"THENY=Y-1:GOTO100` -- der Rundenkopf
    // (Abweichung Nr. 140).
    _player->step_back_from_exit();
    _update_game_state_local_position();
    _input_mode = InputMode::MOVEMENT;
    if (_ingame_screen != nullptr) {
        // Z. 999 rueckt zweimal vor, der Zugkopf noch einmal (Nr. 470).
        _ingame_screen->push_blank_line();
    }
    _process_turn(CityTurnProcessor::ACTION_NON_MOVING_KEY);
    _draw();
    _update_status(true);
}

// Z. 258 `PRINT"NEIN{13}":SYS5681:Z=0:GOTO100`. `twnk`/`twnl` tragen die
// Richtungsabfrage Z. 240-258 wortgleich mit den Staedten; im Port fehlte
// sie hier ganz -- eine falsche Taste blieb stumm. `GOTO100` zieht einen
// Zug (Z. 100 endet auf `SYS5440`).
//
// Nr. 316: `NEIN` haengt an der Abfragezeile (` - RICHT.? NEIN`), dahinter
// eine Leerzeile (`SYS5681`), dann Zug und Cursor -- in den Staedten am
// G64-Original gemessen, Druidenhuette und Feuerburg bauen es schon so.
// Hier ersetzte `_last_message`/`show_message()` die Abfragezeile.
void MagicOrderController::_abort_talk_direction() {
    _input_mode = InputMode::MOVEMENT;
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result("NEIN"_s);
        _ingame_screen->push_blank_line();
    }
    _process_turn(CityTurnProcessor::ACTION_NON_MOVING_KEY);
    _draw();
    if (_ingame_screen != nullptr) {
        _ingame_screen->show_idle_cursor();
    }
    _round_timer->reset(WAIT_ORIGIN_MANUAL);
}

// Z. 254-260: "K" plus Richtung. JEDER NPC des Ordens fuehrt danach
// dasselbe Gespraech (Z. 400-449); ein Zauberlehrer bekommt darin
// zusaetzlich seinen Lernzweig.
// Z. 240 (Abweichung Nr. 266): "KOMMUNIZIERE" haengt sich an die laufende
// Cursorzeile, darunter die gelbe Richtungsabfrage mit weissem Cursor --
// dieselbe Umsetzung wie in Druidenhuette und Staedten.
void MagicOrderController::_start_awaiting_talk_direction() {
    _input_mode = InputMode::AWAITING_TALK_DIRECTION;
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(TALK_COMMAND_TEXT);
        _ingame_screen->show_input_prompt(TALK_DIRECTION_PROMPT, IngameScreen::PROMPT_COLOR());
    }
    _update_status();
}

void MagicOrderController::_handle_talk_direction_input(Ref<InputEvent> event) {
    Vector2i direction = _direction_from_input(event);
    if (direction == Vector2i::ZERO) {
        // Z. 254-257 pruefen vier Tasten, Z. 258 faengt jede andere ab.
        Ref<InputEventKey> other_key = cast<InputEventKey>(event);
        if (other_key != nullptr && other_key->pressed && !other_key->echo
            && LocationDialogueRenderer::is_typed_key(KeyboardLayout::command_keycode(other_key))) {
            _abort_talk_direction();
        }
        return;
    }
    // Z. 254-257 haengen den abgekuerzten Richtungsnamen an die Abfrage.
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(TALK_DIRECTION_NAMES()[direction].to<String>());
    }
    Dictionary npc = _map_data->get_npc_at(_player->map_position + direction);
    _input_mode = InputMode::MOVEMENT;
    if (npc.is_empty()) {
        // Z. 279: eigene hellrote Zeile plus Leerzeile, damit die
        // Richtungszeile darueber stehenbleibt (Abweichung Nr. 266).
        _input_mode = InputMode::MOVEMENT;
        if (_ingame_screen != nullptr) {
            // Nr. 448: `twnl` Z. 260 `{9E}`, als einziger Ortstreiber gelb.
            _ingame_screen->append_message_line(
                "KEINE ANTWORT!"_s,
                location_id == BLACK_CIRCLE_LOCATION_ID ? IngameScreen::PROMPT_COLOR() : IngameScreen::BLOCKED_MESSAGE_COLOR());
            _ingame_screen->push_blank_line();
        }
        // Nr. 310: Z. 279 endet auf `GOTO100` -- Rundenkopf (`twnk`/`twnl`
        // Z. 100 mit `SYS5440`), dann Z. 105 mit dem Cursor. Dieselbe Zeile
        // wie in den Staedten, dort am G64-Original gemessen: `KEINE
        // ANTWORT!` / leer / `▶`. Hier fehlten Zug und Cursor.
        _process_turn(CityTurnProcessor::ACTION_NON_MOVING_KEY);
        _draw();
        if (_ingame_screen != nullptr) {
            _ingame_screen->show_idle_cursor();
        }
        _round_timer->reset(WAIT_ORIGIN_MANUAL);
        return;
    }
    // Abweichung Nr. 267: Z. 260 beendet die Richtungszeile mit `SYS5681`,
    // Z. 280 (`SYS5681:PRINT"{9F}DU SPRICHST{13}"`) schiebt einen ZWEITEN
    // Umbruch davor -- dazwischen bleibt eine Zeile leer. Die Gegenprobe
    // ist der Zweig darueber: `KEINE ANTWORT!` (`twnk` Z. 279, `twnl`
    // Z. 260) druckt ohne eigenen Umbruch und steht direkt unter der
    // Richtungszeile.
    if (_ingame_screen != nullptr) {
        _ingame_screen->push_blank_line();
    }
    _last_interacted_npc = npc;
    _begin_npc_keyword_conversation(npc);
}

// Z. 280-297 -> 400: JEDER NPC des Ordens fuehrt dasselbe Gespraech; ein
// Zauberlehrer bekommt zusaetzlich seinen Lernzweig angehaengt (Z. 405-412).
void MagicOrderController::_begin_npc_keyword_conversation(Dictionary npc) {
    Ref<GameStateData> game_state = _get_game_state();
    String npc_id = to_string(npc.get("npc_id"_s, ""_s));
    if (game_state == nullptr || game_state->character == nullptr || npc_id.is_empty()) {
        _last_message = "KEINE ANTWORT!"_s;
        _update_status();
        return;
    }
    TypedArray<String> speaker_header;
    for (Variant line : each<Variant>(npc.get("speaker_header"_s, Array()))) {
        speaker_header.append(to_string(line));
    }
    TypedArray<String> greeting_lines;
    for (Variant line : each<Variant>(npc.get("greeting_lines"_s, Array()))) {
        greeting_lines.append(to_string(line));
    }
    _npc_keyword_conversation = make<NpcKeywordConversation>(
        npc_id, location_id, to_string(npc.get("display_name"_s, ""_s)), game_state->character, game_state, speaker_header,
        truthy(npc.get("speaker_is_female"_s, false)), greeting_lines);
    Ref<SpellTeacherData> teacher = SpellTeacherCatalog::get_teacher_for_npc(location_id, npc_id);
    if (teacher != nullptr) {
        _npc_keyword_conversation->attach_spell_teacher(teacher);
    }
    _input_mode = InputMode::NPC_KEYWORD_CONVERSATION;
    _set_active_interaction(npc_id, true);
    _render_npc_keyword_steps(_npc_keyword_conversation->start());
}

void MagicOrderController::_handle_npc_keyword_conversation_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo || _npc_keyword_conversation == nullptr) {
        return;
    }
    Int mode = _npc_keyword_conversation->state->mode;
    // Z. 2004/2020: die beiden J/N-Fragen des Zauberlernzweigs.
    if (mode == NpcKeywordConversationState::Mode::SPELL_LEARNING) {
        String answer = _step_renderer->accepted_letter(KeyboardLayout::command_keycode(key_event));
        if (answer.is_empty()) {
            return;
        }
        Ref<SpellLearningResult> previous_result;
        if (_npc_keyword_conversation->spell_conversation != nullptr) {
            previous_result = _npc_keyword_conversation->spell_conversation->last_result;
        }
        _render_npc_keyword_steps(_npc_keyword_conversation->handle_spell_learning_yes_no(answer == "J"_s));
        _emit_character_updated_if_new_success(previous_result);
        _after_npc_keyword_conversation_step();
        return;
    }
    if (mode == NpcKeywordConversationState::Mode::COST_CONFIRM || mode == NpcKeywordConversationState::Mode::QUIZ_CONFIRM
        || mode == NpcKeywordConversationState::Mode::PRE_CONFIRM) {
        String gate_answer = _step_renderer->accepted_letter(KeyboardLayout::command_keycode(key_event));
        if (gate_answer.is_empty()) {
            return;
        }
        _render_npc_keyword_steps(_npc_keyword_conversation->handle_yes_no(gate_answer == "J"_s));
        _after_npc_keyword_conversation_step();
        return;
    }
    if (key_event->physical_keycode == KEY_BACKSPACE) {
        _npc_keyword_conversation->handle_backspace();
        _redraw_npc_keyword_input();
    } else if (key_event->physical_keycode == KEY_ENTER || key_event->physical_keycode == KEY_KP_ENTER) {
        // Z. 910 kehrt aus `GOSUB900` zurueck wie Z. 930 -- und Z. 400
        // wuerfelt danach genauso (Nr. 214.8.5).
        if (_keyword_abort->should_abort_on_farewell(_npc_keyword_conversation->can_say_farewell())) {
            _render_npc_keyword_steps(_npc_keyword_conversation->abort_farewell());
        } else {
            _render_npc_keyword_steps(_npc_keyword_conversation->handle_enter());
        }
    } else {
        String letter = _letter_from_key_event(key_event);
        if (!letter.is_empty()) {
            // Z. 930 vor Z. 400: das getippte Zeichen erscheint sofort.
            if (_npc_keyword_conversation->input_buffer.length() < 4) {
                _redraw_npc_keyword_input(letter);
            }
            if (_keyword_abort->should_abort(_npc_keyword_conversation->input_buffer.length())) {
                _render_npc_keyword_steps(_npc_keyword_conversation->abort());
            } else {
                _render_npc_keyword_steps(_npc_keyword_conversation->handle_letter(letter));
            }
        }
    }
    _after_npc_keyword_conversation_step();
}

// `GOSUB960`: eine beliebige Taste blaettert weiter.
//
// Ohne Leerzeile -- Z. 960 endet selbst auf `SYS5681` (Abweichung Nr. 270,
// Begruendung in `CityController._handle_page_key_input()`). Von den 36
// Umbruechen beider Ordenstreiber hat genau einer eine zweite (`twnk`
// Z. 2842); die setzt `data/quests/dialogue_rules.json`.
void MagicOrderController::_handle_page_key_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    TypedArray<Ref<LocationDialogueStep>> empty;
    _render_npc_keyword_steps(empty);
    _after_npc_keyword_conversation_step();
}

void MagicOrderController::_redraw_npc_keyword_input(String extra_letter) {
    if (_npc_keyword_conversation == nullptr || _ingame_screen == nullptr) {
        return;
    }
    // Nr. 368: die Zeile ERSETZEN wie in der Stadt. Angehaengt wuchs sie mit
    // jeder Taste um den ganzen Puffer ("BBEBERBERUF?").
    _ingame_screen->set_input_line(IngameScreen::MOVEMENT_CURSOR + _npc_keyword_conversation->input_buffer + extra_letter);
}

void MagicOrderController::_render_npc_keyword_steps(TypedArray<Ref<LocationDialogueStep>> steps) {
    _render_steps(steps, InputMode::NPC_KEYWORD_CONVERSATION);
}

void MagicOrderController::_render_steps(TypedArray<Ref<LocationDialogueStep>> steps, Int conversation_mode) {
    _step_conversation_mode = conversation_mode;
    _pending_steps.append_array(steps);
    switch (_step_renderer->render(_ingame_screen, _pending_steps)) {
        case LocationDialogueRenderer::Pause::PAGE_KEY: {
            _input_mode = InputMode::AWAITING_PAGE_KEY;
            break;
        }
        case LocationDialogueRenderer::Pause::SINGLE_KEY:
        case LocationDialogueRenderer::Pause::KEYWORD: {
            _input_mode = conversation_mode;
            break;
        }
        case LocationDialogueRenderer::Pause::ENDED: {
            _input_mode = InputMode::MOVEMENT;
            break;
        }
    }
}

void MagicOrderController::_after_npc_keyword_conversation_step() {
    if (_npc_keyword_conversation != nullptr && !_npc_keyword_conversation->is_active && _pending_steps.is_empty()) {
        _input_mode = InputMode::MOVEMENT;
        _clear_active_interaction();
        // Z. 897-898 enden auf `GOTO100` -- das Gespraechsende zieht einen Zug.
        _process_turn(CityTurnProcessor::ACTION_DIALOG_ENDED);
        _draw();
        if (_ingame_screen != nullptr) {
            _ingame_screen->show_idle_cursor();
        }
    }
    _update_debug_text();
}

// Signal genau einmal, nur bei tatsaechlich neu erfolgreichem Kauf (siehe
// Aufgabenstellung Abschnitt 6: "bei Ablehnung kein Signal"). Vergleich
// per Objektidentitaet statt `success`-Flag allein, damit ein stehen
// gebliebener alter Erfolgs-Result (aus einem frueheren Kauf im selben
// Gespraech) bei einer spaeteren Ablehnung nicht faelschlich erneut ein
// Signal ausloest (Doppelschutz, siehe Aufgabenstellung Abschnitt 7).
void MagicOrderController::_emit_character_updated_if_new_success(Ref<SpellLearningResult> previous_result) {
    if (_npc_keyword_conversation == nullptr || _npc_keyword_conversation->spell_conversation == nullptr) {
        return;
    }
    Ref<SpellLearningResult> current_result = _npc_keyword_conversation->spell_conversation->last_result;
    if (current_result == nullptr || current_result == previous_result) {
        return;
    }
    if (!current_result->success) {
        return;
    }
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr) {
        game_state->character_updated.emit(game_state->character);
    }
}

void MagicOrderController::_set_active_interaction(String npc_id, bool active) {
    _active_interaction_npc_id = active ? npc_id : ""_s;
    for (Ref<CityNPCRuntimeState> npc_state : _npc_states) {
        if (npc_state->npc_id == npc_id) {
            npc_state->active_interaction = active;
            break;
        }
    }
}

void MagicOrderController::_clear_active_interaction() {
    if (_active_interaction_npc_id.is_empty()) {
        return;
    }
    _set_active_interaction(_active_interaction_npc_id, false);
}

// Der getippte Buchstabe -- **das Zeichen auf der Taste**, nicht die
// US-QWERTY-Position (Abweichung Nr. 264). Bis zum 2026-09-06 stand hier
// `char(key_event.physical_keycode)`, und auf einem deutschen Layout wurde
// daraus bei `Z` ein `Y`.
String MagicOrderController::_letter_from_key_event(Ref<InputEventKey> key_event) {
    return KeyboardLayout::letter_from(key_event);
}

Vector2i MagicOrderController::_direction_from_input(Ref<InputEvent> event) {
    if (event->is_action_pressed("ui_up"_s)) {
        return Vector2i::UP;
    }
    if (event->is_action_pressed("ui_down"_s)) {
        return Vector2i::DOWN;
    }
    if (event->is_action_pressed("ui_left"_s)) {
        return Vector2i::LEFT;
    }
    if (event->is_action_pressed("ui_right"_s)) {
        return Vector2i::RIGHT;
    }
    return Vector2i::ZERO;
}

// Z. 122 `IFU$=" "GOTO200`.
bool MagicOrderController::_is_wait_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    return key_event != nullptr && key_event->pressed && !key_event->echo && key_event->physical_keycode == KEY_SPACE;
}

// Der Tastencode eines Tastendrucks, oder -1 fuer alles andere.
Int MagicOrderController::_keycode_of(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return -1;
    }
    return KeyboardLayout::command_keycode(key_event);
}

// Setzt die Meldung und zeigt sie an -- dasselbe Muster wie die uebrigen
// Zweige dieses Controllers.
void MagicOrderController::_show_lines(TypedArray<String> lines) {
    _last_message = "\n"_s.join(PackedStringArray(lines));
    _update_status();
}

// Abweichung Nr. 280: die ERSTE Zeile einer Antwort steht auf der
// Cursorzeile, nicht an deren Stelle.
//
// `Z. 105`/`Z. 500` setzen bei JEDEM Schleifendurchlauf die Marke:
//
//   105 SYS5681:PRINT"{05}@{C7}{9D}";:Z=0:IFY=37GOTO3300
//
// `{05}` weiss, `@` das Dreieck, `{C7}` die Cursorzelle, `{9D}` ein Schritt
// nach links -- der Cursor steht also AUF der Zelle direkt hinter dem
// Dreieck. Jedes folgende `PRINT` ohne eigenes `SYS5681` schreibt dorthin:
//
//   190 PRINT"WIE BITTE..?{13}":GOTO100        -> Dreieck + "WIE BITTE..?"
//   200 PRINT"WARTEN...{13}":GOTO100           -> Dreieck + "WARTEN..."
//   240 PRINT"KOMMUNIZIERE";:SYS5681:...       -> Dreieck + "KOMMUNIZIERE"
//
// `_show_lines()` laeuft ueber `show_message()`, und das ERSETZT die unterste
// Zeile -- das Dreieck ging dabei verloren. Stadt und Feuerburg haben es
// richtig (`append_movement_result()`), Schaedelfeste und Magierorden nicht.
//
// **Nicht fuer Bloecke, die im Original mit `SYS5681` anfangen** -- der
// Ueberfall (`twnq` Z. 400 `SYS5681:PRINT"{9E}DU WIRST{13}"`) und
// "BLOCKIERT!" (Z. 214) gehoeren weiterhin auf eigene Zeilen und laufen
// unveraendert ueber `_show_lines()`.
void MagicOrderController::_show_lines_at_cursor(TypedArray<String> lines) {
    if (_ingame_screen == nullptr || lines.is_empty()) {
        _show_lines(lines);
        return;
    }
    _ingame_screen->append_movement_result(lines[0]);
    TypedArray<String> rest;
    for (Int i = 1, i_end = lines.size(); i < i_end; ++i) {
        rest.append(lines[i]);
    }
    if (!rest.is_empty()) {
        // Nr. 447: Z. 191 `{9E}MACH DAS` -- gelb wie in den Staedten.
        _ingame_screen->append_new_lines(rest, IngameScreen::PROMPT_COLOR());
    }
    _ingame_screen->show_idle_cursor();
    _update_debug_text();
}

bool MagicOrderController::_is_talk_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    return key_event != nullptr && key_event->pressed && !key_event->echo && KeyboardLayout::matches(key_event, KEY_K);
}

bool MagicOrderController::_is_spell_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    // Nr. 264: der Buchstabe auf der Taste, nicht die US-QWERTY-Position --
    // dort liegt auf einem deutschen Layout das `Y`.
    return KeyboardLayout::matches(key_event, KEY_Z);
}

Task<void> MagicOrderController::_handle_non_combat_spell_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo || _non_combat_spell_conversation == nullptr) {
        co_return;
    }
    _non_combat_spell_conversation->handle_keycode(KeyboardLayout::command_keycode(key_event));
    if (!_non_combat_spell_conversation->is_active) {
        _non_combat_spell_conversation->render_bannbrecher_answer(_ingame_screen);
        if (!co_await _hold_for_concentration(_non_combat_spell_conversation->state->last_messages)) {
            co_return;
        }
        Ref<GameStateData> game_state = _get_game_state();
        if (game_state != nullptr && game_state->character != nullptr) {
            game_state->character_updated.emit(game_state->character);
        }
        Ref<SpellCastResult> result = _non_combat_spell_conversation->state->last_result;
        if (result != nullptr && result->success) {
            // Bis die Mauer weg ist, gilt keine Taste; die letzte gilt danach.
            _is_transitioning = true;
            if (!co_await _play_bannbrecher_wall_fade(result->sound_event_id)) {
                co_return;
            }
            _is_transitioning = false;
            _draw();
        }
        // Nr. 479: jeder Ausgang -- `N`, die Absagen und das Gelingen -- endet
        // auf `GOTO100`, also mit einem Zug.
        _input_mode = InputMode::MOVEMENT;
        _process_turn(CityTurnProcessor::ACTION_NON_MOVING_KEY);
        if (_ingame_screen != nullptr) {
            _ingame_screen->show_idle_cursor();
        }
        _update_status();
        Ref<InputEventKey> held = _held_key;
        _held_key = nullptr;
        if (held != nullptr) {
            _unhandled_input(held);
        }
    }
}

// Nr. 558: haelt nach `DU KONZENTRIERST DICH...` inne. `false`: der Ort wurde
// waehrenddessen verlassen.
Task<bool> MagicOrderController::_hold_for_concentration(TypedArray<String> messages) {
    double seconds = ConcentrationPause::seconds_in(messages, _ingame_screen);
    if (seconds <= 0.0) {
        co_return true;
    }
    _is_transitioning = true;
    if (!co_await ConcentrationPause::wait(Ref<MagicOrderController>(this), seconds)) {
        co_return false;
    }
    _is_transitioning = false;
    co_return true;
}

void MagicOrderController::_start_bannbrecher_conversation() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr || _ingame_screen == nullptr) {
        return;
    }
    _non_combat_spell_conversation = make<NonCombatSpellConversation>();
    _input_mode = InputMode::NON_COMBAT_MAGIC;
    _non_combat_spell_conversation->start_bannbrecher_special(
        game_state->character, location_id, _map_data, game_state->map_mutation_service);
    // Z. 3000-3004: Kopf auf der Cursorzeile, zwei Leerzeilen, Rumpf cyan,
    // Frage gelb, Inline-Cursor (Abweichung Nr. 284). Dieselbe Routine wie in
    // der Schaedelfeste -- bis zum 2026-09-08 hatte jeder Ort seine eigene,
    // und der Tempel hatte nicht einmal das Dreieck aus Nr. 280.
    NonCombatSpellConversation::render_bannbrecher_prompt(_ingame_screen);
    _update_debug_text();
}

// Die Kachelart der Mauer. `TileData.modulate` gilt fuer ALLE Zellen einer
// Kachel -- genau wie `$C800 + tile_id` im Original, das ebenfalls nicht
// eine Zelle faerbt, sondern die Kachelart. Kachel 0 liegt seit Abweichung
// Nr. 256 **weiss** im Atlas, deshalb trifft die Multiplikation jede Stufe
// exakt.
Ref<TileData> MagicOrderController::_wall_tile_data() {
    if (_tile_layer == nullptr || _tile_layer->tile_set == nullptr) {
        return nullptr;
    }
    Ref<TileSetAtlasSource> source = cast<TileSetAtlasSource>(_tile_layer->tile_set->get_source(CityMapRenderer::SOURCE_ID));
    if (source == nullptr) {
        return nullptr;
    }
    Vector2i coords = _catalog->get_atlas_coords(location_id, WALL_TILE_ID);
    if (coords.x < 0 || coords.y < 0 || !source->has_tile(coords)) {
        return nullptr;
    }
    return source->get_tile_data(coords, 0);
}

// `twnk`/`twnl` Z. 3020-3028 (Nr. 511): Blitz, dann blendet die Mauer in vier
// Stufen aus -- und bleibt schwarz. Die Schaedelfeste stellt in Z. 3030
// zurueck, die Orden haben diese Zeile nicht.
Task<bool> MagicOrderController::_play_bannbrecher_wall_fade(String sound_event_id) {
    co_return co_await BannbrecherAnimation::play(
        Ref<MagicOrderController>(this), _ingame_screen, method(this, &MagicOrderController::_wall_tile_data, "_wall_tile_data"_s),
        sound_event_id, location_id == BLACK_CIRCLE_LOCATION_ID ? BANNBRECHER_LEAD_SECONDS_TOWER : BANNBRECHER_LEAD_SECONDS_TEMPLE,
        bannbrecher_fade_step_seconds);
}

bool MagicOrderController::_is_debug_toggle_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    return key_event != nullptr && key_event->pressed && !key_event->echo && key_event->physical_keycode == KEY_F3;
}

void MagicOrderController::_toggle_debug_overlay() {
    if (_ingame_screen == nullptr) {
        return;
    }
    _ingame_screen->set_debug_visible(!_ingame_screen->is_debug_visible());
    _update_debug_text();
}

void MagicOrderController::_update_game_state_local_position() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr) {
        game_state->player_local_position = _player->map_position;
    }
}

// Z. 6000, hellrot (`{96}`), in beiden Treibern dieselbe Bauart:
//
//     6000 SYS5681:PRINT"{96}DU VERLÄSST{13}":SYS5681:PRINT"DEN TEMPEL.{13}"  (twnk)
//     6000 SYS5681:PRINT"{96}DU VERLÄSST{13}":SYS5681:PRINT"DEN TURM.{13}"    (twnl)
//
// Dasselbe Muster wie FireCastleController und DruidCottageController. Die
// Warteschleife in Z. 6010 ist LocationFarewellPause (Nr. 403).
void MagicOrderController::_leave_to_overworld() {
    if (_is_transitioning) {
        return;
    }
    if (_ingame_screen != nullptr) {
        // Z. 6000 `SYS5681` rueckt noch einmal vor (Nr. 465).
        _ingame_screen->push_blank_line();
        for (Variant line : _leave_message_lines()) {
            _ingame_screen->append_message_line(line.to<String>(), IngameScreen::BLOCKED_MESSAGE_COLOR());
        }
    }
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr) {
        game_state->leave_location();
    }
    _is_transitioning = true;
    LocationFarewellPause::change_scene_after_pause(Ref<MagicOrderController>(this), WORLD_MAP_SCENE_PATH);
}

Array MagicOrderController::_leave_message_lines() {
    if (location_id == BLACK_CIRCLE_LOCATION_ID) {
        return LEAVE_MESSAGE_LINES_TOWER();
    }
    return LEAVE_MESSAGE_LINES_TEMPLE();
}

void MagicOrderController::_bind_status_panel(Ref<GameStateData> game_state) {
    if (_ingame_screen == nullptr) {
        return;
    }
    Ref<DddPlayerStatusPanel> status_panel = _ingame_screen->get_status_panel();
    if (status_panel != nullptr) {
        status_panel->bind_game_state(game_state);
    }
}

// `movement_line_written` meldet, dass `_handle_movement_input()` bereits
// eine Zeile geschrieben hat. Z. 105 setzt den Cursor bei JEDEM Durchlauf.
void MagicOrderController::_update_status(bool movement_line_written) {
    if (_ingame_screen == nullptr) {
        return;
    }
    // Abweichung Nr. 279: die Ausgangsfrage bringt ihren eigenen INLINE-
    // Cursor mit (Z. 970 `PRINT" {05}{C7}{9D}"`), ein zusaetzlicher Zugkopf
    // darunter gehoert nicht dorthin. `city_controller` hat diese Sperre
    // seit Nr. 265 (2026-09-06); hier fehlte sie, und der Zugkopf ueberschrieb
    // den Inline-Cursor mit einer eigenen Dreieckszeile.
    if (_input_mode == InputMode::EXIT_CONFIRMATION) {
        _update_debug_text();
        return;
    }
    bool had_outcome = movement_line_written;
    if (!_last_message.is_empty()) {
        _ingame_screen->show_message(_last_message);
        _last_message = ""_s;
        had_outcome = true;
    }
    // Der fruehere `elif`-Zweig fuer RESULT_BLOCKED steht seit 2026-08-22 in
    // `_handle_movement_input()`: "BLOCKIERT!" gehoert im Original (Z. 214)
    // auf eine eigene Zeile UNTER den Richtungsnamen, nicht an dessen Stelle.
    if (had_outcome) {
        _ingame_screen->show_idle_cursor();
    }
    _update_debug_text();
}

void MagicOrderController::_update_debug_text() {
    if (_ingame_screen == nullptr || !_ingame_screen->is_debug_visible() || _map_data == nullptr) {
        return;
    }
    Ref<GameStateData> game_state = _get_game_state();
    Vector2i saved = game_state != nullptr ? game_state->saved_world_position : Vector2i(-1, -1);
    Vector2i world = game_state != nullptr ? game_state->player_map_position : Vector2i(-1, -1);
    Int tile_id = _map_data->is_inside(_player->map_position) ? _map_data->get_tile(_player->map_position) : -1;
    Dictionary npc = _map_data->get_npc_at(_player->map_position);
    Ref<CharacterData> character = game_state != nullptr ? game_state->character : Ref<CharacterData>(nullptr);
    Ref<SpellLearningConversation> spell_talk = get_spell_conversation();
    _ingame_screen->set_debug_text("\n"_s.join(
        PackedStringArray::of(
            {"DEBUG (F3)"_s,
             BootDebugFormatter::format_block(game_state),
             "magic_order_id: %s"_s % location_id,
             "Area-ID: %d"_s % _map_data->area_id,
             "Karte: %dx%d"_s % array({_map_data->width, _map_data->height}),
             "Spieler: %s"_s % _player->map_position,
             "Eintritt: %s"_s % _map_data->get_entry_position(),
             "Tile-ID: %d"_s % tile_id,
             "Kollision: %s"_s % _map_data->get_collision(_player->map_position),
             "Viewport: %s"_s % _renderer->viewport_origin,
             "Ausgang: %s"_s % _map_data->is_exit(_player->map_position),
             "NPC-ID: %s"_s % to_string(npc.get("npc_id"_s, ""_s)),
             "spell_teacher_id: %s"_s % to_string(npc.get("spell_teacher_id"_s, ""_s)),
             "spell_master_id: %s"_s % to_string(npc.get("spell_master_id"_s, ""_s)),
             "letzte Interaktion: %s"_s % to_string(_last_interacted_npc.get("npc_id"_s, ""_s)),
             "bekannte Zauber: %s"_s % array({character != nullptr ? Variant(character->known_spell_ids) : Variant(Array())}),
             "Gold: %s"_s % (character != nullptr ? character->gold : -1),
             "Astral: %s"_s % (character != nullptr ? "%d/%d"_s % array({character->astral_energy, character->astral_energy_max}) : "-"_s),
             "Weltposition: %s"_s % world,
             "Gespeichert: %s"_s % saved,
             "Eingabemodus: %s"_s % _input_mode,
             "--- Schluesselwortgespraech ---"_s,
             "npc_keyword_mode: %s"_s % (_npc_keyword_conversation != nullptr ? _npc_keyword_conversation->state->mode : -1),
             "npc_keyword_buffer: %s"_s % (_npc_keyword_conversation != nullptr ? _npc_keyword_conversation->input_buffer : ""_s),
             "--- Zauberlernen ---"_s,
             "teacher_id: %s"_s % (spell_talk != nullptr ? spell_talk->selection_keyword() : ""_s),
             "Lernzustand: %s"_s % (spell_talk != nullptr ? spell_talk->state : -1),
             "Preis (letztes Quote): %s"_s
                 % (spell_talk != nullptr && spell_talk->last_quote != nullptr ? spell_talk->last_quote->gold_cost : -1),
             "Klugheitsanforderung: %s"_s
                 % (spell_talk != nullptr && spell_talk->last_quote != nullptr ? spell_talk->last_quote->intelligence_requirement : -1),
             "aktuelle Klugheit: %s"_s % (character != nullptr ? character->intelligence : -1),
             "letzter Result: %s"_s % _format_spell_learning_result_debug(),
             "blocked_reason: %s"_s
                 % (spell_talk != nullptr && spell_talk->last_result != nullptr ? spell_talk->last_result->blocked_reason : ""_s),
             "--- Zauberwirkung ---"_s,
             "selected_spell_id: %s"_s
                 % (_non_combat_spell_conversation != nullptr ? _non_combat_spell_conversation->state->selected_spell_id : -1),
             "usage_context: %s"_s
                 % (_non_combat_spell_conversation != nullptr ? _non_combat_spell_conversation->state->usage_context : ""_s),
             "Eingabemodus Zauber: %s"_s % (_non_combat_spell_conversation != nullptr ? _non_combat_spell_conversation->state->mode : -1),
             "variable Zaubereingabe: %s"_s
                 % (_non_combat_spell_conversation != nullptr ? _non_combat_spell_conversation->state->variable_amount : -1),
             "astral_cost: %s"_s
                 % (_non_combat_spell_conversation != nullptr && _non_combat_spell_conversation->state->last_quote != nullptr
                        ? _non_combat_spell_conversation->state->last_quote->astral_cost
                        : -1),
             "astral_after: %s"_s
                 % (_non_combat_spell_conversation != nullptr && _non_combat_spell_conversation->state->last_result != nullptr
                        ? _non_combat_spell_conversation->state->last_result->astral_after
                        : -1),
             "effect_id: %s"_s
                 % (_non_combat_spell_conversation != nullptr && _non_combat_spell_conversation->state->last_result != nullptr
                        ? _non_combat_spell_conversation->state->last_result->effect_id
                        : ""_s),
             "blocked_reason Cast: %s"_s
                 % (_non_combat_spell_conversation != nullptr && _non_combat_spell_conversation->state->last_result != nullptr
                        ? _non_combat_spell_conversation->state->last_result->blocked_reason
                        : ""_s),
             "bannbares Ziel: %s"_s
                 % array(
                     {_non_combat_spell_conversation != nullptr ? _non_combat_spell_conversation->controller->last_bannbrecher_effect
                                                                : Dictionary()}),
             "benoetigte Zutaten: %s"_s
                 % array(
                     {_non_combat_spell_conversation != nullptr && _non_combat_spell_conversation->state->last_quote != nullptr
                          ? Variant(_non_combat_spell_conversation->state->last_quote->ingredients_required)
                          : Variant(Array())}),
             "vorhandene Zutaten: %s"_s % array({character != nullptr ? Variant(character->ingredient_quantities) : Variant(Array())})})));
}

String MagicOrderController::_format_spell_learning_result_debug() {
    Ref<SpellLearningConversation> spell_talk = get_spell_conversation();
    if (spell_talk == nullptr || spell_talk->last_result == nullptr) {
        return ""_s;
    }
    Ref<SpellLearningResult> result = spell_talk->last_result;
    return "%s spell=%d success=%s gold %d->%d cost=%d known=%s"_s
           % array(
               {result->teacher_id, result->spell_id, result->success, result->gold_before, result->gold_after, result->calculated_cost,
                array({result->known_after})});
}

Ref<GameStateData> MagicOrderController::_get_game_state() {
    Ref<SceneTree> scene_tree = cast<SceneTree>(Engine::get_main_loop());
    if (scene_tree == nullptr) {
        return nullptr;
    }
    Ref<GameStateData> autoload_state = cast<GameStateData>(scene_tree->root->get_node_or_null("GameState"_s));
    if (autoload_state != nullptr) {
        return autoload_state;
    }
    if (Engine::is_editor_hint()) {
        if (_editor_preview_state == nullptr) {
            _editor_preview_state = make<GameStateData>();
            _editor_preview_state->begin_new_game();
        }
        return _editor_preview_state;
    }
    return nullptr;
}

void MagicOrderController::_consume_input() {
    Ref<Viewport> viewport = get_viewport();
    if (viewport != nullptr) {
        viewport->set_input_as_handled();
    }
}

void MagicOrderController::_show_error(String message) {
    _last_error = message;
    push_error(message);
    if (_ingame_screen != nullptr) {
        _ingame_screen->show_message(message);
    }
}

static const ClassBinder<MagicOrderController> binder_MagicOrderController(
    "MagicOrderController", "res://scripts/magic_orders/magic_order_controller.gd", [](ClassInfo& c) {
        c.constant("InputMode", [] { return Variant(MagicOrderController::InputMode::dictionary()); });
        c.field("location_id", &MagicOrderController::location_id);
        c.field("bannbrecher_fade_step_seconds", &MagicOrderController::bannbrecher_fade_step_seconds);
        c.field("_ingame_screen", &MagicOrderController::_ingame_screen);
        c.field("_tile_layer", &MagicOrderController::_tile_layer);
        c.field("_map_data", &MagicOrderController::_map_data);
        c.field("_player", &MagicOrderController::_player);
        c.field("_turn_processor", &MagicOrderController::_turn_processor);
        c.field("_input_mode", &MagicOrderController::_input_mode);
        c.field("_last_message", &MagicOrderController::_last_message);
        c.field("_npc_keyword_conversation", &MagicOrderController::_npc_keyword_conversation);
        c.field("_non_combat_spell_conversation", &MagicOrderController::_non_combat_spell_conversation);
        c.field("_step_renderer", &MagicOrderController::_step_renderer);
        c.field("_is_transitioning", &MagicOrderController::_is_transitioning);
        c.field("_held_step", &MagicOrderController::_held_step);
        c.method("get_map_data", &MagicOrderController::get_map_data);
        c.method("get_player", &MagicOrderController::get_player);
        c.method("get_input_mode", &MagicOrderController::get_input_mode);
        c.method("get_keyword_abort", &MagicOrderController::get_keyword_abort);
        c.method("get_ingame_screen", &MagicOrderController::get_ingame_screen);
        c.method("get_round_timer", &MagicOrderController::get_round_timer);
        c.method("_advance_round_timer", &MagicOrderController::_advance_round_timer);
        c.method("_begin_npc_keyword_conversation", &MagicOrderController::_begin_npc_keyword_conversation);
        c.method("_redraw_npc_keyword_input", &MagicOrderController::_redraw_npc_keyword_input, [] { return array({""_s}); });
        c.method("_show_lines_at_cursor", &MagicOrderController::_show_lines_at_cursor);
        c.method("_start_bannbrecher_conversation", &MagicOrderController::_start_bannbrecher_conversation);
        c.method("_wall_tile_data", &MagicOrderController::_wall_tile_data);
        c.method("_play_bannbrecher_wall_fade", &MagicOrderController::_play_bannbrecher_wall_fade, [] { return array({""_s}); });
        c.method("_leave_to_overworld", &MagicOrderController::_leave_to_overworld);
        c.method("_update_debug_text", &MagicOrderController::_update_debug_text);
        c.method("_get_game_state", &MagicOrderController::_get_game_state);
    });

}  // namespace ddd
