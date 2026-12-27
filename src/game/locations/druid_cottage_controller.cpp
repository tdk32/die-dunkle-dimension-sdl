#include "game/locations/druid_cottage_controller.h"

#include "game/audio/original_audio_controller.h"
#include "game/boot/boot_debug_formatter.h"
#include "game/core/game_state.h"
#include "game/core/held_step_pacer.h"
#include "game/core/keyboard_layout.h"
#include "game/dialogue/location_dialogue_renderer.h"
#include "game/dialogue/status_panel_hold.h"
#include "game/locations/cerfax_conversation.h"
#include "game/locations/cerfax_dialogue_data.h"
#include "game/locations/cerfax_dialogue_loader.h"
#include "game/locations/location_farewell_pause.h"
#include "game/locations/location_map_data.h"
#include "game/locations/location_map_loader.h"
#include "game/locations/location_npc_movement_service.h"
#include "game/locations/location_player.h"
#include "game/locations/location_tileset_builder.h"
#include "game/turns/round_timer_result.h"
#include "game/turns/round_timer_service.h"
#include "game/turns/round_timer_state.h"
#include "game/ui/ddd_player_status_panel.h"
#include "game/ui/ingame_screen.h"
#include "game/world/turn_counter_state.h"

namespace ddd {

const Dictionary& DruidCottageController::InputMode::dictionary() {
    static const Dictionary value = dict(
        {{"MOVEMENT"_s, MOVEMENT},
         {"AWAITING_TALK_DIRECTION"_s, AWAITING_TALK_DIRECTION},
         {"CONVERSATION"_s, CONVERSATION},
         {"AWAITING_PAGE_KEY"_s, AWAITING_PAGE_KEY},
         {"INVENTORY_OVERVIEW"_s, INVENTORY_OVERVIEW},
         {"AWAITING_DELAY"_s, AWAITING_DELAY}});
    return value;
}

DruidCottageController::DruidCottageController() {
    _player = make<LocationPlayer>();
    _step_renderer = make<LocationDialogueRenderer>();
    _npc_movement = make<LocationNPCMovementService>();
    _cat_rng = make<RandomNumberGenerator>();
    _round_timer = make<RoundTimerService>(IDLE_WAIT_SECONDS);
    _held_step = make<HeldStepPacer>("druid_cottage"_s);
}

const Dictionary& DruidCottageController::HEAL_FLASH_VARIABLES() {
    static const Dictionary value = dict({{"K"_s, 5}, {"Z"_s, 5}});
    return value;
}

const Dictionary& DruidCottageController::MOVEMENT_DIRECTION_NAMES() {
    static const Dictionary value =
        dict({{Vector2i::UP, "NORDEN"_s}, {Vector2i::DOWN, "SÜDEN"_s}, {Vector2i::LEFT, "WESTEN"_s}, {Vector2i::RIGHT, "OSTEN"_s}});
    return value;
}

const Dictionary& DruidCottageController::TALK_DIRECTION_NAMES() {
    static const Dictionary value =
        dict({{Vector2i::UP, "NORD"_s}, {Vector2i::DOWN, "SÜD"_s}, {Vector2i::LEFT, "WEST"_s}, {Vector2i::RIGHT, "OST"_s}});
    return value;
}

const TypedArray<String>& DruidCottageController::LEAVE_MESSAGE_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU VERLÄSST"_s, "DAS HAUS."_s});
    return value;
}

void DruidCottageController::_ready() {
    _step_renderer->npc_turn_handler =
        method(this, &DruidCottageController::_process_conversation_npc_cycle, "_process_conversation_npc_cycle"_s);
    _step_renderer->effect_handler = method(this, &DruidCottageController::_play_dialogue_effect, "_play_dialogue_effect"_s);
    _step_renderer->sound_loop_seconds = Callable(&OriginalAudioController::shared_current_loop_seconds);
    _ingame_screen = cast<IngameScreen>(get_node_or_null("IngameScreen"_s));
    if (_ingame_screen != nullptr) {
        Ref<Node2D> container = _ingame_screen->get_game_viewport_container();
        _tile_layer = cast<TileMapLayer>(container->get_node_or_null("TileLayer"_s));
        _actor_layer = cast<TileMapLayer>(container->get_node_or_null("ActorLayer"_s));
    }
    _load_and_render();
    _round_timer->start();
}

// Wie bei WorldMapView lebt hier nur der Editor-Hint-Schutz -- die Logik
// steht in _advance_round_timer(), damit Tests sie ohne echten Engine-Frame
// aufrufen koennen.
void DruidCottageController::_process(double delta) {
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
void DruidCottageController::_advance_round_timer(double delta) {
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

// Original Z. 200: "WARTEN..." haengt sich wie ein Richtungsname an die
// Cursor-Zeile an, danach laeuft ein ganz normaler Hauptschleifendurchlauf
// (NPC-Zyklus + frische Cursor-Zeile). Leertaste (Z. 122) und Zeitablauf
// (Z. 110) fuehren im Original auf exakt dieselbe Zeile -- `origin` dient
// nur der Debug-/Testunterscheidung.
void DruidCottageController::_perform_wait(String origin) {
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(WAIT_MESSAGE);
    }
    _show_idle_cursor();
    _update_debug_text();
    _round_timer->reset(origin);
}

// Original Z. 258 `PRINT"NEIN{13}":SYS5681:Z=0:GOTO100`. Die Zeile hat
// keinen Zeitablauf (Z. 250 zaehlt nur einmal, Z. 252 springt auf sich
// selbst) -- sie gehoert einer Taste, die keine der vier Richtungen ist.
// Der Aufrufer fehlte, seit der Zeitablauf 2026-08-12 entfernt wurde.
// `_show_idle_cursor()` fuehrt den Rundenkopf (GOSUB300 + `SYS5440`) aus.
void DruidCottageController::_abort_talk_direction() {
    _input_mode = InputMode::MOVEMENT;
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(TALK_DIRECTION_TIMEOUT_TEXT);
        _ingame_screen->push_blank_line();
    }
    _show_idle_cursor();
    _update_debug_text();
}

Ref<LocationPlayer> DruidCottageController::get_player() {
    return _player;
}

Ref<LocationMapData> DruidCottageController::get_map_data() {
    return _map_data;
}

String DruidCottageController::get_last_error() {
    return _last_error;
}

bool DruidCottageController::is_transitioning_to_overworld() {
    return _is_transitioning;
}

Int DruidCottageController::get_input_mode() {
    return _input_mode;
}

Ref<CerfaxConversation> DruidCottageController::get_conversation() {
    return _conversation;
}

Ref<CerfaxDialogueData> DruidCottageController::get_dialogue_data() {
    return _dialogue_data;
}

Ref<LocationNPCMovementService> DruidCottageController::get_npc_movement_service() {
    return _npc_movement;
}

Ref<RandomNumberGenerator> DruidCottageController::get_cat_rng() {
    return _cat_rng;
}

Ref<RoundTimerService> DruidCottageController::get_round_timer() {
    return _round_timer;
}

Ref<TileMapLayer> DruidCottageController::get_tile_layer() {
    return _tile_layer;
}

Ref<TileMapLayer> DruidCottageController::get_actor_layer() {
    return _actor_layer;
}

Ref<IngameScreen> DruidCottageController::get_ingame_screen() {
    return _ingame_screen;
}

void DruidCottageController::_unhandled_input(Ref<InputEvent> event) {
    if (_is_transitioning) {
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
        case InputMode::CONVERSATION: {
            _handle_conversation_input(event);
            _consume_input();
            return;
        }
        case InputMode::AWAITING_TALK_DIRECTION: {
            _handle_talk_direction_input(event);
            _consume_input();
            return;
        }
        case InputMode::AWAITING_PAGE_KEY: {
            _handle_page_key_input(event);
            _consume_input();
            return;
        }
        case InputMode::AWAITING_DELAY: {
            // Z. 512/1005: die Klangschleife liest keine Taste.
            _consume_input();
            return;
        }
        case InputMode::MOVEMENT: {
            if (_is_talk_input(event)) {
                _start_awaiting_talk_direction();
                _consume_input();
                return;
            }
            if (_is_wait_input(event)) {
                _perform_wait(WAIT_ORIGIN_MANUAL);
                _consume_input();
                return;
            }
            // Z. 122-128 kennt genau sechs Tasten. `I`, `W` und `R` sind
            // KEINE davon -- sie fallen wie jede andere in Z. 190
            // ("WIE BITTE..?"), siehe _answer_unknown_key().
            if (_direction_from_input(event) == Vector2i::ZERO) {
                _answer_unknown_key();
                _consume_input();
                return;
            }
            _handle_movement_input(event);
            break;
        }
    }
}

// Debugmodus-Taste (siehe docs/ingame_screen_implementation.md Abschnitt
// "Debugmodus"): zeigt Koordinaten/Eingabemodus/Pending-State, die im
// normalen Ingame-Bildschirm nicht sichtbar sind.
bool DruidCottageController::_is_debug_toggle_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return key_event->physical_keycode == KEY_F3;
}

void DruidCottageController::_toggle_debug_overlay() {
    if (_ingame_screen == nullptr) {
        return;
    }
    _ingame_screen->set_debug_visible(!_ingame_screen->is_debug_visible());
    _update_debug_text();
}

// Original ddd.twnb.prg Z. 210-236: der Richtungsname wird IMMER zuerst an
// die Cursor-Zeile angehaengt ("▶OSTEN"), erst danach prueft das Original die
// Kollision und schreibt "BLOCKIERT!" auf eine eigene, hellrote Zeile --
// gefolgt von einer Leerzeile (Z. 214) und einer frischen Cursor-Zeile.
// Der Schrittklang der Druidenhuette. Er steht hier NICHT auf Z. 6100 wie in
// den zwoelf uebrigen Ortstreibern, sondern auf Z. 202:
//
//   202 POKEJ,27:SYS6041:POKES+5,16:POKES+1,12:POKES+4,129:GOTO100
//
// Register und Klang sind dieselben wie ueberall (dasselbe Rauschen wie der
// Weltkartenschritt zu Fuss, `twna` Z. 584); davor steht nur das Neuzeichnen
// der verlassenen Kachel. Ausgeloest wird er vom AUSGEFUEHRTEN Schritt: ein
// blockierter geht im Original direkt zur Hauptschleife zurueck.
void DruidCottageController::_play_step_sound() {
    OriginalAudioController::play_shared_event("location_step"_s);
}

void DruidCottageController::_handle_movement_input(Ref<InputEvent> event) {
    Vector2i direction = _direction_from_input(event);
    if (direction == Vector2i::ZERO || _map_data == nullptr) {
        return;
    }
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(MOVEMENT_DIRECTION_NAMES()[direction].to<String>());
    }
    String result = _player->try_move(direction);
    if (result == LocationPlayer::RESULT_MOVED) {
        _play_step_sound();
        _update_game_state_local_position();
        _draw_actors();
    } else if (result == LocationPlayer::RESULT_LEFT_LOCATION) {
        _draw_actors();
        // Z. 100 setzt den Cursor auf eine frische Zeile, BEVOR Z. 600 mit
        // `{9D}  ` dessen Dreieck loescht und den Abschied darunter
        // schreibt. Ohne diesen Schritt raeumt `set_message_log_line()` den
        // eben gedruckten Richtungsnamen weg statt der Cursorzeile
        // (Abweichung Nr. 281, vom Pruefmass gemeldet).
        if (_ingame_screen != nullptr) {
            _ingame_screen->show_idle_cursor();
        }
        _leave_to_overworld();
        _consume_input();
        return;
    } else if (result == LocationPlayer::RESULT_BLOCKED && _ingame_screen != nullptr) {
        _ingame_screen->append_message_line(IngameScreen::BLOCKED_MESSAGE_TEXT, IngameScreen::BLOCKED_MESSAGE_COLOR());
        _ingame_screen->push_blank_line();
    }
    _show_idle_cursor();
    _update_debug_text();
    _consume_input();
}

// Ein erfolgreicher Szenenwechsel kann diesen Knoten bereits aus dem Baum
// geloest haben, wodurch der Viewport hier schon null ist.
void DruidCottageController::_consume_input() {
    Ref<Viewport> viewport = get_viewport();
    if (viewport != nullptr) {
        viewport->set_input_as_handled();
    }
}

// Original ddd.twnb.prg Z. 240: "KOMMUNIZIERE" wird an die laufende
// Cursor-Zeile angehaengt, danach folgt die gelbe Richtungsabfrage mit
// weissem Cursor -- die spaeter angehaengte Richtung bleibt ebenfalls weiss.
void DruidCottageController::_start_awaiting_talk_direction() {
    _input_mode = InputMode::AWAITING_TALK_DIRECTION;
    _round_timer->reset(WAIT_ORIGIN_ACTION);
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(TALK_COMMAND_TEXT);
        _ingame_screen->show_input_prompt(TALK_DIRECTION_PROMPT, IngameScreen::PROMPT_COLOR());
    }
    _update_debug_text();
}

// Original: K + Richtungstaste ermittelt das NPC-Tile in dieser Richtung
// (ddd.twnb.prg Zeilen 254-270). In dieser Umsetzung ist nur Cerfax ein
// ansprechbarer NPC; die Katzen (Rohwert 74) antworten im Original mit einem
// zufaelligen Laut, sind hier aber bewusst nicht ansprechbar.
void DruidCottageController::_handle_talk_direction_input(Ref<InputEvent> event) {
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
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(TALK_DIRECTION_NAMES()[direction].to<String>());
    }
    Vector2i target = _player->map_position + direction;
    Dictionary npc = _map_data != nullptr ? _map_data->get_npc_at(target) : Dictionary();
    if (!npc.is_empty() && truthy(npc.get("movable"_s, false))) {
        // Original Z. 270-294: eine Katze antwortet mit einem zufaelligen Laut
        // statt mit dem Schluesselwortdialog.
        _input_mode = InputMode::CONVERSATION;
        if (_ingame_screen != nullptr) {
            _ingame_screen->push_blank_line();
        }
        _pending_steps = CerfaxConversation::build_cat_steps(_dialogue_data, _cat_rng);
        _render_pending_steps();
        return;
    }
    if (npc.is_empty()) {
        _input_mode = InputMode::MOVEMENT;
        if (_ingame_screen != nullptr) {
            _ingame_screen->append_message_line(_dialogue_data->no_answer_message, IngameScreen::BLOCKED_MESSAGE_COLOR());
            _ingame_screen->push_blank_line();
        }
        _show_idle_cursor();
        _update_debug_text();
        return;
    }
    _begin_conversation();
}

void DruidCottageController::_begin_conversation() {
    Ref<GameStateData> game_state = _get_game_state();
    _conversation = make<CerfaxConversation>(_dialogue_data, game_state);
    if (!_conversation->heal_triggered.is_connected(method(this, &DruidCottageController::_on_heal_triggered, "_on_heal_triggered"_s))) {
        _conversation->heal_triggered.connect(method(this, &DruidCottageController::_on_heal_triggered, "_on_heal_triggered"_s));
    }
    _input_mode = InputMode::CONVERSATION;
    if (_ingame_screen != nullptr) {
        // Original Z. 260: eine Leerzeile trennt die Richtungsabfrage von der
        // Ansprache-Meldung.
        _ingame_screen->push_blank_line();
    }
    _pending_steps = _conversation->start();
    _render_pending_steps();
}

void DruidCottageController::_handle_conversation_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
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
    // Original Z. 930: der getippte Buchstabe erscheint sofort, der Cursor
    // rueckt eine Stelle weiter. Die Anzeige entsteht deshalb VOR der
    // Auswertung -- danach ist der Eingabepuffer bei vier Buchstaben bereits
    // wieder geleert.
    if (_conversation->input_buffer.length() < 4) {
        _redraw_keyword_input(letter);
    }
    _pending_steps = _conversation->handle_letter(letter);
    _render_pending_steps();
}

// Beliebige Taste setzt einen Seitenumbruch fort (ddd.twnb.prg Z. 960:
// `POKE198,0:WAIT198,1`).
//
// Ohne Leerzeile -- Z. 960 endet selbst auf `SYS5681` (Abweichung Nr. 270,
// Begruendung in `CityController._handle_page_key_input()`). Keiner der acht
// Umbrueche von `twnb` hat eine zweite.
void DruidCottageController::_handle_page_key_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    _render_pending_steps();
}

void DruidCottageController::_redraw_keyword_input(String extra_letter) {
    if (_ingame_screen == nullptr || _conversation == nullptr) {
        return;
    }
    _ingame_screen->set_input_line(IngameScreen::MOVEMENT_CURSOR + _conversation->input_buffer + extra_letter);
}

// Arbeitet die Ausgabefolge des Originals ab, bis ein Schritt auf eine
// Eingabe wartet (Seitenumbruch, J/N-Frage, Schluesselwortabfrage) oder das
// Gespraech endet -- genau wie die Original-BASIC-Zeilen zwischen zwei
// `GET`-Schleifen am Stueck ausgegeben werden.
Task<void> DruidCottageController::_render_pending_steps() {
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
            _show_idle_cursor();
            break;
        }
        case LocationDialogueRenderer::Pause::DELAY: {
            _input_mode = InputMode::AWAITING_DELAY;
            co_await get_tree()->create_timer(_step_renderer->delay_seconds)->timeout;
            if (!is_inside_tree()) {
                co_return;
            }
            _render_pending_steps();
            break;
        }
    }
    _update_debug_text();
}

// Die beiden ortsspezifischen Effekte, die CerfaxConversation als
// `Kind.EFFECT` anmeldet (Z. 510-516 / 1004-1006).
//
// Blitz UND Ton stehen im Original in derselben Anweisungsfolge -- es ist ein
// Ereignis, nicht zwei:
//
//   510  ...:POKES+5,201:POKES+12,201:POKES+11,129:POKES+4,17:K=5
//   1004 S=54272:SYS6041:POKES+5,10+160:POKES+4,33:K=7:...
//   1005 FORI=0TO66:K=10-K:POKES+1,K*8:POKE53281,K:POKE53280,K:NEXT:SYS6041
//
// Z. 1005 zeigt das besonders deutlich: dieselbe Variable `K` fuehrt die
// Tonhoehe UND die Bildschirmfarbe, beide kippen im Gleichtakt zwischen 7 und
// 3. Der Blitz war hier schon nachgebaut, der Ton fehlte.
void DruidCottageController::_play_dialogue_effect(String effect_id) {
    if (StatusPanelHold::release(_get_game_state(), effect_id)) {
        return;
    }
    if (effect_id == CerfaxConversation::EFFECT_HEAL) {
        // Dieselbe Behandlung wie beim Heiler der Staedte (twnd Z. 1034),
        // nur unter anderer Zeilennummer -- deshalb derselbe Ereignisname.
        OriginalAudioController::play_shared_event("healer_treatment"_s, HEAL_FLASH_VARIABLES());
    } else if (effect_id == CerfaxConversation::EFFECT_MAGIC) {
        OriginalAudioController::play_shared_event("druid_magic_receptivity_raised"_s);
    }
}

// Der getippte Buchstabe -- **das Zeichen auf der Taste**, nicht die
// US-QWERTY-Position (Abweichung Nr. 264). Bis zum 2026-09-06 stand hier
// `char(key_event.physical_keycode)`, und auf einem deutschen Layout wurde
// daraus bei `Z` ein `Y`.
String DruidCottageController::_letter_from_key_event(Ref<InputEventKey> key_event) {
    return KeyboardLayout::letter_from(key_event);
}

// Der Effekt selbst wird ueber LocationDialogueStep.Kind.EFFECT mit CerfaxConversation.EFFECT_HEAL ausgeloest (das
// Original spielt ihn NACH der Textausgabe ab, ddd.twnb.prg Z. 504-516) --
// das Signal dient nur noch als Beleg fuer Tests und moegliche weitere
// Zuhoerer.
void DruidCottageController::_on_heal_triggered() {}

void DruidCottageController::_load_and_render() {
    if (_tile_layer == nullptr || _actor_layer == nullptr) {
        _show_error("TileLayer oder ActorLayer fehlt in der Druidenhuette-Szene."_s);
        return;
    }
    Ref<LocationMapLoader> loader = make<LocationMapLoader>();
    _map_data = loader->load_from_file(MAP_PATH);
    if (_map_data == nullptr) {
        _show_error("Ortskarte konnte nicht geladen werden: %s"_s % loader->last_error);
        return;
    }
    Ref<CerfaxDialogueLoader> dialogue_loader = make<CerfaxDialogueLoader>();
    _dialogue_data = dialogue_loader->load_from_file(DIALOGUE_PATH);
    if (_dialogue_data == nullptr) {
        _show_error("Cerfax-Dialogdaten konnten nicht geladen werden: %s"_s % dialogue_loader->last_error);
        return;
    }
    Ref<TileSet> tile_set = LocationTilesetBuilder::build_tileset(_map_data, TILE_SIZE);
    if (tile_set == nullptr) {
        _show_error("Ortsatlas konnte nicht erstellt werden."_s);
        return;
    }
    _tile_layer->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    _tile_layer->tile_set = tile_set;
    _tile_layer->position = Vector2(SCREEN_ORIGIN);
    _actor_layer->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    _actor_layer->tile_set = tile_set;
    _actor_layer->position = Vector2(SCREEN_ORIGIN);
    _actor_layer->z_index = 10;
    if (!_draw_terrain()) {
        return;
    }
    Vector2i start_position = _resolve_start_position();
    _player->configure(_map_data, TILE_SIZE, start_position);
    _draw_actors();
    _bind_status_panel(_get_game_state());
    // `twnb` Z. 30 (`GOSUB10000`) faellt auf Z. 100 durch: der Rundenkopf
    // laeuft EINMAL, bevor die erste Taste gelesen wird -- `GOSUB300` zieht
    // die Katzen, `SYS5440` zaehlt den Zug.
    _process_npc_turn();
    // Kein zusaetzlicher Cursor beim Laden -- IngameScreen startet bereits mit
    // einer wartenden "▶"-Zeile (siehe IngameScreen._padded_start_lines()).
    _update_debug_text();
}

void DruidCottageController::_bind_status_panel(Ref<GameStateData> game_state) {
    if (_ingame_screen == nullptr) {
        return;
    }
    Ref<DddPlayerStatusPanel> status_panel = _ingame_screen->get_status_panel();
    if (status_panel != nullptr) {
        status_panel->bind_game_state(game_state);
    }
}

// Nutzt eine bereits laufende lokale Position aus GameState (z.B. nach
// erneutem Laden derselben Area), sonst den Kartenstandard-Spielerstart.
Vector2i DruidCottageController::_resolve_start_position() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr && game_state->is_in_location() && game_state->current_area_id == _map_data->area_id) {
        Vector2i local_position = game_state->player_local_position;
        if (_map_data->is_in_bounds(local_position)) {
            return local_position;
        }
    }
    return _map_data->player_start;
}

bool DruidCottageController::_draw_terrain() {
    _tile_layer->clear();
    for (Int y = 0, y_end = _map_data->height; y < y_end; ++y) {
        for (Int x = 0, x_end = _map_data->width; x < x_end; ++x) {
            Vector2i pos = Vector2i(x, y);
            Int value = _map_data->get_tile_id(pos);
            Int atlas_index = _map_data->get_atlas_index(value);
            if (atlas_index < 0) {
                _show_error("Unbekannter Ortskarten-Rohwert %d bei %s."_s % array({value, pos}));
                return false;
            }
            _tile_layer->set_cell(pos, LocationTilesetBuilder::SOURCE_ID, Vector2i(atlas_index, 0));
        }
    }
    return true;
}

// Zeichnet NPCs an ihrer LAUFZEITposition (bewegliche Katzen, siehe
// LocationMapData.get_npc_position()), nicht an ihrer Startaufstellung.
void DruidCottageController::_draw_actors() {
    _actor_layer->clear();
    for (Int index = 0, index_end = _map_data->npc_count(); index < index_end; ++index) {
        Int raw_tile = to_int(_map_data->get_npc(index).get("raw_tile"_s, -1));
        Int atlas_index = _map_data->get_atlas_index(raw_tile);
        if (atlas_index >= 0) {
            _actor_layer->set_cell(_map_data->get_npc_position(index), LocationTilesetBuilder::SOURCE_ID, Vector2i(atlas_index, 0));
        }
    }
    Int player_atlas_index = _map_data->get_atlas_index(_map_data->player_marker_raw_value);
    if (player_atlas_index >= 0) {
        _actor_layer->set_cell(_player->map_position, LocationTilesetBuilder::SOURCE_ID, Vector2i(player_atlas_index, 0));
    }
}

// KORRIGIERT 2026-08-12 (`I`) und 2026-08-16 (`W`, `R`): hier standen drei
// Tasten, die dieser Ort ueberhaupt nicht kennt.
//
// `ddd.twnb.prg` Z. 122-128 ist die vollstaendige Tastenliste der
// Druidenhuette -- Leertaste, die vier Richtungen, `K`. Danach kommt sofort
//
//     190 PRINT"WIE BITTE..?{13}":GOTO100
//
// Es gibt in diesem Treiber weder eine Waffen- noch eine Ruestungs- noch
// eine Inventurroutine; ein `grep` nach "WAFFE"/"RÜSTUNG"/"INVENTUR" ueber
// das ganze Detokenisat findet **nichts**. Die frueheren Kommentare hier
// beriefen sich auf "GOSUB232" und "GOSUB247" -- in `twnb` sind das die
// Bewegungszeilen `232 POKEJ+1,11:X=X-1:GOTO202` und `247` aus dem
// Ansprech-Unterprogramm, keine Ausruestungsmenues
// ([[feedback_a_comment_that_cites_the_port_never_asked_the_original]]).
//
// Anders als in den Staedten und in der Feuerburg gibt es hier also nicht
// einmal die Absage "MACH DAS DRAUSSEN!" -- die Druidenhuette behandelt
// `I`, `W` und `R` wie jede andere unbekannte Taste. Ohne Farbcode ist die
// Zeile weiss, und das schmucklose `PRINT` haengt sie an die stehende
// Cursorzeile an.
void DruidCottageController::_answer_unknown_key() {
    if (_ingame_screen == nullptr) {
        return;
    }
    _ingame_screen->append_movement_result(UNKNOWN_KEY_TEXT);
    _show_idle_cursor();
    _update_debug_text();
}

// Original-Taste Leertaste fuer die manuelle WARTEN-Aktion (Z. 122).
bool DruidCottageController::_is_wait_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return key_event->physical_keycode == KEY_SPACE;
}

bool DruidCottageController::_is_talk_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return KeyboardLayout::matches(key_event, KEY_K);
}

Vector2i DruidCottageController::_direction_from_input(Ref<InputEvent> event) {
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
    // KEINE WASD-Zweitbelegung: das Original bewegt mit `@ / : ;`, und keine
    // dieser vier Buchstabentasten steht in Z. 122-128. Sie muessen deshalb
    // in Z. 190 fallen ("WIE BITTE..?"), sonst laufen sie an der einzigen
    // Antwort vorbei, die der Ort auf sie hat. Dieselbe Bereinigung wie im
    // Dungeon3DController am 2026-08-11.
    return Vector2i::ZERO;
}

void DruidCottageController::_update_game_state_local_position() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr) {
        return;
    }
    game_state->player_local_position = _player->map_position;
}

// Original: ddd.twnb.prg Zeilen 600/610/612 -- hellrote Abschiedsmeldung,
// dann POKE2,0 (Area zurueck auf Overworld) und Neuladen des
// Overworld-Treibers. Die Aussenweltposition bleibt dabei unveraendert
// (Abschnitt 8 der Analyse).
void DruidCottageController::_leave_to_overworld() {
    if (_is_transitioning) {
        return;
    }
    if (_ingame_screen != nullptr) {
        // Abweichung Nr. 281: `twnb` Z. 600 ist der EINZIGE Abschied, der
        // mit `PRINT"{9D}  {13}"` anfaengt -- er raeumt die frische
        // Cursorzeile aus Z. 100 weg und laesst sie als Leerzeile stehen:
        //
        //   100 GOSUB300:SYS4361:SYS5681:SYS5440:PRINT"{05}@{C7}{9D}";:Z=0:IFY>9GOTO600
        //   600 PRINT"{9D}  {13}":SYS5681:PRINT"{96}DU VERLAESST{13}":SYS5681:PRINT"DAS HAUS.{13}
        //
        // Der Grund ist der Ablauf, nicht der Text: die Huette hat KEINE
        // Ausgangsfrage, `IFY>9GOTO600` steht direkt in Z. 100 -- genau da,
        // wo die anderen Treiber `IFY=37GOTO3300` haben. Deren Z. 6000
        // faengt darum ohne diese Zeile an (`SYS5681:PRINT"{96}DU
        // VERLAESST…"`), weil die Cursorzeile dort schon von der Frage
        // verbraucht ist.
        _ingame_screen->set_message_log_line(IngameScreen::MESSAGE_LOG_LINE_COUNT - 1, ""_s);
        for (String line : LEAVE_MESSAGE_LINES()) {
            _ingame_screen->append_message_line(line, IngameScreen::BLOCKED_MESSAGE_COLOR());
        }
    }
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr) {
        game_state->leave_location();
    }
    _is_transitioning = true;
    LocationFarewellPause::change_scene_after_pause(Ref<DruidCottageController>(this), WORLD_MAP_SCENE_PATH);
}

Ref<GameStateData> DruidCottageController::_get_game_state() {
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

// Original ddd.twnb.prg Z. 100: `GOSUB300:SYS4361:SYS5681:...PRINT"@"` -- am
// Anfang jedes Hauptschleifendurchlaufs ziehen erst die beweglichen NPCs,
// dann wird neu gezeichnet, dann erscheint eine frische Cursor-Zeile "▶" im
// 12-Zeilen-Textfenster. Alle Meldungen dieses Ortes laufen ueber dieses Log;
// Koordinaten/Eingabemodus sind im Original nirgends sichtbar und erscheinen
// deshalb nur im Debugmodus (siehe _update_debug_text()).
//
// Die Schluesselwortabfrage (Z. 900) druckt ihr Dreieck bewusst OHNE
// vorherigen NPC-Zyklus -- dort wird deshalb direkt
// `IngameScreen.show_idle_cursor()` aufgerufen.
void DruidCottageController::_show_idle_cursor() {
    _process_npc_turn();
    if (_ingame_screen != nullptr) {
        _ingame_screen->show_idle_cursor();
    }
    // Original Z. 105: jeder Durchlauf setzt den Leerlaufzaehler auf 0.
    _round_timer->reset(WAIT_ORIGIN_ACTION);
}

// Ein NPC-Zyklus (Original `GOSUB300`, siehe LocationNPCMovementService)
// -- und der Zugzaehler. `twnb` Z. 100 lautet vollstaendig
// `GOSUB300:SYS4361:SYS5681:SYS5440:...`, und `SYS5440` (`$1540`,
// "inc $C038") ist derselbe eine Zaehler, den Weltkarte und Dungeon lesen.
// Er hing bis 2026-08-17 nur an jenen beiden (Nr. 69) -- die Belegliste war
// ueber die Lesestellen erhoben, nicht ueber `SYS5440` selbst.
void DruidCottageController::_process_npc_turn() {
    if (_map_data == nullptr) {
        return;
    }
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr) {
        game_state->turn_counter_state->advance();
    }
    _process_conversation_npc_cycle();
}

// **Nur der NPC-Zyklus, ohne Zugzaehler** (Abweichung Nr. 141). Der
// Redeblock des Druiden ruft `GOSUB300` und sonst nichts:
//
//     950 GOSUB300:SYS4361:GOSUB999:PRINT"{9E}DER DRUIDE SAGT:";:SYS4361
//     100 GOSUB300:SYS4361:SYS5681:SYS5440:PRINT"{05}@{C7}{9D}";:Z=0:IFY>9GOTO600
//
// Die Katzen ziehen also waehrend des Gespraechs weiter -- `SYS5440` steht
// aber ausschliesslich in Z. 100. Bis zum 2026-08-21 hing der
// Schritt-Renderer am vollen `_process_npc_turn()`, und jede Antwort des
// Druiden zog einen Zug, den das Original nicht zaehlt. Ein Gespraech mit
// zehn Antworten kostete zehn Zuege Gift, Hunger und Nahrungstakt.
void DruidCottageController::_process_conversation_npc_cycle() {
    if (_map_data == nullptr) {
        return;
    }
    if (!_npc_movement->process_turn(_map_data, _player->map_position).is_empty()) {
        _draw_actors();
    }
}

void DruidCottageController::_update_debug_text() {
    if (_ingame_screen == nullptr || !_ingame_screen->is_debug_visible()) {
        return;
    }
    Ref<GameStateData> game_state = _get_game_state();
    _ingame_screen->set_debug_text("\n"_s.join(
        PackedStringArray::of(
            {"DEBUG (F3)"_s, BootDebugFormatter::format_block(game_state),
             "Koordinate: x=%d y=%d"_s % array({_player->map_position.x, _player->map_position.y}),
             "Bewegung: %s"_s % _player->last_move_result, "Eingabemodus: %s"_s % _input_mode,
             "Pending-Transition: %s"_s % _is_transitioning})));
}

void DruidCottageController::_show_error(String message) {
    _last_error = message;
    push_error(message);
    if (_ingame_screen != nullptr) {
        _ingame_screen->show_message(message);
    }
}

static const ClassBinder<DruidCottageController> binder_DruidCottageController(
    "DruidCottageController", "res://scripts/locations/druid_cottage_controller.gd", [](ClassInfo& c) {
        c.constant("LEAVE_MESSAGE_LINES", [] { return Variant(DruidCottageController::LEAVE_MESSAGE_LINES()); });
        c.constant("InputMode", [] { return Variant(DruidCottageController::InputMode::dictionary()); });
        c.field("_ingame_screen", &DruidCottageController::_ingame_screen);
        c.field("_tile_layer", &DruidCottageController::_tile_layer);
        c.field("_map_data", &DruidCottageController::_map_data);
        c.field("_player", &DruidCottageController::_player);
        c.field("_is_transitioning", &DruidCottageController::_is_transitioning);
        c.field("_input_mode", &DruidCottageController::_input_mode);
        c.field("_step_renderer", &DruidCottageController::_step_renderer);
        c.field("_held_step", &DruidCottageController::_held_step);
        c.method("_advance_round_timer", &DruidCottageController::_advance_round_timer);
        c.method("get_player", &DruidCottageController::get_player);
        c.method("get_map_data", &DruidCottageController::get_map_data);
        c.method("get_input_mode", &DruidCottageController::get_input_mode);
        c.method("get_round_timer", &DruidCottageController::get_round_timer);
        c.method("get_ingame_screen", &DruidCottageController::get_ingame_screen);
        c.method("_play_dialogue_effect", &DruidCottageController::_play_dialogue_effect);
        c.method("_leave_to_overworld", &DruidCottageController::_leave_to_overworld);
        c.method("_get_game_state", &DruidCottageController::_get_game_state);
        c.method("_update_debug_text", &DruidCottageController::_update_debug_text);
    });

}  // namespace ddd
