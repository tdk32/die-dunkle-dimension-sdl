#include "game/fire_castle/fire_castle_controller.h"

#include "game/audio/original_audio_controller.h"
#include "game/boot/boot_debug_formatter.h"
#include "game/character/character_data.h"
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
#include "game/core/typed_ahead_keys.h"
#include "game/dialogue/location_dialogue_renderer.h"
#include "game/fire_castle/fire_castle_conversation.h"
#include "game/fire_castle/fire_castle_dialogue_data.h"
#include "game/fire_castle/fire_castle_dialogue_loader.h"
#include "game/fire_castle/fire_castle_tile_catalog.h"
#include "game/fire_castle/lava_hazard_result.h"
#include "game/fire_castle/lava_hazard_service.h"
#include "game/locations/location_farewell_pause.h"
#include "game/locations/tile_atlas_catalog.h"
#include "game/map/map_tileset_builder.h"
#include "game/map/world_tile_types.h"
#include "game/quests/game_flag_state.h"
#include "game/turns/round_timer_result.h"
#include "game/turns/round_timer_service.h"
#include "game/turns/round_timer_state.h"
#include "game/ui/ddd_player_status_panel.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

const Dictionary& FireCastleController::InputMode::dictionary() {
    static const Dictionary value = dict(
        {{"MOVEMENT"_s, MOVEMENT},
         {"AWAITING_TALK_DIRECTION"_s, AWAITING_TALK_DIRECTION},
         {"EXIT_CONFIRMATION"_s, EXIT_CONFIRMATION},
         {"CONVERSATION"_s, CONVERSATION},
         {"AWAITING_PAGE_KEY"_s, AWAITING_PAGE_KEY},
         {"LAVA_BURN"_s, LAVA_BURN},
         {"LAVA_DEATH"_s, LAVA_DEATH},
         {"LIZARD_FLIGHT"_s, LIZARD_FLIGHT}});
    return value;
}

FireCastleController::FireCastleController() {
    _catalog = make<FireCastleTileCatalog>();
    _renderer = make<CityMapRenderer>();
    _player = make<CityPlayerController>();
    _movement_service = make<CityNPCMovementService>();
    _turn_processor = make<CityTurnProcessor>();
    _round_timer = make<RoundTimerService>(IDLE_WAIT_SECONDS);
    _held_step = make<HeldStepPacer>("fire_castle"_s);
    _typed_keys = make<TypedAheadKeys>();
    _lava_service = make<LavaHazardService>();
    _step_renderer = make<LocationDialogueRenderer>();
    _lava_rng = make<RandomNumberGenerator>();
}

const Dictionary& FireCastleController::MOVEMENT_DIRECTION_NAMES() {
    static const Dictionary value =
        dict({{Vector2i::UP, "NORDEN"_s}, {Vector2i::DOWN, "SÜDEN"_s}, {Vector2i::LEFT, "WESTEN"_s}, {Vector2i::RIGHT, "OSTEN"_s}});
    return value;
}

const Dictionary& FireCastleController::TALK_DIRECTION_NAMES() {
    static const Dictionary value =
        dict({{Vector2i::UP, "NORD"_s}, {Vector2i::DOWN, "SÜD"_s}, {Vector2i::LEFT, "WEST"_s}, {Vector2i::RIGHT, "OST"_s}});
    return value;
}

const Dictionary& FireCastleController::OUTSIDE_ONLY_ACTION_TEXTS() {
    static const Dictionary value = dict({{KEY_W, "WAFFE"_s}, {KEY_R, "RÜSTUNG"_s}, {KEY_I, "INVENTUR"_s}});
    return value;
}

const TypedArray<String>& FireCastleController::OUTSIDE_ONLY_LINES() {
    static const TypedArray<String> value = array_of<String>({"MACH DAS"_s, "DRAUSSEN!"_s});
    return value;
}

const TypedArray<String>& FireCastleController::LEAVE_MESSAGE_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU VERLÄSST"_s, "DIE BURG."_s});
    return value;
}

const String& FireCastleController::FIRE_RING_FLAG() {
    static const String value = FireCastleDialogueData::FIRE_RING_FLAG;
    return value;
}

const TypedArray<String>& FireCastleController::FIRE_LIZARD_MOUNT_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU SCHWINGST"_s, "DICH AUF DEN"_s, "RÜCKEN DER"_s, "FEUERECHSE!"_s});
    return value;
}

const Dictionary& FireCastleController::TALK_TARGET_LINES() {
    static const Dictionary value = dict(
        {{ROLE_GUARD, array_of<String>({"EINE WACHE "_s})},
         {ROLE_CASTELLAN, array_of<String>({"EINEN FEUER-"_s, "TEUFEL "_s})},
         {ROLE_STABLE_HAND, array_of<String>({"EINEN FEUER-"_s, "TEUFEL "_s})},
         {ROLE_FIRE_DEMON, array_of<String>({"DEN FEUERDÄMON"_s, "FULGAR "_s})}});
    return value;
}

void FireCastleController::_ready() {
    _ingame_screen = cast<IngameScreen>(get_node_or_null("IngameScreen"_s));
    if (_ingame_screen != nullptr) {
        Ref<Node2D> container = _ingame_screen->get_game_viewport_container();
        _tile_layer = cast<TileMapLayer>(container->get_node_or_null("TileLayer"_s));
        _actor_layer = cast<TileMapLayer>(container->get_node_or_null("ActorLayer"_s));
    }
    // Der NPC-Zyklus waehrend eines Gespraechs (GOSUB7) bleibt Sache des
    // Controllers -- der Renderer ruft ihn nur auf.
    _step_renderer->npc_turn_handler =
        method(this, &FireCastleController::_process_conversation_npc_turn, "_process_conversation_npc_turn"_s);
    _load_and_render();
    _round_timer->start();
}

Ref<CityMapData> FireCastleController::get_map_data() {
    return _map_data;
}

Ref<CityPlayerController> FireCastleController::get_player() {
    return _player;
}

Int FireCastleController::get_input_mode() {
    return _input_mode;
}

String FireCastleController::get_last_error() {
    return _last_error;
}

Dictionary FireCastleController::get_last_interacted_npc() {
    return _last_interacted_npc;
}

TypedArray<Ref<CityNPCRuntimeState>> FireCastleController::get_npc_runtime_states() {
    return _npc_states;
}

Ref<CityTurnResult> FireCastleController::get_last_turn_result() {
    return _last_turn_result;
}

Ref<RoundTimerService> FireCastleController::get_round_timer() {
    return _round_timer;
}

Ref<LavaHazardResult> FireCastleController::get_last_lava_result() {
    return _last_lava_result;
}

Ref<FireCastleDialogueData> FireCastleController::get_dialogue_data() {
    return _dialogue;
}

Ref<FireCastleConversation> FireCastleController::get_conversation() {
    return _conversation;
}

Ref<IngameScreen> FireCastleController::get_ingame_screen() {
    return _ingame_screen;
}

bool FireCastleController::is_transitioning_to_overworld() {
    return _is_transitioning;
}

// Wie bei DruidCottageController lebt hier nur der Editor-Hint-Schutz; die
// Logik steht in _advance_round_timer(), damit Tests sie ohne echten
// Engine-Frame aufrufen koennen.
void FireCastleController::_process(double delta) {
    if (Engine::is_editor_hint()) {
        return;
    }
    _advance_round_timer(delta);
}

// Der Zaehler laeuft NUR in der Bewegungsschleife.
//
// KORRIGIERT 2026-08-12: die Richtungsabfrage nach `K` zaehlte hier bisher
// mit und brach nach rund 8 Sekunden mit "NEIN" ab. Diesen Zeitablauf gibt
// es im Original nicht. Z. 250/252 lauten:
//
//   250 Z=Z+1:IFZ>499GOTO258
//   252 GETU$:IFU$=""GOTO252
//
// Z. 252 springt auf **sich selbst**, nicht auf die Zaehlzeile 250 -- `Z`
// wird beim Betreten genau einmal erhoeht und danach nie wieder. `Z>499` ist
// damit unerreichbar; Z. 258 ("NEIN") kommt ausschliesslich ueber eine
// Taste, die keine Richtung ist. Die Abfrage wartet also unbegrenzt.
//
// Byteweise geprueft (`... 89 32 35 32` = `GOTO252`) in `ddd.twnb.prg` und
// `ddd.twnj.prg`; alle dreizehn Ortstreiber (`twnb`-`twnl`, `twno`) tragen
// dieselbe Zeile. Siehe docs/original_idle_timer_and_conversation_extras.md
// Abschnitt 2.2.
void FireCastleController::_advance_round_timer(double delta) {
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

void FireCastleController::_load_and_render() {
    if (_tile_layer == nullptr || _actor_layer == nullptr) {
        _show_error("FireCastleController: TileLayer oder ActorLayer fehlt."_s);
        return;
    }
    if (!_catalog->load_default()) {
        _show_error(_catalog->last_error);
        return;
    }
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    _map_data = loader->load_path(MAP_PATH);
    if (_map_data == nullptr) {
        _show_error(loader->last_error);
        return;
    }
    Ref<FireCastleDialogueLoader> dialogue_loader = make<FireCastleDialogueLoader>();
    _dialogue = dialogue_loader->load_from_file();
    if (_dialogue == nullptr) {
        _show_error("Feuerburg-Dialogdaten konnten nicht geladen werden: %s"_s % dialogue_loader->last_error);
        return;
    }
    Ref<TileSet> tile_set = _renderer->build_tileset(
        _map_data->tile_size, FireCastleTileCatalog::ATLAS_PATH, FireCastleTileCatalog::TILE_COUNT,
        TileAtlasCatalog::ANIMATED_ROWS_PER_BLOCK, MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS());
    if (tile_set == nullptr) {
        _show_error(_renderer->last_error);
        return;
    }
    _tile_layer->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    _actor_layer->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    _tile_layer->tile_set = tile_set;
    _actor_layer->tile_set = tile_set;
    _tile_layer->position = Vector2(CityMapRenderer::SCREEN_ORIGIN);
    _actor_layer->position = Vector2(CityMapRenderer::SCREEN_ORIGIN);
    _actor_layer->z_index = 10;
    _remove_fire_lizard_if_already_taken();
    _player->configure(_map_data, _resolve_start_position());
    _initialize_npc_runtime_states();
    _bind_status_panel(_get_game_state());
    // `twno` Z. 25 faellt auf Z. 100 durch: der Rundenkopf laeuft EINMAL,
    // bevor die erste Taste gelesen wird -- die Wachen ziehen bereits, und
    // `SYS5440` zaehlt den Zug.
    _process_turn(CityTurnProcessor::ACTION_LOCATION_ENTERED);
    _draw();
    // Kein zusaetzlicher Cursor beim Laden -- IngameScreen startet bereits
    // mit einer wartenden "▶"-Zeile.
    _update_debug_text();
}

void FireCastleController::_initialize_npc_runtime_states() {
    _npc_states.clear();
    for (Dictionary npc : _map_data->get_npc_spawns()) {
        Ref<CityNPCRuntimeState> state = make<CityNPCRuntimeState>();
        state->configure_from_spawn(_map_data->city_id, npc);
        _npc_states.append(state);
    }
    _map_data->set_npc_runtime_states(_npc_states);
}

// Z. 25 setzt `X=17:Y=36`; eine bereits laufende lokale Position derselben
// Area hat Vorrang (Rueckkehr in denselben Ort).
Vector2i FireCastleController::_resolve_start_position() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr && game_state->is_in_location() && game_state->current_area_id == _map_data->area_id) {
        if (_map_data->is_inside(game_state->player_local_position)) {
            return game_state->player_local_position;
        }
    }
    return _map_data->get_entry_position();
}

void FireCastleController::_draw() {
    _renderer->draw(_tile_layer, _actor_layer, _map_data, _player->map_position, _catalog);
}

void FireCastleController::_unhandled_input(Ref<InputEvent> event) {
    if (_is_transitioning) {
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
            return;
        }
        case InputMode::CONVERSATION: {
            _handle_conversation_input(event);
            _consume_input();
            return;
        }
        case InputMode::AWAITING_PAGE_KEY: {
            _handle_page_key_input(event);
            _consume_input();
            return;
        }
        case InputMode::AWAITING_TALK_DIRECTION: {
            _handle_talk_direction_input(event);
            _consume_input();
            return;
        }
        case InputMode::LAVA_BURN:
        case InputMode::LAVA_DEATH: {
            _typed_keys->push(event);
            _consume_input();
            return;
        }
        case InputMode::MOVEMENT: {
            _handle_movement_mode_input(event);
            break;
        }
    }
}

void FireCastleController::_handle_movement_mode_input(Ref<InputEvent> event) {
    event = _held_step->filter(event);
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    // Entspricht `U$`: jede gelesene Taste ueberschreibt die Merkvariable,
    // Nicht-Richtungstasten loeschen sie damit (siehe _last_key_direction).
    // `U$` traegt die Taste auch dann, wenn die Kartenrandsperre unten sie
    // nicht in die Bewegung laesst -- Z. 120 liest sie vor Z. 126/127.
    _last_key_direction = _direction_from_input(event);
    if (_last_key_direction != Vector2i::ZERO && !_is_blocked_by_map_edge(_last_key_direction)) {
        _handle_movement_input(event);
        return;
    }
    if (KeyboardLayout::matches(key_event, KEY_K)) {
        _start_awaiting_talk_direction();
        _consume_input();
        return;
    }
    // Z. 122: die Leertaste loest denselben Zyklus aus wie der Zeitablauf.
    if (key_event->physical_keycode == KEY_SPACE) {
        _perform_wait(WAIT_ORIGIN_MANUAL);
        _consume_input();
        return;
    }
    Int outside_keycode = KeyboardLayout::command_keycode(key_event);
    if (OUTSIDE_ONLY_ACTION_TEXTS().has(outside_keycode)) {
        _reject_outside_only_action(OUTSIDE_ONLY_ACTION_TEXTS()[outside_keycode].to<String>());
        _consume_input();
        return;
    }
    // Z. 190: jede andere Taste.
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(UNKNOWN_KEY_TEXT);
    }
    _show_idle_cursor();
    _update_debug_text();
    _consume_input();
}

// Z. 126/127 -- die Randsperre, die `twno` als EINZIGER Ortstreiber hat:
//
//     126 IFU$=":"ANDX>.GOTO230
//     127 IFU$=";"ANDX<34GOTO234
//
// Alle anderen Treiber (`twnb`-`twnl`) schreiben dort `126 IFU$=":"GOTO230`.
// Steht der Spieler am west- oder ostlichen Kartenrand, faellt die Taste
// deshalb hier NICHT in die Bewegung, sondern durch bis Z. 190 -- der
// Richtungsname wird gar nicht erst gedruckt, und statt "BLOCKIERT!"
// erscheint "WIE BITTE..?".
//
// Beide Randspalten sind erreichbar: je neun begehbare Zellen (x=0 und
// x=34, Kachelwerte 7 und 10), vom Eingang aus zusammenhaengend.
//
// Nord und Sued haben KEINE solche Sperre -- dort greift die normale
// Kollisionspruefung aus Z. 211/220.
bool FireCastleController::_is_blocked_by_map_edge(Vector2i direction) {
    if (_map_data == nullptr) {
        return false;
    }
    if (direction == Vector2i::LEFT) {
        return _player->map_position.x <= 0;
    }
    if (direction == Vector2i::RIGHT) {
        return _player->map_position.x >= _map_data->width - 1;
    }
    return false;
}

// Z. 129-131 + 191: die Aktion wird zuerst benannt, dann abgelehnt. Anders
// als in der Druidenhuette bietet dieser Ort das Inventar bewusst NICHT als
// Erweiterung an -- hier gibt es einen expliziten Originaltext dagegen.
void FireCastleController::_reject_outside_only_action(String action_text) {
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(action_text);
        for (String line : OUTSIDE_ONLY_LINES()) {
            _ingame_screen->append_message_line(line, IngameScreen::PROMPT_COLOR());
        }
    }
    _show_idle_cursor();
    _update_debug_text();
}

// Z. 210-236: der Richtungsname wird IMMER zuerst an die Cursor-Zeile
// angehaengt, erst danach prueft das Original die Kollision und schreibt
// "BLOCKIERT!" (Z. 214) auf eine eigene, hellrote Zeile mit folgender
// Leerzeile.
void FireCastleController::_handle_movement_input(Ref<InputEvent> event) {
    Vector2i direction = _direction_from_input(event);
    if (direction == Vector2i::ZERO || _map_data == nullptr) {
        return;
    }
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(MOVEMENT_DIRECTION_NAMES()[direction].to<String>());
    }
    // Z. 210: der Blick nach Norden auf die Feuerechse wird VOR der
    // Kollisionspruefung abgefangen -- Kachel 18 ist sonst nicht begehbar.
    Vector2i target = _player->map_position + direction;
    if (direction == FIRE_LIZARD_MOUNT_DIRECTION && _map_data->is_inside(target) && _map_data->get_tile(target) == FIRE_LIZARD_TILE_VALUE) {
        _mount_fire_lizard(target);
        _consume_input();
        return;
    }
    String result = _player->try_move(direction);
    if (result == CityPlayerController::RESULT_BLOCKED) {
        if (_ingame_screen != nullptr) {
            _ingame_screen->append_message_line(IngameScreen::BLOCKED_MESSAGE_TEXT, IngameScreen::BLOCKED_MESSAGE_COLOR());
            _ingame_screen->push_blank_line();
        }
        _run_main_loop_round(CityTurnProcessor::ACTION_PLAYER_BLOCKED);
    } else {
        // Der Schrittklang der Feuerburg (`twno` Z. 6100, wortgleich mit den
        // elf anderen Ortstreibern):
        //
        //   6100 POKES+4,0:POKES+5,16:POKES+1,12:POKES+4,129:GOTO100
        //
        // Dasselbe Rauschen wie der Weltkartenschritt zu Fuss. Er haengt am
        // AUSGEFUEHRTEN Schritt -- der blockierte Zweig darueber geht im
        // Original ueber Z. 214 direkt zur Hauptschleife und ist stumm.
        OriginalAudioController::play_shared_event("location_step"_s);
        _update_game_state_local_position();
        _run_main_loop_round(
            result == CityPlayerController::RESULT_EXIT_REACHED ? CityTurnProcessor::ACTION_EXIT_REACHED
                                                                : CityTurnProcessor::ACTION_PLAYER_MOVED);
    }
    _update_debug_text();
    _consume_input();
}

// Ein Durchlauf der Original-Hauptschleife ab Z. 100: erst ziehen die
// Wachen (GOSUB7) und es wird neu gezeichnet, dann prueft Z. 102 die Lava
// unter dem Spieler, und erst danach erscheint in Z. 105 die frische
// Cursor-Zeile bzw. -- bei `Y=37` -- die Ausgangsfrage.
void FireCastleController::_run_main_loop_round(String action_type) {
    _process_turn(action_type);
    _draw();
    // Nr. 339: der Lavatod laeuft in der Zeit -- die Runde endet erst mit ihm.
    if (_apply_lava_cycles()) {
        return;
    }
    _finish_main_loop_round();
}

// Z. 105 (oder Z. 3300 bei `Y=37`): der Rest eines Hauptschleifendurchlaufs.
void FireCastleController::_finish_main_loop_round() {
    if (_map_data->is_exit(_player->map_position)) {
        // Z. 105 setzt den Cursor auf eine frische Zeile, BEVOR Z. 3300 mit
        // `{9D}  ` dessen Dreieck loescht und die Frage darunter schreibt.
        // Ohne diesen Schritt raeumt `set_message_log_line()` den eben
        // gedruckten Richtungsnamen weg statt der Cursorzeile
        // (Abweichung Nr. 279, vom neuen Pruefmass gemeldet).
        if (_ingame_screen != nullptr) {
            _ingame_screen->show_idle_cursor();
        }
        _start_exit_confirmation();
        return;
    }
    if (_ingame_screen != nullptr) {
        _ingame_screen->show_idle_cursor();
    }
    _round_timer->reset(WAIT_ORIGIN_ACTION);
}

// Z. 102/6200-6240: steht der Spieler ohne Feuerring auf Lava, verbrennt
// er, wird zurueckgeschoben -- und Z. 6240 springt zurueck an den
// Schleifenanfang, prueft also erneut. Landet der Rueckstoss wieder auf
// Lava, wiederholt sich alles.
//
// Gibt `true` zurueck, wenn der Spieler jetzt brennt -- dann beendet
// `_end_lava_round()` die Runde.
bool FireCastleController::_apply_lava_cycles() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr) {
        return false;
    }
    Ref<LavaHazardResult> result = [&] {
        const Int part1 = _map_data->get_tile(_player->map_position);
        const bool part2 = _has_fire_ring();
        const Int part3 = game_state->character->vitality;
        const Vector2i part4 = _player->map_position;
        const Vector2i part5 = _last_key_direction;
        return _lava_service->evaluate(part1, part2, part3, part4, part5);
    }();
    _last_lava_result = result;
    if (!result->triggered) {
        return false;
    }
    _begin_lava_burn(result);
    return true;
}

// Nr. 538: Z. 6200-6220. Die Figur steht als Brandzeichen auf dem Lavafeld,
// solange es zischt; die Vitalitaet aendert sich erst danach (Z. 6240
// `GOSUB10000`, im Todeszweig Z. 6300). Der Klang haengt sich an den
// Schrittklang an, statt ihn abzuschneiden.
void FireCastleController::_begin_lava_burn(Ref<LavaHazardResult> result) {
    _lava_result = result;
    _input_mode = InputMode::LAVA_BURN;
    OriginalAudioController::enqueue_shared_event(SOUND_LAVA_BURNS);
    _show_lava_line_entries(result->lines.slice(0, _first_death_line(result)));
    _mark_player_cell(BURNING_PLAYER_TILE);
    _timed_steps.clear();
    if (result->rescued) {
        _queue_timed_step(LAVA_BURN_LOOP_SECONDS, method(this, &FireCastleController::_begin_lava_death, "_begin_lava_death"_s));
    } else {
        _queue_timed_step(LAVA_BURN_SECONDS, method(this, &FireCastleController::_end_lava_round, "_end_lava_round"_s));
    }
    _run_next_timed_step();
}

// Z. 6230-6240: neue Vitalitaet (nach der Rettung Z. 6320 `POKE49230,30`),
// zurueckgeschoben, und die naechste Runde prueft das Feld erneut.
void FireCastleController::_end_lava_round() {
    Ref<LavaHazardResult> result = _lava_result;
    _lava_result = nullptr;
    _input_mode = InputMode::MOVEMENT;
    Ref<GameStateData> game_state = _get_game_state();
    if (result == nullptr || game_state == nullptr) {
        return;
    }
    game_state->character->vitality = result->vitality_after;
    game_state->character_updated.emit(game_state->character);
    if (_push_back_from_lava(result) && _apply_lava_cycles()) {
        return;
    }
    _finish_main_loop_round();
    _held_step->restart();
    _replay_typed_keys();
}

// Nr. 537/538: was waehrend des Brennens getippt wurde, liest Z. 120 danach.
void FireCastleController::_replay_typed_keys() {
    while (!_typed_keys->is_empty() && !_is_burning()) {
        if (!is_inside_tree() || _is_transitioning) {
            _typed_keys->clear();
            return;
        }
        _unhandled_input(_typed_keys->take());
    }
}

bool FireCastleController::_is_burning() {
    return _input_mode == InputMode::LAVA_BURN || _input_mode == InputMode::LAVA_DEATH;
}

// Wo hinter "VERBRENNT DICH!" der Todesrahmen beginnt.
Int FireCastleController::_first_death_line(Ref<LavaHazardResult> result) {
    for (Int index = 0, index_end = result->lines.size(); index < index_end; ++index) {
        if (to_string(result->lines[index].get("role"_s, ""_s)) == LavaHazardService::LINE_ROLE_DEATH_FRAME) {
            return index;
        }
    }
    return result->lines.size();
}

bool FireCastleController::_push_back_from_lava(Ref<LavaHazardResult> result) {
    if (result->push_back_direction == Vector2i::ZERO) {
        return false;
    }
    _player->map_position = result->position_after;
    // Z. 6240 `GOTO6100`: der Schrittklang kommt ein zweites Mal (Nr. 538).
    OriginalAudioController::play_shared_event("location_step"_s);
    _update_game_state_local_position();
    _process_turn(CityTurnProcessor::ACTION_PLAYER_MOVED);
    _draw();
    return true;
}

// Nr. 339: Z. 6300-6324 in der Zeit des Originals. Bis "DU BIST TOT!" steht
// alles sofort da (die Vitalitaet zeigt 0, Z. 6300 `PRINT…"00"`), dann:
//
//   Pause, das Feuer breitet sich aus (151 Zellen), die Karte kommt zurueck,
//   Pause -- "ODER DOCH NICHT?" -- Pause -- "DU FUEHLST EINE STARKE
//   MAGIE...", Blitz und Klang -- "DIE MAGIE DES FEUERDAEMONS RETTET DICH."
//
// Die Pausen stehen jeweils VOR der naechsten Leerzeile (`SYS5681:SYS5681`
// in Z. 6306/6310/6320); die Zeilen selbst bleiben die des
// LavaHazardService.
void FireCastleController::_begin_lava_death() {
    Ref<LavaHazardResult> result = _lava_result;
    _input_mode = InputMode::LAVA_DEATH;
    Ref<GameStateData> game_state = _get_game_state();
    game_state->character->vitality = 0;
    game_state->character_updated.emit(game_state->character);
    TypedArray<Dictionary> lines = result->lines;
    // Nr. 341: bis einschliesslich der Unterkante des Todesrahmens.
    Int death_at = 0;
    for (Int index = 0, index_end = lines.size(); index < index_end; ++index) {
        String role = to_string(lines[index].get("role"_s, ""_s));
        if (role == LavaHazardService::LINE_ROLE_DEATH || role == LavaHazardService::LINE_ROLE_DEATH_FRAME) {
            death_at = index;
        }
    }
    _show_lava_line_entries(lines.slice(_first_death_line(result), death_at + 1));
    _mark_player_cell(BURNED_PLAYER_TILE);
    _timed_steps.clear();
    Int stage = 0;
    for (Dictionary entry : lines.slice(death_at + 1)) {
        if (to_string(entry.get("role"_s, ""_s)) == LavaHazardService::LINE_ROLE_BLANK) {
            _queue_lava_stage(stage);
            stage += 1;
        }
        _queue_timed_step(
            0.0, method(this, &FireCastleController::_show_lava_line_entries, "_show_lava_line_entries"_s).bind(array({entry})));
    }
    _queue_timed_step(0.0, method(this, &FireCastleController::_end_lava_round, "_end_lava_round"_s));
    _run_next_timed_step();
}

// Was vor der n-ten Leerzeile nach "DU BIST TOT!" geschieht.
void FireCastleController::_queue_lava_stage(Int stage) {
    switch (stage) {
        case 0: {
            _queue_timed_step(LAVA_DEATH_PAUSE_SECONDS, Callable());
            for (Int _cell = 0; _cell < LAVA_SPREAD_CELLS; ++_cell) {
                _queue_timed_step(LAVA_SPREAD_STEP_SECONDS, method(this, &FireCastleController::_spread_fire, "_spread_fire"_s));
            }
            // Z. 6306 `POKE2,20:SYS5782:SYS4361` -- die Karte kommt zurueck.
            _queue_timed_step(0.0, method(this, &FireCastleController::_redraw_without_player, "_redraw_without_player"_s));
            _queue_timed_step(LAVA_DEATH_PAUSE_SECONDS, Callable());
            break;
        }
        case 1: {
            _queue_timed_step(LAVA_DEATH_PAUSE_SECONDS, Callable());
            break;
        }
        case 2: {
            // Z. 6314/6316. `K=5` wie bisher (Abweichung Nr. 148).
            _queue_timed_step(0.0, lambda(this, [=, this]() mutable -> void {
                                  OriginalAudioController::play_shared_event_chain(
                                      array_of<String>({SOUND_DEMON_REVIVES}), dict({{"K"_s, 5}}));
                              }));
            _queue_timed_step(DEMON_FLASH_SECONDS, Callable());
            break;
        }
    }
}

void FireCastleController::_queue_timed_step(double wait_seconds, Callable action) {
    _timed_steps.append(dict({{"wait"_s, wait_seconds}, {"action"_s, action}}));
}

// Ohne SceneTree (und in Tests ueber finish_timed_steps_for_test()) laeuft
// alles ohne Wartezeit durch.
//
// Eine Aktion darf selbst neue Schritte einreihen und starten: laeuft der
// Zeitgeber schon wieder, hoert die aeussere Schleife auf.
void FireCastleController::_run_next_timed_step() {
    while (!_timed_steps.is_empty() && (_step_timer == nullptr || _step_timer->is_stopped())) {
        Dictionary step = _timed_steps[0];
        double wait = to_float(step["wait"_s]);
        if (wait > 0.0 && is_inside_tree()) {
            _timed_steps[0].set("wait"_s, 0.0);
            _start_step_timer(wait);
            return;
        }
        _timed_steps.pop_front();
        Callable action = step["action"_s].to<Callable>();
        if (action.is_valid()) {
            action.call();
        }
    }
}

void FireCastleController::_start_step_timer(double seconds) {
    if (_step_timer == nullptr) {
        _step_timer = make<Timer>();
        _step_timer->one_shot = true;
        _step_timer->timeout.connect(method(this, &FireCastleController::_run_next_timed_step, "_run_next_timed_step"_s));
        add_child(_step_timer);
    }
    _step_timer->start(seconds);
}

// Nur fuer Tests: die laufende Folge ohne Wartezeit zu Ende bringen.
void FireCastleController::finish_timed_steps_for_test() {
    while (!_timed_steps.is_empty()) {
        skip_timed_wait_for_test();
    }
}

// Nur fuer Tests: die gerade laufende Wartezeit ueberspringen.
void FireCastleController::skip_timed_wait_for_test() {
    if (_step_timer != nullptr) {
        _step_timer->stop();
    }
    _run_next_timed_step();
}

// Nur fuer Tests: wie viele Schritte noch ausstehen.
Int FireCastleController::get_pending_timed_steps() {
    return _timed_steps.size();
}

void FireCastleController::_mark_player_cell(Int tile) {
    if (_actor_layer == nullptr || _tile_layer == nullptr) {
        return;
    }
    Vector2i cell = _player->map_position - _renderer->viewport_origin;
    _actor_layer->erase_cell(cell);
    _tile_layer->set_cell(cell, CityMapRenderer::SOURCE_ID, _catalog->get_atlas_coords(_map_data->city_id, tile));
}

void FireCastleController::_spread_fire() {
    if (_tile_layer == nullptr) {
        return;
    }
    Int index = _lava_rng->randi_range(0, CityMapRenderer::VIEWPORT_SIZE.x * CityMapRenderer::VIEWPORT_SIZE.y - 1);
    Int width = CityMapRenderer::VIEWPORT_SIZE.x;
    Vector2i cell = Vector2i(imod(index, width), floori(double(index) / double(width)));
    _tile_layer->set_cell(cell, CityMapRenderer::SOURCE_ID, _catalog->get_atlas_coords(_map_data->city_id, LAVA_SPREAD_TILE));
}

// Z. 6306 laedt die Karte neu; die Figur kommt erst mit dem naechsten
// Durchlauf von Z. 100 zurueck.
void FireCastleController::_redraw_without_player() {
    _draw();
    if (_actor_layer != nullptr) {
        _actor_layer->erase_cell(_player->map_position - _renderer->viewport_origin);
    }
}

void FireCastleController::_show_lava_line_entries(Array entries) {
    if (_ingame_screen == nullptr) {
        return;
    }
    for (Variant line : entries) {
        String text = to_string(invoke(line, "get"_s, "text"_s, ""_s));
        Color color = _color_for_lava_role(to_string(invoke(line, "get"_s, "role"_s, ""_s)));
        // Nr. 341: Z. 6302 -- Rahmen weiss, "DU BIST TOT!" gelb.
        if (truthy(invoke(line, "has"_s, "inset_start"_s))) {
            _ingame_screen->append_message_line_with_inset(
                text, IngameScreen::DEFAULT_MESSAGE_COLOR, to_int(line["inset_start"_s]), to_int(line["inset_end"_s]), color);
        } else {
            _ingame_screen->append_message_line(text, color);
        }
    }
}

// Original-Farbsteuerbytes aus Z. 6200/6300/6302/6310/6322.
Color FireCastleController::_color_for_lava_role(String role) {
    if (role == LavaHazardService::LINE_ROLE_DEATH || role == LavaHazardService::LINE_ROLE_TWIST) {
        return IngameScreen::PROMPT_COLOR();
    } else if (role == LavaHazardService::LINE_ROLE_DEATH_FRAME) {
        return IngameScreen::DEFAULT_MESSAGE_COLOR;
    }
    return IngameScreen::BLOCKED_MESSAGE_COLOR();
}

bool FireCastleController::_has_fire_ring() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->game_flag_state == nullptr) {
        return false;
    }
    return truthy(game_state->game_flag_state->get_value(FIRE_RING_FLAG()));
}

// Z. 2500-2520: kein Gespraech, keine Nachfrage -- der Schritt nach Norden
// auf die weisse Feuerechse setzt den Transportmodus und leert ihre Kachel.
// Danach fliegt sie mit dem Spieler nach Sueden, erst dann ist die Burg
// verlassen.
void FireCastleController::_mount_fire_lizard(Vector2i lizard_position) {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr) {
        game_state->set_travel_mode(WorldTileTypes::TravelMode::FLIGHT);
        if (game_state->game_flag_state != nullptr) {
            game_state->game_flag_state->set_flag(FLIGHT_MOUNT_FLAG, true);
        }
    }
    _clear_fire_lizard_tile(lizard_position);
    // Z. 2500 `POKE892,11:SYS4361`: die Figur verschwindet, die Echse steht
    // bis zum ersten Flugbild noch ein Feld weiter oben.
    if (_actor_layer != nullptr) {
        _actor_layer->erase_cell(_player->map_position - _renderer->viewport_origin);
    }
    if (_ingame_screen != nullptr) {
        for (String line : FIRE_LIZARD_MOUNT_LINES()) {
            _ingame_screen->append_message_line(line, IngameScreen::PROMPT_COLOR());
        }
    }
    _input_mode = InputMode::LIZARD_FLIGHT;
    _timed_steps.clear();
    for (Int frame = 0; frame < LIZARD_FLIGHT_FRAMES; ++frame) {
        Vector2i position = _player->map_position + Vector2i(0, frame);
        _queue_timed_step(
            LIZARD_FLIGHT_STEP_SECONDS,
            method(this, &FireCastleController::_show_lizard_flight_frame, "_show_lizard_flight_frame"_s).bind(frame, position));
    }
    _queue_timed_step(0.0, method(this, &FireCastleController::_leave_to_overworld, "_leave_to_overworld"_s));
    _update_debug_text();
    _run_next_timed_step();
}

// Z. 2506 der Klang bei jedem vierten Bild, Z. 2510 das Bild selbst.
void FireCastleController::_show_lizard_flight_frame(Int frame, Vector2i position) {
    if (imod(frame, MOUNT_LIZARD_SOUND_EVERY) == 0) {
        OriginalAudioController::play_shared_event_chain(array_of<String>({SOUND_MOUNT_LIZARD}));
    }
    _player->map_position = position;
    _draw();
    if (_actor_layer != nullptr) {
        _actor_layer->set_cell(
            position - _renderer->viewport_origin, CityMapRenderer::SOURCE_ID,
            _catalog->get_atlas_coords(_map_data->city_id, FIRE_LIZARD_TILE_VALUE));
    }
}

// Z. 2500 `POKE7153,11` bzw. Z. 2 beim erneuten Betreten: die Echse
// verschwindet dauerhaft von der Karte.
void FireCastleController::_clear_fire_lizard_tile(Vector2i lizard_position) {
    if (_map_data == nullptr || !_map_data->is_inside(lizard_position)) {
        return;
    }
    _map_data->tiles[lizard_position.y].set(lizard_position.x, 11);
    _map_data->collision_grid[lizard_position.y].set(lizard_position.x, "walkable"_s);
}

// Z. 2: `IFPEEK(49161)<255THENPOKE7153,11` -- wer die Echse geholt hat,
// findet sie beim naechsten Besuch nicht wieder.
void FireCastleController::_remove_fire_lizard_if_already_taken() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->game_flag_state == nullptr) {
        return;
    }
    if (!truthy(game_state->game_flag_state->get_value(FLIGHT_MOUNT_FLAG))) {
        return;
    }
    for (Int cell = 0, cell_end = _map_data->height * _map_data->width; cell < cell_end; ++cell) {
        Vector2i position = Vector2i(imod(cell, _map_data->width), idiv(cell, _map_data->width));
        if (_map_data->get_tile(position) == FIRE_LIZARD_TILE_VALUE) {
            _clear_fire_lizard_tile(position);
        }
    }
}

// Fuer Aktionen ohne eigenen Bewegungsschritt (WARTEN, abgelehnte Aktionen,
// unbekannte Taste, abgebrochene Ansprache): erst Wachenzyklus, dann Lava,
// dann Cursor -- dieselbe Reihenfolge wie in Z. 100-105.
void FireCastleController::_show_idle_cursor() {
    _run_main_loop_round(CityTurnProcessor::ACTION_WAIT);
}

// Z. 200: "WARTEN..." haengt sich wie ein Richtungsname an die Cursor-Zeile
// an, danach laeuft ein ganz normaler Hauptschleifendurchlauf. Leertaste
// (Z. 122) und Zeitablauf (Z. 110) fuehren auf exakt dieselbe Zeile --
// `origin` dient nur der Debug-/Testunterscheidung.
void FireCastleController::_perform_wait(String origin) {
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(WAIT_MESSAGE);
    }
    _run_main_loop_round(CityTurnProcessor::ACTION_WAIT);
    _round_timer->reset(origin);
    _update_debug_text();
}

// `twno` Z. 100 traegt denselben Rundenkopf wie die Staedte, inklusive
// `SYS5440` -- die Feuerburg zaehlt den Zugzaehler seit 2026-08-17 mit
// (siehe CityTurnProcessor).
void FireCastleController::_process_turn(String action_type) {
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

// Z. 240: "KOMMUNIZIERE" wird an die laufende Cursor-Zeile angehaengt,
// danach folgt die gelbe Richtungsabfrage mit weissem Cursor.
void FireCastleController::_start_awaiting_talk_direction() {
    _input_mode = InputMode::AWAITING_TALK_DIRECTION;
    _round_timer->reset(WAIT_ORIGIN_ACTION);
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(TALK_COMMAND_TEXT);
        _ingame_screen->show_input_prompt(TALK_DIRECTION_PROMPT, IngameScreen::PROMPT_COLOR());
    }
    _update_debug_text();
}

// Z. 258 `PRINT"NEIN{13}":SYS5681:Z=0:GOTO100` -- erreichbar nur ueber eine
// Taste, die keine der vier Richtungen ist (der Zaehler in Z. 250 laeuft
// nie hoch). Genau dieser Aufrufer fehlte; `GOTO100` zieht dabei einen Zug.
void FireCastleController::_abort_talk_direction() {
    _input_mode = InputMode::MOVEMENT;
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(TALK_DIRECTION_TIMEOUT_TEXT);
        _ingame_screen->push_blank_line();
    }
    _show_idle_cursor();
    _update_debug_text();
}

// Z. 254-297: Richtung anhaengen, Ziel-NPC bestimmen, bei H=0 hellrot
// "KEINE ANTWORT!", sonst die Anrede ausgeben.
void FireCastleController::_handle_talk_direction_input(Ref<InputEvent> event) {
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
    // Auch diese Richtungstaste landet im Original in `U$` und bestimmt
    // damit die Rueckstossrichtung eines folgenden Lava-Zyklus.
    _last_key_direction = direction;
    _input_mode = InputMode::MOVEMENT;
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(TALK_DIRECTION_NAMES()[direction].to<String>());
    }
    Dictionary npc = _map_data->get_npc_at(_player->map_position + direction);
    if (npc.is_empty()) {
        if (_ingame_screen != nullptr) {
            _ingame_screen->append_message_line(NO_ANSWER_TEXT, IngameScreen::BLOCKED_MESSAGE_COLOR());
            _ingame_screen->push_blank_line();
        }
        _show_idle_cursor();
        _update_debug_text();
        return;
    }
    _last_interacted_npc = npc;
    // Abweichung Nr. 267: Z. 260 beendet die Richtungszeile mit `SYS5681`,
    // Z. 280 (`SYS5681:PRINT"{9F}DU SPRICHST{13}"`) schiebt einen ZWEITEN
    // Umbruch davor -- dazwischen bleibt eine Zeile leer. Die Gegenprobe
    // ist der Zweig darueber: Z. 279 (`KEINE ANTWORT!`) druckt ohne eigenen
    // Umbruch und steht direkt unter der Richtungszeile.
    if (_ingame_screen != nullptr) {
        _ingame_screen->push_blank_line();
    }
    _show_talk_intro(to_string(npc.get("role"_s, ""_s)));
    _begin_conversation(to_string(npc.get("role"_s, ""_s)));
}

// Z. 280-297. Die Anrede ist im Original zweizeilig aufgebaut: "DU
// SPRICHST" (cyan), dann die Zielbezeichnung, an deren letzte Zeile "AN."
// direkt angehaengt wird ("EINE WACHE " + "AN.").
void FireCastleController::_show_talk_intro(String role) {
    if (_ingame_screen == nullptr) {
        return;
    }
    _ingame_screen->append_message_line(TALK_INTRO_TEXT, IngameScreen::CYAN_MESSAGE_COLOR());
    Array target_lines = TALK_TARGET_LINES().get(role, Array()).to<Array>();
    for (Int index = 0, index_end = target_lines.size(); index < index_end; ++index) {
        String line = to_string(target_lines[index]);
        if (index == target_lines.size() - 1) {
            line += TALK_INTRO_SUFFIX;
        }
        _ingame_screen->append_message_line(line, IngameScreen::CYAN_MESSAGE_COLOR());
    }
}

void FireCastleController::_begin_conversation(String role) {
    if (_dialogue == nullptr) {
        // Ohne Dialogdaten bleibt es bei der Anrede -- Ladefehler stehen in
        // get_last_error().
        _show_idle_cursor();
        _update_debug_text();
        return;
    }
    _conversation = [&] {
        const Ref<FireCastleDialogueData> part1 = _dialogue;
        const String part2 = role;
        const Ref<GameStateData> part3 = _get_game_state();
        const Dictionary part4 = _dialogue_conditions();
        return make<FireCastleConversation>(part1, part2, part3, part4);
    }();
    if (!_conversation->character_state_changed.is_connected(
            method(this, &FireCastleController::_on_character_state_changed, "_on_character_state_changed"_s))) {
        _conversation->character_state_changed.connect(
            method(this, &FireCastleController::_on_character_state_changed, "_on_character_state_changed"_s));
    }
    _input_mode = InputMode::CONVERSATION;
    _pending_steps = _conversation->start();
    _render_pending_steps();
}

// Die vier Original-PEEKs, die das Gespraech liest (Z. 405/408/2004/2200/2290).
Dictionary FireCastleController::_dialogue_conditions() {
    Ref<GameStateData> game_state = _get_game_state();
    Ref<GameFlagState> flags = game_state != nullptr ? game_state->game_flag_state : Ref<GameFlagState>(nullptr);
    return dict(
        {{"kroloc_alive"_s, flags == nullptr || !truthy(flags->get_value(KROLOC_DEFEATED_FLAG))},
         {"fire_lizard_present"_s, _map_data != nullptr && _map_data->get_tile(FIRE_LIZARD_CELL) == FIRE_LIZARD_TILE_VALUE},
         {"has_fire_ring"_s, _has_fire_ring()},
         {"fire_lizard_taken"_s, flags != nullptr && truthy(flags->get_value(FLIGHT_MOUNT_FLAG))}});
}

void FireCastleController::_on_character_state_changed() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr && game_state->character != nullptr) {
        game_state->character_updated.emit(game_state->character);
    }
}

// Z. 900-940: die Schluesselworteingabe nimmt vier Buchstaben, die Ruecktaste
// und Enter (leere Eingabe = "WIED"); waehrend einer J/N-Frage zaehlen nur
// "J" und "N".
void FireCastleController::_handle_conversation_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo || _conversation == nullptr) {
        return;
    }
    if (_conversation->is_awaiting_yes_no) {
        if (KeyboardLayout::matches(key_event, KEY_J)) {
            _pending_steps = _conversation->handle_yes_no(true);
        } else if (KeyboardLayout::matches(key_event, KEY_N)) {
            _pending_steps = _conversation->handle_yes_no(false);
        } else {
            return;
        }
        _render_pending_steps();
        return;
    }
    if (key_event->physical_keycode == KEY_BACKSPACE) {
        _conversation->handle_backspace();
        _redraw_keyword_input();
        return;
    }
    if (key_event->physical_keycode == KEY_ENTER || key_event->physical_keycode == KEY_KP_ENTER) {
        _pending_steps = _conversation->handle_enter();
        _render_pending_steps();
        return;
    }
    String letter = _letter_from_key_event(key_event);
    if (letter == ""_s) {
        return;
    }
    // Z. 930: der getippte Buchstabe erscheint sofort, der Cursor rueckt eine
    // Stelle weiter -- die Anzeige entsteht deshalb VOR der Auswertung.
    if (_conversation->input_buffer.length() < 4) {
        _redraw_keyword_input(letter);
    }
    _pending_steps = _conversation->handle_letter(letter);
    _render_pending_steps();
}

// Z. 960: ein Seitenumbruch wartet auf eine beliebige Taste.
//
// Ohne Leerzeile -- Z. 960 endet selbst auf `SYS5681` (Abweichung Nr. 270,
// Begruendung in `CityController._handle_page_key_input()`). Wo `twno` eine
// zweite hat (Z. 2042 und Z. 2212), setzt sie `FireCastleConversation`.
void FireCastleController::_handle_page_key_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    _input_mode = InputMode::CONVERSATION;
    _render_pending_steps();
}

// **Im Gespraech zieht in Burg Fulgar gar nichts** (Abweichung Nr. 141).
// `twno` Z. 800 ist nur `GOSUB999:PRINT"{9E}DER ";` -- kein `GOSUB7`, kein
// `SYS5440`. `GOSUB7` steht in `twno` genau EINMAL, in Z. 100.
//
// Bis zum 2026-08-21 rief diese Methode `_process_turn(ACTION_WAIT)`, und
// der Kommentar darueber behauptete "die Wachen ziehen auch waehrend des
// Gespraechs weiter". Das gilt fuer die Druidenhuette (`twnb` Z. 950 ruft
// `GOSUB300`), nicht fuer Burg Fulgar -- eine Regel des einen Ortes, auf
// den anderen uebertragen. Sie bleibt als leerer Haken stehen, damit die
// Schrittfolge des Gespraechs unveraendert bleibt.
void FireCastleController::_process_conversation_npc_turn() {}

void FireCastleController::_redraw_keyword_input(String extra_letter) {
    if (_ingame_screen == nullptr || _conversation == nullptr) {
        return;
    }
    _ingame_screen->set_input_line(IngameScreen::MOVEMENT_CURSOR + _conversation->input_buffer + extra_letter);
}

// Arbeitet die Ausgabefolge des Originals ab, bis ein Schritt auf eine
// Eingabe wartet (Seitenumbruch, J/N-Frage, Schluesselwortabfrage) oder das
// Gespraech endet -- genau wie die Original-BASIC-Zeilen zwischen zwei
// `GET`-Schleifen am Stueck ausgegeben werden. Die Abbildung Schritt ->
// Farbe/Wartezustand steht gemeinsam in LocationDialogueRenderer.
void FireCastleController::_render_pending_steps() {
    switch (_step_renderer->render(_ingame_screen, _pending_steps)) {
        case LocationDialogueRenderer::Pause::PAGE_KEY: {
            _input_mode = InputMode::AWAITING_PAGE_KEY;
            break;
        }
        case LocationDialogueRenderer::Pause::SINGLE_KEY:
        case LocationDialogueRenderer::Pause::KEYWORD: {
            _input_mode = InputMode::CONVERSATION;
            break;
        }
        case LocationDialogueRenderer::Pause::ENDED: {
            _input_mode = InputMode::MOVEMENT;
            _conversation = nullptr;
            _show_idle_cursor();
            break;
        }
    }
    _update_debug_text();
}

// Der getippte Buchstabe -- **das Zeichen auf der Taste**, nicht die
// US-QWERTY-Position (Abweichung Nr. 264). Bis zum 2026-09-06 stand hier
// `char(key_event.physical_keycode)`, und auf einem deutschen Layout wurde
// daraus bei `Z` ein `Y`.
String FireCastleController::_letter_from_key_event(Ref<InputEventKey> key_event) {
    return KeyboardLayout::letter_from(key_event);
}

// Z. 105/3300: das Original prueft `Y=37` am Anfang des naechsten
// Schleifendurchlaufs, also nach dem Wachenzyklus. Die drei Zeilen der
// Frage stehen so in der Quelle und werden deshalb nicht dem
// zeichenbasierten Umbruch des Textfensters ueberlassen.
void FireCastleController::_start_exit_confirmation() {
    _input_mode = InputMode::EXIT_CONFIRMATION;
    if (_ingame_screen == nullptr) {
        return;
    }
    TypedArray<String> lines = _map_data->get_exit_prompt_lines(_player->map_position);
    // Abweichung Nr. 279: `Z. 3300` faengt mit `PRINT"{9D}  {13}"` an und
    // macht damit aus der frischen Cursorzeile (Z. 105) eine LEERZEILE.
    // Burg Fulgar hatte den Inline-Cursor schon, aber nicht diese Zeile --
    // Nr. 265 war am 2026-09-06 nur in `city_controller` gebaut worden.
    _ingame_screen->set_message_log_line(IngameScreen::MESSAGE_LOG_LINE_COUNT - 1, ""_s);
    for (String line : lines) {
        _ingame_screen->append_message_line(line, IngameScreen::PROMPT_COLOR());
    }
    // Z. 970: ein Leerzeichen hinter der Frage, dahinter der weisse Cursor.
    _ingame_screen->begin_inline_input();
}

// Z. 3301/6000 + GOSUB970/999: die gedrueckte Taste erscheint hinter der
// Frage, danach eine Leerzeile.
void FireCastleController::_handle_exit_confirmation(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    if (!KeyboardLayout::matches(key_event, KEY_J) && !KeyboardLayout::matches(key_event, KEY_N)) {
        return;
    }
    bool confirmed = KeyboardLayout::matches(key_event, KEY_J);
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(confirmed ? "J"_s : "N"_s);
        _ingame_screen->push_blank_line();
    }
    if (confirmed) {
        _leave_to_overworld();
        return;
    }
    _input_mode = InputMode::MOVEMENT;
    if (_ingame_screen != nullptr) {
        // Z. 999 rueckt zweimal vor, der Zugkopf noch einmal (Nr. 470).
        _ingame_screen->push_blank_line();
    }
    _player->step_back_from_exit();
    _update_game_state_local_position();
    // `twno` Z. 3301 `IFU$="N"THENY=Y-1:GOTO100` -- der Rueckschritt laeuft
    // in den Rundenkopf (Abweichung Nr. 140). Das Buchstabenecho darueber
    // war hier als einzigem Ort schon richtig. Den Zug (Nr. 471: genau
    // einen) zieht _show_idle_cursor().
    _show_idle_cursor();
    _update_debug_text();
}

void FireCastleController::_leave_to_overworld() {
    if (_is_transitioning) {
        return;
    }
    if (_ingame_screen != nullptr) {
        // Z. 6000 `SYS5681` rueckt noch einmal vor (Nr. 465).
        _ingame_screen->push_blank_line();
        for (String line : LEAVE_MESSAGE_LINES()) {
            _ingame_screen->append_message_line(line, IngameScreen::BLOCKED_MESSAGE_COLOR());
        }
    }
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr) {
        game_state->leave_location();
    }
    _is_transitioning = true;
    LocationFarewellPause::change_scene_after_pause(Ref<FireCastleController>(this), WORLD_MAP_SCENE_PATH);
}

void FireCastleController::_update_game_state_local_position() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr) {
        game_state->player_local_position = _player->map_position;
    }
}

void FireCastleController::_bind_status_panel(Ref<GameStateData> game_state) {
    if (_ingame_screen == nullptr) {
        return;
    }
    Ref<DddPlayerStatusPanel> status_panel = _ingame_screen->get_status_panel();
    if (status_panel != nullptr) {
        status_panel->bind_game_state(game_state);
    }
}

Vector2i FireCastleController::_direction_from_input(Ref<InputEvent> event) {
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

bool FireCastleController::_is_debug_toggle_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    return key_event != nullptr && key_event->pressed && !key_event->echo && key_event->physical_keycode == KEY_F3;
}

void FireCastleController::_toggle_debug_overlay() {
    if (_ingame_screen == nullptr) {
        return;
    }
    _ingame_screen->set_debug_visible(!_ingame_screen->is_debug_visible());
    _update_debug_text();
}

void FireCastleController::_consume_input() {
    Ref<Viewport> viewport = get_viewport();
    if (viewport != nullptr) {
        viewport->set_input_as_handled();
    }
}

Ref<GameStateData> FireCastleController::_get_game_state() {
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

void FireCastleController::_update_debug_text() {
    if (_ingame_screen == nullptr || !_ingame_screen->is_debug_visible() || _map_data == nullptr) {
        return;
    }
    Ref<GameStateData> game_state = _get_game_state();
    Int tile_id = _map_data->is_inside(_player->map_position) ? _map_data->get_tile(_player->map_position) : -1;
    Dictionary npc = _map_data->get_npc_at(_player->map_position);
    _ingame_screen->set_debug_text("\n"_s.join(
        PackedStringArray::of(
            {"DEBUG (F3)"_s,
             BootDebugFormatter::format_block(game_state),
             "location_id: %s"_s % LOCATION_ID,
             "Area-ID: %d"_s % _map_data->area_id,
             "Karte: %dx%d"_s % array({_map_data->width, _map_data->height}),
             "Spieler: %s"_s % _player->map_position,
             "Tile-ID: %d"_s % tile_id,
             "Kollision: %s"_s % _map_data->get_collision(_player->map_position),
             "Viewport: %s"_s % _renderer->viewport_origin,
             "Ausgang: %s"_s % _map_data->is_exit(_player->map_position),
             "NPC-ID: %s"_s % to_string(npc.get("npc_id"_s, ""_s)),
             "letzte Ansprache: %s"_s % to_string(_last_interacted_npc.get("npc_id"_s, ""_s)),
             "Gespraech: %s"_s % _format_conversation_debug(),
             "Eingabemodus: %s"_s % _input_mode,
             "letzte Richtungstaste: %s"_s % _last_key_direction,
             "Feuerring: %s"_s % _has_fire_ring(),
             "Lava zuletzt: %s"_s % _format_lava_debug(),
             "Wachenzyklus: %d"_s % _turn_processor->turn_index,
             "Leerlauf: %.1f/%.1f"_s % array({_round_timer->elapsed_seconds, _round_timer->duration_seconds}),
             "Pending-Transition: %s"_s % _is_transitioning})));
}

String FireCastleController::_format_conversation_debug() {
    if (_conversation == nullptr) {
        return ""_s;
    }
    return "Rolle=%s aktiv=%s J/N=%s Puffer='%s' Szene=%s offen=%d"_s
           % array(
               {_conversation->role, _conversation->is_active, _conversation->is_awaiting_yes_no, _conversation->input_buffer,
                _conversation->current_scene_id, _pending_steps.size()});
}

String FireCastleController::_format_lava_debug() {
    if (_last_lava_result == nullptr) {
        return ""_s;
    }
    return "ausgeloest=%s %d->%d gerettet=%s Rueckstoss=%s"_s
           % array(
               {_last_lava_result->triggered, _last_lava_result->vitality_before, _last_lava_result->vitality_after,
                _last_lava_result->rescued, _last_lava_result->push_back_direction});
}

void FireCastleController::_show_error(String message) {
    _last_error = message;
    push_error(message);
    if (_ingame_screen != nullptr) {
        _ingame_screen->show_message(message);
    }
}

static const ClassBinder<FireCastleController> binder_FireCastleController(
    "FireCastleController", "res://scripts/fire_castle/fire_castle_controller.gd", [](ClassInfo& c) {
        c.constant("LEAVE_MESSAGE_LINES", [] { return Variant(FireCastleController::LEAVE_MESSAGE_LINES()); });
        c.constant("InputMode", [] { return Variant(FireCastleController::InputMode::dictionary()); });
        c.field("_ingame_screen", &FireCastleController::_ingame_screen);
        c.field("_tile_layer", &FireCastleController::_tile_layer);
        c.field("_map_data", &FireCastleController::_map_data);
        c.field("_player", &FireCastleController::_player);
        c.field("_turn_processor", &FireCastleController::_turn_processor);
        c.field("_held_step", &FireCastleController::_held_step);
        c.field("_typed_keys", &FireCastleController::_typed_keys);
        c.field("_step_renderer", &FireCastleController::_step_renderer);
        c.field("_input_mode", &FireCastleController::_input_mode);
        c.field("_is_transitioning", &FireCastleController::_is_transitioning);
        c.method("get_map_data", &FireCastleController::get_map_data);
        c.method("get_player", &FireCastleController::get_player);
        c.method("get_input_mode", &FireCastleController::get_input_mode);
        c.method("get_round_timer", &FireCastleController::get_round_timer);
        c.method("get_ingame_screen", &FireCastleController::get_ingame_screen);
        c.method("_advance_round_timer", &FireCastleController::_advance_round_timer);
        c.method("_replay_typed_keys", &FireCastleController::_replay_typed_keys);
        c.method("_leave_to_overworld", &FireCastleController::_leave_to_overworld);
        c.method("_get_game_state", &FireCastleController::_get_game_state);
        c.method("_update_debug_text", &FireCastleController::_update_debug_text);
    });

}  // namespace ddd
