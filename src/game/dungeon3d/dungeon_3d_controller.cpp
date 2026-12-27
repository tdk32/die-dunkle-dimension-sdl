#include "game/dungeon3d/dungeon_3d_controller.h"

#include "game/audio/original_audio_controller.h"
#include "game/audio/sid_effect_render_result.h"
#include "game/audio/sound_effect_event_catalog.h"
#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/core/held_step_pacer.h"
#include "game/core/keyboard_layout.h"
#include "game/core/typed_ahead_keys.h"
#include "game/death/death_cause_data.h"
#include "game/dungeon3d/dungeon_3d_view.h"
#include "game/dungeon3d/dungeon_camera_motion_controller.h"
#include "game/dungeon3d/dungeon_catalog.h"
#include "game/dungeon3d/dungeon_combat_state.h"
#include "game/dungeon3d/dungeon_compass.h"
#include "game/dungeon3d/dungeon_door_service.h"
#include "game/dungeon3d/dungeon_flash_timing.h"
#include "game/dungeon3d/dungeon_item_use_service.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_light_service.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_movement_service.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/dungeon_stamp_renderer.h"
#include "game/dungeon3d/dungeon_transition_service.h"
#include "game/dungeon3d/dungeon_trap_result.h"
#include "game/dungeon3d/dungeon_turn_processor.h"
#include "game/dungeon3d/dungeon_turn_result.h"
#include "game/items/equipment_change_lines.h"
#include "game/items/equipment_result.h"
#include "game/items/equipment_service.h"
#include "game/items/inventory_overview_menu.h"
#include "game/items/inventory_overview_service.h"
#include "game/loot/loot_roll_service.h"
#include "game/magic/concentration_pause.h"
#include "game/magic/non_combat_spell_conversation.h"
#include "game/magic/spell_cast_result.h"
#include "game/magic/spell_casting_service.h"
#include "game/quests/game_flag_state.h"
#include "game/turns/round_timer_result.h"
#include "game/turns/round_timer_service.h"
#include "game/turns/round_timer_state.h"
#include "game/ui/c64_palette.h"
#include "game/ui/ddd_player_status_panel.h"
#include "game/ui/pause_banner_sequence.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_turn_result.h"

namespace ddd {

const Dictionary& Dungeon3DController::MenuTimer::dictionary() {
    static const Dictionary value = dict({{"NONE"_s, NONE}, {"WEAPON"_s, WEAPON}, {"ARMOR"_s, ARMOR}, {"SPELL"_s, SPELL}});
    return value;
}

const Dictionary& Dungeon3DController::EquipmentPrompt::dictionary() {
    static const Dictionary value = dict({{"NONE"_s, NONE}, {"WEAPON"_s, WEAPON}, {"ARMOR"_s, ARMOR}, {"SHIELD"_s, SHIELD}});
    return value;
}

const Dictionary& Dungeon3DController::EquipmentPromptReturn::dictionary() {
    static const Dictionary value = dict({{"EXPLORATION"_s, EXPLORATION}, {"COMBAT"_s, COMBAT}, {"CRYPT"_s, CRYPT}});
    return value;
}

Dungeon3DController::Dungeon3DController() {
    _catalog = make<DungeonCatalog>();
    _turn_processor = make<DungeonTurnProcessor>();
    _rng = make<RandomNumberGenerator>();
    _combat_round_timer = make<RoundTimerService>(RoundTimerService::DUNGEON_COMBAT_DURATION_SECONDS);
    _explore_round_timer = make<RoundTimerService>(RoundTimerService::DUNGEON_DURATION_SECONDS);
    _held_step = make<HeldStepPacer>();
    _crypt_round_timer = make<RoundTimerService>(RoundTimerService::KROLOC_CRYPT_DURATION_SECONDS);
    _menu_round_timer = make<RoundTimerService>(RoundTimerService::DUNGEON_WEAPON_PROMPT_DURATION_SECONDS);
    _typed_keys = make<TypedAheadKeys>();
    search_dot_delay_seconds = DungeonDoorService::SEARCH_DOT_DELAY_SECONDS;
}

const TypedArray<String>& Dungeon3DController::DUNGEON_SPELL_EXITS_WITH_OPEN_LINE() {
    static const TypedArray<String> value =
        array_of<String>({"KANNST DU NICHT!"_s, "INGREDENZIEN!"_s, "WOZU JETZT?"_s, "GELINGT NICHT!"_s});
    return value;
}

void Dungeon3DController::_ready() {
    if (Engine::is_editor_hint()) {
        _resolve_nodes();
        return;
    }
    _rng->randomize();
    _resolve_nodes();
    _load_and_start();
}

// Der Leerlaufzaehler der Kampfschleife (Z. 1110). Als eigene Methode neben
// `_process()`, damit Tests sie ohne echten Engine-Frame aufrufen koennen --
// dasselbe Muster wie WorldMapView._advance_round_timer().
void Dungeon3DController::_process(double delta) {
    if (Engine::is_editor_hint()) {
        return;
    }
    _advance_combat_round_timer(delta);
    _advance_explore_round_timer(delta);
    _advance_crypt_round_timer(delta);
    _advance_menu_round_timer(delta);
}

// Laeuft ausschliesslich in der Kampfschleife und nur, solange dort
// tatsaechlich auf eine Befehlstaste gewartet wird. Jedes offene Untermenue
// (Waffenprompt, Zaubermenue, Inventur) hat im Original seine EIGENE
// Zaehlschleife mit eigenem Grenzwert -- solange eines davon offen ist,
// zaehlt dieser Timer deshalb nicht weiter.
void Dungeon3DController::_advance_combat_round_timer(double delta) {
    bool in_combat = _dungeon_combat != nullptr && !_dungeon_combat->combat_finished;
    bool blocked = !in_combat || _is_transitioning || _awaiting_stunned_round || _is_announcing_encounter || _is_concentrating
                   || _equipment_prompt != EquipmentPrompt::NONE
                   || (_inventory_overview_menu != nullptr && _inventory_overview_menu->is_open)
                   || (_non_combat_spell_conversation != nullptr && truthy(prop(_non_combat_spell_conversation, "is_active"_s)));
    if (blocked) {
        _combat_round_timer->pause(COMBAT_WAIT_PAUSE_MODAL);
        return;
    }
    if (_combat_round_timer->pause_reasons.has(COMBAT_WAIT_PAUSE_MODAL)) {
        _combat_round_timer->resume(COMBAT_WAIT_PAUSE_MODAL);
        _combat_round_timer->reset("resumed_from_modal"_s);
        return;
    }
    if (_combat_round_timer->state == RoundTimerState::State::IDLE) {
        _combat_round_timer->start();
        return;
    }
    Ref<RoundTimerResult> result = _combat_round_timer->advance(delta);
    if (result->auto_wait_requested) {
        _combat_round_timer->acknowledge_auto_wait();
        // Z. 1110 druckt "WARTEN..." und faellt nach Z. 2000 -- exakt
        // derselbe Weg wie die Leertaste (Z. 1134).
        _after_combat_step(_dungeon_combat->wait_turn());
        _combat_round_timer->reset("auto_wait"_s);
    }
}

// Der Leerlaufzaehler der Erkundung (Z. 110). Laeuft nur, wenn wirklich auf
// eine Bewegungstaste gewartet wird -- waehrend eines Kampfes zaehlt der
// Kampfzaehler, und jedes Untermenue hat im Original seine eigene
// GET-Schleife ohne Zaehler. Auch eine laufende Kameraanimation haelt ihn
// an: solange sie laeuft, steht das Original in seiner eigenen Warteschleife.
void Dungeon3DController::_advance_explore_round_timer(double delta) {
    bool in_combat = _dungeon_combat != nullptr && !_dungeon_combat->combat_finished;
    // Nr. 459: auch Klangfolgen und Wartemarken halten ihn an.
    bool blocked = in_combat || _is_transitioning || _is_in_crypt_combat || _is_searching || _is_concentrating || _awaiting_key_pause
                   || _is_playing_shard_sequence || _is_playing_crypt_sequence || _is_awaiting_use_word
                   || _equipment_prompt != EquipmentPrompt::NONE
                   || (_inventory_overview_menu != nullptr && _inventory_overview_menu->is_open)
                   || (_non_combat_spell_conversation != nullptr && truthy(prop(_non_combat_spell_conversation, "is_active"_s)))
                   || (_dungeon_view != nullptr && _dungeon_view->is_camera_busy());
    if (blocked) {
        _explore_round_timer->pause(EXPLORE_WAIT_PAUSE_MODAL);
        return;
    }
    if (_explore_round_timer->pause_reasons.has(EXPLORE_WAIT_PAUSE_MODAL)) {
        _explore_round_timer->resume(EXPLORE_WAIT_PAUSE_MODAL);
        _explore_round_timer->reset("resumed_from_modal"_s);
        return;
    }
    if (_explore_round_timer->state == RoundTimerState::State::IDLE) {
        _explore_round_timer->start();
        return;
    }
    Ref<RoundTimerResult> result = _explore_round_timer->advance(delta);
    if (result->auto_wait_requested) {
        _explore_round_timer->acknowledge_auto_wait();
        // Z. 200: dieselbe Meldung und derselbe Zug wie bei jeder anderen Taste.
        // Sie haengt sich an das Cursordreieck (Nr. 179.2).
        _echo_action(EXPLORE_WAIT_MESSAGE);
        _run_idle_turn();
        _explore_round_timer->reset("auto_wait"_s);
    }
}

// Laeuft ausschliesslich in der Gruftschleife und nur, solange dort
// tatsaechlich auf eine Befehlstaste gewartet wird. Waffenprompt,
// BENUTZE-Eingabe und Inventur haben im Original eigene GET-Schleifen.
void Dungeon3DController::_advance_crypt_round_timer(double delta) {
    bool blocked = !_is_in_crypt_combat || _is_transitioning || _awaiting_key_pause || _is_playing_crypt_sequence || _is_awaiting_use_word
                   || _equipment_prompt != EquipmentPrompt::NONE
                   || (_inventory_overview_menu != nullptr && _inventory_overview_menu->is_open)
                   || (_non_combat_spell_conversation != nullptr && truthy(prop(_non_combat_spell_conversation, "is_active"_s)));
    if (blocked) {
        _crypt_round_timer->pause(CRYPT_WAIT_PAUSE_MODAL);
        return;
    }
    if (_crypt_round_timer->pause_reasons.has(CRYPT_WAIT_PAUSE_MODAL)) {
        _crypt_round_timer->resume(CRYPT_WAIT_PAUSE_MODAL);
        _crypt_round_timer->reset("resumed_from_modal"_s);
        return;
    }
    if (_crypt_round_timer->state == RoundTimerState::State::IDLE) {
        _crypt_round_timer->start();
        return;
    }
    Ref<RoundTimerResult> result = _crypt_round_timer->advance(delta);
    if (result->auto_wait_requested) {
        _crypt_round_timer->acknowledge_auto_wait();
        // Z. 5621 druckt "WARTEN..." und springt nach Z. 5631 -- genau der
        // Weg, den auch die Leertaste ueber `Z=666` nimmt.
        _run_crypt_action("wait"_s);
        _crypt_round_timer->reset("auto_wait"_s);
    }
}

// Welche der drei Buchstabenabfragen gerade offen steht -- oder NONE.
//
// Das Zaubermenue zaehlt NUR in seiner ersten Stufe: Z. 4010 ist die
// Abfrage nach dem Buchstaben. Die Rueckfragen danach (Heilmenge,
// Bannbrecher-Bestaetigung) sind eigene GET-Schleifen ohne Zaehler.
Int Dungeon3DController::_current_menu_timer_mode() {
    if (_equipment_prompt == EquipmentPrompt::WEAPON) {
        return MenuTimer::WEAPON;
    }
    if (_equipment_prompt == EquipmentPrompt::ARMOR) {
        return MenuTimer::ARMOR;
    }
    if (_non_combat_spell_conversation != nullptr && truthy(prop(_non_combat_spell_conversation, "is_active"_s))
        && to_int(prop(prop(_non_combat_spell_conversation, "state"_s), "mode"_s)) == SPELL_MODE_AWAITING_SPELL) {
        return MenuTimer::SPELL;
    }
    return MenuTimer::NONE;
}

double Dungeon3DController::_menu_timer_duration(Int mode) {
    switch (mode) {
        case MenuTimer::WEAPON: {
            return RoundTimerService::DUNGEON_WEAPON_PROMPT_DURATION_SECONDS;
        }
        case MenuTimer::ARMOR: {
            return RoundTimerService::DUNGEON_ARMOR_PROMPT_DURATION_SECONDS;
        }
        case MenuTimer::SPELL: {
            return RoundTimerService::DUNGEON_SPELL_PROMPT_DURATION_SECONDS;
        }
    }
    return 0.0;
}

// Ein Tastenereignis, das keine gueltige Auswahl ist -- damit der Ablauf
// denselben Weg nimmt wie eine ungueltige Taste im Original.
Ref<InputEventKey> Dungeon3DController::_timeout_key_event() {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->pressed = true;
    event->keycode = KEY_NONE;
    event->physical_keycode = KEY_NONE;
    return event;
}

void Dungeon3DController::_advance_menu_round_timer(double delta) {
    Int mode = _current_menu_timer_mode();
    double duration = _menu_timer_duration(mode);
    if (_is_transitioning || duration <= 0.0) {
        _menu_round_timer->pause(MENU_WAIT_PAUSE_MODAL);
        _menu_timer_mode = MenuTimer::NONE;
        return;
    }
    if (_menu_round_timer->pause_reasons.has(MENU_WAIT_PAUSE_MODAL)) {
        _menu_round_timer->resume(MENU_WAIT_PAUSE_MODAL);
        _menu_timer_mode = mode;
        _menu_round_timer->duration_seconds = duration;
        _menu_round_timer->reset("menu_opened"_s);
        return;
    }
    // Jedes der drei Unterprogramme setzt beim Betreten sein eigenes `Z=0`
    // (Z. 3000/3100/4000) -- ein Moduswechsel ist also ein Neuanfang.
    if (_menu_timer_mode != mode) {
        _menu_timer_mode = mode;
        _menu_round_timer->duration_seconds = duration;
        _menu_round_timer->reset("menu_opened"_s);
        return;
    }
    _menu_round_timer->duration_seconds = duration;
    if (_menu_round_timer->state == RoundTimerState::State::IDLE) {
        _menu_round_timer->start();
        return;
    }
    Ref<RoundTimerResult> result = _menu_round_timer->advance(delta);
    if (!result->auto_wait_requested) {
        return;
    }
    _menu_round_timer->acknowledge_auto_wait();
    _menu_round_timer->reset("auto_choice"_s);
    Ref<InputEventKey> event = _timeout_key_event();
    switch (mode) {
        case MenuTimer::WEAPON:
        case MenuTimer::ARMOR: {
            _handle_equipment_letter_input(event);
            break;
        }
        case MenuTimer::SPELL: {
            if (_dungeon_combat != nullptr && !_dungeon_combat->combat_finished) {
                _handle_combat_spell_input(event);
            } else {
                _handle_non_combat_spell_input(event);
            }
            break;
        }
    }
}

// Nur fuer Tests.
Ref<RoundTimerService> Dungeon3DController::get_menu_round_timer() {
    return _menu_round_timer;
}

// Nur fuer Tests.
Ref<RoundTimerService> Dungeon3DController::get_crypt_round_timer() {
    return _crypt_round_timer;
}

// Nur fuer Tests.
Ref<RoundTimerService> Dungeon3DController::get_combat_round_timer() {
    return _combat_round_timer;
}

// Nur fuer Tests.
Ref<RoundTimerService> Dungeon3DController::get_explore_round_timer() {
    return _explore_round_timer;
}

void Dungeon3DController::_resolve_nodes() {
    _ingame_screen = cast<IngameScreen>(get_node_or_null("IngameScreen"_s));
    if (_ingame_screen == nullptr) {
        return;
    }
    Ref<Node2D> container = _ingame_screen->get_game_viewport_container();
    _dungeon_view = cast<Dungeon3DView>(container->get_node_or_null("ViewportContainer/SubViewport/Dungeon3DView"_s));
}

String Dungeon3DController::get_last_error() {
    return _last_error;
}

Ref<DungeonTurnResult> Dungeon3DController::get_last_result() {
    return _last_result;
}

Ref<DungeonMapData> Dungeon3DController::get_map_data() {
    return _map_data;
}

bool Dungeon3DController::is_transitioning() {
    return _is_transitioning;
}

// ----- Laden/Start -----

void Dungeon3DController::_load_and_start() {
    if (_ingame_screen == nullptr || _dungeon_view == nullptr) {
        _show_error("Schatzhoehle-Szene ist unvollstaendig (IngameScreen/Dungeon3DView fehlt)."_s);
        return;
    }
    if (_dungeon_view->camera_controller != nullptr) {
        if (!_dungeon_view->camera_controller->animation_finished.is_connected(
                method(this, &Dungeon3DController::_on_camera_animation_finished, "_on_camera_animation_finished"_s))) {
            _dungeon_view->camera_controller->animation_finished.connect(
                method(this, &Dungeon3DController::_on_camera_animation_finished, "_on_camera_animation_finished"_s));
        }
    }
    _map_data = _catalog->load_by_id(dungeon_id);
    _held_step->load_place(dungeon_id);
    if (_map_data == nullptr) {
        _show_error("Dungeon-Karte konnte nicht geladen werden: %s"_s % _catalog->last_error);
        return;
    }
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr) {
        _show_error("GameState nicht verfuegbar."_s);
        return;
    }
    // Nr. 69: `twnm`/`twnp` Z. 104 pruefen dieselbe Adresse 49208 wie die
    // Weltkarte in Z. 7 -- der Nahrungstakt laeuft im Original ueber den
    // Ortswechsel hinweg durch und faengt hier nicht neu an.
    _turn_processor->use_shared_counter(game_state->turn_counter_state);
    Ref<DungeonRuntimeState> state = game_state->dungeon_runtime_state;
    if (state == nullptr || state->dungeon_id != dungeon_id) {
        state = _map_data->make_start_runtime_state();
        game_state->dungeon_runtime_state = state;
    }
    Ref<DungeonLevelData> level = _map_data->get_level(state->level_index);
    if (level == nullptr) {
        _show_error("Unbekannte Dungeon-Ebene: %d"_s % state->level_index);
        return;
    }
    // Z. 6202: das Farbband des Tuerbogens ist je Treiber ein anderes.
    _dungeon_view->locked_arch_color_index = _map_data->locked_arch_color_index;
    _dungeon_view->render_level(level);
    _dungeon_view->update_camera(state, false, false);
    _apply_darkness(state);
    _update_map_name_banner(level);
    _update_compass_banner(state);
    _bind_status_panel(game_state);
    if (_resume_special_room(game_state, state)) {
        _update_debug_text();
        return;
    }
    _show_entry_description();
    // Nr. 311: der Eintrittszug setzt den Cursor selbst  (`_run_idle_turn()`
    // -> `_update_status()`). Hier stand ein zweites `show_idle_cursor()`,
    // das einen verwaisten `▶` unter dem ersten hinterliess.
    _process_dungeon_entry_turn();
    _update_debug_text();
}

// Nr. 394: wer in der Gruft oder im Schatzlager gespeichert hat, betritt den
// Raum beim Laden erneut -- mit Raumtext, Raumansicht und, solange er lebt,
// dem Grafen.
bool Dungeon3DController::_resume_special_room(Ref<GameStateData> game_state, Ref<DungeonRuntimeState> state) {
    Ref<DungeonTurnResult> result = _turn_processor->process_special_room_resume(
        _map_data, state, game_state->character, game_state->quest_item_state, game_state->game_flag_state);
    if (result == nullptr) {
        return false;
    }
    _ingame_screen->show_message(""_s);
    _apply_action_result(result, DungeonTurnProcessor::Action::MOVE_FORWARD);
    return true;
}

// Nr. 102 -- die Ortsbeschreibung beim Betreten (`twnm`/`twnp` Z. 20
// `GOSUB15000`). Sie steht VOR dem Eintrittszug und vor dem Eingabecursor:
//
//   20    D$="...":GOSUB15000:GOSUB300:POKE50840,.
//   15000 SYS5681:PRINT"{9E}DU BIST IN EINEM{13}":SYS5681:PRINT"TIEFEN, FEUCHTEN{13}
//   15001 SYS5681:PRINT"GANGSYSTEM.{13}":SYS5681:RETURN
//
// Der Text ist je Treiber verschieden (Burg Kroloc: "DU BIST IN DEN /
// DUNKLEN, FEUCH- / TEN GÄNGEN DER / BURG.") und steht deshalb in den
// Kartendaten, nicht hier (DungeonMapData.entry_description_lines).
//
// Das `SYS5681` HINTER dem letzten `PRINT` erzeugt die Leerzeile zwischen
// Beschreibung und der naechsten Meldung -- dieselbe Bauform wie die
// Leerzeile vor "DEIN BEGEHR?" in den Stadtgespraechen. Der Cursor aus
// Z. 106 bringt sein eigenes `SYS5681` mit, faengt also erst darunter an.
//
// Nur beim Betreten des Treibers, nicht beim Ebenenwechsel: Z. 940
// (`IFJTHENGOSUB300:GOTO100`) springt an Z. 20 vorbei.
void Dungeon3DController::_show_entry_description() {
    if (_ingame_screen == nullptr || _map_data == nullptr) {
        return;
    }
    if (_map_data->entry_description_lines.is_empty()) {
        return;
    }
    // Nr. 311: Z. 15000 beginnt mit `SYS5681` auf einem frisch geleerten
    // Fenster -- ueber der Beschreibung steht eine Leerzeile, kein Cursor.
    // Das Meldungsfenster des Ports startet mit einem `▶` in der untersten
    // Zeile (IngameScreen._padded_start_lines()); die Beschreibung haengte
    // sich darunter und liess ihn verwaist stehen. Am G64-Original gemessen:
    // leer / `DU BIST IN EINEM` / … / `GANGSYSTEM.` / leer / `▶`.
    _ingame_screen->show_message(""_s);
    for (String line : _map_data->entry_description_lines) {
        // `{9E}` = gelb, siehe IngameScreen.PROMPT_COLOR. Eine PETSCII-Farbe
        // gilt bis zur naechsten, also traegt jede Zeile der Beschreibung sie.
        _ingame_screen->append_message_line(line, IngameScreen::PROMPT_COLOR());
    }
    _ingame_screen->push_blank_line();
}

// Abweichung Nr. 79.4 -- der Eintrittszug des 3D-Dungeons, das Gegenstueck
// zum Weltkartenfall in WorldMapView._process_world_entry_turn().
//
// `twnm`/`twnp` Z. 99 (`FORI=0TO6:POKE49279+I,1:NEXT:GOSUB3500`) endet ohne
// Sprung und faellt auf Z. 100 durch:
//
//   100 SYS5440:WH=PEEK(49157):KP=.:IFPEEK(49245)THENIFFNR(3)=1ANDU$="@"THENGOSUB3250
//   102 GOSUB3300:IFPEEK(49244)=.THENGOSUB3280
//   104 IF(PEEK(49208)AND31)=.THENIFPEEK(49244)THENPOKE49244,PEEK(49244)-1:GOSUB10000
//
// Erst Z. 106 setzt `Z=.` und druckt den Eingabecursor.
//
// **Ohne Giftwurf**, und das ist der Unterschied zur Weltkarte: Z. 100
// wuerfelt Gift nur bei `U$="@"`. Erreicht wird die Zeile im laufenden Spiel
// ueber das `GOTO100` am Ende jeder Aktion, wo `U$` die gerade gedrueckte
// Taste traegt -- beim `RUN` des Treibers ist sie dagegen leer, weil `RUN`
// alle Variablen loescht. Genau dafuer gibt es process_idle_turn(), das
// `_run_idle_turn()` bereits benutzt: Astralregeneration, Hungerschaden und
// Nahrungstakt laufen, der Giftwurf nicht.
//
// Anders als auf der Weltkarte braucht es hier keine Kampfausnahme: der
// Dungeonkampf laeuft in derselben Szene (`_dungeon_combat`), _load_and_start()
// laeuft danach also gar nicht erneut. Ein Ebenenwechsel ruft ebenfalls nur
// render_level(), nicht diese Methode.
void Dungeon3DController::_process_dungeon_entry_turn() {
    _run_idle_turn();
}

// Laeuft die Pausenanzeige gerade?
bool Dungeon3DController::is_paused() {
    return _pause_banner != nullptr && is_instance_valid(_pause_banner);
}

// Nur fuer Tests: die Blinkflaeche.
Ref<PauseBannerView> Dungeon3DController::get_pause_banner() {
    return _pause_banner;
}

// Z. 31000 `GOSUB30052:FORI=1TO7:SYS5681:NEXT:PRINT"...P A U S E"...`.
// Derselbe Klang und dieselbe Anzeige wie auf der Weltkarte (Z. 457), nur
// mit SIEBEN Leerzeilen davor statt sechs -- und ohne das `PRINT"{9D}  "`,
// das dort den Eingabecursor ueberschreibt.
void Dungeon3DController::_begin_pause() {
    if (is_paused() || _ingame_screen == nullptr) {
        return;
    }
    OriginalAudioController::play_shared_event("world_pause"_s);
    _pause_banner = PauseBannerSequence::open(_ingame_screen, PauseBannerSequence::DUNGEON_LINES_BEFORE_TEXT);
}

// Z. 31002 `GETU$:IFU$=""GOTO31002` -- jede Taste beendet die Pause,
// Z. 31004 schiebt die Anzeige mit sieben Leerzeilen hinaus. Danach
// `GOTO100`: der Rundenkopf laeuft, die Pause kostet also eine Runde.
//
// Aus dem KAMPF heraus (G64 Z. 1138) geht der Ruecksprung dagegen auf
// `GOTO2000` -- den Rundenkopf des Kampfes. Die Pause kostet dort eine
// KAMPFrunde, der Gegner ist also danach dran. `consume_turn_without_action()`
// ist genau dieser Schritt: dieselbe Stelle, an der auch Waffenwechsel
// (Z. 1136) und Inventur (Z. 1140) landen, und ohne die Meldung
// "WARTEN...", die nur die Leertaste (Z. 1134) druckt.
void Dungeon3DController::_resume_from_pause() {
    PauseBannerSequence::close(_ingame_screen, _pause_banner);
    _pause_banner = nullptr;
    if (_dungeon_combat != nullptr && !_dungeon_combat->combat_finished) {
        _after_combat_step(_dungeon_combat->consume_turn_without_action());
        return;
    }
    _run_idle_turn();
}

void Dungeon3DController::_unhandled_input(Ref<InputEvent> event) {
    if (_is_transitioning) {
        return;
    }
    if (_is_announcing_encounter) {
        _consume_input();
        return;
    }
    if (_is_concentrating) {
        _typed_keys->push(event);
        _consume_input();
        return;
    }
    // Die Pause hat Vorrang vor allem ausser dem Debugumschalter -- sie
    // wartet im Original in einer eigenen Schleife (Z. 31002).
    if (is_paused()) {
        Ref<InputEventKey> pause_key = cast<InputEventKey>(event);
        if (pause_key != nullptr && pause_key->pressed && !pause_key->echo) {
            _resume_from_pause();
            _consume_input();
        }
        return;
    }
    if (_is_debug_toggle_input(event)) {
        _toggle_debug_overlay();
        _consume_input();
        return;
    }
    // Waehrend eines Dungeon-Kampfes hat die Kampfeingabe Vorrang: das
    // Original verlaesst die Kampfschleife (Z. 1100-1190) erst bei Sieg,
    // Niederlage oder Flucht.
    //
    // Drei Tasten der Kampfschleife oeffnen dabei ein eigenes Untermenue
    // (Z. 1136 `W` -> GOSUB3000, Z. 1137 `Z` -> GOSUB4000, Z. 1140 `I` ->
    // GOSUB14000). Solange eines davon offen ist, gehoert die Eingabe ihm --
    // sonst schluckt der Kampfzweig den Zauberbuchstaben und antwortet mit
    // "WIE BITTE..?".
    if (_dungeon_combat != nullptr && !_dungeon_combat->combat_finished) {
        if (!_handle_combat_submenu_input(event)) {
            _handle_combat_input(event);
        }
        _consume_input();
        return;
    }
    // Waehrend die fuenf Suchpunkte laufen (Z. 6000), nimmt das Original
    // keine Eingaben an -- die Zaehlschleife haelt die Hauptschleife auf, und
    // `GETU$` kommt erst in Z. 112 wieder dran. Der Tastendruck faellt
    // ersatzlos weg, genau wie in der Stadt (Nr. 239).
    // Die Tastendruck-Pausen des Raumtexts (Z. 5614/5620, Nr. 242.3): hier
    // wartet das Original auf eine BELIEBIGE Taste, und sie verfaellt
    // danach (`POKE198,0` hinter dem `WAIT198,1`). Steht vor der Suchsperre
    // unten, weil dieser Tastendruck etwas ausloest statt wegzufallen.
    if (_awaiting_key_pause) {
        Ref<InputEventKey> pause_key = cast<InputEventKey>(event);
        if (pause_key != nullptr && pause_key->pressed && !pause_key->echo) {
            _key_pause_released.emit();
        }
        _consume_input();
        return;
    }
    // Dieselbe Sperre traegt die Splitter-Szene der Schatzhoehle (Z. 5510-
    // 5552, Nr. 241.5): auch dort steht kein `GETU$` zwischen den
    // Wartepaaren und der Fallbewegung.
    if (_is_searching || _is_playing_shard_sequence || _is_playing_crypt_sequence || _awaiting_stunned_round) {
        if (_prints_search_dots) {
            _typed_keys->push(event);
        }
        _consume_input();
        return;
    }
    if (_dungeon_view != nullptr && _dungeon_view->is_camera_busy()) {
        // Nicht stillschweigend verwerfen: jede Bewegungs-/Drehtaste wird der
        // Warteschlange angehaengt und der Reihe nach nachgeholt, sobald die
        // jeweils laufende Kamera-Animation fertig ist (siehe
        // _on_camera_animation_finished()). Wichtig: JEDE Eingabe zaehlt
        // einzeln -- 3x rechts drehen muss zu drei tatsaechlichen Drehungen
        // fuehren, nicht nur zu einer (siehe docs/dungeon3d_camera_and_movement.md).
        if (!event->is_echo()) {
            _held_step->note_press(event);
        }
        _typed_keys->push(event);
        _consume_input();
        return;
    }
    if (_non_combat_spell_conversation != nullptr && truthy(prop(_non_combat_spell_conversation, "is_active"_s))) {
        _handle_non_combat_spell_input(event);
        _consume_input();
        return;
    }
    if (_inventory_overview_menu != nullptr && _inventory_overview_menu->is_open) {
        _inventory_overview_menu->handle_input(event);
        _consume_input();
        return;
    }
    if (_is_awaiting_use_word) {
        _handle_use_word_input(event);
        _consume_input();
        return;
    }
    // Steht vor der Gruftschleife, damit deren Tasten waehrend eines offenen
    // Ausruestungsprompts nicht dazwischenfunken (Z. 5627 ruft dasselbe
    // Unterprogramm, das erst mit RETURN endet).
    if (_equipment_prompt == EquipmentPrompt::SHIELD) {
        _handle_shield_prompt_input(event);
        _consume_input();
        return;
    }
    if (_equipment_prompt != EquipmentPrompt::NONE) {
        _handle_equipment_letter_input(event);
        _consume_input();
        return;
    }
    if (_is_in_crypt_combat) {
        _handle_crypt_combat_input(event);
        _consume_input();
        return;
    }
    event = _held_step->filter(event);
    if (event == nullptr) {
        return;
    }
    Int movement_action = _movement_action_for_key(event);
    if (movement_action != -1) {
        _run_action(movement_action);
        _consume_input();
        return;
    }
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    // Jede dieser Tasten endet im Original auf `GOTO100` und zieht damit eine
    // Runde (Z. 137/140/142/144/199) -- genau wie auf der Weltkarte, wo jeder
    // Tastendruck auf `GOTO4` endet. `I` und `Z` holen ihre Runde erst beim
    // Schliessen des Menues/Gespraechs nach (das Blaettern selbst ist im
    // Original noch im Unterprogramm), `B` bringt sie in process_use_item()
    // mit.
    // Die Pausetaste wird layoutunabhaengig erkannt (Abweichung Nr. 263) und
    // dafuer auf ihre physische Kennung normalisiert -- so bleibt die
    // Tastenverteilung darunter unveraendert.
    Int command_keycode = KeyboardLayout::command_keycode(key_event);
    if (PauseBannerSequence::is_pause_input(key_event)) {
        command_keycode = PauseBannerSequence::PAUSE_PHYSICAL_KEYCODE;
    }
    switch (command_keycode) {
        case KEY_MINUS: {
            // Z. 149 `IFU$="_"THENGOSUB31000:GOTO100`. Der C64-Unterstrich
            // liegt auf derselben Taste wie das Minus der Weltkartenpause
            // (Z. 31 `IFU$="_"`), deshalb hier dieselbe Godot-Kennung wie in
            // WorldMapView._is_pause_input().
            _begin_pause();
            break;
        }
        case KEY_E: {
            _ignite_torch();
            _run_idle_turn();
            break;
        }
        case KEY_I: {
            _open_inventory_overview();
            break;
        }
        case KEY_Z: {
            _start_non_combat_spell_conversation();
            break;
        }
        case KEY_W: {
            // Z. 136 `IFU$="W"THENGOSUB3000:GOTO100`.
            _start_equipment_prompt(EquipmentPrompt::WEAPON, EquipmentPromptReturn::EXPLORATION);
            break;
        }
        case KEY_R: {
            // Z. 138 `IFU$="R"THENGOSUB3100:GOTO100`.
            _start_equipment_prompt(EquipmentPrompt::ARMOR, EquipmentPromptReturn::EXPLORATION);
            break;
        }
        case KEY_B: {
            // Original Zeile 100-199: kein U$="B"-Zweig in Burg Kroloc (siehe
            // docs/kroloc_castle_original_inventory.md Abschnitt 9) -- BENUTZE
            // existiert dort ausschliesslich innerhalb der Gruft-Kampfschleife
            // (siehe _handle_crypt_combat_input()).
            if (_map_data != nullptr && _map_data->supports_use_command_in_exploration) {
                _start_use_word_input();
            } else {
                _echo_action("WIE BITTE..?"_s);
                _run_idle_turn();
            }
            break;
        }
        default: {
            _echo_action("WIE BITTE..?"_s);
            _run_idle_turn();
            break;
        }
    }
    _consume_input();
}

// Liefert die zugehoerige DungeonTurnProcessor.Action fuer eine
// Bewegungs-/Dreh-/Klettern-/Suchen-Taste, oder -1 wenn die Taste keine
// dieser Aktionen ausloest (dann greift stattdessen der Meta-Tasten-Zweig
// in _unhandled_input() oben, siehe auch docs/dungeon3d_camera_and_movement.md).
//
// Bewegung laeuft ausschliesslich ueber die Pfeiltasten, weil das Original
// dafuer C64-Sondertasten benutzt, die dieser Port nicht uebernehmen kann
// (`@` vorwaerts, `/` umdrehen, `;` rechts, `:` links -- Z. 120-126, siehe
// docs/original_3d_dungeon_movement_and_turn_order.md Abschnitt 1). Die
// fruehere WASD-Zweitbelegung ist am 2026-08-11 entfallen: sie hat `W`, `R`
// und `S` besetzt, die im Original Buchstabenbefehle sind (Z. 136 Waffe,
// Z. 138 Ruestung, Z. 148 SUCHEN). Dieselbe Aufteilung hat die Weltkarte
// schon immer (WorldMapView: Pfeiltasten fuer Bewegung, Buchstaben fuer
// Befehle).
Int Dungeon3DController::_movement_action_for_key(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return -1;
    }
    switch (key_event->physical_keycode) {
        case KEY_UP: {
            return DungeonTurnProcessor::Action::MOVE_FORWARD;
        }
        case KEY_DOWN: {
            return DungeonTurnProcessor::Action::TURN_ABOUT;
        }
        case KEY_LEFT: {
            return DungeonTurnProcessor::Action::TURN_LEFT;
        }
        case KEY_RIGHT: {
            return DungeonTurnProcessor::Action::TURN_RIGHT;
        }
        case KEY_SPACE: {
            return DungeonTurnProcessor::Action::WAIT;
        }
        case KEY_K: {
            return DungeonTurnProcessor::Action::CLIMB;
        }
        // Z. 148 `IFU$="S"GOTO6000`. `F` ("Finden") bleibt als Zweitbelegung
        // aus der Zeit, in der `S` noch die 180-Grad-Drehung war.
        case KEY_S:
        case KEY_F: {
            return DungeonTurnProcessor::Action::SEARCH;
        }
    }
    return -1;
}

// Wird aufgerufen, sobald die Kamera-Animation fertig ist (Signal von
// DungeonCameraMotionController). Holt eine waehrend der Sperre
// zwischengespeicherte Eingabe nach, falls vorhanden.
Task<void> Dungeon3DController::_on_camera_animation_finished() {
    if (_is_transitioning) {
        _typed_keys->clear();
        co_return;
    }
    // Text und Blitz des laufenden Zuges gehen vor, danach geht es weiter.
    while (_is_searching || _is_announcing_encounter) {
        co_await get_tree()->process_frame;
        if (!is_inside_tree() || _is_transitioning) {
            co_return;
        }
    }
    _replay_typed_keys();
}

// Die waehrend Kamerafahrt und Suchpunkten getippten Tasten, der Reihe nach,
// bis wieder etwas laeuft, das sie aufhaelt.
void Dungeon3DController::_replay_typed_keys() {
    while (!_typed_keys->is_empty()) {
        // Ein Ueberfall leert den Tastenpuffer (Z. 1016 `POKE198,0`), die
        // Wartemarken ebenso (Z. 5614, 6230).
        if (!is_inside_tree() || _is_transitioning || _awaiting_key_pause || _is_in_crypt_combat
            || (_dungeon_combat != nullptr && !_dungeon_combat->combat_finished)) {
            _typed_keys->clear();
            return;
        }
        if (_is_searching || _is_concentrating || _is_announcing_encounter || _is_playing_shard_sequence || _is_playing_crypt_sequence
            || (_dungeon_view != nullptr && _dungeon_view->is_camera_busy())) {
            return;
        }
        _unhandled_input(_typed_keys->take());
    }
}

Task<void> Dungeon3DController::_run_action(Int action) {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || _map_data == nullptr) {
        co_return;
    }
    Ref<DungeonRuntimeState> state = game_state->dungeon_runtime_state;
    if (state == nullptr) {
        co_return;
    }
    Ref<DungeonTurnResult> result = _turn_processor->process_action(
        _map_data, state, game_state->character, action, _rng, game_state->quest_item_state, game_state->game_flag_state);
    co_await _apply_action_result(result, action);
    _replay_typed_keys();
}

// Alles, was nach der Regelrechnung eines Zuges zu sehen und zu hoeren ist.
Task<void> Dungeon3DController::_apply_action_result(Ref<DungeonTurnResult> result, Int action) {
    Ref<GameStateData> game_state = _get_game_state();
    Ref<DungeonRuntimeState> state = game_state->dungeon_runtime_state;
    _last_result = result;
    // Z. 230 `GOSUB300:IFFNR(6)=1GOTO5200`: erst steht der neue Blick, dann
    // meldet sich die Falle mit Text und Blitz (Nr. 517).
    if (result->moved || result->turned) {
        _redraw_after_move(result, state, action);
    } else if (result->entered_special_room) {
        _dungeon_view->show_special_room_view();
    }
    co_await _show_turn_messages(result);
    _show_turn_head_messages(result);
    // Schritt (Z. 220), Wandstoss (Z. 212) und die Fundklaenge des SUCHEN
    // (Z. 6022/6206/6210/6220) -- als Folge, nicht gleichzeitig: Z. 6206
    // schlaegt neunmal dieselbe Unterroutine an, und ein zweiter Anschlag im
    // selben Bild wuerde den ersten abschneiden.
    // Was zwischen den Saetzen klingt, hat _show_turn_messages() gespielt.
    TypedArray<String> closing_sounds = result->unstaged_sound_event_ids();
    if (!closing_sounds.is_empty()) {
        OriginalAudioController::play_shared_event_chain(closing_sounds);
    }
    // Der Grufteintritt (Z. 5617) kommt ueber die normale Zugverarbeitung und
    // faerbt nicht -- er nimmt trotzdem den Schrittweg, weil der Rest des
    // Grafenkampfs ihn auch nimmt.
    if (!result->sound_steps.is_empty()) {
        _play_sound_steps(result->sound_steps);
    }
    // Der Klang reist mit der Meldung: im Original stehen Klang und PRINT auf
    // derselben Fallenzeile (Z. 5221 `POKE53281,4:GOSUB30054:PRINT
    // "STEINSCHLAG!"`). Deshalb unmittelbar nach der Anzeige und VOR der
    // Todesabfrage -- Z. 5223 zieht die Trefferpunkte erst danach ab, eine
    // toedliche Falle klingt also noch.
    if (result->trap_result != nullptr && !result->has_staged_trap()) {
        _play_sound_steps(result->trap_result->sound_steps);
    }
    // Z. 3262/3304/104 enden alle auf `GOSUB10000` bzw. drucken die Statuszahl
    // selbst -- der Rundenkopf schreibt den Statuskasten nach JEDEM Zug neu,
    // nicht nur bei Schaden (Astralregeneration und Nahrungsverbrauch aendern
    // ihn ebenfalls, ohne eine Meldung zu hinterlassen).
    game_state->character_updated.emit(game_state->character);
    if (_handle_turn_death(game_state, result)) {
        co_return;
    }
    if (result->exited_to_overworld) {
        _leave_to_overworld();
        co_return;
    }
    if (action == DungeonTurnProcessor::Action::SEARCH) {
        // SUCHEN aendert weder Position noch Blickrichtung (result.moved/
        // turned bleiben false), kann aber state.door_pass_flag setzen
        // (siehe dungeon_door_service.gd) -- die Stempelansicht muss
        // trotzdem neu gezeichnet werden, damit ein gefundener Geheimgang
        // sofort als offener Torbogen sichtbar wird (siehe
        // DungeonStampRenderer._draw_door_overlay_ring1()). Kamera/
        // Geometrie bleiben unveraendert, daher kein render_level()/
        // update_camera() noetig.
        _apply_darkness(state);
    }
    // Nach der Sichtfenster-Neuzeichnung, nicht davor: `update_stamp_view()`
    // blendet jede stehende Ueberlagerung aus, und im Original zeichnet
    // Z. 5600 `SYS49650` den Blick ebenfalls erst neu, bevor Z. 5621 den
    // Splitter darueberschreibt (Nr. 242).
    if (result->crystal_shard_on_ceiling) {
        _show_shard_overlay(DungeonStampRenderer::render_shard_ceiling_overlay());
    }
    if (result->crypt_combat_active) {
        _is_in_crypt_combat = true;
        _show_count();
        co_await _wait_crypt_seconds(KrolocCryptCombatService::ENTRY_RAMP_SECONDS);
        if (_ingame_screen == nullptr || !is_inside_tree()) {
            co_return;
        }
    } else if (result->crypt_combat_ended) {
        _is_in_crypt_combat = false;
    }
    if (result->encounter != nullptr) {
        _begin_encounter(result->encounter);
        co_return;
    }
    _update_status(result);
}

// `GOSUB300` nach Schritt, Drehung und Leiter.
void Dungeon3DController::_redraw_after_move(Ref<DungeonTurnResult> result, Ref<DungeonRuntimeState> state, Int action) {
    bool is_turn_only = result->turned && !result->moved;
    Ref<DungeonLevelData> current_level = _map_data->get_level(state->level_index);
    if (current_level != nullptr) {
        // Billige No-Op, falls die Ebene unveraendert blieb (siehe
        // Dungeon3DView.render_level()) -- deckt sowohl normale Schritte
        // als auch Leiterwechsel (Ebenenindexwechsel) ab.
        _dungeon_view->render_level(current_level);
        _update_map_name_banner(current_level);
    }
    // Z. 300 haengt an `GOSUB300` nach JEDER Drehung und jedem Schritt.
    _update_compass_banner(state);
    bool animate_camera = action != DungeonTurnProcessor::Action::CLIMB;
    _dungeon_view->update_camera(state, is_turn_only, animate_camera);
    _apply_darkness(state);
    if (result->entered_special_room) {
        _dungeon_view->show_special_room_view();
    }
}

// Bei Tod (Kampf/Falle wird zentral wiederverwendet -- Gift/Hunger siehe
// dungeon_turn_processor.gd): keine weitere Interaktion mehr. Sperrt
// Eingabe/leert die Warteschlange VOR dem Aufruf von request_death(), auch
// wenn der zentrale DeathFlowController (siehe
// scripts/death/death_flow_controller.gd) den Szenenwechsel ohnehin synchron
// ausloest -- explizite Absicherung statt stillschweigender Verlass auf
// Reihenfolge-Zufall. Liefert true, wenn der Zug damit beendet ist.
bool Dungeon3DController::_handle_turn_death(Ref<GameStateData> game_state, Ref<DungeonTurnResult> result) {
    if (!result->is_dead) {
        return false;
    }
    _is_transitioning = true;
    _transition_kind = "death"_s;
    _typed_keys->clear();
    // Nr. 549: Z. 100 zaehlt den Zug (`SYS5440`) und laesst dann Gift und
    // Hunger wirken; die Falle (Z. 5225) schlaegt vor diesem Rundenkopf zu.
    bool in_trap = result->death_cause == DungeonTurnProcessor::TRAP_DEATH_CAUSE;
    game_state->request_death(
        result->death_cause, ""_s, in_trap ? "dungeon_trap"_s : "dungeon"_s,
        in_trap ? _turn_processor->turn_count() : _turn_processor->current_turn_number());
    return true;
}

// Eine Runde, die nur aus dem Rundenkopf besteht -- fuer die Tasten, deren
// Original-Unterprogramm mit `GOTO100` zurueckkehrt, ohne selbst Bewegung
// oder Kampf zu sein: `E` (Z. 137/812), `I` (Z. 142), `Z` (Z. 140), `W`
// (Z. 136), `R` (Z. 138) und jede unbekannte Taste (Z. 199). Dieselbe Regel
// wie auf der Weltkarte, wo jeder Tastendruck auf `GOTO4` endet (siehe
// WorldMapView).
void Dungeon3DController::_run_idle_turn(Int poison_action) {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || _map_data == nullptr || game_state->character == nullptr) {
        return;
    }
    if (_is_transitioning) {
        return;
    }
    Ref<DungeonTurnResult> result = _turn_processor->process_idle_turn(_map_data, game_state->character, poison_action);
    _last_result = result;
    _show_turn_head_messages(result);
    if (_sound_steps_running) {
        _sounds_after_steps = result->sound_event_ids.duplicate();
    } else if (!result->sound_event_ids.is_empty()) {
        OriginalAudioController::play_shared_event_chain(result->sound_event_ids);
    }
    game_state->character_updated.emit(game_state->character);
    if (_handle_turn_death(game_state, result)) {
        return;
    }
    _update_status(result);
}

// Aktualisiert das Namensbanner im oberen Kartenrahmen (siehe
// IngameScreen.set_map_name_banner(), DungeonMapData.level_name_prefix) --
// an jeder Stelle aufzurufen, an der auch render_level() fuer eine
// (moeglicherweise neue) Ebene aufgerufen wird.
void Dungeon3DController::_update_map_name_banner(Ref<DungeonLevelData> level) {
    if (level != nullptr) {
        _update_map_name_banner_text(level->gewoelbe_nr);
    }
}

void Dungeon3DController::_update_map_name_banner_text(Int level_number) {
    if (_ingame_screen == nullptr) {
        return;
    }
    String prefix = _map_data != nullptr ? _map_data->level_name_prefix : "GEWÖLBE"_s;
    // Zwei Leerzeichen zwischen Namen und Ebenennummer (Nutzerkorrektur,
    // live per VICE-Bildschirm-RAM bestaetigt: " GEWOELBE  1 " -- die
    // symmetrische Zentrierung in DddMapNameBanner._center_in_field()
    // reproduziert damit exakt das Original-Padding).
    _ingame_screen->set_map_name_banner("%s  %d"_s % array({prefix, level_number}));
}

// Kompassanzeige in der unteren Kartenkante (`ddd.twnm.prg`/
// `ddd.twnp.prg` Z. 300: `IFPEEK(49354)THEN...MID$("NORDENOSTEN SÜDEN
// WESTEN",1+6*A,6)`). Ohne Kompass im Gepaeck druckt das Original gar
// nichts -- die Kante bleibt dann durchgehend.
void Dungeon3DController::_update_compass_banner(Ref<DungeonRuntimeState> state) {
    if (_ingame_screen == nullptr) {
        return;
    }
    Ref<GameStateData> game_state = _get_game_state();
    Ref<GameFlagState> flag_state = game_state != nullptr ? game_state->game_flag_state : Ref<GameFlagState>(nullptr);
    if (state == nullptr || !DungeonCompass::has_compass(flag_state)) {
        _ingame_screen->set_compass_banner(""_s);
        return;
    }
    _ingame_screen->set_compass_banner(DungeonCompass::direction_text(state->facing));
}

// Nr. 502: `twnm`/`twnp` Z. 13000-13030 schreiben beim Tod nur ins
// Meldungsfenster -- Ansicht, Gegner, Kopfzeile und Kompass bleiben stehen
// (siehe DeathViewportSnapshot).
Dictionary Dungeon3DController::prepare_death_viewport() {
    if (_dungeon_view == nullptr || _ingame_screen == nullptr) {
        return Dictionary();
    }
    return dict(
        {{"pictures"_s, _dungeon_view->visible_pictures()},
         {"map_name"_s, _ingame_screen->get_map_name_banner_text()},
         {"compass"_s, _ingame_screen->get_compass_banner_text()}});
}

void Dungeon3DController::_apply_darkness(Ref<DungeonRuntimeState> state) {
    if (_dungeon_view == nullptr) {
        return;
    }
    bool is_lit = DungeonLightService::is_lit(state);
    _dungeon_view->set_geometry_visible(is_lit);
    if (_map_data != nullptr && state != nullptr) {
        Ref<DungeonLevelData> level = _map_data->get_level(state->level_index);
        // Korrekturauftrag: "ES IST DUNKEL!" erscheint im Original direkt im
        // schwarzen Kartenfenster (siehe DungeonStampRenderer._draw_dark_message()),
        // nicht mehr zusaetzlich im rechten Meldungsbereich -- update_stamp_view()
        // deckt deshalb jetzt auch den unlit-Fall ab (vorher nur bei is_lit
        // aufgerufen, das Sichtfenster blieb dann leer/schwarz ohne Text).
        _dungeon_view->update_stamp_view(level, state);
    }
}

// Z. 800-812. Der Klang steht auf Z. 810 hinter "BRENNT!", die Rampe auf
// Z. 812.
//
// Im Original klingt er NUR bei erfolgreichem Entzuenden: Z. 801 ("WOZU?",
// es brennt schon) und Z. 802 ("KEINE VORHANDEN!", Vorrat leer) springen
// vorher zurueck.
//
// Z. 800-804 in voller Reihenfolge -- sie ist nicht symmetrisch und darf
// nicht "aufgeraeumt" werden:
//
//   1. Lampe im Besitz (49355)? Dann IMMER Lampe, F=1E38. Die
//      "WOZU?"-Sperre wird uebersprungen, ein Lampenbesitzer kann also
//      beliebig oft nachzuenden.
//   2. Sonst: brennt schon etwas (F)? "WOZU?", kein Verbrauch.
//   3. Sonst: Vorrat leer (49356=0)? "KEINE VORHANDEN!", kein Verbrauch.
//   4. Sonst: eine Fackel abziehen, F=100.
//
// Alle vier Ausgaenge enden auf `GOTO100` und ziehen damit eine Runde
// (siehe [[feedback_a_jump_target_is_the_turn]]) -- die Runde liegt beim
// Aufrufer.
void Dungeon3DController::_ignite_torch() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->dungeon_runtime_state == nullptr) {
        return;
    }
    Ref<DungeonRuntimeState> state = game_state->dungeon_runtime_state;
    Ref<GameFlagState> flags = game_state->game_flag_state;
    bool has_lamp = flags != nullptr && flags->has_flag(LAMP_FLAG_ID);
    // Z. 800: `PRINT"ENTZÜNDE ";` und dahinter auf derselben Zeile das Wort.
    TypedArray<String> lines = array_of<String>({MSG_IGNITE_PREFIX + (has_lamp ? MSG_LAMP : MSG_TORCH)});
    if (has_lamp) {
        DungeonLightService::ignite_lamp(state);
    } else if (DungeonLightService::is_lit(state)) {
        _ingame_screen_lines(lines, MSG_ALREADY_LIT, IngameScreen::BLOCKED_MESSAGE_COLOR());
        _consume_input();
        return;
    } else {
        Int torches = flags != nullptr ? to_int(flags->get_value(TORCH_FLAG_ID)) : 0;
        if (torches <= 0) {
            _ingame_screen_lines(lines, MSG_NO_TORCHES, IngameScreen::BLOCKED_MESSAGE_COLOR());
            _consume_input();
            return;
        }
        // Z. 804 `POKE49356,PEEK(49356)-1`.
        flags->set_value(TORCH_FLAG_ID, torches - 1);
        DungeonLightService::ignite_torch(state);
    }
    _ingame_screen_lines(lines, MSG_BURNING, IngameScreen::PROMPT_COLOR());
    OriginalAudioController::play_shared_event(DungeonLightService::SOUND_LIGHT_LIT);
    _apply_darkness(state);
    _update_debug_text();
    _consume_input();
}

// Z. 800 druckt die Aktionszeile in der laufenden Farbe, Z. 801/802/810 die
// Antwort darunter in ihrer eigenen ({96} rot bzw. {9E} gelb).
void Dungeon3DController::_ingame_screen_lines(TypedArray<String> action_lines, String result_line, Color result_color) {
    if (_ingame_screen == nullptr) {
        return;
    }
    // Z. 800 `PRINT"ENTZÜNDE ";` steht ohne `SYS5681` und haengt sich damit
    // an das Cursordreieck (Nr. 179.2).
    _echo_action_lines(action_lines);
    _ingame_screen->append_new_lines(array_of<String>({result_line}), result_color);
}

// ----- BENUTZE (DRAC/KRAL, FLOE/GLAS -- siehe
// docs/crystal_shard_bonus_room_original_analysis.md Abschnitt 2.3) -----

void Dungeon3DController::_start_use_word_input() {
    _is_awaiting_use_word = true;
    _use_word_buffer = ""_s;
    // Z. 5300: `BENUTZE` haengt am Cursordreieck, die Aufforderung darunter
    // ist die neue Zeile hinter `SYS5681` (Nr. 179.2).
    _echo_action(MSG_USE_HEADER);
    if (_ingame_screen == nullptr) {
        return;
    }
    // Z. 5300 zweiter Teil plus Z. 5310 `PRINT"{C7}{9D}";` -- die
    // Aufforderung bleibt eingabebereit stehen, der Cursor sitzt hinter
    // ihrem Leerzeichen (Nr. 183). Dasselbe Muster wie beim
    // Ausruestungswechsel (`_start_equipment_prompt()`).
    _ingame_screen->show_input_prompt(MSG_USE_PROMPT, IngameScreen::PROMPT_COLOR());
}

void Dungeon3DController::_handle_use_word_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    // KEINE Ruecktaste -- die Regel steht samt Beleg in
    // DungeonItemUseService.accepts_letter_key() (Z. 5320).
    if (!DungeonItemUseService::accepts_letter_key(KeyboardLayout::command_keycode(key_event))) {
        return;
    }
    String letter = chr(KeyboardLayout::command_keycode(key_event));
    _use_word_buffer += letter;
    // Z. 5330 `PRINTU$;` schreibt den Buchstaben mit, Z. 5310 setzt den
    // Cursor gleich dahinter neu -- die Zeile waechst also sichtbar
    // (`-WAS? D`, `-WAS? DR`, ...). `update_input_prompt()` ist genau
    // dieses Paar: Aufforderung gelb, Antwort weiss, Cursor bleibt
    // (Abweichung Nr. 183).
    if (_ingame_screen != nullptr) {
        _ingame_screen->update_input_prompt(MSG_USE_PROMPT, _use_word_buffer, IngameScreen::PROMPT_COLOR());
    }
    if (_use_word_buffer.length() < USE_WORD_LENGTH) {
        return;
    }
    String keyword = _use_word_buffer;
    _use_word_buffer = ""_s;
    _is_awaiting_use_word = false;
    _run_use_item(keyword);
}

Task<void> Dungeon3DController::_run_use_item(String keyword) {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || _map_data == nullptr) {
        co_return;
    }
    Ref<DungeonRuntimeState> state = game_state->dungeon_runtime_state;
    if (state == nullptr) {
        co_return;
    }
    if (_is_in_crypt_combat) {
        Ref<DungeonTurnResult> crypt_result = _turn_processor->process_crypt_use_item(
            state, game_state->character, game_state->quest_item_state, game_state->game_flag_state, keyword, _rng);
        _finish_crypt_action(crypt_result);
        co_return;
    }
    Ref<DungeonTurnResult> result =
        _turn_processor->process_use_item(_map_data, state, game_state->character, game_state->quest_item_state, keyword, _rng);
    _last_result = result;
    // Die Splitter-Szene bringt ihre eigene Reihenfolge mit: das Original
    // setzt jeden der drei Klaenge hinter SEINEN Satz (Z. 5520/5530/5552)
    // und zieht die Saetze mit zwei Wartepaaren und der Fallbewegung
    // auseinander. Sie uebernimmt deshalb Text UND Klang, und die
    // Sammelausgabe unten faellt fuer sie aus (Nr. 241.5).
    if (result->crystal_shard_sequence) {
        Int taken = result->sound_event_ids.find(DungeonItemUseService::SOUND_SHARD_TAKEN);
        co_await _play_crystal_shard_sequence(result->sound_event_ids.slice(taken));
    } else {
        co_await _show_turn_messages(result);
    }
    _show_turn_head_messages(result);
    if (!result->sound_event_ids.is_empty() && !result->crystal_shard_sequence) {
        OriginalAudioController::play_shared_event_chain(result->sound_event_ids);
    }
    // Siehe _run_action(): der Rundenkopf schreibt den Statuskasten nach
    // JEDEM Zug neu, nicht nur beim Fund eines Questgegenstands.
    game_state->character_updated.emit(game_state->character);
    if (_handle_turn_death(game_state, result)) {
        co_return;
    }
    _update_status(result);
}

// ----- Splitter-Szene der Schatzhoehle (twnm Z. 5510-5552, Nr. 241.5) -----

// Die vier Saetze der Glasfloetenszene erscheinen im Original NICHT auf
// einmal. Zwischen ihnen stehen zwei Wartepaare und eine elfschrittige
// Fallbewegung, und jeder der drei Klaenge steht hinter seinem eigenen
// Satz:
//
//   5510 "DU SPIELST EINEN" / "TON AN."      5520 Klang 1 an
//   5522 445 Durchlaeufe, Gate aus, 501 Durchlaeufe
//   5524 "DER SPLITTER" / "REAGIERT!"        + Erscheinungsbild (Z. 3/4)
//   5530 Klang 2 an
//   5532 445 Durchlaeufe, Gate aus, 501 Durchlaeufe
//   5534 "ER SCHWEBT" / "HERAB!"
//   5540 elf Schritte, je 445 Durchlaeufe -- der Splitter faellt
//   5550 "DU NIMMST DEN" / "SPLITTER!"
//   5552 Ziegelverband ueber die letzte Position + Klang 3
//
// Bauart wie die Suchpunkte aus Nr. 239.4: Coroutine plus Eingabesperre.
// Der Aufrufer (_run_use_item) wartet sie mit `await` ab, und alles, was im
// Original nach Z. 5552 kommt -- Rundenkopf, Statuskasten --, kommt damit
// auch hier danach.
//
// Der Splitter ist beim Betreten dieser Methode bereits vergeben: das
// Original setzt `POKE49351,1` erst in Z. 5552, der Port aber schon im
// Service, weil dessen Rueckgabe den Zug abschliesst. Sichtbar wird der
// Unterschied nicht -- die Eingabesperre laesst bis Z. 5552 keinen Zug zu.
//
// `closing_sounds`: der dritte Klang und dahinter, was der Rundenkopf noch
// anschlaegt -- Gift und Hunger (Nr. 530).
Task<void> Dungeon3DController::_play_crystal_shard_sequence(TypedArray<String> closing_sounds) {
    if (_ingame_screen == nullptr) {
        co_return;
    }
    _is_playing_shard_sequence = true;
    // Z. 5510/5520
    _append_message_lines(DungeonItemUseService::MSG_PLAYS_TONE_LINES(), IngameScreen::PURPLE_MESSAGE_COLOR());
    OriginalAudioController::play_shared_event(DungeonItemUseService::SOUND_TONE_PLAYED);
    if (!co_await _wait_shard_pause()) {
        co_return;
    }
    // Z. 5524/5530 -- Text und Bild stehen auf DERSELBEN Zeile, das
    // Erscheinungsbild kommt also mit dem Satz und nicht nach ihm.
    _append_message_lines(DungeonItemUseService::MSG_SHARD_REACTS_LINES(), IngameScreen::YELLOW_MESSAGE_COLOR());
    _show_shard_overlay(DungeonStampRenderer::render_shard_reveal_overlay());
    OriginalAudioController::play_shared_event(DungeonItemUseService::SOUND_SHARD_ANSWERS);
    if (!co_await _wait_shard_pause()) {
        co_return;
    }
    // Z. 5534 -- stumm, hier laeuft nur die Bildfolge.
    _append_message_lines(DungeonItemUseService::MSG_SHARD_DESCENDS_LINES(), IngameScreen::CYAN_MESSAGE_COLOR());
    // Z. 5540/5542: gezeichnet wird VOR der Wartezeit, auch im letzten
    // Schritt -- `FORJ=0TO444:NEXTJ,I` steht hinter dem `PRINT`.
    for (Int step = 0; step < DungeonStampRenderer::SHARD_DESCENT_STEPS; ++step) {
        _show_shard_overlay(DungeonStampRenderer::render_shard_descent_overlay(step));
        if (!co_await _wait_shard_seconds(DungeonItemUseService::SHARD_DESCENT_STEP_SECONDS)) {
            co_return;
        }
    }
    // Z. 5550/5552 -- Nr. 325: `SYS5681:SYS5681:PRINT"{9E}DU NIMMST DEN"`,
    // eine Leerzeile hinter `HERAB!`.
    _ingame_screen->push_blank_line();
    _append_message_lines(DungeonItemUseService::MSG_SHARD_TAKEN_LINES(), IngameScreen::YELLOW_MESSAGE_COLOR());
    _show_shard_overlay(DungeonStampRenderer::render_shard_taken_overlay());
    OriginalAudioController::play_shared_event_chain(closing_sounds);
    _is_playing_shard_sequence = false;
}

// Das Wartepaar aus Z. 5522/5532: erst der stehende Ton, dann die Stille
// nach dem Gate-Off. Zwei getrennte Wartezeiten, weil im Original der
// `POKE` dazwischen steht (siehe DungeonItemUseService).
Task<bool> Dungeon3DController::_wait_shard_pause() {
    if (!co_await _wait_shard_seconds(DungeonItemUseService::SHARD_TONE_HOLD_SECONDS)) {
        co_return false;
    }
    co_return co_await _wait_shard_seconds(DungeonItemUseService::SHARD_TONE_RELEASE_SECONDS);
}

// Liefert `false`, wenn die Szene abgebrochen werden muss -- ein
// Szenenwechsel waehrend der Wartezeit (Tod, Verlassen) wuerde sonst in
// einen freigegebenen Bildschirm schreiben. Dieselbe Vorsichtsmassnahme
// wie in _echo_search_lines().
Task<bool> Dungeon3DController::_wait_shard_seconds(double seconds) {
    double scaled = seconds * shard_sequence_time_scale;
    if (scaled <= 0.0) {
        co_return true;
    }
    co_await get_tree()->create_timer(scaled)->timeout;
    if (_ingame_screen == nullptr || !is_inside_tree()) {
        _is_playing_shard_sequence = false;
        _hide_shard_overlay();
        co_return false;
    }
    co_return true;
}

void Dungeon3DController::_show_shard_overlay(Ref<Texture2D> texture) {
    if (_dungeon_view != nullptr && is_instance_valid(_dungeon_view)) {
        _dungeon_view->show_shard_overlay(texture);
    }
}

// Das Original laesst den Ziegelverband aus Z. 5552 stehen, bis der naechste
// `SYS49650` das Sichtfenster ohnehin neu malt -- die Ueberlagerung wird
// deshalb nicht am Szenenende versteckt, sondern von
// Dungeon3DView.update_stamp_view(). Hier braucht sie nur der Abbruchweg.
void Dungeon3DController::_hide_shard_overlay() {
    if (_dungeon_view != nullptr && is_instance_valid(_dungeon_view)) {
        _dungeon_view->hide_shard_overlay();
    }
}

// ----- Gruft-Kampfschleife (Graf Kroloc, siehe kroloc_crypt_combat_service.gd) -----

void Dungeon3DController::_handle_crypt_combat_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    // Z. 5622 hat gelesen und verlaesst die Zaehlschleife; Z. 5620 setzt
    // beim naechsten Durchlauf `Z=.`.
    _crypt_round_timer->reset("input"_s);
    // Tastenbelegung der Gruftschleife (`ddd.twnp.prg` Z. 5622-5630):
    // `A` Attacke, `B` BENUTZE, `/` Verlassen, `Z` Zauber, `W` Waffenwechsel,
    // `I` Inventur, Leertaste warten, alles andere "WIE BITTE...?". Die
    // Pfeiltasten sind Zweitbelegungen fuer die C64-Sondertasten (`/` = runter).
    //
    // Anders als in der Erkundungsschleife endet hier KEIN Zweig folgenlos:
    // Z. 5630 hat kein Sprungziel und laeuft in Z. 5631 weiter, die Leertaste
    // kommt ueber Z. 5622/5629/5621 an derselben Stelle heraus. Der Graf
    // greift also auch nach einer unbekannten Taste und nach dem Warten an.
    // Nr. 264: die Befehlstaste nach dem Zeichen auf der Taste. Die
    // Pfeiltasten bleiben davon unberuehrt -- sie tragen kein Zeichen und
    // fallen deshalb auf ihre Position zurueck.
    switch (KeyboardLayout::command_keycode(key_event)) {
        case KEY_A:
        case KEY_UP: {
            _run_crypt_action("attack"_s);
            break;
        }
        case KEY_DOWN:
        case KEY_SLASH: {
            _run_crypt_action("flee"_s);
            break;
        }
        case KEY_Z: {
            _run_crypt_action("spell"_s);
            break;
        }
        case KEY_W: {
            // Z. 5627 `IFU$="W"THENGOSUB3000:GOTO5631` -- danach greift der Graf
            // an, wie nach jeder anderen Aktion auch.
            _start_equipment_prompt(EquipmentPrompt::WEAPON, EquipmentPromptReturn::CRYPT);
            break;
        }
        case KEY_B: {
            _start_use_word_input();
            break;
        }
        case KEY_I: {
            _open_inventory_overview();
            break;
        }
        case KEY_SPACE: {
            // Z. 5622 `IFU$=" "THENZ=666:U$=""` -- die Leertaste zwingt den
            // Leerlaufzaehler ueber die Schwelle von Z. 5621 (dort `Z>100`,
            // nicht `Z>600` wie in den beiden anderen Schleifen).
            _run_crypt_action("wait"_s);
            break;
        }
        default: {
            _run_crypt_action("unknown"_s);
            break;
        }
    }
}

void Dungeon3DController::_run_crypt_action(String kind) {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr) {
        return;
    }
    Ref<DungeonRuntimeState> state = game_state->dungeon_runtime_state;
    if (state == nullptr) {
        return;
    }
    Ref<DungeonTurnResult> result;
    if (kind == "attack"_s) {
        result = _turn_processor->process_crypt_attack(state, game_state->character, game_state->game_flag_state, _rng);
    } else if (kind == "spell"_s) {
        result = _turn_processor->process_crypt_spell(state, game_state->character, game_state->game_flag_state, _rng);
    } else if (kind == "flee"_s) {
        result = _turn_processor->process_crypt_flee(state);
    } else if (kind == "wait"_s) {
        result = _turn_processor->process_crypt_wait(game_state->character, _rng);
    } else if (kind == "unknown"_s) {
        result = _turn_processor->process_crypt_unknown_command(game_state->character, _rng);
    } else {
        return;
    }
    _finish_crypt_action(result);
    if (kind == "flee"_s && result != nullptr && result->moved) {
        Ref<DungeonLevelData> current_level =
            _map_data != nullptr ? _map_data->get_level(state->level_index) : Ref<DungeonLevelData>(nullptr);
        if (current_level != nullptr) {
            _dungeon_view->render_level(current_level);
            _update_map_name_banner(current_level);
        }
        _dungeon_view->update_camera(state, false, true);
        _apply_darkness(state);
    }
}

void Dungeon3DController::_show_count(Int color_index) {
    if (_dungeon_view != nullptr) {
        _dungeon_view->show_combat_monster(KrolocCryptCombatService::COUNT_GRAPHIC_ID, color_index);
    }
}

// Haelt Eingabe und Leerlaufzaehler an. Ohne Blitzdauer (Tests) kein Warten,
// wie in _let_sound_ring().
Task<void> Dungeon3DController::_wait_crypt_seconds(double seconds) {
    if (combat_flash_seconds <= 0.0 || !is_inside_tree()) {
        co_return;
    }
    _is_playing_crypt_sequence = true;
    co_await get_tree()->create_timer(seconds)->timeout;
    _is_playing_crypt_sequence = false;
}

// Z. 5383 `FORI=0TO48:POKE831,FNR(15):GOSUB30054:SYS50976:NEXT:SYS49650`:
// der Graf flackert in wechselnden Farben und ist danach weg. Erst dann
// druckt Z. 5384 `GRAF KROLOC / IST TOT!`.
Task<void> Dungeon3DController::_play_count_destruction() {
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    Int started = Time::get_ticks_msec();
    for (Int step = 0; step < KrolocCryptCombatService::DESTRUCTION_SOUND_REPEATS; ++step) {
        _show_count(_rng->randi_range(1, KrolocCryptCombatService::DESTRUCTION_COLOR_COUNT));
        if (audio != nullptr) {
            audio->play_event(KrolocCryptCombatService::SOUND_COUNT_DESTROYED);
        }
        // Gegen die Startzeit gerechnet, damit sich die Bildgrenzen nicht
        // zu einer laengeren Szene aufsummieren.
        double due = double(step + 1) * KrolocCryptCombatService::DESTRUCTION_STEP_SECONDS;
        double rest = due - double(Time::get_ticks_msec() - started) / 1000.0;
        if (rest > 0.0) {
            co_await _wait_crypt_seconds(rest);
            if (_ingame_screen == nullptr || !is_inside_tree()) {
                co_return;
            }
        }
    }
    if (_dungeon_view != nullptr) {
        _dungeon_view->hide_combat_monster();
    }
}

Task<void> Dungeon3DController::_finish_crypt_action(Ref<DungeonTurnResult> result) {
    Ref<GameStateData> game_state = _get_game_state();
    _last_result = result;
    co_await _show_turn_messages(result);
    // Der Grafenkampf nutzt beide Klangwege: die Schritte tragen den einen
    // Blitz des Kampfes (Z. 5634), die Folge das Rattern des Zerfalls
    // (Z. 5383, neunundvierzig Anschlaege). Sie treten nie zusammen auf --
    // der toedliche Stoss beendet den Kampf ohne Gegenangriff.
    // Den Zerfall spielt _play_count_destruction() Schlag fuer Schlag.
    if (!result->sound_event_ids.is_empty() && !result->crypt_combat_victory) {
        OriginalAudioController::play_shared_event_chain(result->sound_event_ids);
    }
    if (!result->sound_steps.is_empty()) {
        _play_sound_steps(result->sound_steps, true);
    }
    if (result->crypt_combat_active) {
        _is_in_crypt_combat = true;
    } else if (result->crypt_combat_ended) {
        _is_in_crypt_combat = false;
        // Nr. 502: beim Tod bleibt der Graf im Bild stehen.
        if (_dungeon_view != nullptr && !result->is_dead) {
            _dungeon_view->hide_combat_monster();
        }
    }
    if (game_state != nullptr && game_state->character != nullptr) {
        game_state->character_updated.emit(game_state->character);
    }
    if (result->is_dead) {
        _is_transitioning = true;
        _transition_kind = "death"_s;
        _typed_keys->clear();
        if (game_state != nullptr) {
            game_state->request_death(
                result->death_cause, KrolocCryptCombatService::DISPLAY_NAME, "dungeon_special_battle"_s, _turn_processor->turn_count());
        }
        co_return;
    }
    // Z. 5700 (Gruft verlassen) und Z. 5385 (Graf tot) enden auf `GOTO100`,
    // also im Rundenkopf (Nr. 461).
    if (result->crypt_combat_ended) {
        _run_idle_turn();
        co_return;
    }
    _update_status(result);
}

// ----- Ebenenwechsel/Ausgang -----

Task<void> Dungeon3DController::_leave_to_overworld() {
    if (_is_transitioning) {
        co_return;
    }
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr) {
        game_state->dungeon_runtime_state = nullptr;
        game_state->leave_location();
    }
    _is_transitioning = true;
    _transition_kind = "exit_to_world_map"_s;
    if (co_await _play_exit_scene()) {
        _perform_scene_transition(WORLD_MAP_SCENE_PATH);
    }
}

// Z. 950-970: im Durchgang erscheint Zeile fuer Zeile das Tageslicht, dann
// haelt das Bild rund vier Sekunden. Bis 2026-12-25 sprang der Port sofort
// auf die Weltkarte, `NACH DRAUSSEN.` war nie zu lesen (Nr. 375).
Task<bool> Dungeon3DController::_play_exit_scene() {
    Ref<SceneTree> tree = is_inside_tree() ? get_tree() : Ref<SceneTree>(nullptr);
    if (tree == nullptr || tree->current_scene != Ref<Dungeon3DController>(this) || _dungeon_view == nullptr) {
        co_return true;
    }
    _update_map_name_banner_text(DungeonTransitionService::EXIT_LEVEL_NUMBER);
    for (Int light_rows = 0, light_rows_end = DungeonStampRenderer::EXIT_LIGHT_ROWS + 1; light_rows < light_rows_end; ++light_rows) {
        _dungeon_view->show_exit_view(light_rows);
        co_await tree->create_timer(DungeonTransitionService::EXIT_LIGHT_ROW_SECONDS)->timeout;
        if (!is_inside_tree()) {
            co_return false;
        }
    }
    co_await tree->create_timer(DungeonTransitionService::EXIT_HOLD_SECONDS)->timeout;
    co_return is_inside_tree();
}

// Reine Weitergabe an das bereits bestehende zentrale Kampfsystem (siehe
// Architekturregel oben) -- keine eigene Kampflogik. `return_scene` traegt
// den Pfad DIESER Dungeonszene (siehe WorldEncounterData-Klassendoku), damit
// CombatFieldController nach Kampfende hierher statt zur Weltkarte
// zurueckkehrt (siehe docs/normal_combat_variant_inventory.md, behebt die
// zuvor hier dokumentierte Einschraenkung). dungeon_runtime_state bleibt in
// GameStateData unveraendert erhalten (siehe CombatState.initialize_from_encounter()/
// GameStateData._return_to_overworld_after_encounter() -- beruehrt weder
// dungeon_runtime_state noch is_inside_location/current_area_id), sodass die
// zurueckkehrende Dungeonszene exakt an derselben Position/Ebene/Blickrichtung
// fortsetzt.
// KORRIGIERT (Nutzerhinweis 2026-08-06, siehe
// docs/dungeon_combat_screen_analysis.md): frueher wurde hier in
// scenes/combat/combat_field.tscn gewechselt -- also in den
// Weltkarten-TAKTIKKAMPF mit 11x11-Raster. Das Original kennt im Dungeon
// kein Kampffeld: es zeigt genau EIN Monster, gross, ueber dem stehenden
// Dungeonblick (Z. 1000), und weist jede Bewegung mit "BEWEGEN...?" /
// "ERST KÄMPFEN!" ab (Z. 1200). Deshalb kein Szenenwechsel mehr.
Task<void> Dungeon3DController::_begin_encounter(Ref<WorldEncounterData> encounter) {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr) {
        co_return;
    }
    Ref<DungeonCombatState> combat = make<DungeonCombatState>();
    Int monster_index = encounter->dungeon_monster_index;
    Int level_number = maxi(encounter->dungeon_level_number, 1);
    if (!combat->initialize(monster_index, game_state->character, level_number, _rng)) {
        push_error("Dungeon3DController: Kampf gegen Monsterindex %d nicht initialisierbar."_s % monster_index);
        co_return;
    }
    if (_map_data != nullptr && game_state->dungeon_runtime_state != nullptr) {
        combat->gold_level = LootRollService::dungeon_gold_level(_map_data->cell_index(game_state->dungeon_runtime_state));
    }
    _dungeon_combat = combat;
    if (_dungeon_view != nullptr) {
        _dungeon_view->show_combat_monster(combat->monster_graphic_id, combat->monster_color_index);
    }
    TypedArray<String> encounter_lines = combat->build_encounter_messages();
    TypedArray<Dictionary> spans = combat->last_message_color_spans;
    // Z. 1012: der Ueberfallklang. `build_encounter_messages()` legt ihn in
    // dieselbe Schrittliste, aus der auch jeder Kampfzug gespielt wird.
    _play_sound_steps(combat->last_combat_steps);
    // Nr. 517: solange er klingt, stehen nur der Name und "GREIFT AN!" da.
    Int announced = DungeonCombatState::ANNOUNCEMENT_LINE_COUNT;
    _append_with_color_spans(encounter_lines.slice(0, announced), spans);
    if (!co_await _hold_for_encounter_sound()) {
        co_return;
    }
    Array rest_spans;
    for (Dictionary span : spans) {
        if (to_int(span["from"_s]) >= announced) {
            rest_spans.append(dict({{"from"_s, to_int(span["from"_s]) - announced}, {"color_index"_s, span["color_index"_s]}}));
        }
    }
    _append_with_color_spans(encounter_lines.slice(announced), rest_spans);
    _ingame_screen_idle_cursor();
}

// Z. 1012-1016: die Ueberfallrampe haelt das Spiel auf; Tasten, die waehrend
// dessen fallen, loescht `POKE198,0`. Liefert `false`, wenn der Bildschirm
// inzwischen weg ist.
Task<bool> Dungeon3DController::_hold_for_encounter_sound() {
    double seconds = ENCOUNTER_SOUND_SECONDS * combat_flash_seconds;
    if (seconds <= 0.0 || !is_inside_tree()) {
        co_return true;
    }
    _is_announcing_encounter = true;
    co_await get_tree()->create_timer(seconds)->timeout;
    _is_announcing_encounter = false;
    co_return _ingame_screen != nullptr&& is_inside_tree();
}

// ----- Zauber (MAG.LICHT etc., wiederverwendet bestehendes Magiesystem) -----

void Dungeon3DController::_start_non_combat_spell_conversation() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr || _ingame_screen == nullptr) {
        return;
    }
    Ref<Script> conversation_script = cast<Script>(load("res://scripts/magic/non_combat_spell_conversation.gd"_s));
    if (conversation_script == nullptr) {
        return;
    }
    _non_combat_spell_conversation = conversation_script->new_();
    // Kein "ist doch schon hell"-Vorbehalt: das Original kennt fuer MAG.
    // LICHT keine solche Sperre (twnm/twnp Z. 4041 sperrt nur 5/8/12/13/16,
    // Z. 4121 zusaetzlich den Dungeonkampf) -- die `WOZU?`-Pruefung in Z. 801
    // gehoert zum Fackel-Befehl. Siehe
    // docs/non_combat_spell_world_effects_analysis.md Abschnitt 2.3.
    // Der Dungeon-Lichtzustand wird durchgereicht, weil MAG. LICHT genau ihn
    // setzt (Z. 4126 `F=100`).
    bool in_dungeon_combat = _dungeon_combat != nullptr && !_dungeon_combat->combat_finished;
    TypedArray<String> messages =
        invoke(
            _non_combat_spell_conversation, "start"_s, game_state->character, SpellCastingService::CONTEXT_DUNGEON, ""_s, Variant(),
            game_state->dungeon_runtime_state, in_dungeon_combat || _is_in_crypt_combat)
            .to<TypedArray<String>>();
    // Z. 4000 `PRINT"ZAUBERSPRUCH{13}":SYS5681:PRINT"{9E}-WELCHER? ..."` --
    // das Aktionswort haengt am Cursordreieck, die Abfrage steht darunter
    // (Nr. 179.2).
    _echo_action_lines(messages);
    _update_debug_text();
}

// Zaubermenue INNERHALB der Kampfschleife (Z. 1137
// `IFU$="Z"THENH=1:ZZ=0:GOSUB4000:GOTO1210`). Dieselbe Unterroutine wie in
// der Erkundung, nur mit `H=1` -- deshalb dieselbe Gespraechsklasse, nur mit
// SpellCastingService.CONTEXT_DUNGEON_COMBAT statt CONTEXT_DUNGEON.
//
// Ausgabe wie in der Erkundung (Nr. 383): das Aktionswort steht hinter dem
// Cursordreieck, Buchstabe und Folgezeilen laufen ueber
// `_advance_spell_menu()`.
void Dungeon3DController::_start_combat_spell_conversation() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr || _ingame_screen == nullptr) {
        return;
    }
    Ref<Script> conversation_script = cast<Script>(load("res://scripts/magic/non_combat_spell_conversation.gd"_s));
    if (conversation_script == nullptr) {
        return;
    }
    _non_combat_spell_conversation = conversation_script->new_();
    TypedArray<String> messages = invoke(
                                      _non_combat_spell_conversation, "start"_s, game_state->character,
                                      SpellCastingService::CONTEXT_DUNGEON_COMBAT, ""_s, Variant(), game_state->dungeon_runtime_state, true)
                                      .to<TypedArray<String>>();
    _echo_action_lines(messages);
    _update_debug_text();
}

Task<void> Dungeon3DController::_handle_combat_spell_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        co_return;
    }
    if (!co_await _hold_for_concentration(_advance_spell_menu(key_event))) {
        co_return;
    }
    if (truthy(prop(_non_combat_spell_conversation, "is_active"_s))) {
        _replay_spell_answer();
        co_return;
    }
    // Klangreihenfolge des Originals: erst der Zauberklang aus dem
    // jeweiligen Zweig (Z. 4504 usw.), dann -- ueber Z. 1210 -> 1310 -- der
    // Trefferklang aus Z. 1600. Deshalb VOR _after_combat_step().
    // Ueber dieselbe Schrittliste (Nr. 510): ein eigener Aufruf davor wurde vom
    // ersten Kampfklang sofort abgeschnitten, samt Zauberblitz.
    _spell_steps_before_combat = _spell_sound_steps();
    Int spell_id = to_int(prop(prop(_non_combat_spell_conversation, "state"_s), "selected_spell_id"_s));
    Ref<SpellCastResult> cast_result = prop(prop(_non_combat_spell_conversation, "state"_s), "last_result"_s).to<SpellCastResult>();
    _after_combat_step(_dungeon_combat->cast_spell(spell_id, cast_result));
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr && game_state->character != nullptr) {
        game_state->character_updated.emit(game_state->character);
    }
    _replay_typed_keys();
}

// ----- Ausruestungswechsel (Z. 3000-3084 Waffe, Z. 3100-3150 Ruestung) -----
//
// Beide Unterprogramme stehen wortgleich in `ddd.twnm.prg` und
// `ddd.twnp.prg` (per diff geprueft) und sind bis auf EINE Zeile identisch
// mit den Weltkartenfassungen `ddd.twna.prg` Z. 232-246/247-254 -- siehe
// docs/dungeon_equipment_change_analysis.md.

// Oeffnet den Buchstabenprompt. `return_loop` merkt sich, wer nach dem
// RETURN des Unterprogramms am Zug ist (siehe EquipmentPromptReturn).
void Dungeon3DController::_start_equipment_prompt(Int kind, Int return_loop) {
    if (_ingame_screen == nullptr) {
        return;
    }
    _equipment_prompt = kind;
    _equipment_prompt_return = return_loop;
    bool is_weapon = kind == EquipmentPrompt::WEAPON;
    // Z. 3000/3100 drucken die Ueberschrift OHNE Zeilenumbruch an die stehende
    // Cursorzeile ("▶WAFFE BENUTZEN"), die Eingabeaufforderung darunter traegt
    // den Cursor selbst (`[$05]G[$9D]`) -- dasselbe Muster wie im
    // Weltkarten-Kampf, siehe CombatFieldController.
    _ingame_screen->append_movement_result(is_weapon ? MSG_WEAPON_HEADER : MSG_ARMOR_HEADER);
    _ingame_screen->show_input_prompt(is_weapon ? WEAPON_LETTER_PROMPT : ARMOR_LETTER_PROMPT, IngameScreen::PROMPT_COLOR());
}

// Z. 3020 `IFU$<"A"ORU$>"S"THENU$=CHR$(PEEK(49246)+65)` bzw. Z. 3120 mit
// `"G"`/`PEEK(49247)` -- eine Taste ausserhalb des gueltigen Bereichs waehlt
// die AKTUELL getragene Ausruestung und beendet das Unterprogramm trotzdem.
// Es gibt hier also kein Warten auf eine gueltige Eingabe (anders als in
// CombatFieldController._weapon_index_from_input(), das bewusst weiterwartet,
// weil dort kein Zug auf dem Spiel steht).
void Dungeon3DController::_handle_equipment_letter_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    Int kind = _equipment_prompt;
    Int return_loop = _equipment_prompt_return;
    _equipment_prompt = EquipmentPrompt::NONE;
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr) {
        return;
    }
    Ref<CharacterData> character = game_state->character;
    Int keycode = KeyboardLayout::command_keycode(key_event);
    Ref<EquipmentResult> result;
    TypedArray<String> lines;
    if (kind == EquipmentPrompt::WEAPON) {
        Int weapon_index = character->equipped_weapon_id;
        if (keycode >= WEAPON_LETTER_MIN && keycode <= WEAPON_LETTER_MAX) {
            weapon_index = keycode - WEAPON_LETTER_MIN;
        }
        _echo_equipment_letter(WEAPON_LETTER_MIN, weapon_index);
        // Nr. 201: fragt das Original bei dieser Waffe nach dem Schild
        // (Z. 3060/3070, nur Index 18), wird er zunaechst NICHT angelegt --
        // Z. 3050 hat ihn gerade auf 0 gesetzt, und ob Z. 3080 ueberhaupt
        // erreicht wird, entscheidet erst die Antwort.
        bool asks_for_shield = EquipmentService::weapon_asks_for_shield(weapon_index);
        result = EquipmentService::equip_weapon(character, weapon_index, !asks_for_shield);
        lines = EquipmentChangeLines::weapon_lines(character, weapon_index, result, !asks_for_shield);
        if (result->success && asks_for_shield) {
            _open_shield_prompt(character, weapon_index, lines, return_loop);
            return;
        }
    } else {
        Int armor_index = character->equipped_armor_id;
        if (keycode >= ARMOR_LETTER_MIN && keycode <= ARMOR_LETTER_MAX) {
            armor_index = keycode - ARMOR_LETTER_MIN;
        }
        _echo_equipment_letter(ARMOR_LETTER_MIN, armor_index);
        // Der Dungeon kennt die Weltkarten-Ausnahme fuer die Magische Ruestung
        // NICHT (`twna` Z. 251 hat in beiden Dungeontreibern keine
        // Entsprechung), deshalb `allow_magic_armor_exception=false`.
        result = EquipmentService::equip_armor(character, armor_index, false);
        lines = EquipmentChangeLines::armor_lines(armor_index, result);
    }
    // Z. 3030/3130 `PRINT"[$96]"W$(...)` -- das Farbbyte steht VOR dem
    // Gegenstandsnamen und gilt bis zum naechsten. In beiden Unterprogrammen
    // folgt keines mehr, also sind alle Folgezeilen ("BEREIT."/"ANGELEGT."/
    // "HAST DU NICHT!"/die beiden Absagen/die Schildzeilen) ebenfalls hellrot.
    //
    // Kein `show_idle_cursor()` hier: den setzt in allen drei Faellen erst der
    // Rueckkehrpfad unten, nachdem seine eigenen Zeilen stehen (Z. 106 druckt
    // den Cursor am Anfang der naechsten Runde, nicht am Ende dieser).
    if (_ingame_screen != nullptr && !lines.is_empty()) {
        _ingame_screen->append_new_lines(lines, IngameScreen::BLOCKED_MESSAGE_COLOR());
        // Nr. 306: der offene Zeilenwechsel des Unterprogramms bleibt vor dem
        // Cursor als Leerzeile stehen -- in der Erkundungsschleife (Z. 106)
        // wie im KAMPF (Z. 1136 `GOSUB3000:GOTO2000`, Rueckkehr nach Z. 1100
        // `KP=1:GOSUB3500:SYS5681`). Beides am 2026-09-18 gemessen, der
        // Kampf auch mit handelndem Gegner: dessen Meldung bringt ihr eigenes
        // `SYS5681` mit und rueckt unter die Leerzeile.
        for (Int _break = 0, break_end = EquipmentChangeLines::open_line_breaks(lines, result); _break < break_end; ++_break) {
            _ingame_screen->push_blank_line();
        }
    }
    if (result->success) {
        game_state->character_updated.emit(character);
    }
    // Rueckkehr des Unterprogramms: Z. 136/138 `GOTO100` (Rundenkopf),
    // Z. 1136 `GOTO2000` (Gegnerzug), Z. 5627 `GOTO5631` (Graf greift an).
    switch (return_loop) {
        case EquipmentPromptReturn::COMBAT: {
            if (_dungeon_combat != nullptr && !_dungeon_combat->combat_finished) {
                _after_combat_step(_dungeon_combat->consume_turn_without_action());
            }
            break;
        }
        case EquipmentPromptReturn::CRYPT: {
            _finish_crypt_action(_turn_processor->process_crypt_counterattack_only(character, _rng));
            break;
        }
        default: {
            _run_idle_turn();
            break;
        }
    }
}

// Z. 3070 (Abweichung Nr. 201): die Frage steht ZWISCHEN "BEREIT." und den
// Schildzeilen. Erst die bisherigen Zeilen ausgeben, dann die Aufforderung.
//
// Kein Rundentimer: Z. 3072/3076 ist eine reine `GETU$`-Schleife ohne
// `Z`-Zaehler -- anders als die Buchstabenabfrage aus Z. 3010, die bei 600
// abbricht. Das Spiel wartet hier unbegrenzt.
void Dungeon3DController::_open_shield_prompt(Ref<CharacterData> character, Int weapon_index, TypedArray<String> lines, Int return_loop) {
    if (_ingame_screen != nullptr && !lines.is_empty()) {
        _ingame_screen->append_new_lines(lines, IngameScreen::BLOCKED_MESSAGE_COLOR());
    }
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr) {
        game_state->character_updated.emit(character);
    }
    _shield_prompt_weapon_index = weapon_index;
    _equipment_prompt = EquipmentPrompt::SHIELD;
    _equipment_prompt_return = return_loop;
    if (_ingame_screen != nullptr) {
        _ingame_screen->show_input_prompt(SHIELD_PROMPT, IngameScreen::PROMPT_COLOR());
    }
}

// Z. 3072/3074/3076:
//
//   3072 GETU$:IFU$="N"THENPRINT"N{13}":RETURN
//   3074 IFU$="J"THENPRINT"J{13}":SYS5681:GOTO3080
//   3076 GOTO3072
//
// Jede andere Taste faellt auf Z. 3076 zurueck und wartet weiter -- deshalb
// endet diese Methode ohne jede Zustandsaenderung, wenn weder J noch N
// gedrueckt wurde. Das "J" traegt ein `SYS5681`, das "N" nicht -- das ist
// aber KEINE Leerzeile, sondern der einzige Umbruch hinter `J{13}`
// (Abweichung Nr. 306, gemessen).
void Dungeon3DController::_handle_shield_prompt_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    Int keycode = KeyboardLayout::command_keycode(key_event);
    if (keycode != KEY_J && keycode != KEY_N) {
        return;
    }
    bool accepted = keycode == KEY_J;
    Int return_loop = _equipment_prompt_return;
    _equipment_prompt = EquipmentPrompt::NONE;
    _shield_prompt_weapon_index = -1;
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr) {
        return;
    }
    Ref<CharacterData> character = game_state->character;
    // Z. 3072/3074 `PRINT"N{13}"` / `PRINT"J{13}"` -- die Antwort haengt
    // sich an die stehende Aufforderung, wie das Buchstabenecho aus Z. 3030.
    if (_ingame_screen != nullptr) {
        _ingame_screen->update_input_prompt(SHIELD_PROMPT, accepted ? "J"_s : "N"_s, IngameScreen::PROMPT_COLOR());
    }
    if (accepted) {
        // Z. 3074 `GOTO3080` -- erst jetzt laeuft die automatische Schildwahl.
        character->equipped_shield_id = EquipmentService::best_owned_shield_id(character);
        TypedArray<String> shield_lines = EquipmentChangeLines::shield_lines(character);
        if (_ingame_screen != nullptr) {
            // Nr. 306: KEINE Leerzeile vor den Schildzeilen. Die Aufforderung
            // aus Z. 3070 endet auf `;`, `J{13}` haengt sich an, und das eine
            // `SYS5681` aus Z. 3074 ist der einzige Umbruch. (Hier stand
            // bis zum 2026-09-15 eine Leerzeile, begruendet mit genau diesem
            // `SYS5681` -- die Messung am Original widerlegt das.)
            if (!shield_lines.is_empty()) {
                _ingame_screen->append_new_lines(shield_lines, IngameScreen::BLOCKED_MESSAGE_COLOR());
            }
            for (Int _break = 0, break_end = EquipmentChangeLines::shield_answer_open_line_breaks(true, shield_lines); _break < break_end;
                 ++_break) {
                _ingame_screen->push_blank_line();
            }
        }
        game_state->character_updated.emit(character);
    }
    // Derselbe Rueckkehrpfad wie nach der Buchstabenabfrage: das
    // Unterprogramm endet in beiden Zweigen mit RETURN.
    switch (return_loop) {
        case EquipmentPromptReturn::COMBAT: {
            if (_dungeon_combat != nullptr && !_dungeon_combat->combat_finished) {
                _after_combat_step(_dungeon_combat->consume_turn_without_action());
            }
            break;
        }
        case EquipmentPromptReturn::CRYPT: {
            _finish_crypt_action(_turn_processor->process_crypt_counterattack_only(character, _rng));
            break;
        }
        default: {
            _run_idle_turn();
            break;
        }
    }
}

// Z. 3030/3130 `PRINTU$;` -- der gewaehlte Buchstabe haengt sich weiss an die
// gelbe Eingabeaufforderung. Bei einer ungueltigen Taste druckt das Original
// den ERSATZbuchstaben aus Z. 3020/3120, nicht die gedrueckte Taste.
void Dungeon3DController::_echo_equipment_letter(Int letter_min, Int index) {
    if (_ingame_screen == nullptr) {
        return;
    }
    _ingame_screen->append_movement_result(chr(letter_min + index));
}

// Z. 3040-3084 bzw. 3140-3150. Die Zeilen stehen in EquipmentChangeLines --
// eine Umsetzung fuer Kampf, Dungeon und Weltkarte (siehe deren
// Klassendoku); bis zum 2026-08-21 stand dieses Unterprogramm zweimal
// wortgleich im Port.

// Eine Taste im Zaubermenue samt Ausgabe -- gemeinsam fuer Erkundung und
// Kampf, weil es im Original EIN Unterprogramm ist (Z. 4000-4808).
TypedArray<String> Dungeon3DController::_advance_spell_menu(Ref<InputEventKey> key_event) {
    // **Abweichung Nr. 303**, hier wie auf der Weltkarte: Z. 4000 endet auf
    // `;`, die Eingabezeile hat also KEIN Zeilenende. Alles Weitere laeuft
    // auf ihr -- der Buchstabe aus Z. 4040 ebenso wie das `KEINER` aus
    // Z. 4030, und Z. 4020 echot die ungueltige Taste nicht.
    //
    //   4000 PRINT"ZAUBERSPRUCH{13}":SYS5681:PRINT"{9E}-WELCHER? ...";:Z=0
    //   4020 IFU$=>"A"ANDU$<="P"GOTO4040
    //   4030 PRINT"{9E}KEINER{13}":RETURN
    //
    // Vor `handle_keycode()` gefragt, weil der Aufruf das Menue schliesst --
    // und nur der Buchstabenmodus hat diese stehende Zeile.
    bool continues_prompt_line = to_int(prop(prop(_non_combat_spell_conversation, "state"_s), "mode"_s)) == SPELL_MODE_AWAITING_SPELL;
    TypedArray<String> messages =
        invoke(_non_combat_spell_conversation, "handle_keycode"_s, KeyboardLayout::command_keycode(key_event)).to<TypedArray<String>>();
    String echo = to_string(prop(prop(_non_combat_spell_conversation, "state"_s), "pending_echo"_s));
    if (!echo.is_empty() && _ingame_screen != nullptr) {
        // Z. 4040 `PRINTU$;` -- der Buchstabe haengt sich an die stehende
        // Eingabezeile. `show_message()` wuerde sie ersetzen und ihn gleich
        // wieder loeschen.
        _ingame_screen->append_movement_result(echo);
        if (!messages.is_empty()) {
            _ingame_screen->append_new_lines(messages);
        }
    } else if (!messages.is_empty() && continues_prompt_line && _ingame_screen != nullptr) {
        // Z. 4030: dieselbe Zeile, ohne Echo davor.
        _ingame_screen->append_movement_result(messages[0], _ingame_screen->color_for_message_line(messages[0]));
        if (messages.size() > 1) {
            _ingame_screen->append_new_lines(messages.slice(1));
        }
    } else if (!messages.is_empty()) {
        _show_message("\n"_s.join(PackedStringArray(messages)));
    }
    _mark_heal_amount_digit_field();
    if (!truthy(prop(_non_combat_spell_conversation, "is_active"_s))) {
        // Nr. 306: vier Ausgaenge des Dungeon-Zaubermenues enden auf ein
        // ABSCHLIESSENDES `SYS5681` (die Weltkarte hat es an keinem):
        //
        //   4042 ...KANNST DU NICHT!{13}":SYS5681:RETURN
        //   4045 ...INGREDENZIEN!{13}":SYS5681:RETURN
        //   4060 ...WOZU JETZT?{13}":SYS5681:RETURN
        //   4091 SYS5681:POKES+5,10:...GOTO3304     (hinter GELINGT NICHT!)
        //
        // Die offene Zeile bleibt vor dem Cursor aus Z. 106 leer stehen --
        // am Original gemessen, alle vier. (Abweichung Nr. 304 hatte das
        // abschliessende `SYS5681` faelschlich fuer unsichtbar erklaert.)
        if (!messages.is_empty() && _ingame_screen != nullptr && DUNGEON_SPELL_EXITS_WITH_OPEN_LINE().has(messages[messages.size() - 1])) {
            _ingame_screen->push_blank_line();
        }
    }
    return messages;
}

// Nr. 558: haelt nach `DU KONZENTRIERST DICH...` inne. `false`: der Ort wurde
// waehrenddessen verlassen.
Task<bool> Dungeon3DController::_hold_for_concentration(TypedArray<String> messages) {
    double seconds = ConcentrationPause::seconds_in(messages, _ingame_screen);
    if (seconds <= 0.0) {
        co_return true;
    }
    _is_concentrating = true;
    if (!co_await ConcentrationPause::wait(Ref<Dungeon3DController>(this), seconds)) {
        co_return false;
    }
    _is_concentrating = false;
    co_return true;
}

// Ziffern der WUNDERHEILUNG, die schon waehrend der Pause getippt wurden.
void Dungeon3DController::_replay_spell_answer() {
    while (!_typed_keys->is_empty() && !_is_concentrating && truthy(prop(_non_combat_spell_conversation, "is_active"_s))) {
        _unhandled_input(_typed_keys->take());
    }
}

Task<void> Dungeon3DController::_handle_non_combat_spell_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        co_return;
    }
    if (!co_await _hold_for_concentration(_advance_spell_menu(key_event))) {
        co_return;
    }
    if (truthy(prop(_non_combat_spell_conversation, "is_active"_s))) {
        _replay_spell_answer();
    } else {
        Ref<GameStateData> game_state = _get_game_state();
        if (game_state != nullptr && game_state->character != nullptr) {
            game_state->character_updated.emit(game_state->character);
            Ref<DungeonRuntimeState> state = game_state->dungeon_runtime_state;
            if (state != nullptr) {
                _apply_darkness(state);
            }
        }
        _play_sound_steps(_spell_sound_steps());
        // Z. 140 `IFU$="Z"THENH=0:GOSUB4000:GOTO100` -- die Runde haengt an der
        // TASTE, nicht am Ausgang des Menues (dieselbe Regel wie auf der
        // Weltkarte, Z. 25).
        _run_idle_turn();
        _replay_typed_keys();
    }
}

// Die Klaenge der Dungeon-Sprungtabelle (twnm/twnp Z. 4050-4052), gespielt
// nachdem das Gespraech geschlossen hat -- im Original steht der Klang
// hinter "ES GELINGT!" bzw. auf der Zeile mit "GELINGT NICHT!".
//
// MAG. LICHT bringt neun Anschlaege mit (Z. 4126 `POKE53281,7:FORI=1TO9:
// GOSUB30050`), solange ist der Schirm gelb. Alle anderen Zauber tragen ihre
// Farbe im Klang selbst.
TypedArray<Dictionary> Dungeon3DController::_spell_sound_steps() {
    TypedArray<Dictionary> steps;
    if (_non_combat_spell_conversation == nullptr) {
        return steps;
    }
    Ref<SpellCastResult> result = prop(prop(_non_combat_spell_conversation, "state"_s), "last_result"_s).to<SpellCastResult>();
    if (result == nullptr) {
        return steps;
    }
    TypedArray<String> events = result->sound_event_ids.duplicate();
    if (events.is_empty() && !result->sound_event_id.is_empty()) {
        events.append(result->sound_event_id);
    }
    for (String event_id : events) {
        steps.append(
            dict({{"sound_event_id"_s, event_id}, {"flash_color_index"_s, event_id == MAG_LIGHT_SOUND ? MAG_LIGHT_FLASH_COLOR : -1}}));
    }
    return steps;
}

// ----- Inventar (originalgetreue Taste I) -----

void Dungeon3DController::_open_inventory_overview() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr || _ingame_screen == nullptr) {
        return;
    }
    if (_inventory_overview_menu == nullptr) {
        _inventory_overview_menu = make<InventoryOverviewMenu>();
        _inventory_overview_menu->closed.connect(
            method(this, &Dungeon3DController::_on_inventory_overview_closed, "_on_inventory_overview_closed"_s));
    }
    // twnm/twnp Z. 14000 `PRINT"INVENTUR{13}"` -- ein schmuckloses PRINT an
    // der Cursorposition, also eine Befehlszeile im TEXTFENSTER wie
    // "WAFFE BENUTZEN". Sie bleibt waehrend der ganzen Anzeige stehen; die
    // rechte Spalte zeigt nur den Seiteninhalt.
    // Ergaenzt 2026-08-12 nach einem Live-Vergleich im Original.
    //
    // VARIANT_DUNGEON: die Dungeontreiber fuehren eine eigene Kopie des
    // Unterprogramms (Z. 14000-14182) mit zwei abweichenden Texten --
    // "INGREDENZIEN:" und "ALS WAFFE HÄLST", beide byteweise geprueft.
    _ingame_screen->append_movement_result(InventoryOverviewService::TITLE);
    _inventory_overview_menu->open(
        _ingame_screen, game_state->character, game_state->game_flag_state, game_state->quest_item_state,
        InventoryOverviewService::VARIANT_DUNGEON());
}

void Dungeon3DController::_on_inventory_overview_closed() {
    _update_debug_text();
    // Z. 1140 `IFU$="I"THENGOSUB14000:GOTO2000` -- in der Kampfschleife kostet
    // das Nachschlagen den Kampfzug.
    //
    // KORREKTUR 2026-08-11: hier stand "In der Erkundung (Z. 142 `GOTO100`)
    // nicht." Die Zeilennummer stimmte, der Schluss war verkehrt herum --
    // `GOTO100` ist der Rundenkopf und damit der Zug selbst. Dieselbe
    // Fehllesart wie bei der Sextanttaste auf der Weltkarte.
    if (_dungeon_combat != nullptr && !_dungeon_combat->combat_finished) {
        _after_combat_step(_dungeon_combat->consume_turn_without_action());
        return;
    }
    // Nr. 323: twnp Z. 5628 `IFU$="I"THENGOSUB14000:GOTO5631` -- in der Gruft
    // greift danach der Graf an, wie nach `W` (Z. 5627). Bisher lief hier
    // der Leerlaufzug der Erkundung.
    if (_is_in_crypt_combat) {
        Ref<GameStateData> game_state = _get_game_state();
        if (game_state != nullptr && game_state->character != nullptr) {
            _finish_crypt_action(_turn_processor->process_crypt_counterattack_only(game_state->character, _rng));
        }
        return;
    }
    _run_idle_turn();
}

// ----- Statuspanel/Debug -----

void Dungeon3DController::_bind_status_panel(Ref<GameStateData> game_state) {
    if (_ingame_screen == nullptr) {
        return;
    }
    Ref<DddPlayerStatusPanel> status_panel = _ingame_screen->get_status_panel();
    if (status_panel != nullptr) {
        status_panel->bind_game_state(game_state);
    }
}

void Dungeon3DController::_update_status(Ref<DungeonTurnResult> _result) {
    if (_ingame_screen != nullptr) {
        _ingame_screen->show_idle_cursor();
    }
    _update_debug_text();
}

bool Dungeon3DController::_is_debug_toggle_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return key_event->physical_keycode == KEY_F3;
}

void Dungeon3DController::_toggle_debug_overlay() {
    if (_ingame_screen == nullptr) {
        return;
    }
    _ingame_screen->set_debug_visible(!_ingame_screen->is_debug_visible());
    _update_debug_text();
}

// Vollstaendiges F3-Debugoverlay (Stufe 19). Feldliste wortgetreu aus der
// Auftragsvorgabe uebernommen: dungeon_id, level_id, grid_x, grid_y, facing,
// camera_position, camera_rotation, current_cell, wall_north/east/south/west,
// movement_state, blocked_reason, door_state, light_active, light_remaining,
// transition_id, encounter_state, return_location, return_position,
// source_version. Zeigt bewusst KEINE vollstaendige Dungeonkarte im
// normalen Spielbild (Auftragsvorgabe) -- nur den unmittelbaren
// Diagnosezustand um die aktuelle Rasterposition.
void Dungeon3DController::_update_debug_text() {
    if (_ingame_screen == nullptr || !_ingame_screen->is_debug_visible()) {
        return;
    }
    Ref<GameStateData> game_state = _get_game_state();
    Ref<DungeonRuntimeState> state = game_state != nullptr ? game_state->dungeon_runtime_state : Ref<DungeonRuntimeState>(nullptr);
    Ref<CharacterData> character = game_state != nullptr ? game_state->character : Ref<CharacterData>(nullptr);
    Ref<DungeonLevelData> level =
        _map_data != nullptr && state != nullptr ? _map_data->get_level(state->level_index) : Ref<DungeonLevelData>(nullptr);
    TypedArray<String> lines = array_of<String>({"DEBUG (F3)"_s});
    if (state == nullptr || level == nullptr) {
        lines.append("kein aktiver Dungeon-Zustand"_s);
        _ingame_screen->set_debug_text("\n"_s.join(PackedStringArray(lines)));
        return;
    }
    lines.append("dungeon_id: %s"_s % state->dungeon_id);
    lines.append("level_id: %d"_s % state->level_index);
    lines.append("grid_x: %d"_s % state->col);
    lines.append("grid_y: %d"_s % state->row);
    lines.append("facing: %s"_s % DungeonRuntimeState::facing_to_string(state->facing));
    Ref<Camera3D> camera = _dungeon_view != nullptr && _dungeon_view->camera_controller != nullptr
                               ? _dungeon_view->camera_controller->camera
                               : Ref<Camera3D>(nullptr);
    if (camera != nullptr) {
        lines.append("camera_position: %s"_s % camera->position);
        lines.append("camera_rotation: %s"_s % camera->get_rotation_degrees());
    } else {
        lines.append("camera_position: n/a"_s);
        lines.append("camera_rotation: n/a"_s);
    }
    lines.append("current_cell: %d"_s % level->get_tile_code(state->row, state->col));
    lines.append(
        "wall_north: %d"_s
        % level->get_tile_code(
            state->row + DungeonRuntimeState::row_offset(DungeonRuntimeState::Facing::NORTH),
            state->col + DungeonRuntimeState::col_offset(DungeonRuntimeState::Facing::NORTH)));
    lines.append(
        "wall_east: %d"_s
        % level->get_tile_code(
            state->row + DungeonRuntimeState::row_offset(DungeonRuntimeState::Facing::EAST),
            state->col + DungeonRuntimeState::col_offset(DungeonRuntimeState::Facing::EAST)));
    lines.append(
        "wall_south: %d"_s
        % level->get_tile_code(
            state->row + DungeonRuntimeState::row_offset(DungeonRuntimeState::Facing::SOUTH),
            state->col + DungeonRuntimeState::col_offset(DungeonRuntimeState::Facing::SOUTH)));
    lines.append(
        "wall_west: %d"_s
        % level->get_tile_code(
            state->row + DungeonRuntimeState::row_offset(DungeonRuntimeState::Facing::WEST),
            state->col + DungeonRuntimeState::col_offset(DungeonRuntimeState::Facing::WEST)));
    bool is_busy = _dungeon_view != nullptr && _dungeon_view->is_camera_busy();
    lines.append("movement_state: %s (queued=%d)"_s % array({is_busy ? "ANIMATING"_s : "IDLE"_s, _typed_keys->size()}));
    lines.append(
        "blocked_reason: %s"_s
        % (_last_result != nullptr && _last_result->blocked && !_last_result->messages.is_empty() ? _last_result->messages[0] : "none"_s));
    lines.append("door_state: %s"_s % (state->door_pass_flag ? "PASSIERSCHEIN"_s : "-"_s));
    bool light_active = DungeonLightService::is_lit(state);
    lines.append("light_active: %s"_s % light_active);
    lines.append("light_remaining: %d"_s % state->light_remaining);
    lines.append("transition_id: %s"_s % _transition_kind);
    Ref<WorldEncounterData> last_encounter = _last_result != nullptr ? _last_result->encounter : Ref<WorldEncounterData>(nullptr);
    lines.append("encounter_state: %s"_s % (last_encounter != nullptr ? last_encounter->encounter_id : "none"_s));
    // Dungeon-Zufallskampf-Diagnosefelder (Stufe 16, siehe
    // docs/dungeon_encounter_service_correction.md) -- ausschliesslich fuer
    // die letzte tatsaechlich erzeugte Begegnung, "n/a" wenn keine oder eine
    // Weltkarten-Begegnung (dungeon_monster_index<0). Rein diagnostisch,
    // keine Spiellogik liest diese Zeilen.
    if (last_encounter != nullptr && last_encounter->dungeon_monster_index >= 0) {
        lines.append("dungeon_monster_id: %d"_s % last_encounter->dungeon_monster_index);
        lines.append(
            "mapped_combat_enemy_id: %s (eigene Dungeon-Tabelle, kein Weltkarten-Index)"_s
            % to_string(last_encounter->resolved_stats.get("index"_s, -1)));
        // KORRIGIERT 2026-08-21 (Abweichung Nr. 122): hier stand "(Original,
        // noch als Platzhalter gerendert)". Das galt bis zur Extraktion der
        // 26 Grafikbloecke aus `ddd.assm.prg`; seitdem zeichnet
        // Dungeon3DView.set_monster() ueber DungeonMonsterGraphics die echte
        // Grafik. Der Platzhalter lebt nur noch im Kampffeld-Pfad
        // (CombatState._build_dungeon_enemy_actors, `is_debug_placeholder`),
        // den der Dungeon nicht nimmt -- er kaempft in DungeonCombatState.
        lines.append(
            "graphics_id: %s (Original, aus ddd.assm.prg extrahiert)"_s
            % to_string(last_encounter->resolved_stats.get("graphic_id"_s, -1)));
        lines.append("group_size: %d"_s % last_encounter->enemy_count);
        lines.append("encounter_table_id: dungeon_monster_stats (M=FNR(32)-1)"_s);
        lines.append("encounter_roll: %d"_s % last_encounter->dungeon_monster_index);
        lines.append("mapping_confidence: confirmed"_s);
        lines.append("mapping_source: ddd.assm.prg"_s);
        lines.append("last_mapping_error: none"_s);
    } else {
        lines.append("dungeon_monster_id: n/a"_s);
    }
    // Burg-Kroloc-Sonderfeld (siehe kroloc_crypt_combat_service.gd) -- bei
    // anderen Dungeons (z.B. Schatzhoehle) immer "n/a", kein erfundener
    // Zustand fuer Orte ohne Spezialkampf.
    if (dungeon_id == KrolocCryptCombatService::DUNGEON_ID) {
        String special_battle_state = "none"_s;
        if (_is_in_crypt_combat) {
            special_battle_state = "in_combat"_s;
        } else if (game_state != nullptr && KrolocCryptCombatService::has_defeated(game_state->game_flag_state)) {
            special_battle_state = "defeated"_s;
        }
        lines.append("special_battle_state: %s"_s % special_battle_state);
    }
    lines.append("return_location: %s"_s % (game_state != nullptr ? "AREA_%d"_s % game_state->previous_area_id : "n/a"_s));
    lines.append("return_position: %s"_s % (game_state != nullptr ? Variant(game_state->saved_world_position) : Variant("n/a"_s)));
    lines.append("source_version: %s"_s % ProjectSettings::get_setting("application/config/version"_s, "dev"_s));
    _ingame_screen->set_debug_text("\n"_s.join(PackedStringArray(lines)));
}

// `twnm`/`twnp` Z. 4202/4204 `PRINT"{9E}-WIEVIEL? ";:PRINT"{1F}000...";` --
// Aufforderung gelb, Schablone blau, getippte Ziffern weiss (Nr. 253).
// Bis 2026-09-04 war die ganze Zeile weiss.
void Dungeon3DController::_mark_heal_amount_digit_field() {
    if (_ingame_screen == nullptr || _non_combat_spell_conversation == nullptr) {
        return;
    }
    // Nr. 305: auch die fertige Zeile nach der dritten Ziffer -- dann ist
    // die Abfrage schon geschlossen, die Farben gelten aber weiter.
    if (!truthy(invoke(_non_combat_spell_conversation, "shows_heal_amount_line"_s))) {
        return;
    }
    _ingame_screen->mark_last_line_as_digit_field(
        NonCombatSpellConversation::HEAL_AMOUNT_LABEL.length(),
        to_int(invoke(_non_combat_spell_conversation, "heal_amount_placeholder_length"_s)), IngameScreen::PROMPT_COLOR());
}

void Dungeon3DController::_show_message(String text) {
    if (_ingame_screen != nullptr) {
        _ingame_screen->show_message(text);
    }
}

// Abweichung Nr. 179.2 -- die Aktionsmeldung eines Zuges.
//
// `twnm`/`twnp` Z. 106 `Z=0:SYS5681:PRINT"{05}@{C7}{9D}";` druckt das
// Cursordreieck auf eine frische Zeile; jedes Aktionswort danach druckt OHNE
// eigenes `SYS5681` und haengt sich damit HINTER das Dreieck (Z. 210
// `VORWÄRTS`, Z. 122/124/126 die drei Drehungen, Z. 199 `WIE BITTE..?`,
// Z. 200 `WARTEN...`, Z. 800 `ENTZÜNDE `, Z. 900 `KLETTERN`, Z. 3000
// `WAFFE BENUTZEN`, Z. 4000 `ZAUBERSPRUCH`, Z. 5300 `BENUTZE`, Z. 5700
// `DU VERLÄSST`, Z. 6000 `SUCHEN`). Erst die Folgezeilen beginnen mit
// `SYS5681`. Z. 106 ist wortgleich mit `twna` Z. 9, wo der Port es seit
// Abweichung Nr. 165 richtig macht (`▶NORDEN`).
//
// `show_message()` ersetzt statt dessen die unterste Zeile und loescht das
// Dreieck dabei -- deshalb `append_movement_result()` fuer die erste Zeile
// und `append_new_lines()` fuer den Rest. Welche der beiden Formen gilt,
// sagt das Ergebnis selbst (DungeonTurnResult.first_message_at_cursor).
// **Coroutine seit Nr. 239.4.** Der Suchzug haengt fuenf Punkte einzeln an
// und wartet dazwischen; alles, was im Original NACH Z. 6000 kommt
// (Ergebnistext, Klaenge aus Z. 6022, Rundenkopf), muss deshalb warten. Die
// drei Aufrufer rufen mit `await`. Fuer jeden anderen Zug faellt kein
// einziges `await` an -- die Funktion kehrt dann synchron zurueck.
Task<void> Dungeon3DController::_show_turn_messages(Ref<DungeonTurnResult> result) {
    if (result == nullptr || result->messages.is_empty()) {
        co_return;
    }
    if (result->search_dot_count > 0 && result->first_message_at_cursor) {
        co_await _echo_search_lines(result);
        co_return;
    }
    // Der Raumtext des Schatzlagers wird von zwei Tastendruck-Pausen
    // geteilt (Z. 5614/5620, Nr. 242.3). Sie stehen VOR einer Meldung,
    // nicht dahinter -- deshalb kommt die Liste der Indizes aus dem
    // Ergebnis und nicht aus einer Zaehlung hier.
    if (!result->key_pause_before_message.is_empty() || !result->stages.is_empty()) {
        if (result->first_message_at_cursor) {
            _echo_first_message(result);
        }
        co_await _append_message_lines_with_pauses(result, result->first_message_at_cursor ? 1 : 0);
        co_return;
    }
    if (result->first_message_at_cursor) {
        // Die erste Meldung haengt am Cursordreieck; alles Weitere kann eine
        // eigene Farbe tragen (Nr. 243.7).
        _echo_first_message(result);
        _append_coloured_messages(result, 1);
    } else {
        _append_coloured_messages(result);
    }
}

// `twnm`/`twnp` Z. 6000: `PRINT"SUCHEN";` haengt sich hinter das
// Cursordreieck, dann `FORI=0TO4:PRINT".";:FORJ=0TO200:NEXTJ,I` -- fuenf
// Punkte an dieselbe Zeile, mit gemessener Wartezeit dazwischen. Erst
// danach kommt `SYS5681:PRINT"DU FINDEST";` und mit ihm der Rest.
//
// Wortgleich mit CityController._perform_search(), nur dass die Meldungen
// hier schon fertig im Ergebnis liegen.
Task<void> Dungeon3DController::_echo_search_lines(Ref<DungeonTurnResult> result) {
    if (_ingame_screen == nullptr) {
        co_return;
    }
    if (result->messages.is_empty()) {
        co_return;
    }
    TypedArray<String> head = _split_message_lines(array_of<String>({result->messages[0]}));
    if (head.is_empty()) {
        co_return;
    }
    _is_searching = true;
    _prints_search_dots = true;
    // Z. 6000 druckt `"SUCHEN";` VOR dem `{9E}` -- das Wort erbt das `{05}`
    // des Schleifenkopfs Z. 106 und bleibt weiss. Erst der Fundtext dahinter
    // ist gelb (Nr. 243.7).
    _ingame_screen->append_movement_result(head[0], _message_color(result, 0));
    for (Int _dot = 0, dot_end = result->search_dot_count; _dot < dot_end; ++_dot) {
        if (search_dot_delay_seconds > 0.0) {
            co_await get_tree()->create_timer(search_dot_delay_seconds)->timeout;
            // Szenenwechsel waehrend der Punkte (Tod, Verlassen): abbrechen,
            // sonst schreibt der Timer in einen freigegebenen Bildschirm.
            if (_ingame_screen == nullptr || !is_inside_tree()) {
                _is_searching = false;
                _prints_search_dots = false;
                co_return;
            }
        }
        _ingame_screen->append_movement_result("."_s);
    }
    _is_searching = false;
    _prints_search_dots = false;
    // Nr. 325: die Tuerreaktion mit der Wartemarke aus Z. 6230.
    if (!result->key_pause_before_message.is_empty() || !result->stages.is_empty()) {
        co_await _append_message_lines_with_pauses(result, 1);
        co_return;
    }
    _append_coloured_messages(result, 1);
}

// Zerlegt eine Meldungsliste an ihren Zeilenwechseln -- genau die Zerlegung,
// die `show_message()` intern vornimmt. Mehrzeilige Konstanten (z.B.
// DungeonTurnProcessor.MSG_TREASURE_ROOM_ENTER) tragen ihre
// Original-PRINT-Grenzen als Zeilenwechsel, siehe Abweichung Nr. 103.
TypedArray<String> Dungeon3DController::_split_message_lines(TypedArray<String> messages) {
    TypedArray<String> lines;
    for (String message : messages) {
        for (String part : message.split("\n"_s)) {
            lines.append(part);
        }
    }
    return lines;
}

// Erste Zeile hinter das Cursordreieck, alle weiteren als echte neue Zeilen.
void Dungeon3DController::_echo_action_lines(TypedArray<String> messages) {
    if (_ingame_screen == nullptr) {
        return;
    }
    TypedArray<String> lines = _split_message_lines(messages);
    if (lines.is_empty()) {
        return;
    }
    _ingame_screen->append_movement_result(lines[0]);
    TypedArray<String> rest;
    for (Int i = 1, i_end = lines.size(); i < i_end; ++i) {
        rest.append(lines[i]);
    }
    if (!rest.is_empty()) {
        _ingame_screen->append_new_lines(rest);
    }
}

// Einzelnes Aktionswort (Z. 199/200) hinter das Cursordreieck.
void Dungeon3DController::_echo_action(String text) {
    TypedArray<String> lines = array_of<String>({text});
    _echo_action_lines(lines);
}

// Meldungen, deren erste Zeile im Original selbst mit `SYS5681` beginnt.
//
// `color` gilt nur fuer Zeilen OHNE eigenen Eintrag in
// `IngameScreen._LINE_COLOR_OVERRIDES` (siehe append_new_lines()). Gebraucht
// wird sie fuer die zwei Zeilen der Splitterszene, die global nicht
// eintragbar sind, weil dieselbe Zeichenkette anderswo eine andere Farbe
// traegt: "DER SPLITTER" (auch `twnb`/`twnq`, cyan und hellgruen) und
// "HERAB!" (auch die Saeurefalle Z. 5241, hellgrau). Siehe Nr. 243.2.
void Dungeon3DController::_append_message_lines(TypedArray<String> messages, Color color) {
    if (_ingame_screen == nullptr) {
        return;
    }
    TypedArray<String> lines = _split_message_lines(messages);
    if (!lines.is_empty()) {
        _ingame_screen->append_new_lines(lines, color);
    }
}

// Die Farbe EINER Meldung aus dem Farbkanal des Ergebnisses
// (`DungeonTurnResult.message_color_indices`, Abweichung Nr. 243.7). Ohne
// Eintrag gilt `fallback` -- fuer die Erkundungsschleife also Weiss, wie das
// `{05}` in Z. 106.
Color Dungeon3DController::_message_color(Ref<DungeonTurnResult> result, Int index, Color fallback) {
    if (result == nullptr || !result->message_color_indices.has(index)) {
        return fallback;
    }
    return C64Palette::color(to_int(result->message_color_indices[index]));
}

// Wie _append_message_lines(), aber jede Meldung in IHRER Farbe. Die
// Aufteilung in Einzelaufrufe ist der Punkt: ein Zug kann Raumtext (cyan)
// und Goldfund (gelb) zusammen zeigen, und `append_new_lines()` faerbt
// immer den ganzen Aufruf.
void Dungeon3DController::_append_coloured_messages(Ref<DungeonTurnResult> result, Int from_index) {
    if (_ingame_screen == nullptr || result == nullptr) {
        return;
    }
    for (Int index = from_index, index_end = result->messages.size(); index < index_end; ++index) {
        _append_message_lines(array_of<String>({result->messages[index]}), _message_color(result, index));
    }
}

// `messages[0]` an das Cursordreieck, in ihrer eigenen Farbe. Eine
// mehrzeilige erste Meldung (z.B. `MSG_ENTER_1` der Gruft) laeuft mit
// derselben Farbe weiter -- im Original steht ihr Farbbyte einmal am Anfang
// und gilt bis zum naechsten.
void Dungeon3DController::_echo_first_message(Ref<DungeonTurnResult> result) {
    if (_ingame_screen == nullptr || result == nullptr || result->messages.is_empty()) {
        return;
    }
    TypedArray<String> lines = _split_message_lines(array_of<String>({result->messages[0]}));
    if (lines.is_empty()) {
        return;
    }
    Color color = _message_color(result, 0);
    _ingame_screen->append_movement_result(lines[0], color);
    TypedArray<String> rest;
    for (Int i = 1, i_end = lines.size(); i < i_end; ++i) {
        rest.append(lines[i]);
    }
    if (!rest.is_empty()) {
        _ingame_screen->append_new_lines(rest, color);
    }
}

// Wie _append_message_lines(), aber mit den Tastendruck-Pausen aus
// `result.key_pause_before_message` (Nr. 242.3).
//
// `twnm` Z. 5610-5626 gibt den Raumtext des Schatzlagers in drei
// Abschnitten aus:
//
//   5610/5611 der Raumtext
//   5613      IFPEEK(49357)GOTO5618   -- springt an der Pause VORBEI
//   5614      Pause
//   5615      "DU FINDEST 500 / GOLDSTÜCKE!"
//   5618/5619 "DANN BEMERKST DU / AN DER DECKE / ETWAS GLITZERN- / DES."
//   5620      Pause
//   5621-5626 "ES IST DER KRISTALLSPLITTER..."
//
// Der Port gab bis 2026-09-01 alles auf einmal aus.
Task<void> Dungeon3DController::_append_message_lines_with_pauses(Ref<DungeonTurnResult> result, Int from_index) {
    if (_ingame_screen == nullptr) {
        co_return;
    }
    for (Int index = from_index, index_end = result->messages.size(); index < index_end; ++index) {
        if (!co_await _play_stages(result, index)) {
            co_return;
        }
        if (key_pauses_enabled && result->key_pause_before_message.has(index)) {
            if (!co_await _wait_for_key_pause()) {
                co_return;
            }
            if (result->crypt_combat_victory) {
                co_await _play_count_destruction();
                if (_ingame_screen == nullptr || !is_inside_tree()) {
                    co_return;
                }
            }
        }
        _append_message_lines(array_of<String>({result->messages[index]}), _message_color(result, index));
    }
    co_await _play_stages(result, result->messages.size());
}

// Klang und Torbogen, die im Original VOR der Meldung `index` stehen
// (Nr. 400, siehe DungeonTurnResult.stages). Eine Klangschleife haelt den
// Text so lange auf wie das Original; der Bogen erscheint mit dem ersten
// Anschlag. Liefert `false`, wenn der Bildschirm inzwischen weg ist.
Task<bool> Dungeon3DController::_play_stages(Ref<DungeonTurnResult> result, Int index) {
    Int played = 0;
    for (Dictionary stage : result->stages) {
        Int count = to_int(stage["sound_count"_s]);
        if (to_int(stage["before_message"_s]) == index) {
            _show_stage_arch(to_int(stage["arch_state"_s]));
            TypedArray<String> sounds = result->sound_event_ids.slice(played, played + count);
            if (!sounds.is_empty()) {
                OriginalAudioController::play_shared_event_chain(sounds);
                co_await _hold_for_strikes(sounds);
            }
            if (truthy(stage["trap_steps"_s]) && result->trap_result != nullptr) {
                _is_searching = true;
                co_await _play_sound_steps(result->trap_result->sound_steps);
                _is_searching = false;
            }
            if (_ingame_screen == nullptr || !is_inside_tree()) {
                co_return false;
            }
        }
        played += count;
    }
    co_return true;
}

void Dungeon3DController::_show_stage_arch(Int arch_state) {
    Ref<GameStateData> game_state = _get_game_state();
    if (arch_state < 0 || game_state == nullptr || game_state->dungeon_runtime_state == nullptr) {
        return;
    }
    game_state->dungeon_runtime_state->door_arch_state = arch_state;
    _apply_darkness(game_state->dungeon_runtime_state);
}

Task<void> Dungeon3DController::_hold_for_strikes(TypedArray<String> sounds) {
    double seconds = 0.0;
    for (String event_id : sounds) {
        seconds += OriginalAudioController::shared_strike_seconds(event_id);
    }
    if (seconds <= 0.0 || combat_flash_seconds <= 0.0 || !key_pauses_enabled || !is_inside_tree()) {
        co_return;
    }
    _is_searching = true;
    co_await get_tree()->create_timer(seconds)->timeout;
    _is_searching = false;
}

// Z. 5614/5620 `SYS5681:PRINTSPC(15)"{05}{C7}{9D}";:POKE198,0:WAIT198,1:
// POKE198,0:PRINT" {13}":SYS5681` -- ein Cursor auf Spalte 15, dann eine
// beliebige Taste, die danach verfaellt.
//
// Den Cursor raeumt die nachfolgende Meldung selbst weg
// (`append_new_lines()` setzt `_awaiting_input_on_current_line` zurueck) --
// genau wie im Original, wo `PRINT" {13}"` ein Leerzeichen darueber
// schreibt und die eingerueckte Zeile stehen laesst.
//
// Liefert `false`, wenn die Szene abgebrochen werden muss (Szenenwechsel
// waehrend der Pause), wie _wait_shard_seconds().
Task<bool> Dungeon3DController::_wait_for_key_pause() {
    _ingame_screen->show_input_prompt(KEY_PAUSE_INDENT);
    _awaiting_key_pause = true;
    co_await _key_pause_released;
    _awaiting_key_pause = false;
    co_return _ingame_screen != nullptr&& is_inside_tree();
}

// Die Meldungen des Rundenkopfs (twnm/twnp Z. 3250-3282). Beide haben die
// Bauform `GOSUB30054:SYS5681` gefolgt vom `PRINT` -- also je eine echte neue
// Zeile ohne Dreieck und ohne Leerzeile dahinter, deshalb `append_new_lines()`
// und nicht `show_message()` (das die Aktionsmeldung darueber ersetzen
// wuerde).
//
// Sie stehen UNTER der Aktionsmeldung: erreicht wird der Rundenkopf durch das
// `GOTO100` am Ende jeder Aktion, gedruckt wird er also nach ihr und vor dem
// naechsten Cursor (Z. 106).
void Dungeon3DController::_show_turn_head_messages(Ref<DungeonTurnResult> result) {
    if (_ingame_screen == nullptr || result == nullptr) {
        return;
    }
    for (String line : result->turn_head_messages) {
        _ingame_screen->append_new_lines(array_of<String>({line}), _turn_head_message_color(line));
    }
}

// Farbe je Rundenkopfmeldung, aus dem PETSCII-Steuerbyte der Originalzeile
// (`DDD-Quellcode.bas` ist entPETSCIIt, die Bytes stehen nur im PRG):
//
//   3252 PRINT"{99}DAS GIFT WIRKT!"   {99} = Farbe 13, Hellgruen
//   3282 PRINT"{9F}DU HUNGERST!"      {9F} = Farbe  3, Cyan
//
// Dieselben zwei Farben wie auf der Weltkarte (twna Z. 259/263), obwohl es
// eine andere Quelldatei ist -- nachgesehen, nicht uebernommen.
Color Dungeon3DController::_turn_head_message_color(String line) {
    if (line == WorldTurnResult::HUNGER_DAMAGE_MESSAGE) {
        return IngameScreen::CYAN_MESSAGE_COLOR();
    }
    return IngameScreen::LIGHT_GREEN_MESSAGE_COLOR();
}

void Dungeon3DController::_show_error(String message) {
    _last_error = message;
    push_error(message);
    _show_message(message);
}

// Jede verarbeitete Taste setzt den Leerlaufzaehler der Erkundung zurueck --
// im Original steht `Z=0` am Schleifeneintritt (Z. 106). Der Kampfzaehler
// haengt dagegen an _after_combat_step(), weil er nur dort neu beginnt.
void Dungeon3DController::_consume_input() {
    _explore_round_timer->reset("input"_s);
    Ref<Viewport> viewport = get_viewport();
    if (viewport != nullptr) {
        viewport->set_input_as_handled();
    }
}

void Dungeon3DController::_perform_scene_transition(String scene_path) {
    Ref<SceneTree> tree = is_inside_tree() ? get_tree() : Ref<SceneTree>(nullptr);
    if (tree == nullptr || tree->current_scene != Ref<Dungeon3DController>(this)) {
        return;
    }
    tree->change_scene_to_file(scene_path);
}

Ref<GameStateData> Dungeon3DController::_get_game_state() {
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

void Dungeon3DController::_handle_combat_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    // Z. 1108 steht VOR der Eingabeschleife (Z. 1109/1110) und sperrt damit
    // jede Taste, nicht nur den Angriff.
    //
    // **Zweite Verteidigungslinie seit Nr. 230 (2026-08-29).** Die eigentliche
    // Sperre sitzt jetzt am Rundenkopf (`resolve_stunned_combat_turns()`) --
    // im Original erreicht ein betaeubter Spieler die Tastenabfrage aus
    // Z. 1120 gar nicht. Dieser Zweig greift nur noch, falls eine Betaeubung
    // ausserhalb des Rundenkopfs gesetzt wird.
    if (_dungeon_combat->is_player_stunned()) {
        _after_combat_step(_dungeon_combat->skip_stunned_turn());
        return;
    }
    // Z. 100 wuerfelt Gift nur bei `U$="@"`, und die Kampfschleife laesst
    // diese Taste durch (Z. 1130). Endet der Kampf, traegt `U$` noch die
    // letzte Kampftaste -- deshalb wird sie hier festgehalten (Nr. 94b).
    _last_combat_key_was_forward = key_event->physical_keycode == KEY_UP;
    // Wie beim Erkunden: die Pausetaste layoutunabhaengig erkennen und auf
    // ihre physische Kennung normalisieren (Abweichung Nr. 263).
    Int command_keycode = KeyboardLayout::command_keycode(key_event);
    if (PauseBannerSequence::is_pause_input(key_event)) {
        command_keycode = PauseBannerSequence::PAUSE_PHYSICAL_KEYCODE;
    }
    switch (command_keycode) {
        case KEY_MINUS: {
            // G64 Z. 1138 `IFU$="_"THENGOSUB31000:GOTO2000` -- die
            // Pausetaste gibt es in der spaeteren Auflage auch in der
            // KAMPFschleife, nicht nur beim Erkunden (Z. 149). Der
            // Ruecksprung geht auf 2000, den Rundenkopf des Kampfes: die
            // Pause kostet also eine Kampfrunde, genau wie beim Erkunden
            // eine Erkundungsrunde. Abweichung Nr. 173.
            _begin_pause();
            break;
        }
        case KEY_A: {
            _after_combat_step(_dungeon_combat->attack());
            break;
        }
        case KEY_DOWN:
        case KEY_SLASH: {
            _after_combat_step(_dungeon_combat->flee());
            break;
        }
        case KEY_Z: {
            _start_combat_spell_conversation();
            break;
        }
        case KEY_W: {
            // Z. 1136 `IFU$="W"THENGOSUB3000:GOTO2000` -- danach ist der Gegner
            // dran, wie im Weltkarten-Kampf (`twna` Z. 82 `GOTO153`, der
            // Gegnerzug). Korrigiert 2026-12-23: hier stand "GOTO153, kein Zug".
            _start_equipment_prompt(EquipmentPrompt::WEAPON, EquipmentPromptReturn::COMBAT);
            break;
        }
        case KEY_I: {
            _open_inventory_overview();
            break;
        }
        case KEY_UP:
        case KEY_LEFT:
        case KEY_RIGHT: {
            _after_combat_step(_dungeon_combat->attempt_move());
            break;
        }
        case KEY_SPACE: {
            // Z. 1134 `IFU$=" "THENZ=666:GOTO1110` -- die Leertaste zwingt den
            // Leerlaufzaehler ueber die Schwelle und meldet "WARTEN...".
            _after_combat_step(_dungeon_combat->wait_turn());
            break;
        }
        default: {
            _after_combat_step(_dungeon_combat->attempt_unknown_command());
            break;
        }
    }
}

// Eingabe fuer ein offenes Untermenue der Kampfschleife. Liefert true, wenn
// sie dort verbraucht wurde.
bool Dungeon3DController::_handle_combat_submenu_input(Ref<InputEvent> event) {
    if (_non_combat_spell_conversation != nullptr && truthy(prop(_non_combat_spell_conversation, "is_active"_s))) {
        _handle_combat_spell_input(event);
        return true;
    }
    if (_inventory_overview_menu != nullptr && _inventory_overview_menu->is_open) {
        _inventory_overview_menu->handle_input(event);
        return true;
    }
    // Nr. 457: die Antwort auf `-SCHILD? (J/N)` ist kein Ruestungsbuchstabe.
    if (_equipment_prompt == EquipmentPrompt::SHIELD) {
        _handle_shield_prompt_input(event);
        return true;
    }
    if (_equipment_prompt != EquipmentPrompt::NONE) {
        _handle_equipment_letter_input(event);
        return true;
    }
    return false;
}

// Der Rundenkopf laesst betaeubte Runden von selbst ablaufen
// (`twnm`/`twnp` Z. 1108 -> 2000).
//
//     1100 KP=1:GOSUB3500:SYS5681
//     1108 IFPEEK(49279)THENPRINT"DU BIST BETÄUBT.":GOTO2000
//     1109 PRINT"...";:Z=.            <- Eingabezeile
//     1120 GETU$:IFU$=""GOTO1110      <- Tastenabfrage
//
// Z. 1108 steht **vor** Z. 1109/1120: ein betaeubter Spieler erreicht die
// Tastenabfrage nicht. Der Zaehler laeuft dabei im Rundenkopf ab -- hier
// bereits richtig, `_begin_player_turn()` haengt am Ende von
// `_process_monster_turn()`.
//
// Bis Nr. 230 lag nur der SPRUNG an der Taste (`_handle_combat_input()`),
// die Runden vergingen also erst beim Druecken. Gegenstueck im Taktikkampf:
// `CombatFieldController.resolve_stunned_turns()`.
//
// Rueckgabe: die Zahl der verbrauchten Runden (0, wenn nicht betaeubt).
Int Dungeon3DController::resolve_stunned_combat_turns() {
    if (_resolving_stunned_combat_turns) {
        return 0;
    }
    _resolving_stunned_combat_turns = true;
    Int rounds = 0;
    while (rounds < MAX_STUNNED_COMBAT_ROUNDS) {
        if (_dungeon_combat == nullptr || _dungeon_combat->combat_finished) {
            break;
        }
        if (!_dungeon_combat->is_player_stunned()) {
            break;
        }
        rounds += 1;
        _after_combat_step(_dungeon_combat->skip_stunned_turn());
    }
    _resolving_stunned_combat_turns = false;
    return rounds;
}

// Der Weg am Zugende: jede betaeubte Runde beginnt erst, wenn die vorige
// ausgeklungen ist (Nr. 390) -- sonst loest ihr Klang den vorigen ab. Ohne
// Blitzdauer (Tests) laufen die Runden sofort durch.
Task<void> Dungeon3DController::_run_stunned_combat_turns() {
    if (_resolving_stunned_combat_turns || _awaiting_stunned_round) {
        co_return;
    }
    if (combat_flash_seconds <= 0.0) {
        resolve_stunned_combat_turns();
        co_return;
    }
    bool waited = false;
    for (Int _round = 0; _round < MAX_STUNNED_COMBAT_ROUNDS; ++_round) {
        if (!_has_stunned_combat_round()) {
            co_return;
        }
        double rest = double(_combat_sounds_end_msec - Time::get_ticks_msec()) / 1000.0;
        if (rest > 0.0) {
            _awaiting_stunned_round = true;
            waited = true;
            co_await get_tree()->create_timer(rest)->timeout;
            if (!is_instance_valid(Ref<Dungeon3DController>(this)) || !is_inside_tree()) {
                co_return;
            }
            _awaiting_stunned_round = false;
            if (!_has_stunned_combat_round()) {
                co_return;
            }
        }
        _resolving_stunned_combat_turns = true;
        _after_combat_step(_dungeon_combat->skip_stunned_turn());
        _resolving_stunned_combat_turns = false;
        // Wer gewartet hat, kehrt nicht mehr in _after_combat_step() zurueck
        // und zeichnet den Cursor des naechsten Zuges selbst.
        if (waited && _dungeon_combat != nullptr && !_dungeon_combat->combat_finished && !_has_stunned_combat_round()) {
            _ingame_screen_idle_cursor();
        }
    }
}

void Dungeon3DController::_note_combat_sounds(TypedArray<Dictionary> steps) {
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    if (audio == nullptr) {
        return;
    }
    TypedArray<String> events;
    double seconds = 0.0;
    for (Dictionary step : steps) {
        String event_id = to_string(step.get("sound_event_id"_s, ""_s));
        if (step.has("gap_after_loop"_s)) {
            Ref<SidEffectRenderResult> spell = audio->get_rendered_effect(audio->event_catalog->get_effect_id(event_id));
            seconds += (spell != nullptr ? spell->sweep_seconds : 0.0) + to_float(step["gap_after_loop"_s]);
        } else {
            events.append(event_id);
        }
    }
    seconds += audio->get_event_chain_seconds(events);
    _combat_sounds_end_msec = Time::get_ticks_msec() + Int(seconds * 1000.0);
}

bool Dungeon3DController::_has_stunned_combat_round() {
    return _dungeon_combat != nullptr && !_dungeon_combat->combat_finished && _dungeon_combat->is_player_stunned();
}

Task<void> Dungeon3DController::_after_combat_step(TypedArray<String> messages) {
    // Z. 1109 `Z=.` -- jeder Durchlauf des Rundenkopfs setzt den
    // Leerlaufzaehler zurueck, egal welche Taste ihn ausgeloest hat.
    _combat_round_timer->reset("combat_action"_s);
    _show_combat_lines(messages, _dungeon_combat->last_message_color_spans);
    TypedArray<Dictionary> steps = _spell_steps_before_combat + _dungeon_combat->last_combat_steps;
    // Der Treffer eines Angriffszaubers wartet nicht auf dessen Ausklang.
    if (!_spell_steps_before_combat.is_empty() && !_dungeon_combat->last_combat_steps.is_empty()
        && to_string(_dungeon_combat->last_combat_steps[0].get("sound_event_id"_s, ""_s)).begins_with("dungeon_combat_player"_s)) {
        _spell_steps_before_combat.back().set("gap_after_loop"_s, DungeonFlashTiming::SPELL_TO_HIT_SECONDS);
    }
    _spell_steps_before_combat = TypedArray<Dictionary>();
    _note_combat_sounds(steps);
    _play_sound_steps(steps, true);
    if (!_dungeon_combat->combat_finished) {
        // Z. 1108 am naechsten Rundenkopf: eine noch stehende Betaeubung
        // laeuft ohne Tastendruck weiter (Nr. 230). Der Aufruf aus der
        // Schleife heraus kehrt sofort zurueck.
        _run_stunned_combat_turns();
        // Der Cursor (Z. 1109) kommt erst, wenn der Spieler wieder am Zug ist.
        if (!_resolving_stunned_combat_turns && !_awaiting_stunned_round && _dungeon_combat != nullptr) {
            _ingame_screen_idle_cursor();
        }
        co_return;
    }
    if (_dungeon_combat->escaped || _dungeon_combat->monster_fled) {
        if (!co_await _hold_view_until_combat_sounds_end()) {
            co_return;
        }
    }
    // Nr. 502: Z. 13000 laesst die Ansicht samt Gegner stehen.
    if (_dungeon_view != nullptr && !_dungeon_combat->defeat) {
        _dungeon_view->hide_combat_monster();
    }
    Ref<GameStateData> game_state = _get_game_state();
    if (_dungeon_combat->defeat && game_state != nullptr) {
        // Tod laeuft ueber dieselbe zentrale Entscheidung wie ueberall
        // (docs/death_architecture.md) -- der Controller entscheidet nicht selbst.
        game_state->request_death(
            DeathCauseData::Cause::MONSTER, _dungeon_combat->monster_name, "dungeon"_s, _turn_processor->turn_count());
    }
    if (game_state != nullptr && game_state->character != nullptr) {
        game_state->character_updated.emit(game_state->character);
    }
    bool was_defeat = _dungeon_combat->defeat;
    if (_dungeon_combat->escaped) {
        _turn_about_after_escape();
    }
    Int poison_action = _last_combat_key_was_forward && _dungeon_combat->keeps_last_key() ? DungeonTurnProcessor::Action::MOVE_FORWARD : -1;
    _dungeon_combat = nullptr;
    _last_combat_key_was_forward = false;
    // Nr. 94b: Z. 1830 (Flucht) und Z. 3200/3230 (Sieg) springen nach `99`,
    // und Z. 99 (`FORI=0TO6:POKE49279+I,1:NEXT:GOSUB3500`) faellt auf Z. 100
    // durch -- den Rundenkopf. Ein Kampfausgang kostet also einen Zug und
    // kann vergiften, hungern lassen und Astral regenerieren. Nur der Tod
    // nicht: Z. 13000 verlaesst die Schleife nach oben.
    if (!was_defeat) {
        _run_idle_turn(poison_action);
    }
}

// Nr. 535: `GOSUB300` malt die Ansicht erst hinter Klang und Text des
// Rueckzugs (Z. 1800-1830) wie der Monsterflucht (Z. 2800/2810) -- bis dahin
// steht das Monster noch da, und keine Taste wirkt.
Task<bool> Dungeon3DController::_hold_view_until_combat_sounds_end() {
    double rest = double(_combat_sounds_end_msec - Time::get_ticks_msec()) / 1000.0;
    if (rest <= 0.0 || combat_flash_seconds <= 0.0 || !key_pauses_enabled || !is_inside_tree()) {
        co_return true;
    }
    _is_searching = true;
    co_await get_tree()->create_timer(rest)->timeout;
    if (!is_instance_valid(Ref<Dungeon3DController>(this)) || !is_inside_tree()) {
        co_return false;
    }
    _is_searching = false;
    co_return _dungeon_combat != nullptr;
}

// Z. 1830 `A=A+2+4*(A>1):T=.:GOSUB300`: wer sich zurueckzieht, dreht sich um.
void Dungeon3DController::_turn_about_after_escape() {
    Ref<GameStateData> game_state = _get_game_state();
    Ref<DungeonRuntimeState> state = game_state != nullptr ? game_state->dungeon_runtime_state : Ref<DungeonRuntimeState>(nullptr);
    if (state == nullptr) {
        return;
    }
    DungeonMovementService::turn(state, DungeonRuntimeState::turn_about(state->facing));
    _update_compass_banner(state);
    if (_dungeon_view != nullptr) {
        _dungeon_view->update_camera(state, true, false);
    }
    _apply_darkness(state);
}

// Eine Kampfaktion samt Gegenzug. Das erste Wort gehoert auf die stehende
// Eingabezeile (Z. 1109 druckt den Cursor ohne Zeilenende, `ATTACKE MIT`,
// `WARTEN...` usw. haengen sich an), alles Weitere darunter. Laeuft kein
// Cursor -- nach Waffenmenue, Inventar, Zauber oder in einer betaeubten
// Runde (Z. 1108 steht VOR Z. 1109) --, beginnt eine neue Zeile.
void Dungeon3DController::_show_combat_lines(TypedArray<String> lines, Array spans) {
    if (_ingame_screen == nullptr || lines.is_empty()) {
        return;
    }
    if (!_ingame_screen->is_idle_cursor_showing()) {
        _append_with_color_spans(lines, spans);
        return;
    }
    _ingame_screen->append_movement_result(lines[0]);
    Array rest_spans;
    for (Dictionary span : each<Dictionary>(spans)) {
        rest_spans.append(dict({{"from"_s, maxi(to_int(span["from"_s]) - 1, 0)}, {"color_index"_s, to_int(span["color_index"_s])}}));
    }
    _append_with_color_spans(lines.slice(1), rest_spans);
}

// Zeilen mit den Farbbytes des Originals (siehe
// `DungeonCombatState.last_message_color_spans`).
void Dungeon3DController::_append_with_color_spans(TypedArray<String> lines, Array spans) {
    if (_ingame_screen == nullptr) {
        return;
    }
    for (Int index = 0, index_end = lines.size(); index < index_end; ++index) {
        Color color = IngameScreen::DEFAULT_MESSAGE_COLOR;
        for (Dictionary span : each<Dictionary>(spans)) {
            if (to_int(span["from"_s]) <= index) {
                color = C64Palette::color(to_int(span["color_index"_s]));
            }
        }
        _ingame_screen->append_new_lines(array_of<String>({lines[index]}), color);
    }
}

void Dungeon3DController::_ingame_screen_idle_cursor() {
    if (_ingame_screen != nullptr) {
        _ingame_screen->show_idle_cursor();
    }
}

Task<void> Dungeon3DController::_play_sound_steps(TypedArray<Dictionary> steps, bool let_ring) {
    if (_ingame_screen == nullptr || steps.is_empty()) {
        co_return;
    }
    _sound_steps_run += 1;
    Int run = _sound_steps_run;
    _sound_steps_running = true;
    _sound_steps_end_msec = Time::get_ticks_msec() + Int(_sound_steps_seconds(steps, let_ring) * 1000.0);
    _sounds_after_steps = TypedArray<String>();
    co_await _strike_sound_steps(steps, let_ring, run);
    if (run != _sound_steps_run) {
        co_return;
    }
    _sound_steps_running = false;
    for (String event_id : _sounds_after_steps) {
        OriginalAudioController::enqueue_shared_event(event_id);
    }
    _sounds_after_steps = TypedArray<String>();
}

double Dungeon3DController::seconds_until_turn_end() {
    return maxf(0.0, double(_sound_steps_end_msec - Time::get_ticks_msec()) / 1000.0);
}

// Dieselbe Rechnung, nach der _strike_sound_steps() anschlaegt.
double Dungeon3DController::_sound_steps_seconds(TypedArray<Dictionary> steps, bool let_ring) {
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    if (audio == nullptr || combat_flash_seconds <= 0.0) {
        return 0.0;
    }
    double seconds = 0.0;
    for (Int index = 0, index_end = steps.size(); index < index_end; ++index) {
        Dictionary step = steps[index];
        String event_id = to_string(step.get("sound_event_id"_s, ""_s));
        double strike = OriginalAudioController::shared_strike_seconds(event_id);
        if (strike > 0.0) {
            seconds += strike;
            continue;
        }
        double flash = 0.0;
        if (to_int(step.get("flash_color_index"_s, -1)) >= 0) {
            flash = DungeonFlashTiming::seconds_for(step) * combat_flash_seconds;
        }
        double ring = 0.0;
        Ref<SidEffectRenderResult> effect =
            audio->get_rendered_effect(audio->event_catalog->get_effect_id_at(event_id, to_int(step.get("variant_index"_s, 0))));
        if (effect != nullptr && (let_ring || index == steps.size() - 1)) {
            ring = effect->duration_seconds;
            if (index == steps.size() - 1) {
                ring = effect->sweep_seconds;
            } else if (step.has("gap_after_loop"_s)) {
                ring = effect->sweep_seconds + to_float(step["gap_after_loop"_s]);
            }
        }
        seconds += maxf(flash, ring);
    }
    return seconds;
}

Task<void> Dungeon3DController::_strike_sound_steps(TypedArray<Dictionary> steps, bool let_ring, Int run) {
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    Int strike_due = Time::get_ticks_msec();
    for (Int index = 0, index_end = steps.size(); index < index_end; ++index) {
        Dictionary step = steps[index];
        Int ring_until = 0;
        if (audio != nullptr) {
            // `variant_index` waehlt bei mehrteiligen Ereignissen die
            // Klangstelle (Fallenzweig Z. 5262 wechselt zwischen zwei
            // Unterroutinen); alle uebrigen Schritte stehen auf 0 und
            // bekommen damit dieselbe Stelle wie play_event().
            audio->play_event_variant(to_string(step.get("sound_event_id"_s, ""_s)), to_int(step.get("variant_index"_s, 0)));
            if (let_ring && index < steps.size() - 1) {
                double ring = audio->get_current_effect_seconds();
                if (step.has("gap_after_loop"_s)) {
                    ring = audio->get_current_loop_seconds() + to_float(step["gap_after_loop"_s]);
                }
                ring_until = Time::get_ticks_msec() + Int(ring * 1000.0);
            }
        }
        Int flash = to_int(step.get("flash_color_index"_s, -1));
        // Nr. 400: die Klangschleifen der Fallen. Der naechste Anschlag kommt
        // im Takt der Originalschleife, die Farbe steht bis dahin -- gegen die
        // Startzeit gerechnet, damit sich die Bildgrenzen nicht aufsummieren.
        double strike = OriginalAudioController::shared_strike_seconds(to_string(step.get("sound_event_id"_s, ""_s)));
        if (strike > 0.0 && combat_flash_seconds > 0.0 && is_inside_tree()) {
            if (flash >= 0) {
                _ingame_screen->apply_screen_flash(C64Palette::BACKGROUND_REGISTER, flash);
            }
            strike_due += roundi(strike * 1000.0);
            double rest = double(strike_due - Time::get_ticks_msec()) / 1000.0;
            if (rest > 0.0) {
                co_await get_tree()->create_timer(rest)->timeout;
                if (!is_instance_valid(Ref<Dungeon3DController>(this)) || _ingame_screen == nullptr || !is_instance_valid(_ingame_screen)) {
                    co_return;
                }
            }
            if (flash >= 0) {
                _ingame_screen->reset_screen_flash();
            }
            if (run != _sound_steps_run) {
                co_return;
            }
            continue;
        }
        if (flash < 0) {
            // Nicht jeder Ausgang faerbt: im Kampf nur drei von sechs
            // (VERFEHLT!, HAT PARIERT. und DU PARIERST. klingen bloss), bei
            // den Fallen faerben Ausweichen und Magischer Wind nicht -- und
            // die Explosion faerbt aus dem Effekt heraus (POKE53281,7 steht
            // in Z. 5290 auf derselben Zeile wie die SID-Zugriffe), also ueber
            // screen_flash_changed statt ueber diesen Zweig.
            if (!co_await _let_sound_ring(ring_until, run)) {
                co_return;
            }
            continue;
        }
        _ingame_screen->apply_screen_flash(C64Palette::BACKGROUND_REGISTER, flash);
        Ref<SceneTree> tree = is_inside_tree() ? get_tree() : Ref<SceneTree>(nullptr);
        if (tree == nullptr) {
            break;
        }
        if (combat_flash_seconds <= 0.0) {
            // Ohne Wartezeit gar kein `await`: sonst bleibt nach jedem
            // Kampfschritt eine haengende Coroutine stehen, die der naechste
            // `CACHE_MODE_IGNORE_DEEP`-Ladevorgang mit "Canceling suspended
            // execution" abbricht -- eine Warnung im Editorlog bei gruenem
            // Test (siehe feedback_a_green_suite_is_not_a_clean_run).
            _ingame_screen->reset_screen_flash();
            continue;
        }
        co_await tree->create_timer(DungeonFlashTiming::seconds_for(step) * combat_flash_seconds)->timeout;
        if (!is_instance_valid(Ref<Dungeon3DController>(this)) || _ingame_screen == nullptr || !is_instance_valid(_ingame_screen)) {
            co_return;
        }
        _ingame_screen->reset_screen_flash();
        if (!co_await _let_sound_ring(ring_until, run)) {
            co_return;
        }
    }
}

// Wartet, bis der laufende Klang aus ist. `false`, wenn inzwischen ein
// neuer Zug klingt oder der Bildschirm weg ist. Mit abgeschaltetem Blitz
// (`combat_flash_seconds <= 0`, Tests) wird gar nicht gewartet.
Task<bool> Dungeon3DController::_let_sound_ring(Int ring_until_msec, Int run) {
    double rest = double(ring_until_msec - Time::get_ticks_msec()) / 1000.0;
    if (ring_until_msec > 0 && rest > 0.0 && combat_flash_seconds > 0.0 && is_inside_tree()) {
        co_await get_tree()->create_timer(rest)->timeout;
        if (!is_instance_valid(Ref<Dungeon3DController>(this)) || _ingame_screen == nullptr || !is_instance_valid(_ingame_screen)) {
            co_return false;
        }
    }
    co_return run == _sound_steps_run;
}

// Testzugriff auf den laufenden Kampf (siehe test_dungeon_combat_screen.gd).
Ref<DungeonCombatState> Dungeon3DController::get_dungeon_combat() {
    return _dungeon_combat;
}

static const ClassBinder<Dungeon3DController> binder_Dungeon3DController(
    "Dungeon3DController", "res://scripts/dungeon3d/dungeon_3d_controller.gd", [](ClassInfo& c) {
        c.field("dungeon_id", &Dungeon3DController::dungeon_id);
        c.constant("MSG_USE_HEADER", [] { return Variant(Dungeon3DController::MSG_USE_HEADER); });
        c.constant("MSG_USE_PROMPT", [] { return Variant(Dungeon3DController::MSG_USE_PROMPT); });
        c.constant("MSG_IGNITE_PREFIX", [] { return Variant(Dungeon3DController::MSG_IGNITE_PREFIX); });
        c.constant("MSG_TORCH", [] { return Variant(Dungeon3DController::MSG_TORCH); });
        c.constant("MSG_LAMP", [] { return Variant(Dungeon3DController::MSG_LAMP); });
        c.constant("MSG_ALREADY_LIT", [] { return Variant(Dungeon3DController::MSG_ALREADY_LIT); });
        c.constant("MSG_NO_TORCHES", [] { return Variant(Dungeon3DController::MSG_NO_TORCHES); });
        c.constant("MSG_BURNING", [] { return Variant(Dungeon3DController::MSG_BURNING); });
        c.constant("MSG_WEAPON_HEADER", [] { return Variant(Dungeon3DController::MSG_WEAPON_HEADER); });
        c.constant("MSG_ARMOR_HEADER", [] { return Variant(Dungeon3DController::MSG_ARMOR_HEADER); });
        c.field("_ingame_screen", &Dungeon3DController::_ingame_screen);
        c.field("_dungeon_combat", &Dungeon3DController::_dungeon_combat);
        c.field("_dungeon_view", &Dungeon3DController::_dungeon_view);
        c.field("_map_data", &Dungeon3DController::_map_data);
        c.field("_turn_processor", &Dungeon3DController::_turn_processor);
        c.field("_rng", &Dungeon3DController::_rng);
        c.field("_is_transitioning", &Dungeon3DController::_is_transitioning);
        c.field("_held_step", &Dungeon3DController::_held_step);
        c.constant("MenuTimer", [] { return Variant(Dungeon3DController::MenuTimer::dictionary()); });
        c.field("_last_result", &Dungeon3DController::_last_result);
        c.field("_transition_kind", &Dungeon3DController::_transition_kind);
        c.field("_typed_keys", &Dungeon3DController::_typed_keys);
        c.field("search_dot_delay_seconds", &Dungeon3DController::search_dot_delay_seconds);
        c.field("_is_searching", &Dungeon3DController::_is_searching);
        c.field("_is_concentrating", &Dungeon3DController::_is_concentrating);
        c.field("_is_playing_shard_sequence", &Dungeon3DController::_is_playing_shard_sequence);
        c.field("shard_sequence_time_scale", &Dungeon3DController::shard_sequence_time_scale);
        c.field("key_pauses_enabled", &Dungeon3DController::key_pauses_enabled);
        c.field("_awaiting_key_pause", &Dungeon3DController::_awaiting_key_pause);
        c.field("_non_combat_spell_conversation", &Dungeon3DController::_non_combat_spell_conversation);
        c.field("_inventory_overview_menu", &Dungeon3DController::_inventory_overview_menu);
        c.field("_is_awaiting_use_word", &Dungeon3DController::_is_awaiting_use_word);
        c.field("_use_word_buffer", &Dungeon3DController::_use_word_buffer);
        c.constant("EquipmentPrompt", [] { return Variant(Dungeon3DController::EquipmentPrompt::dictionary()); });
        c.constant("EquipmentPromptReturn", [] { return Variant(Dungeon3DController::EquipmentPromptReturn::dictionary()); });
        c.field("_equipment_prompt", &Dungeon3DController::_equipment_prompt);
        c.field("_is_in_crypt_combat", &Dungeon3DController::_is_in_crypt_combat);
        c.field("_is_playing_crypt_sequence", &Dungeon3DController::_is_playing_crypt_sequence);
        c.method("_advance_combat_round_timer", &Dungeon3DController::_advance_combat_round_timer);
        c.method("_advance_explore_round_timer", &Dungeon3DController::_advance_explore_round_timer);
        c.method("_advance_crypt_round_timer", &Dungeon3DController::_advance_crypt_round_timer);
        c.method("_current_menu_timer_mode", &Dungeon3DController::_current_menu_timer_mode);
        c.method("_advance_menu_round_timer", &Dungeon3DController::_advance_menu_round_timer);
        c.method("get_menu_round_timer", &Dungeon3DController::get_menu_round_timer);
        c.method("get_crypt_round_timer", &Dungeon3DController::get_crypt_round_timer);
        c.method("get_combat_round_timer", &Dungeon3DController::get_combat_round_timer);
        c.method("get_explore_round_timer", &Dungeon3DController::get_explore_round_timer);
        c.method("get_map_data", &Dungeon3DController::get_map_data);
        c.method("is_transitioning", &Dungeon3DController::is_transitioning);
        c.method("_load_and_start", &Dungeon3DController::_load_and_start);
        c.method("_show_entry_description", &Dungeon3DController::_show_entry_description);
        c.method("is_paused", &Dungeon3DController::is_paused);
        c.method("get_pause_banner", &Dungeon3DController::get_pause_banner);
        c.method("_replay_typed_keys", &Dungeon3DController::_replay_typed_keys);
        c.method("_run_action", &Dungeon3DController::_run_action);
        c.method("_handle_turn_death", &Dungeon3DController::_handle_turn_death);
        c.method("_run_idle_turn", &Dungeon3DController::_run_idle_turn, [] { return array({-1}); });
        c.method("prepare_death_viewport", &Dungeon3DController::prepare_death_viewport);
        c.method("_apply_darkness", &Dungeon3DController::_apply_darkness);
        c.method("_handle_use_word_input", &Dungeon3DController::_handle_use_word_input);
        c.method("_run_use_item", &Dungeon3DController::_run_use_item);
        c.method("_run_crypt_action", &Dungeon3DController::_run_crypt_action);
        c.method("_show_count", &Dungeon3DController::_show_count, [] { return array({KrolocCryptCombatService::COUNT_COLOR_INDEX}); });
        c.method("_play_count_destruction", &Dungeon3DController::_play_count_destruction);
        c.method("_leave_to_overworld", &Dungeon3DController::_leave_to_overworld);
        c.field("_is_announcing_encounter", &Dungeon3DController::_is_announcing_encounter);
        c.method("_begin_encounter", &Dungeon3DController::_begin_encounter);
        c.method("_start_equipment_prompt", &Dungeon3DController::_start_equipment_prompt);
        c.method("_spell_sound_steps", &Dungeon3DController::_spell_sound_steps);
        c.field("_spell_steps_before_combat", &Dungeon3DController::_spell_steps_before_combat);
        c.method("_on_inventory_overview_closed", &Dungeon3DController::_on_inventory_overview_closed);
        c.method("_update_debug_text", &Dungeon3DController::_update_debug_text);
        c.method("_show_turn_messages", &Dungeon3DController::_show_turn_messages);
        c.method("_get_game_state", &Dungeon3DController::_get_game_state);
        c.method("resolve_stunned_combat_turns", &Dungeon3DController::resolve_stunned_combat_turns);
        c.field("_combat_sounds_end_msec", &Dungeon3DController::_combat_sounds_end_msec);
        c.field("_awaiting_stunned_round", &Dungeon3DController::_awaiting_stunned_round);
        c.method("_after_combat_step", &Dungeon3DController::_after_combat_step);
        c.field("combat_flash_seconds", &Dungeon3DController::combat_flash_seconds);
        c.field("_sound_steps_running", &Dungeon3DController::_sound_steps_running);
        c.field("_sounds_after_steps", &Dungeon3DController::_sounds_after_steps);
        c.method("_play_sound_steps", &Dungeon3DController::_play_sound_steps, [] { return array({false}); });
        c.method("seconds_until_turn_end", &Dungeon3DController::seconds_until_turn_end);
        c.method("get_dungeon_combat", &Dungeon3DController::get_dungeon_combat);
    });

}  // namespace ddd
