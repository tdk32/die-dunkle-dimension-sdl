#include "game/combat/combat_field_controller.h"

#include "game/audio/original_audio_controller.h"
#include "game/audio/sound_effect_event_catalog.h"
#include "game/boot/boot_debug_formatter.h"
#include "game/character/character_data.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_action_result.h"
#include "game/combat/combat_actor_catalog.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_ammunition_service.h"
#include "game/combat/combat_completion_result.h"
#include "game/combat/combat_completion_service.h"
#include "game/combat/combat_equipment_calculator.h"
#include "game/combat/combat_equipment_values.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_state.h"
#include "game/combat/combat_tileset_builder.h"
#include "game/core/game_state.h"
#include "game/core/keyboard_layout.h"
#include "game/core/typed_ahead_keys.h"
#include "game/items/armor_data.h"
#include "game/items/equipment_catalog.h"
#include "game/items/equipment_change_lines.h"
#include "game/items/equipment_result.h"
#include "game/items/equipment_service.h"
#include "game/items/inventory_overview_menu.h"
#include "game/items/inventory_overview_service.h"
#include "game/items/shield_data.h"
#include "game/items/weapon_data.h"
#include "game/magic/concentration_pause.h"
#include "game/magic/spell_catalog.h"
#include "game/magic/spell_data.h"
#include "game/map/world_map_view.h"
#include "game/map/world_viewport_renderer.h"
#include "game/turns/round_timer_result.h"
#include "game/turns/round_timer_service.h"
#include "game/turns/round_timer_state.h"
#include "game/ui/c64_palette.h"
#include "game/ui/ddd_player_status_panel.h"
#include "game/ui/ingame_screen.h"
#include "game/ui/pause_banner_sequence.h"
#include "game/world/swamp_gas_result.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_enemy_data.h"

namespace ddd {

CombatFieldController::CombatFieldController() {
    _rng = make<RandomNumberGenerator>();
    _round_timer = make<RoundTimerService>(RoundTimerService::COMBAT_DURATION_SECONDS);
    _pending_return_scene = WORLD_MAP_SCENE_PATH;
    _typed_answer = make<TypedAheadKeys>();
}

void CombatFieldController::_ready() {
    _load_projectile_settings();
    _ingame_screen = cast<IngameScreen>(get_node_or_null("IngameScreen"_s));
    if (_ingame_screen != nullptr) {
        Ref<Node2D> container = _ingame_screen->get_game_viewport_container();
        _map_layer = cast<TileMapLayer>(container->get_node_or_null("CombatMapLayer"_s));
        _actor_layer = cast<TileMapLayer>(container->get_node_or_null("CombatActorLayer"_s));
        _effect_layer = cast<TileMapLayer>(container->get_node_or_null("CombatEffectLayer"_s));
    }
    _bind_status_panel();
    _ensure_audio_controller();
    _ensure_active_combat();
    _draw_combat_field();
    _show_encounter_message();
    // twna Z. 57/58: die Ansage "<NAME> GREIFT AN!" und der Klang stehen
    // unmittelbar hintereinander, bevor der Kampfbildschirm aufgebaut wird.
    //
    // Direkt danach folgt im Original der ERSTE Zugbeginn (Z. 71) -- der
    // Sumpfgas-Wurf kann also schon vor der ersten Eingabe zuschlagen. Sein
    // Klang haengt sich an den Begegnungsklang an, statt ihn zu ersetzen
    // (siehe _play_turn_sound_events()-Klassendoku zu play_event_chain()).
    Ref<SwampGasResult> start_gas = _roll_turn_start_swamp_gas();
    _show_turn_start_swamp_gas(start_gas);
    // Der Cursor steht im Original erst hinter dem Zugbeginn (Z. 73), nicht
    // schon hinter der Ausruestungsansage -- deshalb hier und nicht in
    // _show_encounter_message().
    if (_ingame_screen != nullptr) {
        _ingame_screen->show_idle_cursor();
    }
    // Abweichung Nr. 292: der Begegnungsklang gehoert zu Z. 58 und laeuft
    // dort, wo Z. 58 laeuft -- auf der WELTKARTE, vor dem Aufbau des
    // Kampffelds (`WorldMapView._begin_encounter_transition()`). Hier bleibt
    // nur, was Z. 71 ff. an den Zugbeginn haengt.
    //
    // Ein Kampf, der nicht von der Weltkarte kommt (Dungeon, Sonderort,
    // direkter Testaufbau), hat den Klang noch nicht gehoert -- deshalb die
    // Abfrage statt eines ersatzlosen Wegfalls.
    TypedArray<String> start_events;
    if (!_encounter_sound_already_played()) {
        start_events.append(WorldMapView::ENCOUNTER_SOUND_EVENT);
    }
    start_events.append_array(_swamp_gas_sound_events(start_gas));
    _play_sound_events(start_events);
}

// Hat die Weltkarte den Begegnungsklang schon gespielt (Nr. 292)? Sie
// setzt dafuer die Rueckkehrszene auf sich selbst -- ein Kampf aus dem
// Dungeon oder aus einem Testaufbau traegt eine andere.
bool CombatFieldController::_encounter_sound_already_played() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->pending_encounter == nullptr) {
        return false;
    }
    return game_state->pending_encounter->return_scene == WORLD_MAP_SCENE_PATH;
}

// Der Leerlaufzaehler der Kampfschleife (Z. 74). Als eigene Methode neben
// `_process()`, damit Tests sie ohne echten Engine-Frame aufrufen koennen --
// dasselbe Muster wie WorldMapView._advance_round_timer().
void CombatFieldController::_process(double delta) {
    if (Engine::is_editor_hint()) {
        return;
    }
    _advance_round_timer(delta);
}

// Welche der drei Zaehlschleifen gerade laeuft, entscheidet der offene
// Eingabezustand -- im Original entscheidet es die Zeilennummer, bei der das
// Programm gerade steht.
double CombatFieldController::_current_timeout_seconds() {
    if (_awaiting_attack_direction || _awaiting_spell_direction) {
        return RoundTimerService::DIRECTION_PROMPT_DURATION_SECONDS;
    }
    if (_awaiting_weapon_letter || _awaiting_spell_selection || _awaiting_shield_answer) {
        return RoundTimerService::LETTER_PROMPT_DURATION_SECONDS;
    }
    return RoundTimerService::COMBAT_DURATION_SECONDS;
}

// Pausiert, sobald etwas laeuft, das im Original gar keine Zaehlschleife hat
// (Pausenanzeige Z. 458 `GETU$:IFU$=""GOTO458`, Inventur `WAIT198,1`,
// Mengenabfrage der WUNDERHEILUNG Z. 316) oder wo kein Spielerzug ansteht.
void CombatFieldController::_advance_round_timer(double delta) {
    Ref<CombatState> combat = _get_active_combat();
    bool blocked = _is_transitioning || combat == nullptr || combat->phase != CombatState::Phase::PLAYER_TURN || _awaiting_heal_amount
                   || _awaiting_shield_answer || _attack_animation_running || _awaiting_stunned_round || is_paused()
                   || (_inventory_overview_menu != nullptr && _inventory_overview_menu->is_open);
    if (blocked) {
        _round_timer->pause(WAIT_PAUSE_MODAL);
        return;
    }
    if (_round_timer->pause_reasons.has(WAIT_PAUSE_MODAL)) {
        _round_timer->resume(WAIT_PAUSE_MODAL);
        _round_timer->reset("resumed_from_modal"_s);
        return;
    }
    if (_round_timer->state == RoundTimerState::State::IDLE) {
        _round_timer->start();
        return;
    }
    _round_timer->duration_seconds = _current_timeout_seconds();
    Ref<RoundTimerResult> result = _round_timer->advance(delta);
    if (result->auto_wait_requested) {
        _round_timer->acknowledge_auto_wait();
        _resolve_round_timeout();
        _round_timer->reset("auto_wait"_s);
    }
}

// Jede der drei Schleifen endet anders -- aber alle drei enden auf Z. 153,
// also im Gegnerzug.
void CombatFieldController::_resolve_round_timeout() {
    Ref<CombatState> combat = _get_active_combat();
    if (combat == nullptr) {
        return;
    }
    if (_awaiting_attack_direction || _awaiting_spell_direction) {
        _give_up_direction();
        return;
    }
    // Nr. 202: die Schildfrage kennt keinen Zeitablauf (Z. 241/243 ohne
    // Zaehler). Der Rundentimer ist waehrenddessen ohnehin pausiert; diese
    // Abzweigung haelt den Fall auch dann fest, wenn er anders erreicht wird.
    if (_awaiting_shield_answer) {
        return;
    }
    if (_awaiting_weapon_letter) {
        // Z. 233/234: ohne Eingabe setzt das Original den BEREITS
        // ausgeruesteten Waffenindex ein -- der Wechsel laeuft also durch,
        // nur eben auf dieselbe Waffe.
        _awaiting_weapon_letter = false;
        Ref<CharacterData> character = combat->character;
        if (character != nullptr) {
            _perform_weapon_change(character->equipped_weapon_id);
        }
        return;
    }
    if (_awaiting_spell_selection) {
        // Z. 292-294: ohne Eingabe meldet das Original "KEINER" und faellt
        // ueber Z. 351 in den Gegnerzug.
        _awaiting_spell_selection = false;
        if (_ingame_screen != nullptr) {
            _ingame_screen->append_movement_result(SPELL_TIMEOUT_TEXT, IngameScreen::PROMPT_COLOR());
        }
        _consume_turn_without_action();
        return;
    }
    // Z. 74 `IFZ>600THENPRINT"WARTEN...":GOTO153` -- derselbe Weg wie die
    // Leertaste (Z. 80).
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result("WARTEN..."_s);
    }
    _perform_player_action(_build_wait_action(combat), true);
}

// Nur fuer Tests.
Ref<RoundTimerService> CombatFieldController::get_round_timer() {
    return _round_timer;
}

// Klangausgabe (Stufe A4, siehe docs/sound_effect_event_mapping_analysis.md).
// Bezieht den gemeinsamen Controller aus dem Autoload `OriginalAudio`; im
// Editor-Testlauf gibt es keine Autoloads, dort bleibt es still (null).
void CombatFieldController::_ensure_audio_controller() {
    _audio_controller = OriginalAudioController::find_shared();
}

void CombatFieldController::_play_sound_event(String event_id) {
    if (_audio_controller == nullptr || event_id.is_empty()) {
        return;
    }
    _audio_controller->play_event(event_id);
}

// Spielerklang und Gegnerklaenge eines Zuges, in derselben Reihenfolge, in
// der das Original sie ausgibt: erst die eigene Aktion, dann der Gegnerzug.
//
// GEAENDERT 2026-08-10: hier klang bewusst nur der ERSTE Klang eines Zuges.
// Die Begruendung war richtig -- der Port verarbeitet den ganzen Gegnerzug
// in einem Rutsch, und `play_event()` ersetzt den Stream, sodass von
// mehreren gleichzeitig angeschlagenen nur der letzte uebrig bliebe. Seit
// es `play_event_chain()` gibt (siehe OriginalAudioController), ist das
// nicht mehr noetig: die Kette schlaegt das naechste Glied an, wenn das
// laufende ausgelaufen ist, und bildet damit ab, was das Original tut --
// jeder Gegner durchlaeuft seine Zeile nacheinander.
// **Abweichung Nr. 302 -- der Klang wartet auf seine Grafik.**
//
// Am Geraet gemeldet (2026-09-13): *"bei pruefstelle 3 passt der flug der
// axt und die animationen. allerdings ist der sound nicht mit den
// treffergrafiken oder verfehlt grafiken uebereinstimmend."*
//
// Im Original steht **jeder** Kampfklang unmittelbar neben dem Zeichen, das
// er begleitet -- alle vier Stellen liegen HINTER der Bahnschleife
// Z. 116-119:
//
//     121 GOSUB590:SYS5681:PRINT"{96}DANEBEN!{13}":SYS4361:GOTO281
//     126 SYS5681:PRINT"VERFEHLT!{13}";:GOSUB590:POKEH,HQ:SYS4361:GOTO281
//     131 GOSUB591:SYS5681:PRINT"HAT PARIERT.{13}":POKEH,HQ:SYS4361:GOTO281
//     133 POKE51223,10:POKEH,23:SYS4361:GOSUB592:K=PEEK(50512+WA):...
//
// `GOSUB590` ist der Fehlschlagklang, `591` die Parade, `592` der Treffer
// (Z. 590-592: `SYS6041:POKES+5,..:POKES+1,..:POKES+4,..:RETURN`).
// Entscheidend ist Z. 133: erst `POKEH,23` (der Treffer-Doppelkreis), dann
// `SYS4361` (rendern), **dann** der Klang. Bild und Ton fallen zusammen.
//
// Der Port gab die ganze Kette im Augenblick des Tastendrucks aus, waehrend
// das Geschoss noch flog. Die MELDUNGEN warteten seit Nr. 288 bereits auf
// die Bahn (`_show_action_messages()` bekommt dieselben zwei Pausen) -- die
// KLAENGE sind damals nicht mitgewandert. Bei einer Bahn ueber fuenf Felder
// lag der Treffergong so rund eine Sekunde vor dem Doppelkreis.
//
// `player_delay_seconds` ist der Augenblick, in dem das Zeichen des
// Spielers erscheint, `enemy_delay_seconds` der Beginn der Gegnerbahnen.
// Beide Ketten laufen getrennt, weil sie zu verschiedenen Zeiten anfangen;
// innerhalb einer Kette haengt `play_event_chain()` die Glieder weiterhin
// aneinander.
void CombatFieldController::_play_turn_sound_events(
    Ref<CombatActionResult> result, Ref<CombatState> combat, TypedArray<String> extra_events, double player_delay_seconds,
    double enemy_delay_seconds) {
    // Z. 309-381: der Zauberklang laeuft vor der Bahn ab (Nr. 427).
    if (!result->cast_sound_event_id.is_empty()) {
        _play_delayed_sound_chain(array_of<String>({result->cast_sound_event_id}), _concentration_seconds(result));
    }
    TypedArray<String> player_events;
    if (!result->sound_event_id.is_empty()) {
        player_events.append(result->sound_event_id);
    }
    player_events.append_array(result->sound_event_ids);
    TypedArray<String> enemy_events;
    enemy_events.append_array(combat->last_enemy_turn_sound_events);
    // Der Zugbeginn des FOLGENDEN Zuges (Z. 71, siehe _begin_player_turn())
    // haengt hinten an: im Original laeuft er unmittelbar nach dem letzten
    // Gegner der Runde ab, noch bevor der Spieler wieder eine Taste druecken
    // kann.
    enemy_events.append_array(extra_events);
    _play_delayed_sound_chain(player_events, player_delay_seconds);
    _play_delayed_sound_chain(enemy_events, enemy_delay_seconds);
}

// Eine Klangkette, die auf ihren Augenblick wartet. Ohne Verzoegerung
// (jeder Zug ohne Bahn) schlaegt sie sofort an -- der Zeitgeber wird dann
// gar nicht erst erzeugt, damit ein Zug ohne Animation exakt so klingt wie
// vorher und kein Test auf einen Frame warten muss.
Task<void> CombatFieldController::_play_delayed_sound_chain(TypedArray<String> events, double delay_seconds) {
    if (events.is_empty() || _audio_controller == nullptr) {
        co_return;
    }
    if (delay_seconds <= 0.0) {
        _audio_controller->play_event_chain(events);
        co_return;
    }
    Ref<SceneTree> tree = is_inside_tree() ? get_tree() : Ref<SceneTree>(nullptr);
    if (tree == nullptr) {
        _audio_controller->play_event_chain(events);
        co_return;
    }
    co_await tree->create_timer(delay_seconds)->timeout;
    // Der Kampf kann waehrend der Bahn verlassen worden sein (Flucht, Tod,
    // Szenenwechsel) -- dann gehoert der Klang niemandem mehr.
    if (!is_instance_valid(Ref<CombatFieldController>(this)) || _audio_controller == nullptr) {
        co_return;
    }
    _audio_controller->play_event_chain(events);
}

void CombatFieldController::_play_sound_events(TypedArray<String> events) {
    if (events.is_empty() || _audio_controller == nullptr) {
        return;
    }
    _audio_controller->play_event_chain(events);
}

// Zugbeginn (twna Z. 71 "IFQ=6THENGOSUB271", siehe
// docs/combat_swamp_gas_analysis.md). Wuerfeln und Anzeigen sind getrennt,
// weil sie an verschiedenen Stellen des Zugs gebraucht werden: der Wurf
// gehoert vor die Klangkette (damit sein Klang sich hinten anhaengen kann,
// statt den Gegnerzugklang zu ersetzen), die Meldungen dahinter.
Ref<SwampGasResult> CombatFieldController::_roll_turn_start_swamp_gas() {
    Ref<CombatState> combat = _get_active_combat();
    if (combat == nullptr) {
        return make<SwampGasResult>();
    }
    Ref<SwampGasResult> gas = combat->begin_player_turn();
    // Z. 275-279 loeschen die Buchstaben der Statuszeile noch im Zugkopf.
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr) {
        game_state->character_updated.emit(game_state->character);
    }
    return gas;
}

TypedArray<String> CombatFieldController::_swamp_gas_sound_events(Ref<SwampGasResult> gas) {
    // Z. 272 ist stumm, der Klang steht erst in Z. 273 hinter der
    // misslungenen Geschicklichkeitsprobe.
    TypedArray<String> events;
    if (gas->poisoned) {
        events.append("world_combat_player_poisoned"_s);
    }
    return events;
}

// Die beiden Meldungen sind hellgruen ({99}); "SUMPFGAS!" holt sich seine
// Farbe ueber IngameScreen._color_for_line() ohnehin selbst, "VERGIFTET!"
// braucht sie als Vorgabe.
void CombatFieldController::_show_turn_start_swamp_gas(Ref<SwampGasResult> gas, double marker_delay_seconds) {
    if (!gas->gas_triggered) {
        return;
    }
    if (_ingame_screen != nullptr) {
        // Z. 71 `SYS5681` und Z. 272 `SYS5681` -- eine Leerzeile davor (Nr. 429).
        TypedArray<String> lines = array_of<String>({""_s, IngameScreen::SWAMP_GAS_MESSAGE_TEXT});
        if (gas->poisoned) {
            lines.append(POISON_MESSAGE_TEXT);
        }
        _ingame_screen->append_new_lines(lines, IngameScreen::LIGHT_GREEN_MESSAGE_COLOR());
    }
    if (!gas->poisoned) {
        return;
    }
    Ref<CombatState> combat = _get_active_combat();
    if (combat == nullptr || combat->player_actor == nullptr) {
        return;
    }
    // Rein dekorativ und deshalb nie awaited -- identisches Muster wie
    // _play_attack_animation(): der Kampfzustand ist zu diesem Zeitpunkt
    // bereits vollstaendig abgeschlossen.
    _play_poison_marker(combat->player_actor->position, marker_delay_seconds);
}

// Z. 273: Markerzeichen 23 in Hellgruen auf das Feld des Spielers, danach
// wieder die urspruengliche Kachel ("POKEP,H:SYS4361"). Im Port liegt der
// Marker auf der Effektebene, die Kachel darunter bleibt unangetastet --
// deshalb genuegt Loeschen statt Wiederherstellen.
//
// Zeichen und Klang fallen zusammen (Z. 273 `SYS4361:GOSUB591`): der Klang
// haengt hinter den Klaengen des Gegnerzugs, also wartet auch das Zeichen.
Task<void> CombatFieldController::_play_poison_marker(Vector2i position, double delay_seconds) {
    if (delay_seconds > 0.0 && !co_await _wait_seconds(delay_seconds)) {
        co_return;
    }
    if (!is_instance_valid(Ref<CombatFieldController>(this)) || _effect_layer == nullptr || !is_instance_valid(_effect_layer)) {
        co_return;
    }
    _show_effect_tile(position, HIT_MARKER_TILE_ID, POISON_MARKER_COLOR_INDEX);
    if (!co_await _wait_seconds(HIT_MARKER_DISPLAY_SECONDS)) {
        co_return;
    }
    if (!is_instance_valid(Ref<CombatFieldController>(this)) || _effect_layer == nullptr || !is_instance_valid(_effect_layer)) {
        co_return;
    }
    _clear_effect_tile(position);
}

// Erlaubt Tests, einen deterministisch geseedeten RNG einzusetzen (siehe
// WorldMapView.set_encounter_roller() fuer dasselbe Testmuster). Muss vor
// _ready() (d.h. vor dem Hinzufuegen zum SceneTree) gesetzt werden.
void CombatFieldController::set_rng(Ref<RandomNumberGenerator> rng) {
    _rng = rng;
}

bool CombatFieldController::is_transitioning_to_overworld() {
    return _is_transitioning;
}

Ref<IngameScreen> CombatFieldController::get_ingame_screen() {
    return _ingame_screen;
}

Ref<TileMapLayer> CombatFieldController::get_map_layer() {
    return _map_layer;
}

Ref<TileMapLayer> CombatFieldController::get_actor_layer() {
    return _actor_layer;
}

// Abweichung Nr. 290 -- das `SYS4361` aus `twna` Z. 194:
//
//   194 PRINT"GETROFFEN!{9D}";:SYS4361:HP=HP-K:IFHP<1THENHP=0:POKEH,26:SYS4361:K=3:GOTO530
//
// Gerufen von DeathFlowController.capture_death_viewport(), unmittelbar
// bevor die Szene faellt. CombatState hat die Spielergrafik in derselben
// Zeile schon auf 26 gestellt (`_set_player_graphic(true)`); hier fehlt nur
// noch das Neuzeichnen, das der Kampf nach einem toedlichen Zug sonst nicht
// mehr ausfuehrt -- die Zugschleife endet mit `combat_finished`.
//
// Zurueckgemeldet wird die Zelle der Leiche, damit Z. 530 sie umfaerben kann
// (`POKE51226,15`, siehe DeathViewportSnapshot).
Dictionary CombatFieldController::prepare_death_viewport() {
    if (_actor_layer == nullptr) {
        return Dictionary();
    }
    _draw_combat_field();
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || !game_state->has_active_combat()) {
        return Dictionary();
    }
    Ref<CombatActorState> player_actor = game_state->active_combat->player_actor;
    if (player_actor == nullptr || !player_actor->is_visible) {
        return Dictionary();
    }
    return dict({{"corpse_layer"_s, _actor_layer->name}, {"corpse_cell"_s, player_actor->position}});
}

// Bindet das PlayerStatusPanel an GameState, damit Spielername und
// Spielerlevel sichtbar sind (siehe ddd_player_status_panel.gd).
void CombatFieldController::_bind_status_panel() {
    if (_ingame_screen == nullptr) {
        return;
    }
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr) {
        return;
    }
    Ref<DddPlayerStatusPanel> status_panel = _ingame_screen->get_status_panel();
    if (status_panel != nullptr) {
        status_panel->bind_game_state(game_state);
    }
}

// Initialisiert CombatState aus der laufenden PendingEncounter, falls noch
// kein aktiver Kampf existiert (siehe GameStateData.begin_combat() --
// PendingEncounter und ActiveCombat werden nie widersprechend doppelt
// gefuehrt, begin_combat() ignoriert einen zweiten Aufruf).
void CombatFieldController::_ensure_active_combat() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || !game_state->has_pending_encounter()) {
        return;
    }
    if (game_state->has_active_combat()) {
        return;
    }
    game_state->begin_combat(game_state->pending_encounter, _rng);
}

void CombatFieldController::_draw_combat_field() {
    if (_map_layer == nullptr || _actor_layer == nullptr) {
        return;
    }
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || !game_state->has_active_combat()) {
        return;
    }
    Ref<CombatState> combat = game_state->active_combat;
    _configure_layers();
    _draw_terrain(combat->map_data);
    // Regressionsfund (Nutzerhinweis): ohne clear() bleibt bei jeder erneuten
    // _draw_combat_field()-Ausfuehrung (nach jedem Zug) die Akteurskachel an
    // der VORHERIGEN Position zusaetzlich zur neuen stehen -- TileMapLayer
    // behaelt alte set_cell()-Eintraege, bis sie explizit geloescht werden
    // (anders als _draw_terrain(), das bereits _map_layer.clear() aufruft).
    _actor_layer->clear();
    // Effektschicht ebenfalls bei jeder Neuzeichnung leeren -- verhindert
    // einen liegen gebliebenen Angriffs-/Trefferkreis, falls die
    // Animationskoroutine (_play_attack_animation()) durch eine neue Aktion
    // unterbrochen wird, bevor sie sich selbst aufraeumt.
    if (_effect_layer != nullptr) {
        _effect_layer->clear();
    }
    _draw_actor(combat->player_actor);
    for (Ref<CombatActorState> enemy : combat->enemy_actors) {
        _draw_actor(enemy);
    }
}

// Kampffeld belegt denselben Bildschirmbereich wie die Aussenwelt (docs/
// combat_screen_analysis.md Abschnitt 3, Q5), daher derselbe Bildursprung
// wie WorldViewportRenderer.SCREEN_ORIGIN.
void CombatFieldController::_configure_layers() {
    Vector2 screen_origin = Vector2(make<WorldViewportRenderer>()->get_screen_origin());
    _map_layer->position = screen_origin;
    _map_layer->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    _map_layer->tile_set = CombatTilesetBuilder::build_tileset(TILE_SIZE);
    _actor_layer->position = screen_origin;
    _actor_layer->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    _actor_layer->tile_set = CombatActorCatalog::build_tileset(TILE_SIZE);
    _actor_layer->z_index = 10;
    if (_effect_layer != nullptr) {
        // Nutzt denselben Kampf-Tile-Atlas wie _map_layer (Tiles 21/23 liegen
        // dort, siehe CombatTilesetBuilder-Klassendoku) -- kein eigener Atlas
        // fuer zwei Marker-Kacheln.
        _effect_layer->position = screen_origin;
        _effect_layer->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
        _effect_layer->tile_set = CombatTilesetBuilder::build_tileset(TILE_SIZE);
        _effect_layer->z_index = 11;
    }
}

// Nr. 534: Z. 150 `POKEP,Q:SYS4361` setzt bei der Flucht nur den Boden an die
// Stelle der Figur -- die Gegner bleiben bis zum Kartenbild stehen.
void CombatFieldController::_leave_field_to(TypedArray<Ref<CombatActorState>> standing) {
    if (_actor_layer == nullptr) {
        return;
    }
    _actor_layer->clear();
    for (Ref<CombatActorState> enemy : standing) {
        _draw_actor(enemy);
    }
}

void CombatFieldController::_draw_terrain(Ref<CombatMapData> map_data) {
    if (map_data == nullptr) {
        return;
    }
    _map_layer->clear();
    for (Int y = 0, y_end = map_data->height; y < y_end; ++y) {
        for (Int x = 0, x_end = map_data->width; x < x_end; ++x) {
            Int tile_id = map_data->tiles[y][x];
            Int atlas_x = CombatTilesetBuilder::get_atlas_x_for_original_tile_id(tile_id);
            if (atlas_x < 0) {
                continue;
            }
            _map_layer->set_cell(Vector2i(x, y), CombatTilesetBuilder::SOURCE_ID, Vector2i(atlas_x, 0));
        }
    }
}

void CombatFieldController::_draw_actor(Ref<CombatActorState> actor) {
    if (actor == nullptr || !actor->is_visible) {
        return;
    }
    Int atlas_x = -1;
    if (actor->graphic_id >= 0) {
        Dictionary actor_data = CombatActorCatalog::get_actor_by_graphic_id(actor->graphic_id);
        if (!actor_data.is_empty()) {
            atlas_x = to_int(actor_data["atlas_position"_s]["x"_s]);
        }
    } else {
        // Keine sicher identifizierte Grafik (z.B. Seeschlange) -- zeigt den
        // gekennzeichneten Debug-Platzhalter, niemals eine andere echte
        // Monstergrafik (siehe CombatActorCatalog-Klassendoku).
        Dictionary placeholder = CombatActorCatalog::get_actor_by_id(CombatActorCatalog::PLACEHOLDER_ACTOR_ID);
        if (!placeholder.is_empty()) {
            atlas_x = to_int(placeholder["atlas_position"_s]["x"_s]);
        }
    }
    if (atlas_x < 0) {
        return;
    }
    _actor_layer->set_cell(actor->position, CombatActorCatalog::SOURCE_ID, Vector2i(atlas_x, 0));
}

// Nutzerkorrektur 2026-08-05 (Live-VICE-Referenzscreenshot, Brueckentroll-
// Begegnung): der bisherige Text (Gegneranzahl "(Xn)", "GELÄNDE: ...",
// "KAMPF BEGINNT...") war erfunden, ohne Quellenbeleg. Original zeigt
// direkt beim Kampfbeginn Angriffsmeldung (pink) -> Leerzeile ->
// "--- KONFLIKT ---" (Standardfarbe) -> Leerzeile -> Ausruestungszeilen
// (gelb) -> Leerzeile -> Eingabecursor, siehe
// IngameScreen.show_combat_encounter_start()-Klassendoku fuer die
// vollstaendige Quellenherleitung.
void CombatFieldController::_show_encounter_message() {
    if (_ingame_screen == nullptr) {
        return;
    }
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || !game_state->has_pending_encounter()) {
        return;
    }
    Ref<WorldEncounterData> encounter = game_state->pending_encounter;
    TypedArray<String> equipment_lines;
    if (game_state->character != nullptr) {
        equipment_lines = _build_equipment_lines(game_state->character);
    }
    // Nr. 423: im Original laeuft das Fenster der Weltkarte einfach weiter.
    TypedArray<String> attack_lines = _build_encounter_attack_lines(encounter);
    Array carried = game_state->take_carried_screen_messages();
    if (!carried.is_empty()) {
        _ingame_screen->restore_message_lines(carried);
        attack_lines.clear();
    }
    _ingame_screen->show_combat_encounter_start(attack_lines, equipment_lines, encounter->is_special_encounter);
}

// Originaltext beim Kampfbeginn (Analyse `docs/equipment_system_analysis.md`
// Abschnitt 1, Z. 71: "DU BENUTZT <Waffe>, <Ruestung>[, <Schild> SCHILD].").
// Original bricht dies ueber vier separate PRINT-Aufrufe (DDD-Quellcode.bas
// Z. 69-70), NICHT ueber automatischen Wortumbruch einer langen Zeile --
// deshalb hier bereits als vorgebrochene Einzelzeilen geliefert (siehe
// IngameScreen.show_combat_encounter_start()-Klassendoku: der generische
// Zeilenumbruch in IngameScreen/DddBitmapLabel bricht rein zeichenbasiert,
// nicht wortbasiert, und wuerde z.B. "HÄNDE" mitten im Wort zerschneiden).
TypedArray<String> CombatFieldController::_build_equipment_lines(Ref<CharacterData> character) {
    Ref<WeaponData> weapon = EquipmentCatalog::get_weapon(character->equipped_weapon_id);
    Ref<ArmorData> armor = EquipmentCatalog::get_armor(character->equipped_armor_id);
    String weapon_name = weapon != nullptr ? weapon->item_name : "?"_s;
    String armor_name = armor != nullptr ? armor->item_name : "?"_s;
    TypedArray<String> lines = array_of<String>({"DU BENUTZT"_s, "%s,"_s % weapon_name});
    if (character->equipped_shield_id >= 0) {
        Ref<ShieldData> shield = EquipmentCatalog::get_shield(character->equipped_shield_id);
        if (shield != nullptr) {
            lines.append("%s,"_s % armor_name);
            lines.append("%s."_s % shield->item_name);
            return lines;
        }
    }
    lines.append("%s."_s % armor_name);
    return lines;
}

// Originaltext (Analyse docs/turn_and_encounter_system_analysis.md
// Abschnitt 2.1/3): generische Zufallsbegegnungen zeigen "GREIFT AN!"
// (DDD-Quellcode.bas Z. 57, "PRINTM$(K)"":...:PRINT"GREIFT AN!""), die drei
// terraingebundenen Sonderbegegnungen (Bruecken-/Wald-/Sumpfterrain) zeigen
// stattdessen "ÜBERFALLEN DICH!" (Z. 490-493) -- live per VICE bestaetigt
// (Nutzerhinweis 2026-08-05, Brueckentroll-Begegnung zeigte
// "BRÜCKENTROLLE"/"ÜBERFALLEN DICH!"). Kein Anzahl-Suffix, keine
// Gelaendezeile im Original. Spielername/-level erscheinen im
// PlayerStatusPanel (siehe _bind_status_panel()), nicht nochmals hier.
TypedArray<String> CombatFieldController::_build_encounter_attack_lines(Ref<WorldEncounterData> encounter) {
    String label = encounter->is_special_encounter ? encounter->special_encounter_type : encounter->enemy_name;
    String attack_text = encounter->is_special_encounter ? "ÜBERFALLEN DICH!"_s : "GREIFT AN!"_s;
    return array_of<String>({label.to_upper(), attack_text});
}

// Angriffstasten sind bewusst nicht verdrahtet (Aufgabenstufe 3, siehe
// Klassendoku). Bewegung/Warten nur waehrend PLAYER_TURN und wenn kein
// Szenenwechsel laeuft.
void CombatFieldController::_unhandled_input(Ref<InputEvent> event) {
    // Z. 458 `GETU$:IFU$=""GOTO458`: waehrend die Pausenanzeige blinkt, haengt
    // das Original in seiner Zaehlschleife -- jede Taste beendet sie, und
    // sonst geschieht nichts.
    if (is_paused()) {
        _resume_from_pause(event);
        _consume_input();
        return;
    }
    if (_is_debug_toggle_input(event)) {
        _toggle_debug_overlay();
        _consume_input();
        return;
    }
    // Abweichung Nr. 288: waehrend ein Geschoss oder Zauber fliegt, liest das
    // Original nicht (Z. 110-121/281-283 ohne `GET`) und verwirft gepufferte
    // Tasten am Zugende (Z. 153 `POKE198,0`). Die Taste wird deshalb
    // verbraucht und NICHT gemerkt -- ein Puffer waere das Gegenteil dessen,
    // was Z. 153 tut. Steht bewusst hinter der Pausen- und der
    // Debugtaste: die Pause ist eine eigene Schleife (Z. 458), F3 gehoert
    // dem Werkzeug und nicht dem Spiel.
    //
    // Ausnahme (Nr. 427): zwischen dem Zauberklang und `-RICHTUNG?` (Z. 350)
    // raeumt niemand den Puffer, die Taste gilt danach.
    if (_attack_animation_running) {
        if (_awaiting_spell_direction || _awaiting_heal_amount) {
            _typed_answer->push(event);
        }
        _consume_input();
        return;
    }
    if (_awaiting_stunned_round) {
        _consume_input();
        return;
    }
    // Die Inventur hat ihre eigene Eingabeschleife (Z. 541-566
    // `POKE198,0:WAIT198,1` je Seite) und muss deshalb VOR jeder anderen
    // Kampftaste greifen -- auch vor der Betaeubungssperre, die im Original
    // erst beim naechsten Durchlauf von Z. 72 wieder zaehlt.
    if (_inventory_overview_menu != nullptr && _inventory_overview_menu->is_open) {
        _inventory_overview_menu->handle_input(event);
        _consume_input();
        return;
    }
    if (_is_debug_return_input(event)) {
        _perform_debug_return();
        _consume_input();
        return;
    }
    if (_is_transitioning) {
        return;
    }
    Ref<CombatState> combat = _get_active_combat();
    if (combat == nullptr || combat->phase != CombatState::Phase::PLAYER_TURN) {
        return;
    }
    // Wartezustaende ("-RICHTUNG?"/"-WELCHER?"-Zwischenschritte) haben immer
    // Vorrang vor frischen Befehlstasten (Angriff/Zauber) -- ein und
    // dieselbe physische Taste (z.B. ENTER/Z) kann je nach aktuellem
    // Zwischenschritt eine andere Bedeutung haben (Analyse Abschnitt 2/3:
    // das Original wartet in einer eigenen Eingabeschleife ausschliesslich
    // auf die dort erlaubten Tasten, bis eine davon passt oder ein Timeout
    // eintritt).
    //
    // Nr. 427: nur ein echter Tastendruck zaehlt. Das LOSLASSEN von `Z` galt
    // bis 2026-12-26 als ungueltige Zauberwahl -- mit einer richtigen
    // Tastatur kam im Kampf immer nur "KEINER" heraus.
    if (_awaiting_attack_direction || _awaiting_spell_direction || _awaiting_spell_selection || _awaiting_weapon_letter) {
        if (!_is_fresh_key_press(event)) {
            return;
        }
    }
    if (_awaiting_attack_direction || _awaiting_spell_direction) {
        Vector2i direction = _direction_from_input(event);
        if (direction == Vector2i::ZERO) {
            // Z. 109 `Z=666:GOTO103` -- jede andere Taste laesst den Zaehler
            // ueberlaufen: "KEINE", Zug vorbei (Nr. 431).
            _give_up_direction();
            _consume_input();
            return;
        }
        // Korrektur 2026-08-05 (Live-Pixelvergleich): "-RICHTUNG? " bleibt
        // gelb, die angehaengte Richtung selbst ist weiss (kein Farbargument
        // noetig -- append_movement_result() faerbt nur den neuen Teil,
        // siehe dortige Klassendoku).
        if (_ingame_screen != nullptr) {
            _ingame_screen->append_movement_result(_attack_direction_name(direction));
        }
        if (_awaiting_attack_direction) {
            _awaiting_attack_direction = false;
            _perform_player_action(_build_attack_action(combat, direction));
        } else {
            _complete_spell_direction(direction);
        }
        _consume_input();
        return;
    }
    if (_awaiting_spell_selection) {
        _awaiting_spell_selection = false;
        Int spell_id = _spell_id_from_input(event);
        if (spell_id > 0 && _ingame_screen != nullptr) {
            // Z. 295 `PRINTU$;` -- der gedrueckte Buchstabe haengt sich hinter
            // die stehende Eingabeaufforderung, genau wie beim Waffenmenue
            // (siehe _perform_weapon_change()). Die Aufforderung bleibt gelb,
            // der Buchstabe ist weiss.
            _ingame_screen->append_movement_result(chr(SPELL_LETTER_MIN + spell_id - 1));
        } else if (_ingame_screen != nullptr) {
            // Z. 294 `PRINT"{9E}KEINER{13}"` -- gelb hinter dem Fragezeichen,
            // nicht auf einer eigenen Zeile (wie Nr. 303 auf der Weltkarte).
            _ingame_screen->append_movement_result(SPELL_TIMEOUT_TEXT, IngameScreen::PROMPT_COLOR());
        }
        _perform_player_action(_build_cast_spell_action(combat, spell_id, Vector2i::ZERO), spell_id <= 0);
        _begin_heal_amount_input_if_pending(combat);
        if (combat->is_awaiting_spell_direction()) {
            _awaiting_spell_direction = true;
            if (_ingame_screen != nullptr) {
                _ingame_screen->show_input_prompt(SPELL_DIRECTION_PROMPT, IngameScreen::PROMPT_COLOR());
            }
        }
        _consume_input();
        return;
    }
    // Z. 241/243 -- nur "J" und "N" kommen heraus, jede andere Taste faellt
    // ueber Z. 243 in die Schleife zurueck (Nr. 202).
    if (_awaiting_shield_answer) {
        _handle_shield_prompt_input(event);
        _consume_input();
        return;
    }
    if (_awaiting_weapon_letter) {
        Int weapon_index = _weapon_index_from_input(event);
        if (weapon_index < 0) {
            // Z. 234: jede andere Taste meint die gefuehrte Waffe (Nr. 431).
            weapon_index = combat->character->equipped_weapon_id;
        }
        _awaiting_weapon_letter = false;
        _perform_weapon_change(weapon_index);
        _consume_input();
        return;
    }
    if (_awaiting_heal_amount) {
        _handle_heal_amount_input(event);
        _consume_input();
        return;
    }
    // Z. 72 `IFPEEK(49279)THENPRINT"DU BIST BETÄUBT.":GOTO153` steht VOR der
    // Eingabeschleife und sperrt deshalb JEDE Befehlstaste, nicht nur den
    // Angriff -- dieselbe Stelle wie Z. 1108 im Dungeonkampf (siehe
    // Dungeon3DController._handle_combat_input()). Steht bewusst HINTER den
    // Zwischenabfragen: die haben ihre eigenen Eingabeschleifen, und eine
    // Betaeubung kann waehrend einer solchen gar nicht eintreffen (sie stammt
    // immer aus dem Gegnerzug).
    //
    // Die Meldung selbst erzeugt CombatState.apply_player_action(); ohne diese
    // Sperre haette der Waffenwechsel den Zug erst nach dem tatsaechlichen
    // Wechsel verloren.
    //
    // **Zweite Verteidigungslinie seit Nr. 230 (2026-08-29).** Die eigentliche
    // Sperre sitzt jetzt am RUNDENKOPF (`resolve_stunned_turns()`), denn Z. 72
    // steht vor Z. 73/75 -- ein betaeubter Spieler kommt im Original gar nicht
    // bis zur Tastenabfrage. Dieser Zweig greift deshalb nur noch, falls eine
    // Betaeubung ausserhalb des Rundenkopfs gesetzt wird; er bleibt stehen,
    // weil er dann immer noch die richtige Antwort ist.
    if (combat->character != nullptr && combat->character->stunned) {
        _consume_turn_without_action(true);
        _consume_input();
        return;
    }
    // Z. 85 `IFU$="_"THENGOSUB457:GOTO153` -- dieselbe Pause wie auf der
    // Weltkarte, nur mit Ruecksprung in die Kampfschleife. Sie steht im
    // BEFEHLSteil von Z. 74-86, also erst hinter den Zwischenabfragen
    // ("-RICHTUNG?"/"-WELCHE?"), die ihre eigenen Eingabeschleifen haben.
    if (_is_pause_input(event)) {
        _begin_pause();
        _consume_input();
        return;
    }
    // Original-Muster (Live-VICE-Pixelvergleich 2026-08-05): jede ausgefuehrte
    // Befehlstaste erscheint zuerst mit vorangestelltem Dreieck auf der
    // bereits stehenden Cursor-Zeile ("▶ATTACKE"/"▶WAFFE BENUTZEN"/
    // "▶ZAUBERSPRUCH", siehe append_movement_result()-Klassendoku), danach
    // folgt bei mehrstufigen Befehlen eine neue, blinkende Eingabeaufforderung
    // (show_input_prompt()) OHNE Dreieck.
    if (_is_attack_input(event)) {
        if (_must_reload(combat)) {
            // Z. 101 steht VOR `ATTACKE`: die leere Fernwaffe meldet sich sofort
            // auf der Cursorzeile, ohne Richtungsfrage (Nr. 426).
            CombatAmmunitionService::force_reload(combat->player_actor);
            if (_ingame_screen != nullptr) {
                _ingame_screen->append_movement_result(EquipmentCatalog::get_weapon(combat->character->equipped_weapon_id)->item_name);
                _ingame_screen->append_new_lines(array_of<String>({"LADEN..."_s}));
            }
            _consume_turn_without_action();
            _consume_input();
            return;
        }
        _awaiting_attack_direction = true;
        if (_ingame_screen != nullptr) {
            _ingame_screen->append_movement_result("ATTACKE"_s);
            _ingame_screen->show_input_prompt(ATTACK_DIRECTION_PROMPT, IngameScreen::PROMPT_COLOR());
        }
        _consume_input();
        return;
    }
    if (_is_spell_menu_input(event)) {
        _awaiting_spell_selection = true;
        if (_ingame_screen != nullptr) {
            _ingame_screen->append_movement_result("ZAUBERSPRUCH"_s);
            _ingame_screen->show_input_prompt(SPELL_SELECTION_PROMPT, IngameScreen::PROMPT_COLOR());
        }
        _consume_input();
        return;
    }
    // Z. 84 `IFU$="I"THENGOSUB540:GOTO153`. Die Runde faellt erst beim
    // Schliessen der letzten Seite an (_on_inventory_overview_closed()) --
    // im Original haengt Z. 541-566 zwischen den Seiten in
    // `POKE198,0:WAIT198,1`, der Ruecksprung auf Z. 84 kommt erst danach.
    //
    // `INVENTUR` steht als Befehlszeile an der Cursorzeile des Textfensters
    // (`▶INVENTUR`, siehe _open_inventory_overview()); die rechte Spalte
    // zeigt nur den Seiteninhalt. Am Original gemessen 2026-12-23 (94.
    // Sitzung): `▶INVENTUR`, nach dem Schliessen direkt der Gegnerzug
    // (`DU PARIERST.`) und `▶`.
    if (_is_inventory_input(event)) {
        _open_inventory_overview();
        _consume_input();
        return;
    }
    if (_is_weapon_menu_input(event)) {
        _awaiting_weapon_letter = true;
        if (_ingame_screen != nullptr) {
            _ingame_screen->append_movement_result("WAFFE BENUTZEN"_s);
            _ingame_screen->show_input_prompt(WEAPON_LETTER_PROMPT, IngameScreen::PROMPT_COLOR());
        }
        _consume_input();
        return;
    }
    Vector2i direction = _direction_from_input(event);
    if (direction != Vector2i::ZERO) {
        if (_ingame_screen != nullptr) {
            _ingame_screen->append_movement_result(_direction_name(direction));
        }
        _perform_player_action(_build_move_action(combat, direction));
        _consume_input();
        return;
    }
    if (_is_wait_input(event)) {
        if (_ingame_screen != nullptr) {
            _ingame_screen->append_movement_result("WARTEN..."_s);
        }
        _perform_player_action(_build_wait_action(combat), true);
        _consume_input();
        return;
    }
    // Z. 86 `PRINT"WIE BITTE..?":GOTO153` -- die unbekannte Taste ist die
    // letzte Zeile der Befehlsliste und faellt wie alle anderen in den
    // Gegnerzug. Bis 2026-08-12 verpuffte sie hier wirkungslos; die
    // Gegenstelle im Dungeonkampf (Z. 1190) kannte den Zugverbrauch bereits.
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result("WIE BITTE..?"_s);
    }
    _consume_turn_without_action();
    _consume_input();
}

bool CombatFieldController::_is_fresh_key_press(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    return key_event != nullptr && key_event->pressed && !key_event->echo;
}

bool CombatFieldController::_must_reload(Ref<CombatState> combat) {
    if (combat->character == nullptr) {
        return false;
    }
    Ref<WeaponData> weapon = EquipmentCatalog::get_weapon(combat->character->equipped_weapon_id);
    return weapon != nullptr && weapon->is_ranged && !CombatAmmunitionService::can_fire(combat->player_actor, weapon);
}

// Z. 103 `IFZ>600THENPRINT"KEINE":GOTO153` -- Zeitablauf und falsche Taste.
void CombatFieldController::_give_up_direction() {
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(DIRECTION_TIMEOUT_TEXT);
    }
    if (_awaiting_spell_direction) {
        _complete_spell_direction(Vector2i::ZERO);
        return;
    }
    _awaiting_attack_direction = false;
    _consume_turn_without_action();
}

// Zweiter Teil eines Richtungszaubers (Z. 350-352 `GOTO103`): die Bahn und
// der Gegnerzug. `Vector2i.ZERO` ist `KEINE`.
void CombatFieldController::_complete_spell_direction(Vector2i direction) {
    _awaiting_spell_direction = false;
    Ref<CombatState> combat = _get_active_combat();
    if (combat == nullptr) {
        return;
    }
    [&] {
        const Ref<CombatAction> part1 = _build_cast_spell_action(combat, -1, direction);
        const Callable part3 =
            lambda(this, [=, this]() mutable -> Ref<CombatActionResult> { return combat->complete_directed_spell(direction, true); });
        return _perform_player_action(part1, false, part3);
    }();
}

Ref<CombatState> CombatFieldController::_get_active_combat() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || !game_state->has_active_combat()) {
        return nullptr;
    }
    return game_state->active_combat;
}

// Bewegung ausschliesslich ueber Pfeiltasten (Nutzerhinweis 2026-08-05: kein
// WASD-Fallback mehr) -- die Original-Steuertasten "@"/"/"/":"" /";" (Analyse
// docs/combat_turn_system_analysis.md) sind PETSCII-Cursorzeichen und
// entsprechen funktional den Cursortasten, nicht WASD. WASD-Buchstaben sind
// fuer die originalgetreuen Kommandotasten (A=Angriff, siehe
// ATTACK_KEYCODE) reserviert.
Vector2i CombatFieldController::_direction_from_input(Ref<InputEvent> event) {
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

bool CombatFieldController::_is_wait_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return key_event->physical_keycode == WAIT_KEYCODE;
}

bool CombatFieldController::_is_attack_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return KeyboardLayout::matches(key_event, ATTACK_KEYCODE);
}

bool CombatFieldController::_is_spell_menu_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return KeyboardLayout::matches(key_event, SPELL_MENU_KEYCODE);
}

bool CombatFieldController::_is_inventory_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return KeyboardLayout::matches(key_event, INVENTORY_KEYCODE);
}

// Schreibgeschuetzte Inventuranzeige im Taktikkampf (twna Z. 84 `GOSUB540`)
// -- dieselbe Klasse, dieselben elf Seiten und derselbe Lazy-Aufbau wie in
// WorldMapView. Der Taktikkampf laeuft im selben Treiber wie die Weltkarte
// und benutzt deshalb auch dieselbe Fassung des Unterprogramms.
void CombatFieldController::_open_inventory_overview() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr || _ingame_screen == nullptr) {
        return;
    }
    if (_inventory_overview_menu == nullptr) {
        _inventory_overview_menu = make<InventoryOverviewMenu>();
        _inventory_overview_menu->closed.connect(
            method(this, &CombatFieldController::_on_inventory_overview_closed, "_on_inventory_overview_closed"_s));
    }
    // Z. 540 `PRINT"INVENTUR{13}"` -- ein schmuckloses PRINT an der
    // Cursorposition, also eine Befehlszeile im TEXTFENSTER wie
    // "WAFFE BENUTZEN" (Z. 232). Sie bleibt waehrend der ganzen Anzeige
    // stehen; die rechte Spalte zeigt nur den Seiteninhalt.
    // Ergaenzt 2026-08-12 nach einem Live-Vergleich im Original.
    _ingame_screen->append_movement_result(InventoryOverviewService::TITLE);
    _inventory_overview_menu->open(
        _ingame_screen, game_state->character, game_state->game_flag_state, game_state->quest_item_state,
        InventoryOverviewService::VARIANT_WORLD());
}

// Der Ruecksprung aus GOSUB540 ist nicht offensichtlich: Z. 566 endet auf
// `GOTO475` (Statuskasten neu beschriften), Z. 475 auf `GOTO466` (Werte
// eintragen), und erst Z. 470 fuehrt das `RETURN` aus -- das landet auf dem
// `GOTO153` der Zeile 84, also im Gegnerzug. Die Inventur kostet damit eine
// volle Kampfrunde, genau wie im Dungeonkampf (Z. 1140 `GOTO2000`).
void CombatFieldController::_on_inventory_overview_closed() {
    _consume_turn_without_action();
    _update_debug_text();
}

// Buchstabe A-P -> Zauberplatz 1-16 (Aufgabenstufe 3, siehe
// docs/combat_magic_analysis.md Abschnitt 2, Z. 293
// "IFU$=>"A"ANDU$<="P"GOTO295": J=ASC(U$)-64"). Godots physische
// Tastencodes fuer A-Z entsprechen den ASCII-Grossbuchstabenwerten, daher
// direkte Bereichspruefung ohne Zeichenkettenumwandlung. Liefert -1
// (kein Original-Fehlerbeleg, siehe CombatState "KEINER") fuer jede
// andere Taste.
Int CombatFieldController::_spell_id_from_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return -1;
    }
    Int spell_keycode = KeyboardLayout::command_keycode(key_event);
    if (spell_keycode < SPELL_LETTER_MIN || spell_keycode > SPELL_LETTER_MAX) {
        return -1;
    }
    return spell_keycode - SPELL_LETTER_MIN + 1;
}

bool CombatFieldController::_is_weapon_menu_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return KeyboardLayout::matches(key_event, WEAPON_MENU_KEYCODE);
}

// Buchstabe A-S -> Waffenindex 0-18 (Original GOSUB232, Z. 234 "IFU$<"A"
// ORU$>"S"THENU$=CHR$(PEEK(49246)+65)"). Liefert -1 fuer jede andere Taste
// -- anders als das Original (das bei ungueltiger/keiner Eingabe nach 600
// Ticks automatisch die aktuell ausgeruestete Waffe waehlt) wartet dieser
// Port weiter auf eine gueltige Taste, identisch zum bereits etablierten
// Muster von _direction_from_input()/_spell_id_from_input() (kein Timeout-
// Modell in diesem synchronen Eingabe-Handler).
// Z. 241/242/243 -- siehe WorldMapView._handle_shield_prompt_input(), es ist
// dasselbe Unterprogramm. Der einzige Unterschied steht am Ende: Z. 82
// springt nach dem RETURN auf Z. 153, den Gegnerzug.
void CombatFieldController::_handle_shield_prompt_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    Int keycode = KeyboardLayout::command_keycode(key_event);
    if (keycode != KEY_J && keycode != KEY_N) {
        return;
    }
    bool accepted = keycode == KEY_J;
    _awaiting_shield_answer = false;
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr || _ingame_screen == nullptr) {
        return;
    }
    Ref<CharacterData> character = game_state->character;
    _ingame_screen->update_input_prompt(SHIELD_PROMPT, accepted ? "J"_s : "N"_s, IngameScreen::PROMPT_COLOR());
    if (accepted) {
        character->equipped_shield_id = EquipmentService::best_owned_shield_id(character);
        TypedArray<String> shield_lines = EquipmentChangeLines::shield_lines(character);
        // Nr. 306: keine Leerzeile vor den Schildzeilen -- `J{13}` und das
        // eine `SYS5681` aus Z. 242 sind ein einziger Umbruch (am Original
        // gemessen, `twnm` Z. 3074, zeilengleich).
        if (!shield_lines.is_empty()) {
            _ingame_screen->append_new_lines(shield_lines, IngameScreen::BLOCKED_MESSAGE_COLOR());
        }
        // Nr. 306: ohne Schild bleibt der eine Wechsel aus Z. 242 offen.
        for (Int _break = 0, break_end = EquipmentChangeLines::shield_answer_open_line_breaks(true, shield_lines); _break < break_end;
             ++_break) {
            _ingame_screen->push_blank_line();
        }
        game_state->character_updated.emit(character);
    }
    // Z. 82 `GOTO153` -- der Waffenwechsel kostet eine volle Runde.
    _consume_turn_without_action();
    _update_debug_text();
}

// Nur fuer Tests.
bool CombatFieldController::is_shield_prompt_open() {
    return _awaiting_shield_answer;
}

Int CombatFieldController::_weapon_index_from_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return -1;
    }
    Int weapon_keycode = KeyboardLayout::command_keycode(key_event);
    if (weapon_keycode < WEAPON_LETTER_MIN || weapon_keycode > WEAPON_LETTER_MAX) {
        return -1;
    }
    return weapon_keycode - WEAPON_LETTER_MIN;
}

// Waffenwechsel im Kampf (Original GOSUB232, DDD-Quellcode.bas Z. 232-238,
// identische Subroutine wie auf der Weltkarte -- siehe
// docs/equipment_system_analysis.md Abschnitt 1). Nutzt EquipmentService
// unveraendert (Besitz-/Geschicklichkeitspruefung, automatische Schild-
// Zuordnung sind dort bereits originalgetreu implementiert, siehe
// EquipmentService-Klassendoku) -- dieselbe Logik wie das Weltkarten-
// Inventarmenue, nur mit dem originalgetreuen textbasierten Ablauf statt
// eines interaktiven Menues (Live-VICE-Pixelvergleich 2026-08-05: Original
// kennt an dieser Stelle kein Menue, nur Buchstabeneingabe).
//
// Nur die ZAUBERSCHWINGE (Waffenindex 18) fragt "-SCHILD? (J/N)" (Z. 240-243,
// Abweichung Nr. 202); allen anderen teilt Z. 244/245 den Schild selbst zu.
//
// KORRIGIERT 2026-08-12: hier stand, der Waffenwechsel verbrauche keinen
// Kampfzug, weil Z. 82 "direkt zum Eingabe-Wartepunkt" zurueckkehre. Der
// Eingabe-Wartepunkt ist Z. 74, nicht Z. 153 -- und Z. 153 ist der Gegnerzug
// (`LD=LD+1:POKE198,0:IFPEEK(49283)GOTO71`). Der Waffenwechsel kostet eine
// volle Runde, wie jede andere Taste dieser Schleife auch. Belege in
// docs/combat_turn_head_analysis.md Abschnitt 4.
void CombatFieldController::_perform_weapon_change(Int weapon_index) {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr || _ingame_screen == nullptr) {
        return;
    }
    Ref<CharacterData> character = game_state->character;
    // Korrektur 2026-08-05 (Live-Pixelvergleich): "-WELCHE? (A-S) " bleibt
    // gelb, der angehaengte Buchstabe selbst ist weiss (kein Farbargument
    // noetig, siehe append_movement_result()-Klassendoku).
    _ingame_screen->append_movement_result(chr(WEAPON_LETTER_MIN + weapon_index));
    // Nr. 202: bei Waffenindex 18 fragt Z. 240 nach dem Schild. Bis zur
    // Antwort bleibt er weg -- Z. 238 hat ihn schon auf 0 gesetzt.
    bool asks_for_shield = EquipmentService::weapon_asks_for_shield(weapon_index);
    Ref<EquipmentResult> result = EquipmentService::equip_weapon(character, weapon_index, !asks_for_shield);
    // Die Zeilen stehen in EquipmentChangeLines -- eine Umsetzung fuer
    // Kampf, Dungeon und Weltkarte (siehe deren Klassendoku).
    TypedArray<String> lines = EquipmentChangeLines::weapon_lines(character, weapon_index, result, !asks_for_shield);
    _ingame_screen->append_new_lines(lines, IngameScreen::BLOCKED_MESSAGE_COLOR());
    // Nr. 306: der offene Zeilenwechsel des Unterprogramms bleibt auch im
    // KAMPF als Leerzeile stehen -- am 2026-09-18 im Dungeonkampf gemessen
    // (`twnm` Z. 1136 `GOSUB3000:GOTO2000`): `BEREIT.` / Leerzeile / Cursor,
    // und mit handelndem Gegner `BEREIT.` / Leerzeile / `ORK` / `HAT DICH`
    // / `SCHWACH` / `GETROFFEN!`. Der Gegnerzug bringt sein eigenes
    // `SYS5681` mit und rueckt darunter. `twna` Z. 82 -> 153 -> 71 ist
    // gleich gebaut (Z. 71 `KP=1:GOSUB275:SYS5681`, Z. 73 der Cursor).
    if (!asks_for_shield) {
        for (Int _break = 0, break_end = EquipmentChangeLines::open_line_breaks(lines, result); _break < break_end; ++_break) {
            _ingame_screen->push_blank_line();
        }
    }
    if (result->success) {
        game_state->character_updated.emit(character);
    }
    if (result->success && asks_for_shield) {
        // Der Zug wird AUFGESCHOBEN: Z. 82 (`GOSUB232:GOTO153`) kommt erst,
        // wenn das Unterprogramm mit RETURN endet.
        _awaiting_shield_answer = true;
        _ingame_screen->show_input_prompt(SHIELD_PROMPT, IngameScreen::PROMPT_COLOR());
        _update_debug_text();
        return;
    }
    // Z. 82 `IFU$="W"THENGOSUB232:GOTO153` -- GOSUB232 endet auf RETURN, der
    // Ruecksprung landet auf dem GOTO153 derselben Zeile, und Z. 153 ist der
    // Gegnerzug. Der Waffenwechsel kostet also eine volle Runde. Die
    // Ruhezeile setzt _perform_player_action() danach selbst.
    _consume_turn_without_action();
    _update_debug_text();
}

// Wahl zwischen Nah- und Fernkampf ist datengetrieben ueber die
// ausgeruestete Waffe -- keine eigene Fernkampftaste (docs/combat_ranged_analysis.md
// Abschnitt 3: "A" (Angriff) + Richtung entscheidet identisch fuer beide,
// die Waffe selbst bestimmt den Codepfad).
Ref<CombatAction> CombatFieldController::_build_attack_action(Ref<CombatState> combat, Vector2i direction) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = _attack_action_type(combat);
    action->direction = direction;
    action->source_position = combat->player_actor->position;
    action->target_position = combat->player_actor->position + direction;
    return action;
}

Int CombatFieldController::_attack_action_type(Ref<CombatState> combat) {
    if (combat->character == nullptr) {
        return CombatAction::Type::MELEE_ATTACK;
    }
    Ref<WeaponData> weapon = EquipmentCatalog::get_weapon(combat->character->equipped_weapon_id);
    if (weapon != nullptr && weapon->is_ranged) {
        return CombatAction::Type::RANGED_ATTACK;
    }
    return CombatAction::Type::MELEE_ATTACK;
}

Ref<CombatAction> CombatFieldController::_build_move_action(Ref<CombatState> combat, Vector2i direction) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::MOVE;
    action->direction = direction;
    action->source_position = combat->player_actor->position;
    action->target_position = combat->player_actor->position + direction;
    return action;
}

// WUNDERHEILUNG haelt den Zug an, bis die Menge feststeht (Z. 314-318).
// Der Gegnerzug hat zu diesem Zeitpunkt NICHT stattgefunden -- im Original
// laeuft die Abfrage innerhalb von `GOSUB291`, und erst der Ruecksprung nach
// Z. 351 zieht den Gegner.
void CombatFieldController::_begin_heal_amount_input_if_pending(Ref<CombatState> combat) {
    if (combat == nullptr || !combat->is_awaiting_variable_amount()) {
        return;
    }
    _awaiting_heal_amount = true;
    _heal_amount_buffer = ""_s;
    if (_ingame_screen != nullptr) {
        // Ohne `update_input_prompt()`: das beendete die Pause aus Nr. 558.
        _ingame_screen->show_input_prompt(HEAL_AMOUNT_PROMPT + _format_heal_amount(""_s), IngameScreen::PROMPT_COLOR());
        _ingame_screen->mark_last_line_as_digit_field(HEAL_AMOUNT_PROMPT.length(), HEAL_AMOUNT_DIGITS);
    }
}

// Z. 315 `PRINT"{1F}000{9D}{9D}{9D}"` -- die drei Nullen stehen schon da und
// werden ueberschrieben.
String CombatFieldController::_format_heal_amount(String buffer) {
    return buffer + "0"_s.repeat(maxi(HEAL_AMOUNT_DIGITS - buffer.length(), 0));
}

// Z. 316-318: nur Ziffern zaehlen, alles andere wird verworfen.
//
// Die Ruecktaste aus Z. 316 (`CHR$(20)`) loescht NICHT ein Zeichen, sondern
// die ganze Eingabe: `IFU$=CHR$(20)THENPRINTLEFT$("{9D}{9D}",I);:GOTO315`
// springt zurueck auf Z. 315 `PRINT"{1F}000{9D}{9D}{9D}";:J=0:FORI=0TO2` --
// das setzt die Summe `J` auf null UND startet die Ziffernschleife neu bei
// `I=0`. Der `LEFT$`-Ausdruck davor schiebt nur den Cursor an den Anfang des
// Feldes zurueck. Bis 2026-08-16 hat dieser Port stattdessen das letzte
// Zeichen entfernt.
void CombatFieldController::_handle_heal_amount_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    if (key_event->physical_keycode == KEY_BACKSPACE) {
        if (_heal_amount_buffer.length() > 0) {
            _heal_amount_buffer = ""_s;
            _redraw_heal_amount();
        }
        return;
    }
    if (key_event->physical_keycode < KEY_0 || key_event->physical_keycode > KEY_9) {
        return;
    }
    _heal_amount_buffer += String::chr(key_event->physical_keycode);
    _redraw_heal_amount();
    if (_heal_amount_buffer.length() < HEAL_AMOUNT_DIGITS) {
        return;
    }
    Int amount = to_int(_heal_amount_buffer);
    _awaiting_heal_amount = false;
    _heal_amount_buffer = ""_s;
    _complete_heal(amount);
}

// Z. 315 druckt die Nullen in BLAU (`{1F}`) und Z. 318 die getippte Ziffer
// in WEISS (`{05}`) darueber -- die Zeile hat waehrend der Eingabe drei
// Farben (Abweichung Nr. 253). Bis 2026-09-04 war sie zweifarbig: die
// Schablone stand da, aber in derselben Farbe wie die Ziffern.
void CombatFieldController::_redraw_heal_amount() {
    if (_ingame_screen == nullptr) {
        return;
    }
    _ingame_screen->update_input_prompt(
        HEAL_AMOUNT_PROMPT, _format_heal_amount(_heal_amount_buffer), IngameScreen::PROMPT_COLOR(),
        maxi(HEAL_AMOUNT_DIGITS - _heal_amount_buffer.length(), 0));
}

// Der zweite Halbzug: heilen, dann den Gegnerzug nachholen. Ablauf wie in
// _perform_player_action(), nur ohne SPIELERbahn -- ein Heilzauber hat
// keine.
//
// **Die Bahnen der GEGNER hat er sehr wohl** (Abweichung Nr. 288, dritter
// Punkt): Z. 320 endet auf `GOTO466`, der Gegnerzug laeuft danach ganz
// normal, und seine Marker (Z. 169-187) gehoeren dazu. Bis zum 2026-09-09
// spielte der Port sie hier gar nicht -- wer wunderheilte, sah den
// Gegenangriff nur als Text.
void CombatFieldController::_complete_heal(Int amount) {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || !game_state->has_active_combat()) {
        return;
    }
    Ref<CombatState> combat = game_state->active_combat;
    Ref<CombatActionResult> result = combat->complete_variable_heal(amount);
    game_state->character_updated.emit(game_state->character);
    _draw_combat_field();
    Ref<SwampGasResult> next_turn_gas = _roll_turn_start_swamp_gas();
    TypedArray<String> gas_events = _swamp_gas_sound_events(next_turn_gas);
    _hold_turn_for([&] {
        const double part1 = _cast_sound_seconds(result);
        const double part2 = _enemy_turn_seconds(combat, gas_events);
        return part1 + part2;
    }());
    // Rein dekorativ, nie awaited -- dasselbe Muster wie in
    // _perform_player_action().
    _play_enemy_only_animations(combat);
    double cast_seconds = _cast_sound_seconds(result);
    _play_turn_sound_events(result, combat, gas_events, 0.0, cast_seconds + _enemy_impact_seconds(combat));
    _show_action_messages(result, combat->last_enemy_turn_messages);
    _show_turn_start_swamp_gas(next_turn_gas, _enemy_impact_seconds(combat) + _sound_seconds(combat->last_enemy_turn_sound_events));
    if (_ingame_screen != nullptr && !combat->combat_finished && !_is_stunned(combat)) {
        _pause_reveal_until(_remaining_turn_seconds());
        _ingame_screen->show_idle_cursor();
    }
    _update_debug_text();
    if (combat->combat_finished) {
        if (combat->defeat) {
            return;
        }
        _handle_combat_completion(combat);
        return;
    }
    _run_stunned_turns();
}

Ref<CombatAction> CombatFieldController::_build_cast_spell_action(Ref<CombatState> combat, Int spell_id, Vector2i direction) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::CAST_SPELL;
    action->spell_id = spell_id;
    action->direction = direction;
    action->source_position = combat->player_actor->position;
    action->target_position = combat->player_actor->position + direction;
    return action;
}

Ref<CombatAction> CombatFieldController::_build_wait_action(Ref<CombatState> combat) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::WAIT;
    action->source_position = combat->player_actor->position;
    return action;
}

// Der Rundenkopf laesst betaeubte Runden von selbst ablaufen (twna Z. 72,
// Dungeonkampf `twnm`/`twnp` Z. 1108).
//
//     71 KP=1:GOSUB275:...
//     72 IFPEEK(49279)THENPRINT"DU BIST BETÄUBT.":GOTO153
//     73 PRINT"...";:Z=0:...        <- Eingabezeile
//     75 GETU$:IFU$=""GOTO74        <- Tastenabfrage
//
// Z. 72 steht **vor** Z. 73 und Z. 75: ein betaeubter Spieler erreicht die
// Tastenabfrage gar nicht. Die Runde laeuft weiter zu Z. 153, der Gegner
// zieht, der naechste Rundenkopf beginnt -- so lange, bis der Zaehler leer
// ist. Der Zaehler selbst wird dabei im Rundenkopf heruntergezaehlt
// (`GOSUB275` -> Z. 279), also VOR der Pruefung in Z. 72; eine Betaeubung
// von N Runden kostet deshalb genau N Runden.
//
// Bis Nr. 230 lag beides am Tastendruck: die Sperre in `_unhandled_input()`,
// der Zaehler in `CombatState.apply_player_action()`. Die Runden vergingen
// dadurch erst, wenn der Spieler etwas drueckte. Begruendet war das mit
// "der Port hat keine Zaehlschleife" -- die hat er laengst, und sie ersetzt
// den Sprung auch nicht (rund 12,5 s gegen sofort).
//
// Rueckgabe: die Zahl der verbrauchten Runden (0, wenn nicht betaeubt).
// Suite: `combat_stun_skips_the_turn`.
Int CombatFieldController::resolve_stunned_turns() {
    if (_resolving_stunned_turns) {
        return 0;
    }
    _resolving_stunned_turns = true;
    Int rounds = 0;
    while (rounds < MAX_STUNNED_ROUNDS) {
        Ref<CombatState> combat = _get_active_combat();
        if (combat == nullptr || combat->combat_finished) {
            break;
        }
        if (combat->phase != CombatState::Phase::PLAYER_TURN) {
            break;
        }
        if (combat->character == nullptr || !combat->character->stunned) {
            break;
        }
        if (combat->player_actor == nullptr) {
            break;
        }
        rounds += 1;
        _perform_player_action(_build_pass_action(combat), false);
    }
    _resolving_stunned_turns = false;
    return rounds;
}

// Der Weg am Zugende: dieselben Runden wie resolve_stunned_turns(), aber jede
// erst, wenn die vorige ausgeklungen ist.
Task<void> CombatFieldController::_run_stunned_turns() {
    if (_resolving_stunned_turns || _awaiting_stunned_round) {
        co_return;
    }
    if (!stunned_rounds_wait) {
        resolve_stunned_turns();
        co_return;
    }
    for (Int _round = 0; _round < MAX_STUNNED_ROUNDS; ++_round) {
        if (!_has_stunned_round()) {
            co_return;
        }
        _awaiting_stunned_round = true;
        co_await _wait_for_turn_end();
        if (!is_instance_valid(Ref<CombatFieldController>(this)) || !is_inside_tree()) {
            co_return;
        }
        _awaiting_stunned_round = false;
        if (!_has_stunned_round()) {
            co_return;
        }
        _resolving_stunned_turns = true;
        _perform_player_action(_build_pass_action(_get_active_combat()), false);
        _resolving_stunned_turns = false;
    }
}

bool CombatFieldController::_has_stunned_round() {
    Ref<CombatState> combat = _get_active_combat();
    return combat != nullptr && !combat->combat_finished && combat->phase == CombatState::Phase::PLAYER_TURN
           && combat->player_actor != nullptr && _is_stunned(combat);
}

bool CombatFieldController::_is_stunned(Ref<CombatState> combat) {
    return combat->character != nullptr && combat->character->stunned;
}

Ref<CombatAction> CombatFieldController::_build_pass_action(Ref<CombatState> combat) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::PASS;
    action->source_position = combat->player_actor->position;
    return action;
}

// Der Zugverbrauch von `W`/`_`/unbekannter Taste (Z. 82/85/86 enden alle auf
// `GOTO153`). Eigene Methode statt eines dritten `_perform_player_action()`-
// Aufrufmusters, weil der Aufrufer seine Meldungen bereits selbst geschrieben
// hat und `result.messages` deshalb leer bleiben muss.
// `show_result_messages` ist nur fuer die Betaeubungssperre true: dort
// erzeugt CombatState selbst die Zeile "DU BIST BETÄUBT." (Z. 72), waehrend
// Waffenwechsel, Pause und unbekannte Taste ihre Ausgabe schon hinter sich
// haben und ein leeres `result.messages` liefern.
void CombatFieldController::_consume_turn_without_action(bool show_result_messages) {
    Ref<CombatState> combat = _get_active_combat();
    if (combat == nullptr || combat->phase != CombatState::Phase::PLAYER_TURN) {
        return;
    }
    _perform_player_action(_build_pass_action(combat), !show_result_messages);
}

// `skip_result_messages`: true NUR fuer WARTEN -- die Aktion selbst wurde
// bereits ueber die Befehlszeile "▶WARTEN..." angezeigt (siehe Aufrufer in
// _unhandled_input()), CombatState._apply_wait_action() liefert aber
// zusaetzlich "WARTEN..." als result.messages[0] (fuer Tests/andere
// Aufrufer weiterhin belegt, siehe test_combat_movement.gd) -- ohne dieses
// Flag wuerde die Meldung doppelt erscheinen. Gegnerzug-Meldungen
// (last_enemy_turn_messages) werden davon NICHT unterdrueckt.
//
// `resolver`: der zweite Teil eines angehaltenen Zauberzugs (Nr. 427) laeuft
// durch denselben Ablauf, loest den Zug aber anders auf.
void CombatFieldController::_perform_player_action(Ref<CombatAction> action, bool skip_result_messages, Callable resolver) {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || !game_state->has_active_combat()) {
        return;
    }
    Ref<CombatState> combat = game_state->active_combat;
    TypedArray<Ref<CombatActorState>> standing = _visible_enemies(combat);
    // Abweichung Nr. 288, zweiter Teil: **erst der Spielerhalbzug.** Der
    // Gegnerzug wartet, bis die Bahn geflogen ist -- so wie im Original
    // Z. 110-121 vor Z. 155-217 stehen.
    Ref<CombatActionResult> result =
        resolver.is_valid() ? resolver.call().to<CombatActionResult>() : combat->apply_player_action(action, true);
    // Vitalitaet/Erfahrung/Stufe koennen sich durch Spieler- und Gegnerzug
    // veraendert haben (Aufgabenstufe 2, siehe
    // docs/progression_system_analysis.md Abschnitt 5) -- Statuspanel ist
    // bereits signalbasiert an character_updated gebunden (_bind_status_panel()),
    // kein Polling.
    game_state->character_updated.emit(game_state->character);
    // Das Bild NACH dem Spielerhalbzug: der Spieler steht auf seinem neuen
    // Feld, die Gegner noch auf ihren alten.
    _draw_combat_field();
    if (combat->escaped) {
        _leave_field_to(standing);
    }
    if (_player_animation_seconds(action, result) > 0.0) {
        _keep_falling_enemies(standing, combat);
    }
    // Der Gegnerzug laeuft sofort -- der ZUSTAND ist damit wie bisher
    // synchron fertig, und jeder Aufrufer bekommt Meldungen, Klaenge und
    // Kampfende unveraendert. Zurueckgehalten wird nur das BILD: die neuen
    // Gegnerfelder zeichnet `_play_turn_animations()` erst hinter der Bahn.
    combat->run_enemy_turn();
    game_state->character_updated.emit(game_state->character);
    // Zugbeginn des naechsten Zuges (Z. 217 "NEXT:GOTO71" bzw. Z. 153/154):
    // der Wurf gehoert noch VOR die naechste Eingabe, seine Meldungen aber
    // HINTER die Ergebnismeldungen dieses Zuges. Deshalb hier gewuerfelt und
    // erst unten angezeigt. begin_player_turn() liefert bei beendetem Kampf
    // ein leeres Ergebnis -- keine Sonderbehandlung noetig.
    Ref<SwampGasResult> next_turn_gas = _roll_turn_start_swamp_gas();
    // Der KLANG haengt am Augenblick des Trefferzeichens (Z. 133 fuer den
    // Spieler, Z. 187 fuer den Gegner), der Gegnerzug zaehlt ab dem Ende der
    // Spielerbahn. Die MELDUNG wartet seit Nr. 386 nicht mehr darauf: sie
    // wird sofort und am Stueck geschrieben, Bahn und Klang laufen daneben.
    double player_moment = _player_sound_delay_seconds(action, result);
    double enemy_moment = _player_animation_seconds(action, result) + _enemy_impact_seconds(combat);
    TypedArray<String> gas_events = _swamp_gas_sound_events(next_turn_gas);
    _hold_turn_for(_turn_seconds(action, result, combat, gas_events));
    if (combat->escaped) {
        // Nr. 534: Z. 150 spielt den Fluchtklang, bevor es mit `GOTO3` zur
        // Karte geht.
        _hold_turn_for(_sound_seconds(array_of<String>({result->sound_event_id})));
    }
    // Rein dekorativ, nie awaited -- siehe _play_turn_animations().
    _play_turn_animations(action, result, combat);
    _play_turn_sound_events(result, combat, gas_events, player_moment, enemy_moment);
    // Flucht (Nutzerhinweis, Live-VICE-Referenzscreenshot): eigene Anzeige
    // statt der generischen _show_action_messages() -- die Fluchtrichtung
    // selbst wurde bereits vom Aufrufer (Bewegungstaste in _unhandled_input())
    // als Befehlszeile "▶NORDEN" angezeigt, siehe IngameScreen.show_flee_sequence().
    if (combat->escaped) {
        _show_escape_messages(result);
    } else {
        _show_action_messages(result, combat->last_enemy_turn_messages, skip_result_messages);
        _show_turn_start_swamp_gas(next_turn_gas, enemy_moment + _sound_seconds(combat->last_enemy_turn_sound_events));
        // Haengt der Zug noch an der Mengenabfrage, kommt KEINE Ruhezeile
        // dazwischen: Z. 4202 setzt `-WIEVIEL?` unmittelbar hinter
        // `GOSUB4110` ("ES GELINGT!"), der Eingabe-Cursor gehoert erst hinter
        // den fertigen Zug.
        //
        // Und er gehoert NUR hinter einen Zug, auf den noch einer folgt
        // (Abweichung Nr. 261, Live-Vergleich 2026-09-05): der Cursor ist im
        // Original der Zugkopf Z. 73 `PRINT"{05}@{C7}{9D}";`, und der wird
        // nach dem Todesstoss des LETZTEN Gegners nie erreicht -- Z. 153
        // faellt ueber Z. 156 (`FORI=0TOMZ:IFM(I)<99GOTO158`) direkt nach
        // Z. 157 in die Siegzeile. Beide Auflagen sind hier zeichengleich
        // (`.d81` und `g64_disk1`). Zwischen "<n> PUNKTE." und
        // "----- SIEG -----" steht im Original genau EINE Leerzeile.
        //
        // Und nicht vor einer betaeubten Runde (Nr. 387): Z. 72 `DU BIST
        // BETÄUBT.` springt nach Z. 153, der Cursor aus Z. 73 kommt erst
        // wieder, wenn der Spieler an der Reihe ist.
        if (_ingame_screen != nullptr && !result->awaiting_variable_amount && !result->awaiting_spell_direction && !combat->combat_finished
            && !_is_stunned(combat)) {
            // Der Cursor ist der Kopf des NAECHSTEN Zuges (Z. 73): er wartet
            // auf alle Bahnen und Klaenge (Nr. 386) -- solange nimmt der
            // Kampf auch keine Taste an.
            _pause_reveal_until(_remaining_turn_seconds());
            _ingame_screen->show_idle_cursor();
        }
    }
    _update_debug_text();
    if (combat->combat_finished) {
        // Tod (docs/death_architecture.md, Architekturregel "kein normaler
        // Kampfabschluss" nach Tod): DeathFlowController hat bereits auf
        // GameStateData.death_triggered reagiert (ausgeloest synchron
        // innerhalb von apply_player_action(), siehe CombatState._resolve_
        // enemy_attack()) und die Szene wird gerade abgebaut -- keine
        // NIEDERLAGE-Meldung, keine Abschluss-Bestaetigungseingabe, kein
        // CombatCompletionService-Aufruf mehr.
        if (combat->defeat) {
            return;
        }
        _handle_combat_completion(combat);
        return;
    }
    // Z. 217 "NEXT:GOTO71" bzw. Z. 153/154 -- der naechste Rundenkopf.
    // Steht der Spieler dort unter Betaeubung, laeuft die Runde von selbst
    // weiter (Z. 72 vor Z. 73/75), ohne auf eine Taste zu warten.
    // Wiedereintritt ist verhindert: der Aufruf aus der Schleife heraus
    // kehrt sofort zurueck. Siehe resolve_stunned_turns() (Nr. 230).
    _run_stunned_turns();
}

// Pusht Ergebnismeldungen IMMER als neue Zeilen (append_new_lines()), nie
// als Ersatz der aktuellen Zeile -- die Befehlszeile ("▶ATTACKE"/"▶NORDEN"/
// "-RICHTUNG? OST"/...) wurde bereits vom Aufrufer geschrieben und darf
// nicht ueberschrieben werden (Live-VICE-Pixelvergleich 2026-08-05: beide
// bleiben gleichzeitig sichtbar). `result.messages` und `enemy_turn_messages`
// werden getrennt gepusht, weil sie im Original zwei getrennte Meldungsbloecke
// mit EIGENEN Farbbytes sind (Z. 124 hellrot gegen Z. 189 hellgruen, siehe
// _append_with_color_spans()).
// Beide Bloecke stehen SOFORT da (Nr. 386): das Geschoss fliegt, waehrend
// der Text geschrieben wird, und auch der Klang laeuft daneben. Von Nr. 288
// bis Nr. 352 wartete der Text auf das Trefferzeichen.
void CombatFieldController::_show_action_messages(
    Ref<CombatActionResult> result, TypedArray<String> enemy_turn_messages, bool skip_result_messages) {
    if (_ingame_screen == nullptr) {
        return;
    }
    if (!skip_result_messages && !result->messages.is_empty()) {
        _append_with_color_spans(result->messages, result->messages_color_spans);
    }
    if (!enemy_turn_messages.is_empty()) {
        Ref<CombatState> combat = _get_active_combat();
        _append_with_color_spans(
            enemy_turn_messages, combat != nullptr ? Array(combat->last_enemy_turn_message_color_spans) : Array(Array()));
    }
}

// Haelt den Textaufbau bis `moment_seconds` an (ab jetzt gerechnet). Was
// schon aussteht, zaehlt mit: der Text davor verschiebt den naechsten
// Block nicht, und nichts summiert sich auf.
void CombatFieldController::_pause_reveal_until(double moment_seconds) {
    if (_ingame_screen == nullptr) {
        return;
    }
    _ingame_screen->queue_reveal_pause(moment_seconds - _ingame_screen->get_pending_reveal_seconds());
}

// Abweichung Nr. 286: schreibt einen Meldungsblock mit den Farben, die im
// ORIGINAL davorstehen. `spans` sind Paare `{from, color_index}` -- ab dieser
// Zeile gilt dieser C64-Farbindex, bis zur naechsten Spanne. Zeilen vor der
// ersten Spanne bleiben bei der Vorgabefarbe.
//
// Das ersetzt `_result_message_color()`, das die Farbe aus dem TEXT erriet
// ("enthaelt GETOETET! oder HAT PARIERT.?"). Diese Erkennung war die
// Verallgemeinerung EINER Live-Messung (2026-08-05, Raeuber-Begegnung), und
// in beiden damals beobachteten Faellen starb oder parierte der Gegner.
// Ueberlebte er, kam der Block WEISS heraus -- obwohl `{96}` aus Z. 124 noch
// galt. Am 2026-09-08 im Farbspeicher `$D800` nachgemessen:
//
//   HELLROT    SEESCHLANGE / VERFEHLT!        (Gegner ueberlebt, Z. 124/126)
//   hellgruen  SEESCHLANGE HAT / DICH ...     (Gegnerzug, Z. 189)
//
// `append_new_lines()` laesst dabei die Zeilen mit eigenem Eintrag in
// `_LINE_COLOR_OVERRIDES` weiterhin ihre Sonderfarbe behalten -- die
// Spannenfarbe ist nur die VORGABE fuer den Rest.
void CombatFieldController::_append_with_color_spans(TypedArray<String> lines, Array spans) {
    if (_ingame_screen == nullptr || lines.is_empty()) {
        return;
    }
    if (spans.is_empty()) {
        _ingame_screen->append_new_lines(lines);
        return;
    }
    Int cursor = 0;
    for (Int index = 0, index_end = spans.size(); index < index_end; ++index) {
        Dictionary span = spans[index].to<Dictionary>();
        Int start = clampi(to_int(span.get("from"_s, 0)), 0, lines.size());
        Int stop = lines.size();
        if (index + 1 < spans.size()) {
            stop = clampi(to_int(spans[index + 1].to<Dictionary>().get("from"_s, stop)), start, lines.size());
        }
        if (start > cursor) {
            _ingame_screen->append_new_lines(lines.slice(cursor, start));
        }
        if (stop > start) {
            _ingame_screen->append_new_lines(lines.slice(start, stop), C64Palette::COLORS()[to_int(span.get("color_index"_s, 1))]);
        }
        cursor = maxi(cursor, stop);
    }
    if (cursor < lines.size()) {
        _ingame_screen->append_new_lines(lines.slice(cursor));
    }
}

// Fluchtrichtung ("▶NORDEN") wurde bereits vom Aufrufer (Bewegungstaste in
// _unhandled_input()) geschrieben, bevor sich die Bewegung als Flucht
// herausstellte -- hier nur noch die Fluchtsequenz selbst.
void CombatFieldController::_show_escape_messages(Ref<CombatActionResult> result) {
    if (_ingame_screen == nullptr) {
        return;
    }
    _ingame_screen->show_flee_sequence(result->messages);
    // Abschliessende frische Cursor-Zeile (Nutzerhinweis: "danach kommt
    // wieder der normale cursor unten mit dreieck davor").
    _ingame_screen->show_idle_cursor();
}

// Dupliziert world_map_view.gd::_direction_name() bewusst lokal (kein
// gemeinsames Utility fuer eine 4-Zeilen-Zuordnung) -- siehe dortige
// Klassendoku fuer dieselbe Original-Richtungsbezeichnung.
String CombatFieldController::_direction_name(Vector2i direction) {
    if (direction == Vector2i::UP) {
        return "NORDEN"_s;
    }
    if (direction == Vector2i::DOWN) {
        return "SÜDEN"_s;
    }
    if (direction == Vector2i::LEFT) {
        return "WESTEN"_s;
    }
    if (direction == Vector2i::RIGHT) {
        return "OSTEN"_s;
    }
    return ""_s;
}

// Eigene, ABGEKUERZTE Richtungsbezeichnung fuer die Angriffs-/Zauber-
// Richtungswahl -- bewusst NICHT dieselbe wie _direction_name() (Original
// unterscheidet hier klar: die Angriffsrichtungs-Eingabeschleife druckt
// "NORD"/"S]D"/"WEST"/"OST", DDD-Quellcode.bas Z. 107-110, waehrend Flucht/
// normale Bewegung an anderer Stelle die vollen Woerter "NORDEN"/"SÜDEN"/
// "WESTEN"/"OSTEN" verwenden -- Live-VICE-Pixelvergleich 2026-08-05
// bestaetigt "-RICHTUNG? OST" mit der kurzen Form).
String CombatFieldController::_attack_direction_name(Vector2i direction) {
    if (direction == Vector2i::UP) {
        return "NORD"_s;
    }
    if (direction == Vector2i::DOWN) {
        return "SÜD"_s;
    }
    if (direction == Vector2i::LEFT) {
        return "WEST"_s;
    }
    if (direction == Vector2i::RIGHT) {
        return "OST"_s;
    }
    return ""_s;
}

// Angriffs-/Trefferanimation (Nutzerbeobachtung: "beim Schlag erscheint kurz
// der Punkt-Tile, bei Treffer danach kurz ein roter Doppelkreis", siehe
// docs/combat_tile_identity_analysis.md Abschnitt 4). Original-Mechanismus
// (DDD-Quellcode.bas Z. 111/117: Marker wird VOR dem Trefferwurf am Zielfeld
// angezeigt, Z. 133: bei Treffer auf Tile 23/Farbe 10 umgeschaltet) gilt fuer
// BEIDE Angriffsrichtungen -- Spieler->Gegner (Z. 111/133, `result` hier)
// UND Gegner->Spieler (Z. 169/187, identisch, siehe
// CombatState.last_enemy_attack_animations-Klassendoku). Spielt beide
// Sequenzen NACHEINANDER ab (nie gleichzeitig auf demselben Zielfeld --
// mehrere Gegner koennten sonst dieselbe Effektschicht-Kachel gegenseitig zu
// frueh loeschen).
//
// Bewusst rein dekorativ: beeinflusst nie Kampfzustand/-meldungen/-timing
// (bereits synchron abgeschlossen, siehe _perform_player_action()), daher
// niemals vom Aufrufer awaited -- identisches Muster zu
// dragon_lair_scene_view.gd::play_flame_breath_effect().
// Setzt und loescht die Sperre aus Nr. 288 um die eigentliche Sequenz --
// eine Klammer, damit kein frueher `return` die Sperre stehen laesst.
//
// **Und sie klammert seit dem 2026-09-09 den ganzen Zug** (Nr. 288,
// zweiter Teil): erst die Bahn des Spielers, dann der zurueckgestellte
// Gegnerzug, dann dessen Bahnen. Dazwischen wird neu gezeichnet -- die
// Gegner wechseln ihr Feld also NACH dem eigenen Schuss, nicht davor.
//
//   110-121  die Bahnschleife des Spielers
//   153/155  Zugende, Astralregeneration
//   158-217  der Gegnerzug, Bewegung in Z. 202-214
//
// Waehrend der ganzen Klammer nimmt der Kampf keine Taste an -- die
// Bahnschleifen des Originals enthalten kein `GET`, und Z. 153 raeumt mit
// `POKE198,0` den Puffer.
// Wie lange die Bahn des SPIELERS laeuft, bevor die Gegner ziehen.
//
// **Abweichung Nr. 288, Restpunkt.** Das Original zeigt die Trefferansage
// (`twna` Z. 122-147) erst hinter der Bahn (Z. 110-121) und den Gegnerzug
// (Z. 158-217) wieder danach. Der Port gab beide Meldungsbloecke im selben
// Augenblick aus, waehrend die Bahnen parallel dazu flogen.
//
// Die Dauer ist **abgeleitet, nicht gewaehlt**: dieselben Konstanten, mit
// denen `_run_player_attack_animation()` tatsaechlich zeichnet. Wer sie
// dort aendert, aendert die Pause mit.
double CombatFieldController::_player_animation_seconds(Ref<CombatAction> action, Ref<CombatActionResult> result) {
    if (!(action->action_type == CombatAction::Type::MELEE_ATTACK || action->action_type == CombatAction::Type::RANGED_ATTACK
          || action->action_type == CombatAction::Type::CAST_SPELL)) {
        return 0.0;
    }
    double seconds = _seconds_before_flight(result);
    if (result->area_strikes) {
        for (Int index = 0, index_end = result->projectile_path.size(); index < index_end; ++index) {
            seconds += _area_strike_seconds(result, index);
        }
        return seconds;
    }
    seconds += double(result->projectile_path.size()) * projectile_step_seconds;
    seconds += double(result->projectile_hit_cells.size())
               * (ATTACK_MARKER_DISPLAY_SECONDS + HIT_MARKER_DISPLAY_SECONDS - projectile_step_seconds);
    if (result->projectile_end_position != Vector2i(-1, -1)) {
        seconds += ATTACK_MARKER_DISPLAY_SECONDS;
        if (_attack_result_was_hit(result)) {
            seconds += HIT_MARKER_DISPLAY_SECONDS;
        }
    }
    seconds += double(result->projectile_return_path.size()) * projectile_step_seconds;
    return seconds;
}

// Der Augenblick, in dem der Klang des SPIELERS anschlaegt (Nr. 302) --
// nicht das Ende der Animation, sondern der Moment seines Zeichens.
//
// Zwei Faelle, beide aus `twna`:
//
// * **Treffer** (Z. 133): `POKEH,23:SYS4361:GOSUB592` -- der Klang faellt
//   mit dem Doppelkreis zusammen, also erst hinter dem Markerfeld.
// * **DANEBEN! / VERFEHLT! / HAT PARIERT.** (Z. 121/126/131): der Klang
//   faellt mit dem Markerzeichen am Bahnende zusammen (`HH`, Z. 117), das
//   in allen drei Zeilen erst DANACH wieder geraeumt wird.
//
// Ein Zug ohne Bahn (Bewegung, WARTEN, Ausruestungswechsel) liefert 0 --
// dort steht im Original auch kein Flug zwischen Tastendruck und Klang.
double CombatFieldController::_player_sound_delay_seconds(Ref<CombatAction> action, Ref<CombatActionResult> result) {
    if (!(action->action_type == CombatAction::Type::MELEE_ATTACK || action->action_type == CombatAction::Type::RANGED_ATTACK
          || action->action_type == CombatAction::Type::CAST_SPELL)) {
        return 0.0;
    }
    double seconds = _seconds_before_flight(result);
    if (result->area_strikes) {
        return seconds;
    }
    if (!result->projectile_hit_cells.is_empty()) {
        Int before = result->projectile_path.find(result->projectile_hit_cells[0]);
        return seconds + double(before) * projectile_step_seconds + ATTACK_MARKER_DISPLAY_SECONDS;
    }
    seconds += double(result->projectile_path.size()) * projectile_step_seconds;
    if (result->projectile_end_position != Vector2i(-1, -1) && _attack_result_was_hit(result)) {
        seconds += ATTACK_MARKER_DISPLAY_SECONDS;
    }
    return seconds;
}

// Bis zum naechsten Schlag eines Flaechenzaubers: der gemessene Abstand
// seines Klangs (`strike_jiffies`, Nr. 528). Zeichen und Klang laufen damit
// im selben Takt.
double CombatFieldController::_area_strike_seconds(Ref<CombatActionResult> result, Int index) {
    if (_audio_controller == nullptr || index >= result->sound_event_ids.size()) {
        return projectile_step_seconds;
    }
    return _audio_controller->event_catalog->get_strike_seconds(result->sound_event_ids[index]);
}

// Nr. 558: die Pause nach `DU KONZENTRIERST DICH...`.
double CombatFieldController::_concentration_seconds(Ref<CombatActionResult> result) {
    return ConcentrationPause::seconds_in(result->messages, _ingame_screen);
}

double CombatFieldController::_seconds_before_flight(Ref<CombatActionResult> result) {
    return [&] {
        const double part1 = _concentration_seconds(result);
        const double part2 = _cast_sound_seconds(result);
        return part1 + part2;
    }();
}

double CombatFieldController::_cast_sound_seconds(Ref<CombatActionResult> result) {
    if (result->cast_sound_event_id.is_empty()) {
        return 0.0;
    }
    return _sound_seconds(array_of<String>({result->cast_sound_event_id}));
}

// Dasselbe fuer die Bahnen der Gegner (Z. 169-187) -- je Ereignis die
// Flugfelder, der Marker und bei Treffer der Doppelkreis.
double CombatFieldController::_enemy_animation_seconds(Ref<CombatState> combat) {
    double seconds = 0.0;
    for (Dictionary event : combat->last_enemy_attack_animations) {
        Array path = event.get("path"_s, Array()).to<Array>();
        seconds += double(path.size()) * projectile_step_seconds;
        seconds += ATTACK_MARKER_DISPLAY_SECONDS;
        if (truthy(event.get("hit"_s, false))) {
            seconds += HIT_MARKER_DISPLAY_SECONDS;
        }
    }
    return seconds;
}

// Der Augenblick, in dem der ERSTE Gegnerangriff sein Zeichen setzt, ab
// Beginn der Gegnerbahnen (Nr. 352) -- das Gegenstueck zu
// `_player_sound_delay_seconds()`. Treffer (Z. 187): hinter dem Markerfeld,
// mit dem Doppelkreis; sonst (Z. 182/184/186) mit dem Marker am Bahnende.
//
// Greifen mehrere Gegner an, steht die ganze Meldung mit dem ersten
// Zeichen da, und Klaenge und Bahnen laufen daneben weiter
// (Auftraggeberwunsch 2026-12-24: "erst der gesamte Text, parallel dazu
// das Geraeusch").
double CombatFieldController::_enemy_impact_seconds(Ref<CombatState> combat) {
    if (combat->last_enemy_attack_animations.is_empty()) {
        return 0.0;
    }
    Dictionary first = combat->last_enemy_attack_animations[0];
    double seconds = double(first.get("path"_s, Array()).to<Array>().size()) * projectile_step_seconds;
    if (truthy(first.get("hit"_s, false))) {
        seconds += ATTACK_MARKER_DISPLAY_SECONDS;
    }
    return seconds;
}

Task<void> CombatFieldController::_play_turn_animations(Ref<CombatAction> action, Ref<CombatActionResult> result, Ref<CombatState> combat) {
    _attack_animation_running = true;
    co_await _run_player_attack_animation(action, result, combat);
    // Erst JETZT wandern die Gegner auf ihre neuen Felder -- der Zustand
    // steht laengst, gezeichnet wird er hinter der Bahn (Z. 110-121 vor
    // Z. 158-217).
    if (is_instance_valid(Ref<CombatFieldController>(this))) {
        // Das Giftzeichen (Z. 160) steht auf dem Gegner, BEVOR er zieht oder
        // faellt -- also noch auf dem alten Bild (Nr. 521).
        Int ticks = _leading_poison_ticks(combat);
        co_await _run_enemy_attack_animations(combat, 0, ticks);
        if (is_instance_valid(Ref<CombatFieldController>(this)) && !combat->escaped) {
            _draw_combat_field();
            co_await _run_enemy_attack_animations(combat, ticks);
        }
    }
    co_await _wait_for_turn_end();
    _attack_animation_running = false;
    _replay_typed_answer();
}

// Wie viele Giftzeichen vor dem ersten Angriff der Gegner stehen.
Int CombatFieldController::_leading_poison_ticks(Ref<CombatState> combat) {
    Int count = 0;
    for (Dictionary event : combat->last_enemy_attack_animations) {
        if (!event.has("poisoned_enemy"_s)) {
            break;
        }
        count += 1;
    }
    return count;
}

// Nur die Bahnen der Gegner, in derselben Eingabesperre wie ein ganzer Zug
// (Nr. 288). Fuer Zuege ohne eigene Spielerbahn -- bisher genau einer: der
// zweite Halbzug von WUNDERHEILUNG.
Task<void> CombatFieldController::_play_enemy_only_animations(Ref<CombatState> combat) {
    _attack_animation_running = true;
    co_await _run_enemy_attack_animations(combat);
    co_await _wait_for_turn_end();
    _attack_animation_running = false;
    _replay_typed_answer();
}

void CombatFieldController::_replay_typed_answer() {
    while (!_typed_answer->is_empty() && !_attack_animation_running && is_inside_tree()
           && (_awaiting_spell_direction || _awaiting_heal_amount)) {
        _unhandled_input(_typed_answer->take());
    }
    _typed_answer->clear();
}

void CombatFieldController::_hold_turn_for(double seconds) {
    _turn_ends_at_msec = maxi(_turn_ends_at_msec, Time::get_ticks_msec() + Int(seconds * 1000.0));
}

double CombatFieldController::_remaining_turn_seconds() {
    return maxf(0.0, double(_turn_ends_at_msec - Time::get_ticks_msec()) / 1000.0);
}

// Nr. 505: der Todesbildschirm wartet auf Bahn und Klang des letzten Zuges.
double CombatFieldController::seconds_until_turn_end() {
    return _remaining_turn_seconds();
}

Task<void> CombatFieldController::_wait_for_turn_end() {
    while (is_instance_valid(Ref<CombatFieldController>(this)) && _remaining_turn_seconds() > 0.0) {
        if (!co_await _wait_seconds(_remaining_turn_seconds())) {
            co_return;
        }
    }
}

// Dauer des ganzen Zuges: alle Bahnen und alle Kampfklaenge, was spaeter
// endet. Ein Zug ohne Bahn (Schritt, WARTEN) wartet nicht auf seinen
// eigenen Klang -- das Gehen bliebe sonst bei jedem Feld haengen.
double CombatFieldController::_turn_seconds(
    Ref<CombatAction> action, Ref<CombatActionResult> result, Ref<CombatState> combat, TypedArray<String> extra_events) {
    double flight = _player_animation_seconds(action, result);
    double seconds = flight + _enemy_turn_seconds(combat, extra_events);
    if (flight > _concentration_seconds(result) && !result->area_strikes) {
        TypedArray<String> events;
        if (!result->sound_event_id.is_empty()) {
            events.append(result->sound_event_id);
        }
        events.append_array(result->sound_event_ids);
        seconds = maxf(seconds, [&] {
            const double part1 = _player_sound_delay_seconds(action, result);
            const double part2 = _sound_seconds(events);
            return part1 + part2;
        }());
    }
    return seconds;
}

// Dasselbe fuer den Gegnerzug, ab dem Beginn seiner Bahnen.
double CombatFieldController::_enemy_turn_seconds(Ref<CombatState> combat, TypedArray<String> extra_events) {
    TypedArray<String> events;
    events.append_array(combat->last_enemy_turn_sound_events);
    events.append_array(extra_events);
    double seconds = _enemy_animation_seconds(combat);
    if (events.all(lambda(this, [=, this](String event) mutable -> bool { return event == ENEMY_STEP_SOUND; }))) {
        return seconds;
    }
    return maxf(seconds, _enemy_impact_seconds(combat) + _sound_seconds(events));
}

double CombatFieldController::_sound_seconds(TypedArray<String> events) {
    if (events.is_empty() || _audio_controller == nullptr) {
        return 0.0;
    }
    return _audio_controller->get_event_chain_seconds(events);
}

TypedArray<Ref<CombatActorState>> CombatFieldController::_visible_enemies(Ref<CombatState> combat) {
    TypedArray<Ref<CombatActorState>> enemies;
    for (Ref<CombatActorState> enemy : combat->enemy_actors) {
        if (enemy->is_visible) {
            enemies.append(enemy);
        }
    }
    return enemies;
}

void CombatFieldController::_keep_falling_enemies(TypedArray<Ref<CombatActorState>> standing, Ref<CombatState> combat) {
    if (_actor_layer == nullptr) {
        return;
    }
    for (Ref<CombatActorState> enemy : standing) {
        if (combat->enemy_actors.has(enemy) && enemy->is_visible) {
            continue;
        }
        bool was_visible = enemy->is_visible;
        enemy->is_visible = true;
        _draw_actor(enemy);
        enemy->is_visible = was_visible;
        _falling_cells.append(enemy->position);
    }
}

void CombatFieldController::_clear_fallen_enemy(Vector2i cell) {
    if (_falling_cells.has(cell) && _actor_layer != nullptr) {
        _actor_layer->erase_cell(cell);
        _falling_cells.erase(cell);
    }
}

void CombatFieldController::_clear_fallen_enemies() {
    for (Vector2i cell : _falling_cells) {
        if (_actor_layer != nullptr) {
            _actor_layer->erase_cell(cell);
        }
    }
    _falling_cells.clear();
}

Task<void> CombatFieldController::_run_player_attack_animation(
    Ref<CombatAction> action, Ref<CombatActionResult> result, Ref<CombatState> combat) {
    if (_effect_layer == nullptr) {
        co_return;
    }
    // Nah- UND Fernkampf fliegen im Original dieselbe Geschossbahn, nur mit
    // unterschiedlicher Laenge (Z. 110: Nahkampf = genau ein Schritt). Der
    // Marker erscheint dabei auch dann, wenn die Bahn ins Leere geht oder an
    // einem Hindernis endet ("DANEBEN!") -- er wird auf dem Abbruchfeld noch
    // gezeigt und erst danach geloescht (Z. 117 zeichnet, Z. 120 raeumt auf).
    // Seit Abweichung Nr. 260 fliegt auch der Zauber: `twna` Z. 351 laesst
    // ihn durch DENSELBEN Bahncode laufen wie den Angriff (Z. 110-121), nur
    // mit eigenem Zeichen und eigener Farbe aus Z. 114/115.
    if (action->action_type == CombatAction::Type::MELEE_ATTACK || action->action_type == CombatAction::Type::RANGED_ATTACK
        || action->action_type == CombatAction::Type::CAST_SPELL) {
        Int color_index = result->projectile_color_index;
        Int tile_id = result->projectile_tile_id;
        if (tile_id < 0) {
            tile_id = ATTACK_MARKER_TILE_ID;
        }
        if (_seconds_before_flight(result) > 0.0) {
            if (!co_await _wait_seconds(_seconds_before_flight(result))) {
                co_return;
            }
        }
        if (result->area_strikes) {
            co_await _run_area_strikes(result, color_index, tile_id);
            co_return;
        }
        for (Vector2i cell : result->projectile_path) {
            if (result->projectile_hit_cells.has(cell)) {
                if (!co_await _play_marker_animation(cell, true, color_index, tile_id)) {
                    co_return;
                }
                _clear_fallen_enemy(cell);
                continue;
            }
            if (!co_await _play_projectile_step(cell, color_index, tile_id)) {
                co_return;
            }
        }
        if (result->projectile_end_position != Vector2i(-1, -1)) {
            if (!co_await _play_marker_animation(result->projectile_end_position, _attack_result_was_hit(result), color_index, tile_id)) {
                co_return;
            }
            _clear_fallen_enemies();
        }
        for (Vector2i cell : result->projectile_return_path) {
            if (!co_await _play_projectile_step(cell, color_index, tile_id)) {
                co_return;
            }
        }
    }
}

// TOTENBANN und MAG. BOMBE (Nr. 528): Zeichen fuer Zeichen im Takt der
// Klaenge. Laenger als ein Treffer steht keines, der Rest ist Wartezeit.
Task<void> CombatFieldController::_run_area_strikes(Ref<CombatActionResult> result, Int color_index, Int tile_id) {
    for (Int index = 0, index_end = result->projectile_path.size(); index < index_end; ++index) {
        Vector2i cell = result->projectile_path[index];
        double seconds = _area_strike_seconds(result, index);
        double shown = minf(seconds, HIT_MARKER_DISPLAY_SECONDS);
        _show_effect_tile(cell, tile_id, color_index);
        if (!co_await _wait_seconds(shown)) {
            co_return;
        }
        if (_effect_layer == nullptr || !is_instance_valid(_effect_layer)) {
            co_return;
        }
        _clear_effect_tile(cell);
        _clear_fallen_enemy(cell);
        if (seconds > shown && !co_await _wait_seconds(seconds - shown)) {
            co_return;
        }
    }
}

// Die Bahnen der Gegner (Z. 169-187). Getrennt von der Spielerbahn, weil
// das Original sie erst NACH dem Zugende laufen laesst (Nr. 288).
Task<void> CombatFieldController::_run_enemy_attack_animations(Ref<CombatState> combat, Int first, Int last) {
    if (_effect_layer == nullptr) {
        co_return;
    }
    TypedArray<Dictionary> events = combat->last_enemy_attack_animations;
    for (Dictionary event : events.slice(first, last < 0 ? events.size() : last)) {
        // Distanzangriff: erst die Flugbahn Feld fuer Feld (siehe
        // CombatState.last_enemy_attack_animations "path"), danach die
        // reguläre Marker-/Treffersequenz am Endpunkt. Beim Nahkampf ist
        // `path` leer, der Ablauf bleibt unveraendert.
        // Zeichen und Farbe stammen aus CombatState._enemy_marker_appearance()
        // (Z. 169-177) -- Gegner nutzen je Sonderfaehigkeit ein anderes
        // Markerzeichen als der Spieler.
        Array path = event.get("path"_s, Array()).to<Array>();
        Int enemy_tile_id = to_int(event.get("tile_id"_s, ATTACK_MARKER_TILE_ID));
        Int enemy_color = to_int(event.get("color_index"_s, -1));
        for (Vector2i cell : each<Vector2i>(path)) {
            if (!co_await _play_projectile_step(cell, enemy_color, enemy_tile_id)) {
                co_return;
            }
        }
        Vector2i target = event["position"_s].to<Vector2i>();
        // Hinter einem Angriff ist der vergiftete Gegner schon gezeichnet, wo
        // er am Ende der Runde steht.
        Ref<CombatActorState> poisoned = cast<CombatActorState>(event.get("poisoned_enemy"_s));
        if (first > 0 || last < 0) {
            target = poisoned != nullptr ? poisoned->position : target;
        }
        if (!co_await _play_marker_animation(target, truthy(event["hit"_s]), enemy_color, enemy_tile_id)) {
            co_return;
        }
    }
}

// Liest die Projekteinstellung. Fehlt sie, bleibt es bei der Vorgabe --
// dasselbe Muster wie `_load_text_output_settings()` im IngameScreen.
// Ein Wert <= 0 wird verworfen: er wuerde die Bahn ueberspringen, statt
// sie zu beschleunigen, und Nr. 288 (keine Taste waehrend der Bahn) haengt
// an ihrer Dauer.
void CombatFieldController::_load_projectile_settings() {
    if (!ProjectSettings::has_setting(PROJECTILE_STEP_SETTING)) {
        return;
    }
    double value = to_float(ProjectSettings::get_setting(PROJECTILE_STEP_SETTING));
    if (value > 0.0) {
        projectile_step_seconds = value;
    }
}

Task<bool> CombatFieldController::_play_projectile_step(Vector2i cell, Int color_index, Int tile_id) {
    if (_effect_layer == nullptr) {
        co_return false;
    }
    _show_effect_tile(cell, tile_id, color_index);
    if (!co_await _wait_seconds(projectile_step_seconds)) {
        co_return false;
    }
    if (!is_instance_valid(Ref<CombatFieldController>(this)) || _effect_layer == nullptr || !is_instance_valid(_effect_layer)) {
        co_return false;
    }
    _clear_effect_tile(cell);
    co_return true;
}

// Eine einzelne Marker-Sequenz an `target`: gelber Punkt (Tile 21) ->
// Wartezeit -> bei `will_hit` roter Doppelkreis (Tile 23) -> Wartezeit ->
// Feld leeren. Liefert `false`, sobald die Szene waehrenddessen freigegeben
// wurde (Aufrufer muss dann sofort abbrechen, identisches Muster zu
// dragon_lair_scene_view.gd::_play_wobble_phase()).
Task<bool> CombatFieldController::_play_marker_animation(Vector2i target, bool will_hit, Int color_index, Int tile_id) {
    if (_effect_layer == nullptr) {
        co_return false;
    }
    _show_effect_tile(target, tile_id, color_index);
    if (!co_await _wait_seconds(ATTACK_MARKER_DISPLAY_SECONDS)) {
        co_return false;
    }
    if (will_hit) {
        // Der Treffer-Doppelkreis behaelt IMMER seine Originalfarbe 10
        // (hellrot) -- Z. 133/187 poken sie unbedingt, unabhaengig von der
        // Waffe und damit auch beim vergiftenden Blasrohrtreffer.
        _show_effect_tile(target, HIT_MARKER_TILE_ID);
        if (!co_await _wait_seconds(HIT_MARKER_DISPLAY_SECONDS)) {
            co_return false;
        }
    }
    if (!is_instance_valid(Ref<CombatFieldController>(this)) || _effect_layer == nullptr || !is_instance_valid(_effect_layer)) {
        co_return false;
    }
    _clear_effect_tile(target);
    co_return true;
}

// Treffer im Sinne des Doppelkreises (Z. 133: er wird NUR nach bestandenem
// Treffer- UND Paradewurf gezeigt). Drei Ausschlusskriterien:
// - kein Ziel getroffen (`target_actor_id` leer) -- die Bahn ging ins Leere
//   oder endete an einem Hindernis ("DANEBEN!", Z. 121),
// - "VERFEHLT!" (Trefferwurf misslungen, Z. 126),
// - "HAT PARIERT." (gegnerische Parade, Z. 131).
// Jede andere Meldung (Verletzungstext, Toetung, Blasrohr-Vergiftung)
// bedeutet einen echten Treffer.
bool CombatFieldController::_attack_result_was_hit(Ref<CombatActionResult> result) {
    if (result->target_actor_id == ""_s) {
        return false;
    }
    for (String message : result->messages) {
        if (message == "VERFEHLT!"_s || message == "HAT PARIERT."_s) {
            return false;
        }
    }
    return true;
}

// `color_index`: C64-Farbindex des Markerzeichens (Z. 111-113, siehe
// CombatActionResult.projectile_color_index). -1 nutzt die Standardkachel
// mit ihrer regulaeren Originalfarbe -- so bleiben alle Aufrufer ohne
// Farbwunsch (Gegnerangriffe, Treffer-Doppelkreis) unveraendert.
void CombatFieldController::_show_effect_tile(Vector2i position, Int original_tile_id, Int color_index) {
    if (_effect_layer == nullptr) {
        return;
    }
    Int atlas_x = -1;
    if (color_index >= 0) {
        atlas_x = CombatTilesetBuilder::get_atlas_x_for_marker_color(original_tile_id, color_index);
    } else {
        atlas_x = CombatTilesetBuilder::get_atlas_x_for_original_tile_id(original_tile_id);
    }
    if (atlas_x < 0) {
        return;
    }
    _effect_layer->set_cell(position, CombatTilesetBuilder::SOURCE_ID, Vector2i(atlas_x, 0));
}

void CombatFieldController::_clear_effect_tile(Vector2i position) {
    if (_effect_layer != nullptr) {
        _effect_layer->erase_cell(position);
    }
}

// Wartet `seconds`, gibt `false` zurueck, wenn die Szene waehrenddessen
// freigegeben wurde (Aufrufer muss dann sofort abbrechen) -- identisches
// Muster zu dragon_lair_scene_view.gd::_wait().
Task<bool> CombatFieldController::_wait_seconds(double seconds) {
    Ref<SceneTree> tree = is_inside_tree() ? get_tree() : Ref<SceneTree>(nullptr);
    if (tree == nullptr) {
        co_return false;
    }
    co_await tree->create_timer(seconds)->timeout;
    co_return is_instance_valid(Ref<CombatFieldController>(this));
}

// Regulaerer Kampfabschluss (Aufgabenstufe 3, siehe
// docs/combat_completion_analysis.md): delegiert an CombatCompletionService,
// zeigt die Meldungen und kehrt **ohne Tastendruck** zur Aussenwelt zurueck.
//
// **Abweichung Nr. 262 (Auftraggeberentscheidung 2026-09-06).** Hier stand
// eine Abschluss-Bestaetigung ("Taste druecken, um fortzufahren"), die im
// Original kein Vorbild hat: `twna` Z. 258 endet auf
// `POKE49243,…:GOSUB466:GOTO3` -- kein `WAIT198,1`, kein `GETU$`. Live
// bestaetigt (2026-09-05): auf den Beuteblock folgte im Original unmittelbar
// der naechste Zufallskampf, ohne dass eine Taste gedrueckt worden waere.
//
// Damit die Meldungen den Szenenwechsel ueberleben, wandern sie ueber
// `GameStateData.carry_screen_messages()` in die Rueckkehrszene. Das
// Original wechselt an dieser Stelle keinen Bildschirm -- die Zeilen bleiben
// dort schlicht im Fenster stehen.
void CombatFieldController::_handle_combat_completion(Ref<CombatState> combat) {
    Ref<CombatCompletionResult> result = CombatCompletionService::complete(combat);
    if (!result->errors.is_empty()) {
        return;
    }
    _pending_completion_result = result;
    _pending_return_scene = combat->return_scene;
    // Zwei getrennte Bloecke mit unterschiedlicher Farbe (Live-VICE-
    // Pixelvergleich 2026-08-06, siehe
    // docs/combat_message_flow_analysis.md Abschnitt 12): die Siegzeile
    // erscheint weiss (255,255,255), der Beuteblock gelb (255,255,70) --
    // dieselbe Gelbfarbe wie die Eingabeaufforderungen.
    if (_ingame_screen != nullptr) {
        if (!result->messages.is_empty()) {
            _ingame_screen->append_new_lines(result->messages);
        }
        if (!result->loot_messages.is_empty()) {
            _ingame_screen->append_new_lines(result->loot_messages, IngameScreen::PROMPT_COLOR());
        }
    }
    // Das GANZE Fenster wandert mit, nicht nur die Abschlusszeilen: im
    // Original steht nach dem Sieg auch die Trefferkette noch da, weil Kampf
    // und Weltkarte derselbe Treiber sind.
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr && _ingame_screen != nullptr) {
        game_state->carry_screen_messages(_ingame_screen->snapshot_message_lines());
    }
    _confirm_combat_completion();
}

Ref<CombatCompletionResult> CombatFieldController::get_pending_completion_result() {
    return _pending_completion_result;
}

// Testzugriff: Szenenpfad, zu dem der Kampfabschluss zurueckkehrt
// (Weltkarte oder Ursprungs-Dungeonszene, siehe CombatState.return_scene).
String CombatFieldController::get_pending_return_scene() {
    return _pending_return_scene;
}

Task<void> CombatFieldController::_confirm_combat_completion() {
    if (_is_transitioning || _pending_completion_result == nullptr) {
        co_return;
    }
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr) {
        co_return;
    }
    game_state->complete_encounter_regular_return();
    _is_transitioning = true;
    // Nr. 386: der letzte Schuss fliegt und klingt zu Ende, bevor die Szene
    // wechselt -- vorher war er weder zu sehen noch zu hoeren.
    if (_remaining_turn_seconds() > 0.0 && is_inside_tree()) {
        co_await _wait_for_turn_end();
        if (!is_instance_valid(Ref<CombatFieldController>(this))) {
            co_return;
        }
    }
    _perform_scene_transition(_pending_return_scene);
}

// Original-Taste `_` fuer die Pause (Z. 85). Auf der C64-Tastatur die
// Pfeil-nach-links-Taste, auf einer PC-Tastatur die Taste mit `-` und `_`.
// Die Erkennung steht layoutunabhaengig in
// PauseBannerSequence.is_pause_input() (Abweichung Nr. 263) -- auf einem
// deutschen Layout traf die reine `physical_keycode`-Abfrage das `ß`.
bool CombatFieldController::_is_pause_input(Ref<InputEvent> event) {
    return PauseBannerSequence::is_pause_input(event);
}

bool CombatFieldController::is_paused() {
    return _pause_banner != nullptr && is_instance_valid(_pause_banner);
}

// Nur fuer Tests: die schreibgeschuetzte Inventuranzeige (null, solange sie
// in diesem Kampf noch nie geoeffnet wurde).
Ref<InventoryOverviewMenu> CombatFieldController::get_inventory_overview_menu() {
    return _inventory_overview_menu;
}

// Nur fuer Tests: die Blinkflaeche.
Ref<PauseBannerView> CombatFieldController::get_pause_banner() {
    return _pause_banner;
}

// Z. 457: Klang, dann Anzeige.
void CombatFieldController::_begin_pause() {
    if (is_paused() || _ingame_screen == nullptr) {
        return;
    }
    OriginalAudioController::play_shared_event("world_pause"_s);
    _pause_banner = PauseBannerSequence::open(_ingame_screen);
}

// Z. 458/459: jede Taste beendet die Pause, danach `GOTO153` -- und das ist
// der Gegnerzug, nicht der Eingabe-Wartepunkt. Die Pause kostet damit eine
// volle Kampfrunde (Z. 85, siehe docs/combat_turn_head_analysis.md
// Abschnitt 4).
void CombatFieldController::_resume_from_pause(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    PauseBannerSequence::close(_ingame_screen, _pause_banner);
    _pause_banner = nullptr;
    // Die Ruhezeile setzt _perform_player_action() am Ende des Zuges selbst.
    // Sie hier zusaetzlich zu setzen haengte eine leere Cursorzeile zwischen
    // Pausenende und Gegnerzugmeldungen.
    Ref<CombatState> combat = _get_active_combat();
    if (combat != nullptr && combat->phase == CombatState::Phase::PLAYER_TURN) {
        _consume_turn_without_action();
    } else if (_ingame_screen != nullptr) {
        _ingame_screen->show_idle_cursor();
    }
}

bool CombatFieldController::_is_debug_toggle_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return key_event->physical_keycode == KEY_F3;
}

void CombatFieldController::_toggle_debug_overlay() {
    if (_ingame_screen == nullptr) {
        return;
    }
    _ingame_screen->set_debug_visible(!_ingame_screen->is_debug_visible());
    _update_debug_text();
}

void CombatFieldController::_update_debug_text() {
    if (_ingame_screen == nullptr || !_ingame_screen->is_debug_visible()) {
        return;
    }
    Ref<CombatState> combat = _get_active_combat();
    Array lines = array({"DEBUG (F3)"_s, BootDebugFormatter::format_death_block(_get_game_state())});
    if (combat != nullptr && combat->is_ready()) {
        lines.append("Kartenvariante: %s (%s)"_s % array({combat->map_data->map_variant_id, combat->map_data->source_type}));
        lines.append("Phase: %s"_s % _phase_name(combat->phase));
        lines.append("Runde: %d"_s % combat->round_number);
        lines.append("Aktiver Gegnerindex: %d"_s % combat->active_enemy_index);
        lines.append("Letzte Aktion: %s"_s % _describe_last_action(combat->last_action_result));
        lines.append("Spielerposition: %s"_s % combat->player_actor->position);
        if (combat->character != nullptr) {
            lines.append("Spieler-Vitalitaet: %d/%d"_s % array({combat->character->vitality, combat->character->vitality_max}));
            lines.append_array(_describe_equipment(combat->character));
            lines.append_array(_describe_ranged_state(combat));
            lines.append_array(_describe_magic_state(combat));
        }
        lines.append(
            "Letzter Rohschaden/Reduktion/Endschaden: %d/%d/%d Kritisch=%s"_s
            % array({combat->last_raw_damage, combat->last_damage_reduction, combat->last_final_damage, combat->last_attack_was_critical}));
        for (Int i = 0, i_end = combat->enemy_actors.size(); i < i_end; ++i) {
            Ref<CombatActorState> enemy = combat->enemy_actors[i];
            Int distance = maxi(
                absi(enemy->position.x - combat->player_actor->position.x), absi(enemy->position.y - combat->player_actor->position.y));
            lines.append(
                "Gegner %d: %s Bewegung=%s Distanz=%d Unterstuetzt=%s Vitalitaet=%d/%d Gift=%d"_s
                % array(
                    {i, enemy->position, WorldEnemyData::movement_type_to_string(enemy->movement_type), distance,
                     truthy(enemy->metadata.get("is_supported"_s, false)), enemy->current_vitality, enemy->vitality_max,
                     enemy->poison_factor}));
        }
        lines.append(
            "Sieg/Niederlage/Flucht: %s/%s/%s (%s)"_s % array({combat->victory, combat->defeat, combat->escaped, combat->defeat_cause}));
        if (combat->escaped) {
            lines.append("Fluchtstrafe (Erfahrung): %d"_s % combat->total_experience_penalty);
        }
    } else {
        lines.append("Kein aktiver Kampf initialisiert."_s);
    }
    _ingame_screen->set_debug_text("\n"_s.join(PackedStringArray(lines)));
}

// Ausruestungs-Debugzeilen (Aufgabenstufe 3, siehe
// docs/equipment_system_analysis.md/docs/combat_equipment_implementation.md).
// Nur im Debugoverlay -- keine neue permanente Statusanzeige, da das
// Original Ausruestung nur im Inventurbildschirm zeigt (siehe Analyse
// Abschnitt "Implementierungsplan Stufe 3").
TypedArray<String> CombatFieldController::_describe_equipment(Ref<CharacterData> character) {
    TypedArray<String> lines;
    Ref<CombatEquipmentValues> equipment = CombatEquipmentCalculator::calculate(character);
    Ref<WeaponData> weapon = EquipmentCatalog::get_weapon(character->equipped_weapon_id);
    Ref<ArmorData> armor = EquipmentCatalog::get_armor(character->equipped_armor_id);
    Ref<ShieldData> shield = EquipmentCatalog::get_shield(character->equipped_shield_id);
    lines.append(
        "Waffe: ID=%d %s Schaden=%d-%d"_s
        % array(
            {character->equipped_weapon_id, weapon != nullptr ? weapon->item_name : "?"_s, equipment->weapon_min_damage,
             equipment->weapon_max_damage}));
    lines.append(
        "Rüstung: ID=%d %s Wert=%d"_s
        % array({character->equipped_armor_id, armor != nullptr ? armor->item_name : "?"_s, equipment->armor_value}));
    lines.append(
        "Schild: ID=%d %s Wert=%d"_s
        % array({character->equipped_shield_id, shield != nullptr ? shield->item_name : "keiner"_s, equipment->shield_value}));
    lines.append(
        "Effektiv ANG.=%d VER.=%d Ruestungswert=%d"_s
        % array({equipment->effective_attack, equipment->effective_parry, equipment->armor_value}));
    if (!equipment->equipment_errors.is_empty()) {
        lines.append("Ausruestungsfehler: %s"_s % ", "_s.join(PackedStringArray(equipment->equipment_errors)));
    }
    return lines;
}

// Fernkampf-Debugzeilen (Aufgabenstufe 3, siehe docs/combat_ranged_analysis.md):
// Ladezustand, nur relevant/aussagekraeftig bei ausgeruesteter Fernkampfwaffe.
TypedArray<String> CombatFieldController::_describe_ranged_state(Ref<CombatState> combat) {
    TypedArray<String> lines;
    Ref<WeaponData> weapon = EquipmentCatalog::get_weapon(combat->character->equipped_weapon_id);
    if (weapon == nullptr || !weapon->is_ranged) {
        return lines;
    }
    lines.append(
        "Fernkampf-Ladezustand: %d/%d (Nachladen noetig=%s)"_s
        % array({combat->player_actor->ranged_load_state, CombatAmmunitionService::LOADED, weapon->reload_required}));
    return lines;
}

// Zauber-Debugzeilen (Aufgabenstufe 3, siehe docs/combat_magic_analysis.md
// Implementierungsplan Stufe 3 Punkt 6): bekannte Zauber, Astralguthaben,
// aktive Statuseffekte.
TypedArray<String> CombatFieldController::_describe_magic_state(Ref<CombatState> combat) {
    TypedArray<String> lines;
    Ref<CharacterData> character = combat->character;
    if (character == nullptr) {
        return lines;
    }
    lines.append("Astral: %d/%d"_s % array({character->astral_energy, character->astral_energy_max}));
    TypedArray<String> known_names;
    for (Int spell_id : character->known_spell_ids) {
        Ref<SpellData> spell = SpellCatalog::get_spell(spell_id);
        if (spell != nullptr) {
            known_names.append("%s(%d AS)"_s % array({spell->display_name, spell->astral_cost}));
        }
    }
    lines.append("Bekannte Zauber: %s"_s % (!known_names.is_empty() ? ", "_s.join(PackedStringArray(known_names)) : "keine"_s));
    if (combat->is_awaiting_spell_direction()) {
        Ref<SpellData> pending_spell = combat->_awaiting_direction_spell;
        if (pending_spell != nullptr) {
            lines.append("Ausgewaehlter Zauber: %s (Kosten %d)"_s % array({pending_spell->display_name, pending_spell->astral_cost}));
        }
    }
    if (!character->active_effects.is_empty()) {
        TypedArray<String> effect_parts;
        for (Variant letter : character->active_effects) {
            effect_parts.append("%s=%d"_s % array({letter, to_int(character->active_effect_turns.get(letter, 0))}));
        }
        lines.append("Aktive Effekte: %s"_s % ", "_s.join(PackedStringArray(effect_parts)));
    }
    for (Ref<CombatActorState> enemy : combat->enemy_actors) {
        if (enemy->magic_ai_type != "none"_s) {
            lines.append("Gegner-Magie (%s): 15%%/Zug Betaeubung"_s % enemy->magic_ai_type);
            break;
        }
    }
    return lines;
}

String CombatFieldController::_phase_name(Int phase) {
    for (Variant key : CombatState::Phase::dictionary().keys()) {
        if (CombatState::Phase::dictionary()[key] == phase) {
            return key.to<String>();
        }
    }
    return "UNBEKANNT"_s;
}

String CombatFieldController::_describe_last_action(Ref<CombatActionResult> result) {
    if (result == nullptr) {
        return "keine"_s;
    }
    if (result->blocked_reason != ""_s) {
        return "blockiert (%s)"_s % result->blocked_reason;
    }
    if (result->actor_moved) {
        return "bewegt nach %s"_s % result->target_position;
    }
    return result->action_consumed ? "verbraucht"_s : "ungueltig"_s;
}

bool CombatFieldController::_is_debug_return_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return key_event->physical_keycode == KEY_ESCAPE;
}

// Reine Entwicklungshilfe ohne Originalvorbild: das Original kennt ausser
// der Flucht keinen Begegnungsabbruch (siehe Analyse Abschnitt 3). Die
// Flucht selbst ist gebaut -- CombatEscapeService fuer den Spieler,
// CombatMovementRules.resolve_enemy_step() fuer den Gegner; diese Methode
// hier ist der Weg fuer Tests und Livepruefungen daneben.
//
// KORRIGIERT 2026-08-21 (Abweichung Nr. 125): "Flucht -- Teil der hier
// ausdruecklich nicht implementierten Kampfmechanik".
void CombatFieldController::perform_debug_return() {
    _perform_debug_return();
}

void CombatFieldController::_perform_debug_return() {
    if (_is_transitioning) {
        return;
    }
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr) {
        return;
    }
    // return_scene VOR dem Aufraeumen lesen (complete_encounter_debug_return()
    // loescht active_combat, siehe GameStateData._return_to_overworld_after_encounter()).
    String return_scene = WORLD_MAP_SCENE_PATH;
    if (game_state->active_combat != nullptr) {
        return_scene = game_state->active_combat->return_scene;
    }
    game_state->complete_encounter_debug_return();
    _is_transitioning = true;
    _perform_scene_transition(return_scene);
}

void CombatFieldController::_perform_scene_transition(String scene_path) {
    Ref<SceneTree> tree = is_inside_tree() ? get_tree() : Ref<SceneTree>(nullptr);
    if (tree == nullptr || tree->current_scene != Ref<CombatFieldController>(this)) {
        return;
    }
    tree->change_scene_to_file(scene_path);
}

// Jede verarbeitete Taste setzt den Leerlaufzaehler zurueck -- im Original
// steht `Z=0` an jedem Schleifeneintritt (Z. 73 fuer die Befehlsschleife,
// Z. 102 fuer die Richtungsabfrage, Z. 232/291 fuer die Buchstabenabfragen).
// Deshalb hier, an der gemeinsamen Stelle, und nicht in jedem Zweig einzeln.
void CombatFieldController::_consume_input() {
    _round_timer->reset("input"_s);
    Ref<Viewport> viewport = get_viewport();
    if (viewport != nullptr) {
        viewport->set_input_as_handled();
    }
}

Ref<GameStateData> CombatFieldController::_get_game_state() {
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

static const ClassBinder<CombatFieldController> binder_CombatFieldController(
    "CombatFieldController", "res://scripts/combat/combat_field_controller.gd", [](ClassInfo& c) {
        c.constant("ATTACK_KEYCODE", [] { return Variant(CombatFieldController::ATTACK_KEYCODE); });
        c.field("_ingame_screen", &CombatFieldController::_ingame_screen);
        c.field("_is_transitioning", &CombatFieldController::_is_transitioning);
        c.field("_rng", &CombatFieldController::_rng);
        c.field("_inventory_overview_menu", &CombatFieldController::_inventory_overview_menu);
        c.method("_advance_round_timer", &CombatFieldController::_advance_round_timer);
        c.method("get_round_timer", &CombatFieldController::get_round_timer);
        c.method("get_ingame_screen", &CombatFieldController::get_ingame_screen);
        c.method("prepare_death_viewport", &CombatFieldController::prepare_death_viewport);
        c.method("_on_inventory_overview_closed", &CombatFieldController::_on_inventory_overview_closed);
        c.field("_awaiting_stunned_round", &CombatFieldController::_awaiting_stunned_round);
        c.method("seconds_until_turn_end", &CombatFieldController::seconds_until_turn_end);
        c.method("_is_pause_input", &CombatFieldController::_is_pause_input);
        c.method("is_paused", &CombatFieldController::is_paused);
        c.method("get_pause_banner", &CombatFieldController::get_pause_banner);
        c.method("_update_debug_text", &CombatFieldController::_update_debug_text);
        c.method("_get_game_state", &CombatFieldController::_get_game_state);
    });

}  // namespace ddd
