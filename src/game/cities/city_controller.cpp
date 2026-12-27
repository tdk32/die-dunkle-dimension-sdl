#include "game/cities/city_controller.h"

#include "game/audio/original_audio_controller.h"
#include "game/boot/boot_debug_formatter.h"
#include "game/cities/city_gate_catalog.h"
#include "game/cities/city_gate_conversation.h"
#include "game/cities/city_gate_data.h"
#include "game/cities/city_gate_service.h"
#include "game/cities/city_keyword_abort.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/cities/city_map_renderer.h"
#include "game/cities/city_npc_move_result.h"
#include "game/cities/city_npc_movement_service.h"
#include "game/cities/city_npc_movement_type.h"
#include "game/cities/city_npc_runtime_state.h"
#include "game/cities/city_player_controller.h"
#include "game/cities/city_tablet_catalog.h"
#include "game/cities/city_tile_catalog.h"
#include "game/cities/city_turn_processor.h"
#include "game/cities/peep_show_conversation.h"
#include "game/cities/peep_show_service.h"
#include "game/core/game_state.h"
#include "game/core/held_step_pacer.h"
#include "game/core/keyboard_layout.h"
#include "game/core/typed_ahead_keys.h"
#include "game/dialogue/location_dialogue_renderer.h"
#include "game/dialogue/status_panel_hold.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/gambling/gambling_card.h"
#include "game/gambling/gambling_conversation.h"
#include "game/gambling/gambling_conversation_state.h"
#include "game/healing/healer_catalog.h"
#include "game/healing/healing_conversation.h"
#include "game/healing/healing_conversation_state.h"
#include "game/herbalist/herbalist_catalog.h"
#include "game/herbalist/herbalist_conversation.h"
#include "game/innkeepers/innkeeper_catalog.h"
#include "game/innkeepers/innkeeper_conversation.h"
#include "game/innkeepers/innkeeper_conversation_state.h"
#include "game/innkeepers/innkeeper_result.h"
#include "game/items/inventory_overview_service.h"
#include "game/kings/king_catalog.h"
#include "game/kings/king_conversation.h"
#include "game/kings/king_conversation_state.h"
#include "game/kings/king_level_up_result.h"
#include "game/locations/location_farewell_pause.h"
#include "game/locations/tile_atlas_catalog.h"
#include "game/magic/concentration_pause.h"
#include "game/magic/non_combat_spell_conversation.h"
#include "game/magic/non_combat_spell_conversation_state.h"
#include "game/magic/spell_cast_quote.h"
#include "game/magic/spell_cast_result.h"
#include "game/magic/spell_casting_service.h"
#include "game/map/map_tileset_builder.h"
#include "game/merchant/merchant_catalog.h"
#include "game/merchant/merchant_conversation.h"
#include "game/old_sailors/old_sailor_catalog.h"
#include "game/old_sailors/old_sailor_conversation.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/keyword_catalog.h"
#include "game/quests/keyword_interaction_result.h"
#include "game/quests/location_greeting_override_catalog.h"
#include "game/quests/npc_keyword_conversation.h"
#include "game/quests/npc_keyword_conversation_state.h"
#include "game/training/trainer_catalog.h"
#include "game/training/training_conversation.h"
#include "game/training/training_conversation_state.h"
#include "game/training/training_result.h"
#include "game/turns/round_timer_result.h"
#include "game/turns/round_timer_service.h"
#include "game/turns/round_timer_state.h"
#include "game/ui/ddd_player_status_panel.h"
#include "game/ui/gambling_table_view.h"
#include "game/ui/ingame_screen.h"
#include "game/world/travel_state.h"

namespace ddd {

const Dictionary& CityController::InputMode::dictionary() {
    static const Dictionary value = dict(
        {{"MOVEMENT"_s, MOVEMENT},
         {"AWAITING_TALK_DIRECTION"_s, AWAITING_TALK_DIRECTION},
         {"AWAITING_PAGE_KEY"_s, AWAITING_PAGE_KEY},
         {"MERCHANT_CONVERSATION"_s, MERCHANT_CONVERSATION},
         {"KING_CONVERSATION"_s, KING_CONVERSATION},
         {"TRAINING_CONVERSATION"_s, TRAINING_CONVERSATION},
         {"HEALING_CONVERSATION"_s, HEALING_CONVERSATION},
         {"INNKEEPER_CONVERSATION"_s, INNKEEPER_CONVERSATION},
         {"HERBALIST_CONVERSATION"_s, HERBALIST_CONVERSATION},
         {"NPC_KEYWORD_CONVERSATION"_s, NPC_KEYWORD_CONVERSATION},
         {"INVENTORY"_s, INVENTORY},
         {"INVENTORY_OVERVIEW"_s, INVENTORY_OVERVIEW},
         {"NON_COMBAT_MAGIC"_s, NON_COMBAT_MAGIC},
         {"EXIT_CONFIRMATION"_s, EXIT_CONFIRMATION},
         {"OLD_SAILOR_CONVERSATION"_s, OLD_SAILOR_CONVERSATION},
         {"PEEP_SHOW_CONVERSATION"_s, PEEP_SHOW_CONVERSATION},
         {"CITY_GATE_CONVERSATION"_s, CITY_GATE_CONVERSATION},
         {"GAMBLING_CONVERSATION"_s, GAMBLING_CONVERSATION},
         {"AWAITING_DELAY"_s, AWAITING_DELAY}});
    return value;
}

CityController::CityController() {
    _catalog = make<CityTileCatalog>();
    _renderer = make<CityMapRenderer>();
    _player = make<CityPlayerController>();
    _movement_service = make<CityNPCMovementService>();
    _keyword_abort = make<CityKeywordAbort>();
    _round_timer = make<RoundTimerService>(IDLE_WAIT_SECONDS);
    _held_step = make<HeldStepPacer>();
    _typed_keys = make<TypedAheadKeys>();
    _turn_processor = make<CityTurnProcessor>();
    _step_renderer = _make_step_renderer();
}

const Dictionary& CityController::TALK_DIRECTION_NAMES() {
    static const Dictionary value =
        dict({{Vector2i::UP, "NORD"_s}, {Vector2i::DOWN, "SÜD"_s}, {Vector2i::LEFT, "WEST"_s}, {Vector2i::RIGHT, "OST"_s}});
    return value;
}

const Dictionary& CityController::OUTSIDE_ONLY_ACTION_TEXTS() {
    static const Dictionary value = dict({{KEY_W, "WAFFE"_s}, {KEY_R, "RÜSTUNG"_s}, {KEY_I, InventoryOverviewService::TITLE}});
    return value;
}

const TypedArray<String>& CityController::OUTSIDE_ONLY_LINES() {
    static const TypedArray<String> value = array_of<String>({"MACH DAS"_s, "DRAUSSEN!"_s});
    return value;
}

const TypedArray<String>& CityController::LEAVE_MESSAGE_LINES_CASTLE() {
    static const TypedArray<String> value = array_of<String>({"DU VERLÄSST"_s, "DAS SCHLOSS."_s});
    return value;
}

const TypedArray<String>& CityController::LEAVE_MESSAGE_LINES_CITY() {
    static const TypedArray<String> value = array_of<String>({"DU VERLÄSST"_s, "DIE STADT."_s});
    return value;
}

const Dictionary& CityController::SEARCH_DOT_JIFFIES_BY_VARIABLE_POSITION() {
    static const Dictionary value = dict({{25, 55.30}, {26, 56.25}, {27, 57.18}});
    return value;
}

const Dictionary& CityController::SEARCH_DOT_VARIABLE_POSITION_BY_CITY() {
    static const Dictionary value = dict({
        {"trisdic"_s, 26},  // twnd

        {"worthal"_s, 26},  // twne

        {"gaht"_s, 27},  // twnf

        {"ackbah"_s, 27},  // twng

        {"damraskan"_s, 25},  // twnh

        {"muspel"_s, 25},  // twni

        {"mubrak"_s, 26}  // twnj
    });
    return value;
}

// Die Wartezeit je Suchpunkt fuer eine Stadt. Unbekannte Kennungen (und
// das Schloss, das gar nicht suchen kann) bekommen den Mittelwert
// SEARCH_DOT_DELAY_SECONDS, damit ein neuer Ort nie ohne Wartezeit
// dasteht.
double CityController::search_dot_delay_for_city(String id) {
    if (!SEARCH_DOT_VARIABLE_POSITION_BY_CITY().has(id)) {
        return SEARCH_DOT_DELAY_SECONDS;
    }
    Int position = SEARCH_DOT_VARIABLE_POSITION_BY_CITY()[id].to<Int>();
    double jiffies = SEARCH_DOT_JIFFIES_BY_VARIABLE_POSITION()[position].to<double>();
    return jiffies * OriginalTiming::JIFFY_SECONDS;
}

const Dictionary& CityController::MOVEMENT_DIRECTION_NAMES() {
    static const Dictionary value =
        dict({{Vector2i::UP, "NORDEN"_s}, {Vector2i::DOWN, "SÜDEN"_s}, {Vector2i::LEFT, "WESTEN"_s}, {Vector2i::RIGHT, "OSTEN"_s}});
    return value;
}

const Color& CityController::TABLET_COLOR() {
    static const Color value = IngameScreen::ORANGE_MESSAGE_COLOR();
    return value;
}

const Dictionary& CityController::HEALER_FLASH_VARIABLES() {
    static const Dictionary value = dict(
        {{HealingConversation::EFFECT_TREATMENT_POISON, dict({{"K"_s, 5}, {"Z"_s, 5}})},
         {HealingConversation::EFFECT_TREATMENT_VITALITY,
          dict({{"K"_s, 5}, {"Z"_s, 18}})},  // Der alte Sammelbezeichner bleibt gueltig und behandelt wie ENTGIFTEN.

         {HealingConversation::EFFECT_TREATMENT,
          dict({{"K"_s, 5}, {"Z"_s, 5}})},  // `twnc` Z. 1211 `Z=19:GOTO1034` -- derselbe Klang, Paar 14/5
                                            // (hellblau/gruen).

         {KingConversation::EFFECT_LEVEL_UP, dict({{"K"_s, 5}, {"Z"_s, 19}})}});
    return value;
}

void CityController::_ready() {
    _ingame_screen = cast<IngameScreen>(get_node_or_null("IngameScreen"_s));
    if (_ingame_screen != nullptr) {
        Ref<Node2D> container = _ingame_screen->get_game_viewport_container();
        _tile_layer = cast<TileMapLayer>(container->get_node_or_null("TileLayer"_s));
        _actor_layer = cast<TileMapLayer>(container->get_node_or_null("ActorLayer"_s));
    }
    _load_and_render();
    _round_timer->start();
}

Ref<CityMapData> CityController::get_map_data() {
    return _map_data;
}

Ref<CityPlayerController> CityController::get_player() {
    return _player;
}

Int CityController::get_input_mode() {
    return _input_mode;
}

String CityController::get_last_error() {
    return _last_error;
}

Ref<KingConversation> CityController::get_king_conversation() {
    return _king_conversation;
}

Ref<TrainingConversation> CityController::get_training_conversation() {
    return _trainer_conversation;
}

Ref<HealingConversation> CityController::get_healing_conversation() {
    return _healing_conversation;
}

Ref<InnkeeperConversation> CityController::get_innkeeper_conversation() {
    return _innkeeper_conversation;
}

Ref<PeepShowConversation> CityController::get_peep_show_conversation() {
    return _peep_show_conversation;
}

Ref<CityGateConversation> CityController::get_city_gate_conversation() {
    return _city_gate_conversation;
}

Ref<GamblingConversation> CityController::get_gambling_conversation() {
    return _gambling_conversation;
}

Ref<GamblingTableView> CityController::get_gambling_table() {
    return _gambling_table;
}

TypedArray<Ref<CityNPCRuntimeState>> CityController::get_npc_runtime_states() {
    return _npc_states;
}

Ref<CityTurnResult> CityController::get_last_turn_result() {
    return _last_turn_result;
}

void CityController::set_city_rng_seed(Int seed) {
    _movement_service->rng->set_seed(seed);
}

Ref<IngameScreen> CityController::get_ingame_screen() {
    return _ingame_screen;
}

Ref<CityKeywordAbort> CityController::get_keyword_abort() {
    return _keyword_abort;
}

Ref<RoundTimerService> CityController::get_round_timer() {
    return _round_timer;
}

// Wie bei WorldMapView/DruidCottageController lebt hier nur der
// Editor-Hint-Schutz; die Logik steht in _advance_round_timer(), damit Tests
// sie ohne echten Engine-Frame aufrufen koennen.
void CityController::_process(double delta) {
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
void CityController::_advance_round_timer(double delta) {
    // Nr. 445: waehrend der Suche (Z. 3200 `FORJ=.TO400:NEXTJ,I`) zaehlt nichts.
    // Sie dauert 4,7 s, der Leerlauf 5 s -- `WARTEN...` lief mitten hinein.
    // Nr. 524: ebenso in Z. 1114 (`FORI=0TO6E3`), solange die Luke offen steht.
    bool counting =
        !_is_transitioning && !_is_searching && !_is_concentrating && !_is_showing_peep_show && _input_mode == InputMode::MOVEMENT;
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

// Original Z. 122/200: Leertaste und Zeitablauf fuehren beide auf dieselbe
// Zeile -- "WARTEN..." an die Cursor-Zeile anhaengen, dann ein regulaerer
// Stadtzug (die NPCs ziehen also auch ohne Eingabe weiter).
void CityController::_perform_wait(String origin) {
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(WAIT_MESSAGE);
    }
    _process_city_turn(CityTurnProcessor::ACTION_WAIT);
    _draw();
    if (_ingame_screen != nullptr) {
        _ingame_screen->show_idle_cursor();
    }
    _update_debug_text();
    _round_timer->reset(origin);
}

// Z. 258 `PRINT"NEIN{13}":SYS5681:Z=0:GOTO100`.
//
// Die Zeile hat KEINEN Zeitablauf (Z. 250 zaehlt nur einmal hoch, weil
// Z. 252 auf sich selbst zurueckspringt) -- sie wird ausschliesslich von
// einer Taste erreicht, die keine der vier Richtungen ist. Genau dieser
// Aufrufer fehlte: die Methode stand seit dem Entfernen des Zeitablaufs
// (2026-08-12) unbenutzt im Controller, und eine falsche Taste blieb in der
// Richtungsabfrage stumm.
//
// `GOTO100` ist auch hier der Rundenkopf: der Abbruch kostet einen Zug.
// Nr. 316, am G64-Original in Trisdic gemessen:
//
//   258 PRINT"NEIN{13}":SYS5681:Z=0:GOTO100
//
// `NEIN` steht an der Abfragezeile (` - RICHT.? NEIN`), das `SYS5681`
// laesst eine Leerzeile, `GOTO100` zieht den Zug und setzt den Cursor.
// Hier lief `NEIN` ueber `_last_message`/`show_message()` und ERSETZTE die
// Abfragezeile; die Leerzeile fehlte. (Der Name `…_TIMEOUT_TEXT` taeuscht:
// Z. 252 springt auf sich selbst, der Zaehler aus Z. 250 laeuft nie ab --
// nur eine falsche Taste fuehrt hierher.)
void CityController::_abort_talk_direction() {
    _input_mode = InputMode::MOVEMENT;
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(TALK_DIRECTION_TIMEOUT_TEXT);
        _ingame_screen->push_blank_line();
    }
    _process_city_turn(CityTurnProcessor::ACTION_NON_MOVING_KEY);
    _draw();
    if (_ingame_screen != nullptr) {
        _ingame_screen->show_idle_cursor();
    }
    _update_debug_text();
    _round_timer->reset(WAIT_ORIGIN_ACTION);
}

// Bricht ein laufendes Gespraech wie das Original ab: das gerade fertig
// getippte Wort wird verworfen und dieselbe Abschiedsantwort ausgegeben wie
// bei "WIED" -- Z. 400 springt auf exakt dasselbe Ziel (880) wie Z. 420.
void CityController::_unhandled_input(Ref<InputEvent> event) {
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
    // Waehrend die fuenf Suchpunkte laufen (Z. 3200), fragt das Original
    // keine Taste ab. Der KERNAL merkt sie sich fuer danach (Nr. 537).
    if (_is_searching || _is_concentrating) {
        _typed_keys->push(event);
        return;
    }
    // Dasselbe waehrend der Warteschleife der Peep-Show-Luke (Z. 1114).
    if (_is_showing_peep_show) {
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
        case InputMode::KING_CONVERSATION: {
            _handle_king_conversation_input(event);
            _consume_input();
            break;
        }
        case InputMode::TRAINING_CONVERSATION: {
            _handle_training_conversation_input(event);
            _consume_input();
            break;
        }
        case InputMode::AWAITING_PAGE_KEY: {
            _handle_page_key_input(event);
            _consume_input();
            break;
        }
        case InputMode::HEALING_CONVERSATION: {
            _handle_healing_conversation_input(event);
            _consume_input();
            break;
        }
        case InputMode::INNKEEPER_CONVERSATION: {
            _handle_innkeeper_conversation_input(event);
            _consume_input();
            break;
        }
        case InputMode::HERBALIST_CONVERSATION: {
            _handle_herbalist_conversation_input(event);
            _consume_input();
            break;
        }
        case InputMode::OLD_SAILOR_CONVERSATION: {
            _handle_old_sailor_conversation_input(event);
            _consume_input();
            break;
        }
        case InputMode::PEEP_SHOW_CONVERSATION: {
            _handle_peep_show_conversation_input(event);
            _consume_input();
            break;
        }
        case InputMode::CITY_GATE_CONVERSATION: {
            _handle_city_gate_conversation_input(event);
            _consume_input();
            break;
        }
        case InputMode::GAMBLING_CONVERSATION: {
            _handle_gambling_conversation_input(event);
            _consume_input();
            break;
        }
        case InputMode::AWAITING_DELAY: {
            // Z. 5020/5080: waehrend der Warteschleife liest das Original
            // keine Taste -- der Tastendruck faellt ersatzlos weg.
            _consume_input();
            break;
        }
        case InputMode::NPC_KEYWORD_CONVERSATION: {
            _handle_npc_keyword_conversation_input(event);
            _consume_input();
            break;
        }
        case InputMode::AWAITING_TALK_DIRECTION: {
            _handle_talk_direction_input(event);
            _consume_input();
            break;
        }
        case InputMode::NON_COMBAT_MAGIC: {
            _handle_non_combat_spell_input(event);
            _consume_input();
            break;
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
            if (_is_spell_input(event)) {
                _start_non_combat_spell_conversation(SpellCastingService::CONTEXT_CITY, ""_s);
                _consume_input();
                return;
            }
            if (_is_outside_only_action(event)) {
                _reject_outside_only_action(
                    OUTSIDE_ONLY_ACTION_TEXTS()[KeyboardLayout::command_keycode(cast<InputEventKey>(event))].to<String>());
                _consume_input();
                return;
            }
            if (_is_search_input(event)) {
                _perform_search();
                _consume_input();
                return;
            }
            // Z. 190 `PRINT"WIE BITTE..?{13}":GOTO100` -- die Sammelantwort auf
            // jede uebrige Taste. Wortgleich in allen zehn Treibern mit
            // Stadtaufbau (`twnc`-`twnl`) und bis 2026-08-16 in keinem davon
            // gebaut: eine unbekannte Taste blieb stumm.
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

void CityController::_load_and_render() {
    if (_tile_layer == nullptr || _actor_layer == nullptr) {
        _show_error("CityController: TileLayer oder ActorLayer fehlt."_s);
        return;
    }
    if (!_catalog->load_default()) {
        _show_error(_catalog->last_error);
        return;
    }
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    _map_data = loader->load_city(city_id);
    _held_step->load_place(city_id);
    if (_map_data == nullptr) {
        _show_error(loader->last_error);
        return;
    }
    // Die Wartezeit je Suchpunkt haengt am Treiber dieser Stadt (Nr. 250).
    // Nur setzen, solange der Vorgabewert unveraendert dasteht -- wer
    // `search_dot_delay_seconds` vorher ausdruecklich gesetzt hat (Tests
    // mit `0.0`), behaelt seinen Wert.
    if (is_equal_approx(search_dot_delay_seconds, SEARCH_DOT_DELAY_SECONDS)) {
        search_dot_delay_seconds = search_dot_delay_for_city(city_id);
    }
    // Wasser-/Lava-Animation (siehe docs/water_lava_animation_implementation.md
    // Abschnitt 5): jede Stadt belegt seit tools/extract_city_water_lava_
    // animation.py 16 Atlaszeilen statt 1 (Basiszeile + Animationsframes),
    // dieselbe Zuordnung wie die Weltkarte (fuer alle 8 Staedte/Schloss
    // identisch gemessen).
    Ref<TileSet> tile_set = _renderer->build_tileset(
        _map_data->tile_size, CityTileCatalog::ATLAS_PATH, CityTileCatalog::TILE_COUNT, CityTileCatalog::ROWS_PER_CITY_BLOCK,
        MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS());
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
    _player->configure(_map_data, _resolve_start_position());
    _initialize_npc_runtime_states();
    _bind_status_panel(_get_game_state());
    // Z. 30 `GOTO100`: die Initialisierung endet im Rundenkopf, nicht in der
    // Eingabeschleife. Z. 100 laeuft also EINMAL, bevor die erste Taste
    // gelesen wird -- die NPCs ziehen bereits, und `SYS5440` zaehlt den Zug.
    // Erst Z. 105 druckt den Eingabecursor.
    //
    // In `twnd` steht hinter dem Sprung noch toter Code (`P(0)=40137:...`,
    // eine zufaellige NPC-Verteilung); die Wachen kommen tatsaechlich aus
    // den DATA-Zeilen, die Z. 6 einliest. Das vorangestellte `GOTO100` hat
    // den alten Weg abgeschaltet.
    _process_city_turn(CityTurnProcessor::ACTION_LOCATION_ENTERED);
    _draw();
    _update_status();
}

void CityController::_initialize_npc_runtime_states() {
    _npc_states.clear();
    for (Dictionary npc : _map_data->get_npc_spawns()) {
        Ref<CityNPCRuntimeState> state = make<CityNPCRuntimeState>();
        state->configure_from_spawn(_map_data->city_id, npc);
        _npc_states.append(state);
    }
    _map_data->set_npc_runtime_states(_npc_states);
}

Vector2i CityController::_resolve_start_position() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr && game_state->is_in_location() && game_state->current_area_id == _map_data->area_id) {
        if (_map_data->is_inside(game_state->player_local_position)) {
            return game_state->player_local_position;
        }
    }
    return _map_data->get_entry_position();
}

void CityController::_draw() {
    _renderer->draw(_tile_layer, _actor_layer, _map_data, _player->map_position, _catalog);
}

// Der Schrittklang am Ort (`twnd` Z. 6100, wortgleich in zwölf Treibern):
//
//   6100 POKES+4,0:POKES+5,16:POKES+1,12:POKES+4,129:GOTO100
//
// Dasselbe Rauschen wie der Weltkartenschritt zu Fuss (`twna` Z. 584), nur
// ohne `SYS6041` davor -- die Zeile nullt stattdessen selbst das Steuerbyte.
//
// HAENGT AM AUSGEFUEHRTEN SCHRITT, nicht an der Zugverarbeitung: Z. 214
// ("BLOCKIERT!") geht direkt nach Z. 100 zurueck und ist stumm, und alles
// andere im Ort (Reden, Warten, Suchen) laeuft gar nicht erst ueber 6100.
// Die Gespraechsklassen melden ortsspezifische Effekte als `Kind.EFFECT` an
// und kennen selbst kein Audio -- ausgefuehrt werden sie hier.
//
// Warum ein eigener Schritt und nicht einfach ein Aufruf beim Berechnen: das
// Original spielt solche Effekte NACH der Textausgabe. Wer sie im Moment der
// Berechnung ausloest, hoert sie mehrere Bildschirmzeilen zu frueh.
Ref<LocationDialogueRenderer> CityController::_make_step_renderer() {
    Ref<LocationDialogueRenderer> renderer = make<LocationDialogueRenderer>();
    renderer->effect_handler = method(this, &CityController::_play_dialogue_effect, "_play_dialogue_effect"_s);
    renderer->sound_loop_seconds = Callable(&OriginalAudioController::shared_current_loop_seconds);
    return renderer;
}

const Dictionary& CityController::TRAINING_SOUND_EVENTS() {
    static const Dictionary value = dict(
        {{"attack"_s, "training_attack_or_parry"_s},
         {"parry"_s, "training_attack_or_parry"_s},
         {"strength"_s, "training_strength"_s},
         {"dexterity"_s, "training_dexterity"_s},
         {"charisma"_s, "training_charisma"_s}});
    return value;
}

void CityController::_play_dialogue_effect(String effect_id) {
    if (StatusPanelHold::release(_get_game_state(), effect_id)) {
        return;
    }
    if (effect_id.begins_with(TrainingConversation::EFFECT_TRAINING_PREFIX)) {
        String stat = effect_id.substr(TrainingConversation::EFFECT_TRAINING_PREFIX.length());
        OriginalAudioController::play_shared_event(to_string(TRAINING_SOUND_EVENTS().get(stat, ""_s)));
        return;
    }
    if (effect_id == CityGateConversation::EFFECT_TOLL_PAID) {
        OriginalAudioController::play_shared_event("city_gate_toll_paid"_s);
    } else if (
        effect_id == HealingConversation::EFFECT_TREATMENT || effect_id == HealingConversation::EFFECT_TREATMENT_POISON
        || effect_id == HealingConversation::EFFECT_TREATMENT_VITALITY || effect_id == KingConversation::EFFECT_LEVEL_UP) {
        OriginalAudioController::play_shared_event(
            "healer_treatment"_s, HEALER_FLASH_VARIABLES().get(effect_id, Dictionary()).to<Dictionary>());
    } else if (effect_id == GamblingConversation::EFFECT_TABLE) {
        _run_gambling_table_command();
    } else if (effect_id == GamblingConversation::EFFECT_PAYOUT) {
        _gambling_conversation->pay_out();
        _emit_character_updated();
    } else if (effect_id == GamblingConversation::EFFECT_SHUFFLE) {
        OriginalAudioController::play_shared_event("gambling_cards_shuffled"_s);
    } else if (effect_id == GamblingConversation::EFFECT_CARD_DEALT) {
        OriginalAudioController::play_shared_event("gambling_card_dealt"_s);
    } else if (effect_id == GamblingConversation::EFFECT_CARD_REVEALED) {
        // Kein play_event_chain: zwischen Rueckseite (Z. 5020) und
        // Aufdecken (Z. 5060) liegen 0,315 s, und das Original schneidet
        // dort mit seinem zweiten SYS6041 selbst ab.
        OriginalAudioController::play_shared_event("gambling_card_revealed"_s);
    }
}

void CityController::_play_step_sound() {
    OriginalAudioController::play_shared_event("location_step"_s);
}

// ERGAENZT 2026-08-22 (zeilenweiser Abgleich `twnd` Z. 200-240): der
// Richtungsname fehlte hier ganz. Elf der sechzehn Ortstreiber drucken ihn,
// im Port hatten ihn nur Druidenhuette und Burg Fulgar -- siehe Abweichung
// Nr. 165.
void CityController::_handle_movement_input(Ref<InputEvent> event) {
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
        _process_city_turn(CityTurnProcessor::ACTION_PLAYER_MOVED);
        _draw();
    } else if (result == CityPlayerController::RESULT_EXIT_REACHED) {
        // Auch das ist ein ausgefuehrter Schritt: im Original springen ALLE
        // vier Bewegungszeilen nach Z. 6100, und erst die Hauptschleife
        // dahinter merkt, dass der Spieler auf dem Ausgang steht.
        _play_step_sound();
        _update_game_state_local_position();
        _process_city_turn(CityTurnProcessor::ACTION_EXIT_REACHED);
        _draw();
        // Z. 105 setzt den Cursor auf eine frische Zeile, bevor Z. 3300 mit
        // `{9D}  ` dessen Dreieck loescht und die Frage darunter schreibt.
        // Ohne diesen Schritt wuerde die Ausgangsfrage (ueber `_last_message`
        // und `show_message()`, das in-place ersetzt) den eben gedruckten
        // Richtungsnamen ueberschreiben.
        if (_ingame_screen != nullptr) {
            _ingame_screen->show_idle_cursor();
        }
        _start_exit_confirmation();
    } else if (result == CityPlayerController::RESULT_BLOCKED) {
        _process_city_turn(CityTurnProcessor::ACTION_PLAYER_BLOCKED);
        _draw();
        // Z. 214 `SYS5681:PRINT"{96}BLOCKIERT!{13}":SYS5681` -- eine eigene
        // hellrote Zeile und eine Leerzeile dahinter. Der Richtungsname
        // darueber bleibt stehen; bis 2026-08-22 hat `_update_status()` ihn
        // stattdessen mit `show_message()` ersetzt.
        if (_ingame_screen != nullptr) {
            _ingame_screen->append_message_line(IngameScreen::BLOCKED_MESSAGE_TEXT, IngameScreen::BLOCKED_MESSAGE_COLOR());
            _ingame_screen->push_blank_line();
        }
    }
    _update_status(true);
    _consume_input();
}

// Z. 100 ist der Rundenkopf, nicht bloss der Schleifenkopf: `GOSUB7` bewegt
// die NPCs und `SYS5440` erhoeht den einen Zugzaehler des Spiels. Der
// Zaehler haengt deshalb hier -- die Stadt zaehlt seit 2026-08-17 mit, siehe
// CityTurnProcessor.
void CityController::_process_city_turn(String action_type) {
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

// Die Ausgangsfrage, Zeile fuer Zeile nach `twnd` Z. 3300/3301
// (Abweichung Nr. 265, in beiden Auflagen zeichengleich):
//
//   3300 PRINT"{9D}  {13}":SYS5681:PRINT"{9E}MÖCHTEST DU{13}":SYS5681:PRINT"TRISDIC{13}
//   3301 SYS5681:PRINT"VERLASSEN?";:GOSUB970:IFU$="N"THENY=Y-1:GOTO100
//    970 PRINT" {05}{C7}{9D}";:POKE198,0
//
// Daraus dreierlei: `{9D}  {13}` macht aus der Cursorzeile eine LEERZEILE
// (Cursor links, zwei Leerzeichen darueber, Zeilenende), die Frage steht
// gelb (`{9E}`) darunter, und Z. 970 setzt den Cursor INLINE hinter
// "VERLASSEN? " -- dieselbe zweite Cursorform wie in Abweichung Nr. 244.
//
// Bis zum 2026-09-06 lief die Frage ueber `_last_message`/`show_message()`:
// die erste Zeile ersetzte den Cursor in-place (keine Leerzeile), und die
// Antwort landete in einer eigenen Zeile mit Dreieck statt hinter der Frage.
void CityController::_start_exit_confirmation() {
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

void CityController::_handle_exit_confirmation(Ref<InputEvent> event) {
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
    // Z. 3301 `IFU$="N"THENY=Y-1:GOTO100` -- der Rueckschritt kostet einen
    // ZWEITEN Zug (Abweichung Nr. 137). Der erste fiel schon beim Betreten
    // des Ausgangsfelds an (Z. 222 -> 6100 -> 100); erst danach prueft
    // Z. 105 `IFY=37GOTO3300` und stellt die Frage.
    _player->step_back_from_exit();
    _update_game_state_local_position();
    _input_mode = InputMode::MOVEMENT;
    if (_ingame_screen != nullptr) {
        // Z. 999 rueckt zweimal vor, der Zugkopf noch einmal (Nr. 470).
        _ingame_screen->push_blank_line();
    }
    _process_city_turn(CityTurnProcessor::ACTION_NON_MOVING_KEY);
    _draw();
    _update_status(true);
}

// Z. 240 (Abweichung Nr. 266): "KOMMUNIZIERE" haengt sich an die laufende
// Cursorzeile, darunter steht die gelbe Richtungsabfrage mit weissem Cursor.
// Dieselbe Umsetzung wie DruidCottageController._start_awaiting_talk_direction().
// Z. 279 `IFH=.THENPRINT"{96}KEINE ANTWORT!{13}":SYS5681:GOTO100`
// (Abweichung Nr. 266): eine eigene hellrote Zeile und eine Leerzeile
// dahinter -- genau wie "BLOCKIERT!" (Z. 214). Die Richtungszeile darueber
// ("` - RICHT.? NORD`") bleibt stehen.
//
// Bis zum 2026-09-06 lief das ueber `_last_message`/`show_message()`, und
// das ersetzt die unterste Zeile **in-place**: die Richtung verschwand,
// sobald die Antwort kam. Derselbe Fehler war fuer "BLOCKIERT!" schon am
// 2026-08-22 behoben worden.
void CityController::_show_no_answer() {
    _input_mode = InputMode::MOVEMENT;
    if (_ingame_screen == nullptr) {
        return;
    }
    _ingame_screen->append_message_line("KEINE ANTWORT!"_s, IngameScreen::BLOCKED_MESSAGE_COLOR());
    _ingame_screen->push_blank_line();
    // Nr. 310: `GOTO100` ist der Rundenkopf (siehe _answer_unknown_key()) --
    // die NPCs ziehen, der Zaehler laeuft, und Z. 105 setzt den Cursor. Am
    // G64-Original in Trisdic gemessen: `KEINE ANTWORT!` / leer / `▶`. Hier
    // fehlten Zug und Cursor; die naechste Ausgabe (`WIE BITTE..?`) schrieb
    // dadurch in die Leerzeile statt an einen Cursor.
    _process_city_turn(CityTurnProcessor::ACTION_NON_MOVING_KEY);
    _draw();
    _ingame_screen->show_idle_cursor();
    _round_timer->reset(WAIT_ORIGIN_ACTION);
}

// Abweichung Nr. 267: die Leerzeile zwischen Richtungsabfrage und Anrede.
//
//     260 J=PEEK(892+J):SYS5681:H=0:IFJ=21THENH=1
//     280 SYS5681:PRINT"{9F}DU SPRICHST{13}":SYS5681:IFH=1THENPRINT"EINE WACHE ";
//
// Z. 260 beendet die Richtungszeile mit `SYS5681`, Z. 280 schiebt einen
// ZWEITEN Umbruch davor -- dazwischen bleibt eine Zeile leer stehen. Das
// gilt fuer jeden Zweig, der Z. 260 verlaesst und mit einem eigenen
// `SYS5681` weiterdruckt; die Peep-Show-Luke (`twnj` Z. 277 -> Z. 1110
// `SYS5681:PRINT"{9E}WILLST DU EINE{13}"`) gehoert dazu.
//
// **Die Gegenprobe steht im selben Treiber:** Z. 279 (`KEINE ANTWORT!`)
// druckt OHNE eigenen Umbruch und steht deshalb direkt unter der
// Richtungszeile -- `_show_no_answer()` ruft das hier bewusst nicht.
//
// Zeichengleich in allen zwoelf Ortstreibern (`twnb`, `twnc`-`twnl`,
// `twno`) und in BEIDEN Auflagen (Referenz-`.prg` und G64 am 2026-09-06
// byteweise verglichen). Die Druidenhuette baut dieselbe Leerzeile schon
// seit Vergleich C in DruidCottageController._begin_conversation().
void CityController::_push_greeting_blank_line() {
    if (_ingame_screen != nullptr) {
        _ingame_screen->push_blank_line();
    }
}

void CityController::_start_awaiting_talk_direction() {
    _input_mode = InputMode::AWAITING_TALK_DIRECTION;
    _round_timer->reset(WAIT_ORIGIN_ACTION);
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(TALK_COMMAND_TEXT);
        _ingame_screen->show_input_prompt(TALK_DIRECTION_PROMPT, IngameScreen::PROMPT_COLOR());
    }
    _update_status();
}

void CityController::_handle_talk_direction_input(Ref<InputEvent> event) {
    Vector2i direction = _direction_from_input(event);
    if (direction == Vector2i::ZERO) {
        // Z. 254-257 pruefen genau vier Tasten; alles andere faellt in
        // Z. 258 durch ("NEIN"), es wird nicht verschluckt.
        Ref<InputEventKey> key_event = cast<InputEventKey>(event);
        if (key_event != nullptr && key_event->pressed && !key_event->echo
            && LocationDialogueRenderer::is_typed_key(KeyboardLayout::command_keycode(key_event))) {
            _abort_talk_direction();
        }
        return;
    }
    // Z. 254-257 haengen den abgekuerzten Richtungsnamen an die Abfrage
    // ("NORD"/"SÜD"/"WEST"/"OST"), nicht die vollen Bewegungsnamen.
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(TALK_DIRECTION_NAMES()[direction].to<String>());
    }
    Vector2i target = _player->map_position + direction;
    // Z. 277 (`IFJ=32GOTO1110`) faengt die Peep-Show-Luke ab, bevor die
    // Rollenzuweisung `H` ueberhaupt anlaeuft -- die Luke ist eine
    // Kartenkachel, kein NPC, und "DU SPRICHST ... AN." (Z. 280) entfaellt.
    if (PeepShowService::is_hatch(_map_data, target)) {
        _push_greeting_blank_line();
        _begin_peep_show_conversation();
        return;
    }
    Dictionary npc = _map_data->get_speaker_at(target, _player->map_position);
    _input_mode = InputMode::MOVEMENT;
    // Z. 279 `IFH=.THENPRINT"{96}KEINE ANTWORT!":SYS5681:GOTO100` --
    // das trifft NICHT nur ein leeres Zielfeld. Wer keine Rollennummer
    // bekommt, bekommt auch kein Gespraech: die beiden beweglichen
    // Figuren mit Kachel 17 stehen in keiner Bedingung der Zeilen
    // 260-278, und `interaction_supported: false` traegt genau das
    // (Abweichung Nr. 213). Bis zum 2026-08-28 oeffneten sie ein
    // vollstaendiges Schluesselwortgespraech.
    if (npc.is_empty() || !truthy(npc.get("interaction_supported"_s, true))) {
        _show_no_answer();
        return;
    }
    _push_greeting_blank_line();
    // Z. 297 `PRINT"AN.":IFPEEK(49352)GOTO1200`: ein eingetretener
    // Weltzustand kann das ganze Gespraech ersetzen, BEVOR die Rolle
    // ueberhaupt zaehlt -- in Mubrak nach dem Koenigsverrat. Deshalb steht
    // die Pruefung vor jedem Dienstleisterzweig; auch Heiler, Wirt und
    // Croupier verweigern dann das Gespraech.
    Ref<GameStateData> game_state_for_override = _get_game_state();
    if (game_state_for_override != nullptr
        && !LocationGreetingOverrideCatalog::get_override(_map_data->city_id, game_state_for_override->game_flag_state).is_empty()) {
        _begin_npc_keyword_conversation(npc);
        return;
    }
    // Z. 402 (`IFH=1ANDN$="STAD"GOTO1001`) bindet den Stadtzoll an die
    // ROLLE, nicht an die Position: jede Wache der Stadt nimmt das Geld.
    Ref<CityGateData> gate = CityGateCatalog::get_for_city(_map_data->city_id);
    if (gate != nullptr && to_string(npc.get("role"_s, ""_s)) == gate->guard_role) {
        _begin_city_gate_conversation(gate, to_string(npc.get("npc_id"_s, ""_s)));
        return;
    }
    String king_id = to_string(npc.get("king_id"_s, ""_s));
    if (!king_id.is_empty()) {
        _begin_king_conversation(king_id, to_string(npc.get("npc_id"_s, ""_s)));
        return;
    }
    String trainer_id = to_string(npc.get("trainer_id"_s, ""_s));
    if (!trainer_id.is_empty()) {
        _begin_training_conversation(trainer_id, to_string(npc.get("npc_id"_s, ""_s)));
        return;
    }
    String healer_id = to_string(npc.get("healer_id"_s, ""_s));
    if (!healer_id.is_empty()) {
        _begin_healing_conversation(healer_id, to_string(npc.get("npc_id"_s, ""_s)));
        return;
    }
    String innkeeper_id = to_string(npc.get("innkeeper_id"_s, ""_s));
    if (!innkeeper_id.is_empty()) {
        _begin_innkeeper_conversation(innkeeper_id, to_string(npc.get("npc_id"_s, ""_s)));
        return;
    }
    String herbalist_id = to_string(npc.get("herbalist_id"_s, ""_s));
    if (!herbalist_id.is_empty()) {
        _begin_herbalist_conversation(herbalist_id, to_string(npc.get("npc_id"_s, ""_s)));
        return;
    }
    String old_sailor_id = to_string(npc.get("old_sailor_id"_s, ""_s));
    if (!old_sailor_id.is_empty()) {
        _begin_old_sailor_conversation(old_sailor_id, to_string(npc.get("npc_id"_s, ""_s)));
        return;
    }
    // Z. 404/405: der Handel ist ein Zweig des gemeinsamen Verteilers, kein
    // eigenes Gespraech -- der NPC bekommt ihn in
    // _begin_npc_keyword_conversation() angehaengt und behaelt daneben
    // seine Questwoerter.
    _begin_npc_keyword_conversation(npc);
}

void CityController::_begin_king_conversation(String king_id, String npc_id) {
    Ref<KingData> king = KingCatalog::get_king(king_id);
    Ref<GameStateData> game_state = _get_game_state();
    if (king == nullptr || game_state == nullptr || game_state->character == nullptr) {
        _show_no_answer();
        return;
    }
    if (KingCatalog::get_king_for_npc(_map_data->city_id, npc_id) == nullptr) {
        _show_no_answer();
        return;
    }
    _king_conversation = make<KingConversation>(king, game_state->character, nullptr, game_state);
    _input_mode = InputMode::KING_CONVERSATION;
    _set_active_interaction(npc_id, true);
    _render_king_steps(_king_conversation->start());
    game_state->character_updated.emit(game_state->character);
}

void CityController::_begin_training_conversation(String trainer_id, String npc_id) {
    Ref<TrainerData> trainer = TrainerCatalog::get_trainer(trainer_id);
    Ref<GameStateData> game_state = _get_game_state();
    if (trainer == nullptr || game_state == nullptr || game_state->character == nullptr) {
        _show_no_answer();
        return;
    }
    if (TrainerCatalog::get_trainer_for_npc(_map_data->city_id, npc_id) == nullptr) {
        _show_no_answer();
        return;
    }
    _trainer_conversation = make<TrainingConversation>(trainer, game_state->character);
    _input_mode = InputMode::TRAINING_CONVERSATION;
    _set_active_interaction(npc_id, true);
    _render_training_steps(_trainer_conversation->start());
    game_state->character_updated.emit(game_state->character);
}

void CityController::_begin_healing_conversation(String healer_id, String npc_id) {
    Ref<HealerData> healer = HealerCatalog::get_healer(healer_id);
    Ref<GameStateData> game_state = _get_game_state();
    if (healer == nullptr || game_state == nullptr || game_state->character == nullptr) {
        _show_no_answer();
        return;
    }
    if (HealerCatalog::get_healer_for_npc(_map_data->city_id, npc_id) == nullptr) {
        _show_no_answer();
        return;
    }
    _healing_conversation = make<HealingConversation>(healer, game_state->character);
    _input_mode = InputMode::HEALING_CONVERSATION;
    _set_active_interaction(npc_id, true);
    _render_healing_steps(_healing_conversation->start());
    game_state->character_updated.emit(game_state->character);
}

void CityController::_begin_innkeeper_conversation(String innkeeper_id, String npc_id) {
    Ref<InnkeeperData> innkeeper = InnkeeperCatalog::get_innkeeper(innkeeper_id);
    Ref<GameStateData> game_state = _get_game_state();
    if (innkeeper == nullptr || game_state == nullptr || game_state->character == nullptr) {
        _show_no_answer();
        return;
    }
    if (InnkeeperCatalog::get_innkeeper_for_npc(_map_data->city_id, npc_id) == nullptr) {
        _show_no_answer();
        return;
    }
    _innkeeper_conversation = make<InnkeeperConversation>(innkeeper, game_state->character, game_state);
    _input_mode = InputMode::INNKEEPER_CONVERSATION;
    _set_active_interaction(npc_id, true);
    _render_innkeeper_steps(_innkeeper_conversation->start());
    game_state->character_updated.emit(game_state->character);
}

// Kraeuterfrau/Ingredienzienhandel (siehe
// docs/ingredient_sources_analysis.md). Laeuft wie jeder Stadt-NPC ueber
// den gemeinsamen Schluesselwort-Prompt; `KRAE` startet den Handel, der
// dann zwei weitere Eingabearten kennt: die Warenauswahl A-D (Z. 2106) und
// die J/N-Gates (Z. 2100/2120).
void CityController::_begin_herbalist_conversation(String herbalist_id, String npc_id) {
    Ref<HerbalistData> herbalist = HerbalistCatalog::get_by_id(herbalist_id);
    Ref<GameStateData> game_state = _get_game_state();
    if (herbalist == nullptr || game_state == nullptr || game_state->character == nullptr) {
        _show_no_answer();
        return;
    }
    _herbalist_conversation = make<HerbalistConversation>();
    _herbalist_conversation->character_override = game_state->character;
    // Fuer den Rueckfallweg in den Verteiler (Abweichung Nr. 149):
    // HerbalistData kennt nur die Stadt, nicht den NPC.
    _herbalist_conversation->npc_id_override = npc_id;
    _input_mode = InputMode::HERBALIST_CONVERSATION;
    _set_active_interaction(npc_id, true);
    _render_herbalist_steps(_herbalist_conversation->start(herbalist));
    game_state->character_updated.emit(game_state->character);
}

void CityController::_handle_herbalist_conversation_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    if (_herbalist_conversation == nullptr) {
        _input_mode = InputMode::MOVEMENT;
        return;
    }
    switch (_herbalist_conversation->mode) {
        case HerbalistConversation::Mode::MAGIC_CONFIRM:
        case HerbalistConversation::Mode::PURCHASE_CONFIRM:
        case HerbalistConversation::Mode::DOMICK_OFFER:
        case HerbalistConversation::Mode::DOMICK_PAY: {
            String answer = _step_renderer->accepted_letter(KeyboardLayout::command_keycode(key_event));
            if (answer.is_empty()) {
                return;
            }
            _render_herbalist_steps(_herbalist_conversation->handle_yes_no(answer == "J"_s));
            break;
        }
        case HerbalistConversation::Mode::CHOOSE_ITEM: {
            // Z. 2106 nimmt JEDE Taste an; Z. 2107 schickt alles ausserhalb
            // A-D per `GOTO2025` in die Absage. Der frueher hier stehende
            // Kommentar ("alles andere ignoriert das Original") las nur die
            // GET-Zeile, nicht die Pruefzeile dahinter.
            if (!LocationDialogueRenderer::is_typed_key(KeyboardLayout::command_keycode(key_event))) {
                return;
            }
            _render_herbalist_steps(
                _herbalist_conversation->handle_item_letter(_step_renderer->accepted_letter(KeyboardLayout::command_keycode(key_event))));
            break;
        }
        default: {
            if (key_event->physical_keycode == KEY_BACKSPACE) {
                _herbalist_conversation->handle_backspace();
                _redraw_herbalist_keyword_input();
            } else if (key_event->physical_keycode == KEY_ENTER || key_event->physical_keycode == KEY_KP_ENTER) {
                // Z. 910 kehrt aus `GOSUB900` zurueck wie Z. 930 -- und Z. 400
                // wuerfelt danach genauso (Nr. 214.8.5).
                if (_keyword_abort->should_abort_on_farewell(_herbalist_conversation->can_say_farewell())) {
                    _render_herbalist_steps(_herbalist_conversation->abort_farewell());
                } else {
                    _render_herbalist_steps(_herbalist_conversation->handle_enter());
                }
            } else {
                String letter = _letter_from_key_event(key_event);
                if (!letter.is_empty()) {
                    // Z. 930 steht VOR Z. 400: der vierte Buchstabe wird noch
                    // gedruckt (`PRINTU$`), erst dahinter wuerfelt Z. 400 den
                    // Abbruch. Das Neuzeichnen gehoert deshalb vor den Wurf.
                    if (_herbalist_conversation->input_buffer.length() < 4) {
                        _redraw_herbalist_keyword_input(letter);
                    }
                    if (_keyword_abort->should_abort(_herbalist_conversation->input_buffer.length())) {
                        _render_herbalist_steps(_herbalist_conversation->abort());
                    } else {
                        _render_herbalist_steps(_herbalist_conversation->handle_letter(letter));
                    }
                }
            }
            break;
        }
    }
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr && game_state->character != nullptr) {
        game_state->character_updated.emit(game_state->character);
    }
    _after_herbalist_conversation_step();
}

void CityController::_redraw_herbalist_keyword_input(String extra_letter) {
    if (_herbalist_conversation == nullptr) {
        return;
    }
    _redraw_keyword_input(_herbalist_conversation->input_buffer, extra_letter);
}

void CityController::_after_herbalist_conversation_step() {
    if (_herbalist_conversation != nullptr && !_herbalist_conversation->is_active() && _pending_steps.is_empty()) {
        _herbalist_conversation = nullptr;
        _input_mode = InputMode::MOVEMENT;
        _clear_active_interaction();
        _process_city_turn(CityTurnProcessor::ACTION_DIALOG_ENDED);
        _draw();
        if (_ingame_screen != nullptr) {
            _ingame_screen->show_idle_cursor();
        }
    }
    _update_status();
    _update_debug_text();
}

// Alter Seebaer in Thorwal (siehe
// docs/old_sailor_sextant_purchase_analysis.md). Laeuft wie jeder Stadt-NPC
// ueber den gemeinsamen Schluesselwort-Prompt; `SEEM` oeffnet die Kette aus
// Bierrunde und Sextantenkauf mit ihren sechs J/N-Gates.
void CityController::_begin_old_sailor_conversation(String old_sailor_id, String npc_id) {
    Ref<OldSailorData> old_sailor = OldSailorCatalog::get_by_id(old_sailor_id);
    Ref<GameStateData> game_state = _get_game_state();
    if (old_sailor == nullptr || game_state == nullptr || game_state->character == nullptr) {
        _show_no_answer();
        return;
    }
    if (OldSailorCatalog::get_for_npc(_map_data->city_id, npc_id) == nullptr) {
        _show_no_answer();
        return;
    }
    _old_sailor_conversation = make<OldSailorConversation>();
    _old_sailor_conversation->character_override = game_state->character;
    _old_sailor_conversation->flag_state_override = game_state->game_flag_state;
    _input_mode = InputMode::OLD_SAILOR_CONVERSATION;
    _set_active_interaction(npc_id, true);
    _render_old_sailor_steps(_old_sailor_conversation->start(old_sailor));
    game_state->character_updated.emit(game_state->character);
}

void CityController::_handle_old_sailor_conversation_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    if (_old_sailor_conversation == nullptr) {
        _input_mode = InputMode::MOVEMENT;
        return;
    }
    if (_old_sailor_conversation->mode == OldSailorConversation::Mode::KEYWORD_INPUT) {
        if (key_event->physical_keycode == KEY_BACKSPACE) {
            _old_sailor_conversation->handle_backspace();
            _redraw_old_sailor_keyword_input();
        } else if (key_event->physical_keycode == KEY_ENTER || key_event->physical_keycode == KEY_KP_ENTER) {
            // Z. 910 kehrt aus `GOSUB900` zurueck wie Z. 930 -- und Z. 400
            // wuerfelt danach genauso (Nr. 214.8.5).
            if (_keyword_abort->should_abort_on_farewell(_old_sailor_conversation->can_say_farewell())) {
                _render_old_sailor_steps(_old_sailor_conversation->abort_farewell());
            } else {
                _render_old_sailor_steps(_old_sailor_conversation->handle_enter());
            }
        } else {
            String letter = _letter_from_key_event(key_event);
            if (!letter.is_empty()) {
                // Z. 930 vor Z. 400 -- siehe _handle_herbalist_conversation_input().
                if (_old_sailor_conversation->input_buffer.length() < 4) {
                    _redraw_old_sailor_keyword_input(letter);
                }
                if (_keyword_abort->should_abort(_old_sailor_conversation->input_buffer.length())) {
                    _render_old_sailor_steps(_old_sailor_conversation->abort());
                } else {
                    _render_old_sailor_steps(_old_sailor_conversation->handle_letter(letter));
                }
            }
        }
    } else if (_old_sailor_conversation->mode != OldSailorConversation::Mode::CLOSED) {
        // Alle sechs Gates sind J/N-Abfragen (GOSUB970).
        String answer = _step_renderer->accepted_letter(KeyboardLayout::command_keycode(key_event));
        if (answer.is_empty()) {
            return;
        }
        _render_old_sailor_steps(_old_sailor_conversation->handle_yes_no(answer == "J"_s));
    }
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr && game_state->character != nullptr) {
        game_state->character_updated.emit(game_state->character);
    }
    _after_old_sailor_conversation_step();
}

void CityController::_redraw_old_sailor_keyword_input(String extra_letter) {
    if (_old_sailor_conversation == nullptr) {
        return;
    }
    _redraw_keyword_input(_old_sailor_conversation->input_buffer, extra_letter);
}

void CityController::_after_old_sailor_conversation_step() {
    if (_old_sailor_conversation != nullptr && !_old_sailor_conversation->is_active() && _pending_steps.is_empty()) {
        _old_sailor_conversation = nullptr;
        _input_mode = InputMode::MOVEMENT;
        _clear_active_interaction();
        _process_city_turn(CityTurnProcessor::ACTION_DIALOG_ENDED);
        _draw();
        if (_ingame_screen != nullptr) {
            _ingame_screen->show_idle_cursor();
        }
    }
    _update_status();
    _update_debug_text();
}

// Z. 402/1001: das Gespraech mit einer Wache. Der Zoll haengt am
// Schluesselwort STAD; alle uebrigen Antworten sind die des gemeinsamen
// Rahmens (siehe CityGateConversation).
void CityController::_begin_city_gate_conversation(Ref<CityGateData> gate, String npc_id) {
    Ref<GameStateData> game_state = _get_game_state();
    if (gate == nullptr || game_state == nullptr || game_state->character == nullptr) {
        _show_no_answer();
        return;
    }
    _city_gate_conversation = make<CityGateConversation>();
    _city_gate_conversation->character_override = game_state->character;
    // Z. 1002 prueft den Kartenzustand, nicht ein Flag -- die Konversation
    // braucht deshalb die Karte selbst.
    _city_gate_conversation->map_data = _map_data;
    _input_mode = InputMode::CITY_GATE_CONVERSATION;
    _set_active_interaction(npc_id, true);
    _render_city_gate_steps(_city_gate_conversation->start(gate));
    game_state->character_updated.emit(game_state->character);
}

void CityController::_render_city_gate_steps(TypedArray<Ref<LocationDialogueStep>> steps) {
    _render_steps(steps, InputMode::CITY_GATE_CONVERSATION);
}

void CityController::_handle_city_gate_conversation_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    if (_city_gate_conversation == nullptr) {
        _input_mode = InputMode::MOVEMENT;
        return;
    }
    if (_city_gate_conversation->mode == CityGateConversation::Mode::KEYWORD_INPUT) {
        if (key_event->physical_keycode == KEY_BACKSPACE) {
            _city_gate_conversation->handle_backspace();
            _redraw_city_gate_keyword_input();
        } else if (key_event->physical_keycode == KEY_ENTER || key_event->physical_keycode == KEY_KP_ENTER) {
            // Z. 910 kehrt aus `GOSUB900` zurueck wie Z. 930 -- und Z. 400
            // wuerfelt danach genauso (Nr. 214.8.5).
            if (_keyword_abort->should_abort_on_farewell(_city_gate_conversation->can_say_farewell())) {
                _render_city_gate_steps(_city_gate_conversation->abort_farewell());
            } else {
                _render_city_gate_steps(_city_gate_conversation->handle_enter());
            }
        } else {
            String letter = _letter_from_key_event(key_event);
            if (!letter.is_empty()) {
                // Z. 930 vor Z. 400 -- siehe _handle_herbalist_conversation_input().
                if (_city_gate_conversation->input_buffer.length() < 4) {
                    _redraw_city_gate_keyword_input(letter);
                }
                if (_keyword_abort->should_abort(_city_gate_conversation->input_buffer.length())) {
                    _render_city_gate_steps(_city_gate_conversation->abort());
                } else {
                    _render_city_gate_steps(_city_gate_conversation->handle_letter(letter));
                }
            }
        }
    } else if (_city_gate_conversation->mode != CityGateConversation::Mode::CLOSED) {
        // Alle drei Gates sind J/N-Abfragen (GOSUB970).
        String answer = _step_renderer->accepted_letter(KeyboardLayout::command_keycode(key_event));
        if (answer.is_empty()) {
            return;
        }
        _render_city_gate_steps(_city_gate_conversation->handle_yes_no(answer == "J"_s));
    }
    if (_city_gate_conversation->consume_gate_grant()) {
        _open_city_gate();
    }
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr && game_state->character != nullptr) {
        game_state->character_updated.emit(game_state->character);
    }
    _after_city_gate_conversation_step();
}

void CityController::_redraw_city_gate_keyword_input(String extra_letter) {
    if (_city_gate_conversation == nullptr) {
        return;
    }
    _redraw_keyword_input(_city_gate_conversation->input_buffer, extra_letter);
}

// Z. 1010: die vier POKEs. Der Dienst zieht Tiles, Begehbarkeit und die
// beiden Wachen-NPCs gemeinsam nach.
void CityController::_open_city_gate() {
    if (_map_data == nullptr || _city_gate_conversation == nullptr) {
        return;
    }
    Ref<CityGateService::Result> result = CityGateService::open(_city_gate_conversation->gate, _map_data, _npc_states);
    if (!result->applied) {
        push_error("CityGateService: Tor konnte nicht geoeffnet werden (%s)."_s % result->blocked_reason);
        return;
    }
    _map_data->set_npc_runtime_states(_npc_states);
}

void CityController::_after_city_gate_conversation_step() {
    if (_city_gate_conversation != nullptr && !_city_gate_conversation->is_active() && _pending_steps.is_empty()) {
        _city_gate_conversation = nullptr;
        _input_mode = InputMode::MOVEMENT;
        _clear_active_interaction();
        _process_city_turn(CityTurnProcessor::ACTION_DIALOG_ENDED);
        _draw();
        if (_ingame_screen != nullptr) {
            _ingame_screen->show_idle_cursor();
        }
    }
    _update_status();
    _update_debug_text();
}

// Z. 1110: das Ansprechen einer Luke fuehrt sofort auf die Muenzfrage --
// ohne Sprecherkopfzeile, ohne Schluesselwortabfrage.
void CityController::_begin_peep_show_conversation() {
    _peep_show_conversation = make<PeepShowConversation>();
    _input_mode = InputMode::PEEP_SHOW_CONVERSATION;
    _render_peep_show_steps(_peep_show_conversation->start());
}

void CityController::_render_peep_show_steps(TypedArray<Ref<LocationDialogueStep>> steps) {
    _render_steps(steps, InputMode::PEEP_SHOW_CONVERSATION);
}

// Genau ein J/N-Gate (Z. 1111). Danach entweder kommentarlos zurueck oder
// der eine bezahlte Bildaufbau.
Task<void> CityController::_handle_peep_show_conversation_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        co_return;
    }
    if (_peep_show_conversation == nullptr) {
        co_return;
    }
    String answer = _step_renderer->accepted_letter(KeyboardLayout::command_keycode(key_event));
    if (answer.is_empty()) {
        co_return;
    }
    _render_peep_show_steps(_peep_show_conversation->handle_yes_no(answer == "J"_s));
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr && game_state->character != nullptr) {
        game_state->character_updated.emit(game_state->character);
    }
    if (_peep_show_conversation->consume_view_grant()) {
        co_await _show_peep_show_view();
    }
    _after_peep_show_conversation_step();
}

// Z. 1112-1114: drei Wandfelder auf, EIN Bildaufbau, Felder sofort wieder
// zu -- stehen bleibt nur das bereits gezeichnete Bild. Die Sichtlinie
// rechnet dabei von selbst richtig, weil sie die Kartenwerte liest (siehe
// PeepShowService).
Task<void> CityController::_show_peep_show_view() {
    if (_map_data == nullptr) {
        co_return;
    }
    TypedArray<Vector2i> opened = PeepShowService::opened_positions(_player->map_position.x);
    TypedArray<Int> previous;
    for (Vector2i position : opened) {
        if (!_map_data->is_inside(position)) {
            previous.append(-1);
            continue;
        }
        previous.append(_map_data->get_tile(position));
        _map_data->set_tile(position, PeepShowService::OPEN_TILE_VALUE);
    }
    _draw();
    for (Int index = 0, index_end = opened.size(); index < index_end; ++index) {
        if (previous[index] >= 0) {
            _map_data->set_tile(opened[index], previous[index]);
        }
    }
    if (peep_show_view_seconds > 0.0) {
        _is_showing_peep_show = true;
        co_await get_tree()->create_timer(peep_show_view_seconds)->timeout;
        _is_showing_peep_show = false;
        if (!is_inside_tree()) {
            co_return;
        }
    }
    // Erst jetzt schliesst sich die Kabine auch im Bild (Z. 1114 `GOTO100`).
    _draw();
}

// Z. 440 `IFH=8ANDN$="SPIE"GOTO4010`. Erreichbar ausschliesslich ueber die
// Schluesselwortabfrage -- der Croupier ist sonst ein gewoehnlicher
// Gespraechspartner (CROU, NAME, BERU, WIED laufen weiter ueber
// NpcKeywordConversation).
void CityController::_begin_gambling_conversation(String npc_id) {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr) {
        _show_no_answer();
        return;
    }
    _set_active_interaction(npc_id, true);
    _gambling_conversation = make<GamblingConversation>();
    _gambling_conversation->character_override = game_state->character;
    _ensure_gambling_table();
    _input_mode = InputMode::GAMBLING_CONVERSATION;
    _render_gambling_steps(_gambling_conversation->start());
}

// Der Tisch haengt im Meldungsbereich und scrollt mit ihm -- im Original
// sind die Karten Fensterinhalt (siehe GamblingTableView).
void CityController::_ensure_gambling_table() {
    if (_gambling_table != nullptr && is_instance_valid(_gambling_table)) {
        return;
    }
    if (_ingame_screen == nullptr) {
        return;
    }
    Ref<Control> container = _ingame_screen->get_message_area_container();
    if (container == nullptr) {
        return;
    }
    _gambling_table = make<GamblingTableView>();
    _gambling_table->name = "GamblingTable"_s;
    _gambling_table->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
    _gambling_table->z_index = TABLET_PICTURE_Z_INDEX;
    container->add_child(_gambling_table);
    if (!_ingame_screen->message_log_scrolled.is_connected(
            method(_gambling_table, &GamblingTableView::_on_message_log_scrolled, "_on_message_log_scrolled"_s))) {
        _ingame_screen->message_log_scrolled.connect(
            method(_gambling_table, &GamblingTableView::_on_message_log_scrolled, "_on_message_log_scrolled"_s));
    }
}

void CityController::_clear_gambling_table() {
    if (_gambling_table != nullptr && is_instance_valid(_gambling_table)) {
        if (_ingame_screen != nullptr
            && _ingame_screen->message_log_scrolled.is_connected(
                method(_gambling_table, &GamblingTableView::_on_message_log_scrolled, "_on_message_log_scrolled"_s))) {
            _ingame_screen->message_log_scrolled.disconnect(
                method(_gambling_table, &GamblingTableView::_on_message_log_scrolled, "_on_message_log_scrolled"_s));
        }
        _gambling_table->queue_free();
    }
    _gambling_table = nullptr;
}

void CityController::_render_gambling_steps(TypedArray<Ref<LocationDialogueStep>> steps) {
    _render_steps(steps, InputMode::GAMBLING_CONVERSATION);
}

// Z. 4110/4210/4220/4420 sind J/N-Fragen, Z. 4122/4126 nehmen Ziffern --
// welches gerade dran ist, weiss die Gespraechsklasse selbst.
void CityController::_handle_gambling_conversation_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    if (_gambling_conversation == nullptr) {
        return;
    }
    if (_gambling_conversation->state->mode == GamblingConversationState::Mode::BET_INPUT) {
        String digit = _digit_from_key_event(key_event);
        if (digit.is_empty()) {
            return;
        }
        _render_gambling_steps(_gambling_conversation->handle_digit(digit));
        _after_gambling_conversation_step();
        return;
    }
    String answer = _step_renderer->accepted_letter(KeyboardLayout::command_keycode(key_event));
    if (answer.is_empty()) {
        return;
    }
    _render_gambling_steps(_gambling_conversation->handle_yes_no(answer == "J"_s));
    _after_gambling_conversation_step();
}

void CityController::_after_gambling_conversation_step() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr && game_state->character != nullptr) {
        // Z. 4130/4520 rufen beide GOSUB9004, und das faellt in die
        // Statusanzeige ab Z. 10000 -- der Goldstand steht sofort neu da.
        game_state->character_updated.emit(game_state->character);
    }
    if (_gambling_conversation != nullptr && !_gambling_conversation->is_active() && _pending_steps.is_empty()) {
        _gambling_conversation = nullptr;
        _clear_gambling_table();
        _clear_active_interaction();
        _input_mode = InputMode::MOVEMENT;
        // Z. 898 `GOTO100`: die beweglichen Figuren ziehen einen Schritt.
        _process_city_turn(CityTurnProcessor::ACTION_DIALOG_ENDED);
        _draw();
        if (_ingame_screen != nullptr) {
            _ingame_screen->show_idle_cursor();
        }
    }
    _update_status();
    _update_debug_text();
}

// Fuehrt eine Tischanweisung aus (EFFECT_TABLE). Die Reihenfolge steht in
// GamblingConversationState.table_commands -- bewusst eine Warteschlange
// und kein Blick in den Endzustand, weil zwischen zwei Anweisungen eine
// gemessene Pause liegen kann.
void CityController::_run_gambling_table_command() {
    if (_gambling_conversation == nullptr) {
        return;
    }
    Dictionary command = _gambling_conversation->state->take_table_command();
    if (command.is_empty()) {
        return;
    }
    const String subject = to_string(command.get("kind"_s, ""_s));
    if (subject == "reset"_s) {
        _ensure_gambling_table();
        if (_gambling_table != nullptr) {
            _gambling_table->reset_table();
        }
    } else if (subject == "line"_s) {
        if (_ingame_screen != nullptr) {
            _ingame_screen->set_message_log_line(
                to_int(command.get("index"_s, 0)), to_string(command.get("text"_s, ""_s)),
                LocationDialogueRenderer::color_for_role(to_int(command.get("role"_s, 0))));
            if (to_int(command.get("digit_placeholder"_s, -1)) >= 0) {
                _ingame_screen->mark_line_as_digit_field(
                    to_int(command.get("index"_s, 0)), to_int(command.get("digit_field_start"_s, 0)),
                    to_int(command.get("digit_placeholder"_s, 0)),
                    LocationDialogueRenderer::color_for_role(to_int(command.get("role"_s, 0))));
            }
        }
    } else if (subject == "card"_s) {
        _ensure_gambling_table();
        if (_gambling_table == nullptr) {
            return;
        }
        Int side = to_int(command.get("side"_s, 0));
        Int index = to_int(command.get("index"_s, 0));
        Array cards = side == GamblingConversation::Side::PLAYER ? _gambling_conversation->state->player_cards
                                                                 : _gambling_conversation->state->dealer_cards;
        if (index < 0 || index >= cards.size()) {
            return;
        }
        Ref<GamblingCard> card = cards[index].to<GamblingCard>();
        _gambling_table->place_card(side, index, card->value, card->pip_color, truthy(command.get("face_up"_s, false)));
    }
}

void CityController::_after_peep_show_conversation_step() {
    if (_peep_show_conversation != nullptr && !_peep_show_conversation->is_active() && _pending_steps.is_empty()) {
        _peep_show_conversation = nullptr;
        _input_mode = InputMode::MOVEMENT;
        // Z. 1111/1114 springen beide auf 100 zurueck, und Z. 100 enthaelt
        // `GOSUB7` -- die beweglichen Figuren ziehen also einen Schritt.
        _process_city_turn(CityTurnProcessor::ACTION_DIALOG_ENDED);
        _draw();
        if (_ingame_screen != nullptr) {
            _ingame_screen->show_idle_cursor();
        }
    }
    _update_status();
    _update_debug_text();
}

// Generischer Rueckfallpfad fuer jeden NPC ohne eigene Dienstleister-Klasse
// (Haendler/Koenig/Trainer/Heiler/Gastwirt). Original: JEDER NPC beantwortet
// "K + Richtung" mit "DEIN BEGEHR?" und dem zentralen Vierbuchstaben-
// Schluesselwortsystem; nur belegte Keywords haben eine Wirkung, alles
// andere faellt auf "DAZU KANN ICH DIR NICHTS SAGEN." zurueck (siehe
// KeywordInteractionService.interact()). Ersetzt die vorherige
// "NICHT IMPLEMENTIERT."-Platzhalterantwort.
void CityController::_begin_npc_keyword_conversation(Dictionary npc) {
    Ref<GameStateData> game_state = _get_game_state();
    String npc_id = to_string(npc.get("npc_id"_s, ""_s));
    if (game_state == nullptr || game_state->character == nullptr || npc_id.is_empty()) {
        _show_no_answer();
        return;
    }
    String display_name = to_string(npc.get("display_name"_s, ""_s));
    // GOSUB800: Rollenname und Geschlecht der Kopfzeile stehen in den
    // Stadtdaten (Z. 801-817 bzw. Z. 897 des jeweiligen Treibers).
    TypedArray<String> speaker_header;
    for (Variant line : each<Variant>(npc.get("speaker_header"_s, Array()))) {
        speaker_header.append(to_string(line));
    }
    // Z. 280-297: die Anrede nennt die ROLLE, nicht den Namen. Fehlt sie in
    // den Ortsdaten, faellt NpcKeywordConversation auf den Anzeigenamen
    // zurueck (siehe dortige _greeting_lines()).
    TypedArray<String> greeting_lines;
    for (Variant line : each<Variant>(npc.get("greeting_lines"_s, Array()))) {
        greeting_lines.append(to_string(line));
    }
    _npc_keyword_conversation = make<NpcKeywordConversation>(
        npc_id, _map_data->city_id, display_name, game_state->character, game_state, speaker_header,
        truthy(npc.get("speaker_is_female"_s, false)), greeting_lines);
    // Z. 404/405: Ruestungsmacher (H=2) und Waffenschmied (H=3) jeder Stadt
    // beantworten zusaetzlich RUES bzw. WAFF mit dem Kauf-/Verkaufsablauf.
    String merchant_id = to_string(npc.get("merchant_id"_s, ""_s));
    if (!merchant_id.is_empty()) {
        Ref<MerchantData> merchant = MerchantCatalog::get_merchant(merchant_id);
        if (merchant != nullptr) {
            _npc_keyword_conversation->attach_merchant(merchant);
        }
    }
    _input_mode = InputMode::NPC_KEYWORD_CONVERSATION;
    _set_active_interaction(npc_id, true);
    _render_npc_keyword_steps(_npc_keyword_conversation->start());
}

// Zwei Eingabearten: die J/N-Frage nach Mubrak (Z. 2002) und die
// Schluesselworteingabe. Die Koordinateneingabe (Z. 2900-2910) laeuft
// ueber denselben Buchstabenpfad, hat aber einen eigenen Puffer.
void CityController::_handle_king_conversation_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    if (_king_conversation->state->mode == KingConversationState::Mode::MUBRAK_CONFIRM) {
        String answer = _step_renderer->accepted_letter(KeyboardLayout::command_keycode(key_event));
        if (answer.is_empty()) {
            return;
        }
        _render_king_steps(_king_conversation->handle_yes_no(answer == "J"_s));
        _after_king_conversation_step();
        return;
    }
    if (key_event->physical_keycode == KEY_BACKSPACE) {
        _king_conversation->handle_backspace();
        _redraw_king_keyword_input();
    } else if (key_event->physical_keycode == KEY_ENTER || key_event->physical_keycode == KEY_KP_ENTER) {
        // Z. 910 kehrt aus `GOSUB900` zurueck wie Z. 930 -- und Z. 400
        // wuerfelt danach genauso (Nr. 214.8.5).
        if (_keyword_abort->should_abort_on_farewell(_king_conversation->can_say_farewell())) {
            _render_king_steps(_king_conversation->abort_farewell());
        } else {
            _render_king_steps(_king_conversation->handle_enter());
        }
    } else {
        String letter = _letter_from_key_event(key_event);
        if (!letter.is_empty()) {
            bool in_coordinates = _king_conversation->state->mode == KingConversationState::Mode::MUBRAK_COORDINATES;
            // Z. 930 vor Z. 400 -- siehe _handle_herbalist_conversation_input().
            if (!in_coordinates && _king_conversation->input_buffer.length() < 4) {
                _redraw_king_keyword_input(letter);
            }
            if (!in_coordinates && _keyword_abort->should_abort(_king_conversation->input_buffer.length())) {
                _render_king_steps(_king_conversation->abort());
            } else {
                _render_king_steps(_king_conversation->handle_letter(letter));
            }
        }
    }
    _after_king_conversation_step();
}

void CityController::_redraw_king_keyword_input(String extra_letter) {
    if (_king_conversation == nullptr) {
        return;
    }
    _redraw_keyword_input(_king_conversation->input_buffer, extra_letter);
}

void CityController::_after_king_conversation_step() {
    if (_king_conversation != nullptr && !_king_conversation->is_active && _pending_steps.is_empty()) {
        _input_mode = InputMode::MOVEMENT;
        _clear_active_interaction();
        _process_city_turn(CityTurnProcessor::ACTION_DIALOG_ENDED);
        _draw();
        if (_ingame_screen != nullptr) {
            _ingame_screen->show_idle_cursor();
        }
    }
    _update_debug_text();
}

// Original hat fuer ATOR keine J/N-Bestaetigung (Auswahl von "ANGR"/"VERT"
// ist selbst die Bestaetigung), fuer die vier allgemeinen Trainer und
// JIOVANs vorgeschaltete Fangfrage schon -- TrainingConversationState.Mode
// entscheidet, siehe scripts/training/training_conversation.gd.
void CityController::_handle_training_conversation_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    Int mode = _trainer_conversation->state->mode;
    if (mode == TrainingConversationState::Mode::QUALIFIER_CONFIRM || mode == TrainingConversationState::Mode::TRAINING_CONFIRM) {
        String answer = _step_renderer->accepted_letter(KeyboardLayout::command_keycode(key_event));
        if (answer.is_empty()) {
            return;
        }
        _render_training_steps(_trainer_conversation->handle_yes_no(answer == "J"_s));
        _emit_character_updated();
        _after_training_conversation_step();
        return;
    }
    if (key_event->physical_keycode == KEY_BACKSPACE) {
        _trainer_conversation->handle_backspace();
        _redraw_training_keyword_input();
    } else if (key_event->physical_keycode == KEY_ENTER || key_event->physical_keycode == KEY_KP_ENTER) {
        // Z. 910 kehrt aus `GOSUB900` zurueck wie Z. 930 -- und Z. 400
        // wuerfelt danach genauso (Nr. 214.8.5).
        if (_keyword_abort->should_abort_on_farewell(_trainer_conversation->can_say_farewell())) {
            _render_training_steps(_trainer_conversation->abort_farewell());
        } else {
            _render_training_steps(_trainer_conversation->handle_enter());
        }
    } else {
        String letter = _letter_from_key_event(key_event);
        if (!letter.is_empty()) {
            // Z. 930: der getippte Buchstabe erscheint sofort, der Cursor
            // rueckt eine Stelle weiter -- die Anzeige entsteht deshalb VOR
            // der Auswertung, und damit auch vor dem Abbruchwurf aus Z. 400.
            if (_trainer_conversation->input_buffer.length() < 4) {
                _redraw_training_keyword_input(letter);
            }
            if (_keyword_abort->should_abort(_trainer_conversation->input_buffer.length())) {
                _render_training_steps(_trainer_conversation->abort());
            } else {
                String applied_before = _training_result_serial();
                _render_training_steps(_trainer_conversation->handle_letter(letter));
                // **ATOR bestaetigt nicht** (Abweichung Nr. 152): `twnc`
                // Z. 417/418 (`ATTA`/`PARA`) steigern sofort und enden in
                // Z. 1081 auf `GOSUB10000:GOTO400` -- die Statuszeilen
                // 10008/10009 schreiben ATT./PAR. neu. Der Emit hing bis
                // zum 2026-08-21 nur am J/N-Zweig, den die vier anderen
                // Trainer nehmen; ATORs neuer Wert erschien deshalb erst
                // beim naechsten beliebigen Signal.
                //
                // Nur bei einer TATSAECHLICHEN Steigerung: `GOSUB10000`
                // steht in Z. 1081 hinter dem POKE, nicht im Verteiler.
                if (_training_result_serial() != applied_before) {
                    _emit_character_updated();
                }
            }
        }
    }
    _after_training_conversation_step();
}

// `GOSUB10000` -- der Statuskasten wird neu geschrieben. Im Port haengt er
// am Signal `character_updated`.
// Eine Kennung des zuletzt angewandten Trainings -- der Unterschied
// zwischen "eine Taste kam an" und "ein Wert hat sich geaendert"
// (Abweichung Nr. 152). Aendert sie sich, wurde gesteigert.
String CityController::_training_result_serial() {
    if (_trainer_conversation == nullptr) {
        return ""_s;
    }
    Ref<TrainingResult> result = _trainer_conversation->state->last_result;
    if (result == nullptr || !result->success) {
        return ""_s;
    }
    return "%s:%d:%d"_s % array({result->rule_id, result->value_after, result->points_after});
}

void CityController::_emit_character_updated() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr && game_state->character != nullptr) {
        game_state->character_updated.emit(game_state->character);
    }
}

void CityController::_redraw_training_keyword_input(String extra_letter) {
    if (_trainer_conversation == nullptr) {
        return;
    }
    _redraw_keyword_input(_trainer_conversation->input_buffer, extra_letter);
}

void CityController::_after_training_conversation_step() {
    if (_trainer_conversation != nullptr && !_trainer_conversation->is_active && _pending_steps.is_empty()) {
        _input_mode = InputMode::MOVEMENT;
        _clear_active_interaction();
        _process_city_turn(CityTurnProcessor::ACTION_DIALOG_ENDED);
        _draw();
        if (_ingame_screen != nullptr) {
            _ingame_screen->show_idle_cursor();
        }
    }
    _update_debug_text();
}

// Original verlangt bei beiden Behandlungen (ENTG/REGE) immer eine J/N-
// Preisbestaetigung (GOSUB9001, siehe docs/healing_system_analysis.md
// Abschnitt 5) -- anders als beim Training gibt es hier keinen
// bestaetigungsfreien Pfad.
void CityController::_handle_healing_conversation_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    if (_healing_conversation->state->mode == HealingConversationState::Mode::CONFIRM) {
        String letter = _step_renderer->accepted_letter(KeyboardLayout::command_keycode(key_event));
        if (letter.is_empty()) {
            return;
        }
        _render_healing_steps(_healing_conversation->handle_yes_no(letter == "J"_s));
        Ref<GameStateData> game_state = _get_game_state();
        if (game_state != nullptr) {
            game_state->character_updated.emit(game_state->character);
        }
        _after_healing_conversation_step();
        return;
    }
    if (key_event->physical_keycode == KEY_BACKSPACE) {
        _healing_conversation->handle_backspace();
        _redraw_healing_keyword_input();
    } else if (key_event->physical_keycode == KEY_ENTER || key_event->physical_keycode == KEY_KP_ENTER) {
        // Z. 910 kehrt aus `GOSUB900` zurueck wie Z. 930 -- und Z. 400
        // wuerfelt danach genauso (Nr. 214.8.5).
        if (_keyword_abort->should_abort_on_farewell(_healing_conversation->can_say_farewell())) {
            _render_healing_steps(_healing_conversation->abort_farewell());
        } else {
            _render_healing_steps(_healing_conversation->handle_enter());
        }
    } else {
        String letter = _letter_from_key_event(key_event);
        if (!letter.is_empty()) {
            // Z. 930 vor Z. 400 -- siehe _handle_training_conversation_input().
            if (_healing_conversation->input_buffer.length() < 4) {
                _redraw_healing_keyword_input(letter);
            }
            if (_keyword_abort->should_abort(_healing_conversation->input_buffer.length())) {
                _render_healing_steps(_healing_conversation->abort());
            } else {
                _render_healing_steps(_healing_conversation->handle_letter(letter));
            }
        }
    }
    _after_healing_conversation_step();
}

// Beliebige Taste setzt einen Seitenumbruch fort (GOSUB960). Gilt fuer jedes
// auf LocationDialogueStep umgestellte Gespraech.
//
// **Hier steht KEINE Leerzeile** (Abweichung Nr. 270). Z. 960 endet selbst
// auf `SYS5681` -- der Cursor steht danach schon auf einer frischen Zeile,
// und die Wartezeile bleibt als die eine Leerzeile stehen, die der Umbruch
// hat. Ob eine ZWEITE folgt, entscheidet die fortsetzende Originalzeile:
// nur wenn die mit einem eigenen `SYS5681` anfaengt. Gemessen ueber alle
// zwoelf Ortstreiber (`tools/audit_page_break_blank_lines.py`) trifft das
// auf 12 von 146 Stellen zu; bis zum 2026-09-07 setzte der Port sie an
// allen 146. Die Leerzeile gehoert deshalb an die Schrittliste des
// Gespraechs, nicht an den Tastendruck.
void CityController::_handle_page_key_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    TypedArray<Ref<LocationDialogueStep>> empty;
    switch (_step_conversation_mode) {
        case InputMode::INNKEEPER_CONVERSATION: {
            _render_innkeeper_steps(empty);
            _after_innkeeper_conversation_step();
            break;
        }
        case InputMode::TRAINING_CONVERSATION: {
            _render_training_steps(empty);
            _after_training_conversation_step();
            break;
        }
        case InputMode::HERBALIST_CONVERSATION: {
            _render_herbalist_steps(empty);
            _after_herbalist_conversation_step();
            break;
        }
        case InputMode::OLD_SAILOR_CONVERSATION: {
            _render_old_sailor_steps(empty);
            _after_old_sailor_conversation_step();
            break;
        }
        case InputMode::KING_CONVERSATION: {
            _render_king_steps(empty);
            _after_king_conversation_step();
            break;
        }
        case InputMode::NPC_KEYWORD_CONVERSATION: {
            _render_npc_keyword_steps(empty);
            _after_npc_keyword_conversation_step();
            break;
        }
        case InputMode::GAMBLING_CONVERSATION: {
            _render_gambling_steps(empty);
            _after_gambling_conversation_step();
            break;
        }
        default: {
            // Frueher der Sammelzweig fuer ALLES -- ein Gespraech, das hier
            // nicht steht, lief dadurch als Heilergespraech weiter und stuerzte
            // beim naechsten Tastendruck an `_healing_conversation == null` ab.
            // Genau das ist mit dem Kartenspiel passiert. Jetzt ist der Heiler
            // ein Zweig wie jeder andere, und ein unbekannter Modus tut nichts.
            if (_step_conversation_mode == InputMode::HEALING_CONVERSATION) {
                _render_healing_steps(empty);
            }
            _after_healing_conversation_step();
            break;
        }
    }
}

void CityController::_redraw_healing_keyword_input(String extra_letter) {
    if (_healing_conversation == nullptr) {
        return;
    }
    _redraw_keyword_input(_healing_conversation->input_buffer, extra_letter);
}

void CityController::_redraw_keyword_input(String buffer, String extra_letter) {
    if (_ingame_screen == nullptr) {
        return;
    }
    _ingame_screen->set_input_line(IngameScreen::MOVEMENT_CURSOR + buffer + extra_letter);
}

void CityController::_render_healing_steps(TypedArray<Ref<LocationDialogueStep>> steps) {
    _render_steps(steps, InputMode::HEALING_CONVERSATION);
}

void CityController::_render_innkeeper_steps(TypedArray<Ref<LocationDialogueStep>> steps) {
    _render_steps(steps, InputMode::INNKEEPER_CONVERSATION);
}

void CityController::_render_training_steps(TypedArray<Ref<LocationDialogueStep>> steps) {
    _render_steps(steps, InputMode::TRAINING_CONVERSATION);
}

void CityController::_render_herbalist_steps(TypedArray<Ref<LocationDialogueStep>> steps) {
    _render_steps(steps, InputMode::HERBALIST_CONVERSATION);
}

void CityController::_render_old_sailor_steps(TypedArray<Ref<LocationDialogueStep>> steps) {
    _render_steps(steps, InputMode::OLD_SAILOR_CONVERSATION);
}

void CityController::_render_king_steps(TypedArray<Ref<LocationDialogueStep>> steps) {
    _render_steps(steps, InputMode::KING_CONVERSATION);
}

void CityController::_render_npc_keyword_steps(TypedArray<Ref<LocationDialogueStep>> steps) {
    _render_steps(steps, InputMode::NPC_KEYWORD_CONVERSATION);
}

// Haengt neue Schritte an und stellt sie dar, bis auf eine Eingabe gewartet
// wird. Die Abbildung Schritt -> Farbe/Wartezustand steht gemeinsam in
// LocationDialogueRenderer; `conversation_mode` sagt nur, wohin ein
// Wartepunkt zurueckfuehrt.
Task<void> CityController::_render_steps(TypedArray<Ref<LocationDialogueStep>> steps, Int conversation_mode) {
    _step_conversation_mode = conversation_mode;
    StatusPanelHold::begin(_get_game_state(), steps);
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
        case LocationDialogueRenderer::Pause::DELAY: {
            // Eine gemessene Warteschleife des Originals. Kein Tastendruck
            // beendet sie -- danach laeuft die Schrittfolge von selbst
            // weiter, mit demselben Gespraechsmodus wie zuvor.
            double seconds = _step_renderer->delay_seconds * gambling_delay_scale;
            _input_mode = InputMode::AWAITING_DELAY;
            if (seconds > 0.0) {
                co_await get_tree()->create_timer(seconds)->timeout;
                if (!is_inside_tree()) {
                    co_return;
                }
            }
            TypedArray<Ref<LocationDialogueStep>> resume;
            _render_steps(resume, conversation_mode);
            break;
        }
    }
}

void CityController::_after_healing_conversation_step() {
    if (_healing_conversation != nullptr && !_healing_conversation->is_active && _pending_steps.is_empty()) {
        _input_mode = InputMode::MOVEMENT;
        _clear_active_interaction();
        _process_city_turn(CityTurnProcessor::ACTION_DIALOG_ENDED);
        _draw();
        if (_ingame_screen != nullptr) {
            _ingame_screen->show_idle_cursor();
        }
    }
    _update_debug_text();
}

// Der Essenskauf hat zwei J/N-Gates hintereinander (Mengenfrage Z. 1043,
// Preisfrage Z. 9001) und nach einem Kauf eine Schleife zurueck auf das
// erste. Welche Frage gerade offen ist, sagt der Modus selbst -- der
// Controller muss beide nur gleich behandeln.
void CityController::_handle_innkeeper_conversation_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    Int mode = _innkeeper_conversation->state->mode;
    if (mode == InnkeeperConversationState::Mode::OFFER_CONFIRM || mode == InnkeeperConversationState::Mode::PAYMENT_CONFIRM) {
        String answer = _step_renderer->accepted_letter(KeyboardLayout::command_keycode(key_event));
        if (answer.is_empty()) {
            return;
        }
        _render_innkeeper_steps(_innkeeper_conversation->handle_yes_no(answer == "J"_s));
        Ref<GameStateData> game_state = _get_game_state();
        if (game_state != nullptr) {
            game_state->character_updated.emit(game_state->character);
        }
        _after_innkeeper_conversation_step();
        return;
    }
    if (key_event->physical_keycode == KEY_BACKSPACE) {
        _innkeeper_conversation->handle_backspace();
        _redraw_innkeeper_keyword_input();
    } else if (key_event->physical_keycode == KEY_ENTER || key_event->physical_keycode == KEY_KP_ENTER) {
        // Z. 910 kehrt aus `GOSUB900` zurueck wie Z. 930 -- und Z. 400
        // wuerfelt danach genauso (Nr. 214.8.5).
        if (_keyword_abort->should_abort_on_farewell(_innkeeper_conversation->can_say_farewell())) {
            _render_innkeeper_steps(_innkeeper_conversation->abort_farewell());
        } else {
            _render_innkeeper_steps(_innkeeper_conversation->handle_enter());
        }
    } else {
        String letter = _letter_from_key_event(key_event);
        if (!letter.is_empty()) {
            // Z. 930 vor Z. 400 -- siehe _handle_training_conversation_input().
            if (_innkeeper_conversation->input_buffer.length() < 4) {
                _redraw_innkeeper_keyword_input(letter);
            }
            if (_keyword_abort->should_abort(_innkeeper_conversation->input_buffer.length())) {
                _render_innkeeper_steps(_innkeeper_conversation->abort());
            } else {
                _render_innkeeper_steps(_innkeeper_conversation->handle_letter(letter));
            }
        }
    }
    _after_innkeeper_conversation_step();
}

void CityController::_redraw_innkeeper_keyword_input(String extra_letter) {
    if (_innkeeper_conversation == nullptr) {
        return;
    }
    _redraw_keyword_input(_innkeeper_conversation->input_buffer, extra_letter);
}

void CityController::_after_innkeeper_conversation_step() {
    if (_innkeeper_conversation != nullptr && !_innkeeper_conversation->is_active && _pending_steps.is_empty()) {
        _input_mode = InputMode::MOVEMENT;
        _clear_active_interaction();
        _process_city_turn(CityTurnProcessor::ACTION_DIALOG_ENDED);
        _draw();
        if (_ingame_screen != nullptr) {
            _ingame_screen->show_idle_cursor();
        }
    }
    _update_debug_text();
}

// "cost" (z.B. BLAS) und "quiz" (HELD) sind die einzigen Regeln mit
// J/N-Rueckfrage; Original-Zifferneingabe fuer den Ruestungsquiz akzeptiert
// keine Korrektur (GETU$-Direktannahme, siehe NpcKeywordConversation).
void CityController::_handle_npc_keyword_conversation_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    Int mode = _npc_keyword_conversation->state->mode;
    // Z. 2000-2057: die drei Einzeltastenzustaende des Handelszweigs
    // (K/V-Frage, Warenbuchstabe, Preisbestaetigung). Welcher gerade gilt,
    // sagt MerchantConversation.State.
    if (mode == NpcKeywordConversationState::Mode::MERCHANT_TRADE) {
        _handle_merchant_trade_input(key_event);
        _after_npc_keyword_conversation_step();
        return;
    }
    if (mode == NpcKeywordConversationState::Mode::COST_CONFIRM || mode == NpcKeywordConversationState::Mode::QUIZ_CONFIRM
        || mode == NpcKeywordConversationState::Mode::PRE_CONFIRM) {
        String answer = _step_renderer->accepted_letter(KeyboardLayout::command_keycode(key_event));
        if (answer.is_empty()) {
            return;
        }
        _render_npc_keyword_steps(_npc_keyword_conversation->handle_yes_no(answer == "J"_s));
        _after_npc_keyword_conversation_step();
        return;
    }
    // Z. 1153 (Quiz) und Z. 1134/1136 (Stueckzahl): beide lesen nackte
    // Ziffern ohne Korrekturmoeglichkeit, beide zeigen die Ziffer sofort
    // hinter der Frage.
    if (mode == NpcKeywordConversationState::Mode::QUIZ_DIGIT_INPUT || mode == NpcKeywordConversationState::Mode::QUANTITY_INPUT) {
        String digit = _digit_from_key_event(key_event);
        if (!digit.is_empty()) {
            String placeholder = _npc_keyword_conversation->state->quantity_placeholder;
            if (_ingame_screen != nullptr) {
                if (mode == NpcKeywordConversationState::Mode::QUANTITY_INPUT && !placeholder.is_empty()) {
                    // Nr. 253: die Ziffer UEBERSCHREIBT eine blaue Null,
                    // sie haengt sich nicht dahinter (Z. 1135/1137).
                    _ingame_screen->update_digit_placeholder(
                        _npc_keyword_conversation->state->quantity_digit_buffer + digit, placeholder.length());
                } else {
                    _ingame_screen->append_movement_result(digit);
                }
            }
            _render_npc_keyword_steps(_npc_keyword_conversation->handle_digit(digit));
        }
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
            // Z. 930 vor Z. 400 -- siehe _handle_training_conversation_input().
            if (_npc_keyword_conversation->input_buffer.length() < 4) {
                _redraw_npc_keyword_input(letter);
            }
            if (_keyword_abort->should_abort(_npc_keyword_conversation->input_buffer.length())) {
                _render_npc_keyword_steps(_npc_keyword_conversation->abort());
            } else {
                // Z. 440 `IFH=8ANDN$="SPIE"GOTO4010`: beim Croupier fuehrt
                // dieses eine Schluesselwort aus der Schluesselwortabfrage
                // heraus ins Kartenspiel. Alle anderen (CROU, NAME, BERU)
                // bleiben gewoehnliche Aussagetexte.
                if (_is_gambling_keyword(letter)) {
                    _switch_to_gambling_conversation();
                    return;
                }
                _render_npc_keyword_steps(_npc_keyword_conversation->handle_letter(letter));
            }
        }
    }
    _after_npc_keyword_conversation_step();
}

// Die drei Einzeltastenzustaende des Handelszweigs (Z. 2000-2057). Sie
// laufen im selben InputMode wie die Schluesselwortabfrage, weil der Handel
// im Original ein Zweig desselben Verteilers ist und mit GOTO400 dorthin
// zurueckkehrt.
void CityController::_handle_merchant_trade_input(Ref<InputEventKey> key_event) {
    Ref<MerchantConversation> merchant = _npc_keyword_conversation->merchant_conversation;
    if (merchant == nullptr) {
        return;
    }
    switch (merchant->state) {
        case MerchantConversation::State::AWAITING_PRICE_CONFIRMATION: {
            String answer = _step_renderer->accepted_letter(KeyboardLayout::command_keycode(key_event));
            if (answer.is_empty()) {
                return;
            }
            _render_npc_keyword_steps(_npc_keyword_conversation->handle_merchant_yes_no(answer == "J"_s));
            break;
        }
        case MerchantConversation::State::AWAITING_BUY_OR_SELL: {
            String choice = _step_renderer->accepted_letter(KeyboardLayout::command_keycode(key_event));
            if (choice.is_empty()) {
                return;
            }
            _render_npc_keyword_steps(_npc_keyword_conversation->handle_merchant_buy_or_sell(choice == MerchantConversation::BUY_KEY));
            break;
        }
        case MerchantConversation::State::AWAITING_ITEM_LETTER: {
            // Z. 2002/2023 nehmen JEDE Taste an -- die Buchstabenspanne wird
            // erst eine Zeile spaeter geprueft. Deshalb hier NICHT auf einen
            // zugelassenen Buchstaben filtern: eine Taste ausserhalb der
            // Spanne ist die Absage aus Z. 2004/2025, kein Nichtereignis.
            if (!LocationDialogueRenderer::is_typed_key(KeyboardLayout::command_keycode(key_event))) {
                return;
            }
            _render_npc_keyword_steps(_npc_keyword_conversation->handle_merchant_item_letter(
                _step_renderer->accepted_letter(KeyboardLayout::command_keycode(key_event))));
            break;
        }
    }
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr && game_state->character != nullptr) {
        game_state->character_updated.emit(game_state->character);
    }
}

// Wird mit diesem Buchstaben "SPIE" voll -- und steht ein Croupier davor?
bool CityController::_is_gambling_keyword(String letter) {
    if (_npc_keyword_conversation == nullptr || _map_data == nullptr) {
        return false;
    }
    if (_npc_keyword_conversation->input_buffer + letter != GamblingConversation::KEYWORD) {
        return false;
    }
    return !to_string(_npc_by_id(_active_interaction_npc_id).get("croupier_id"_s, ""_s)).is_empty();
}

void CityController::_switch_to_gambling_conversation() {
    String npc_id = _active_interaction_npc_id;
    _npc_keyword_conversation = nullptr;
    _begin_gambling_conversation(npc_id);
}

Dictionary CityController::_npc_by_id(String npc_id) {
    if (_map_data == nullptr || npc_id.is_empty()) {
        return Dictionary();
    }
    for (Dictionary spawn : _map_data->get_npc_spawns()) {
        if (to_string(spawn.get("npc_id"_s, ""_s)) == npc_id) {
            return spawn;
        }
    }
    return Dictionary();
}

void CityController::_redraw_npc_keyword_input(String extra_letter) {
    if (_npc_keyword_conversation == nullptr) {
        return;
    }
    _redraw_keyword_input(_npc_keyword_conversation->input_buffer, extra_letter);
}

void CityController::_after_npc_keyword_conversation_step() {
    if (_npc_keyword_conversation != nullptr && !_npc_keyword_conversation->is_active && _pending_steps.is_empty()) {
        _input_mode = InputMode::MOVEMENT;
        _clear_active_interaction();
        _apply_pending_keyword_player_move();
        _process_city_turn(CityTurnProcessor::ACTION_DIALOG_ENDED);
        _draw();
        if (_ingame_screen != nullptr) {
            _ingame_screen->show_idle_cursor();
        }
    }
    _update_debug_text();
}

// Z. 1222 `X=29:Y=36`: der Reittierkauf versetzt den Spieler in die
// Sackgasse vor dem Stallausgang. Von dort fuehrt nur ein Feld weiter --
// nach Norden steht der Stallbursche selbst (Kachel 16), nach Sueden liegt
// die Ausgangszeile Y=37. Wer kauft, verlaesst die Stadt also beritten.
// Ohne den Kauf ist das Feld gar nicht erreichbar.
void CityController::_apply_pending_keyword_player_move() {
    if (_npc_keyword_conversation == nullptr) {
        return;
    }
    if (!_npc_keyword_conversation->state->has_pending_player_position) {
        return;
    }
    Vector2i target = _npc_keyword_conversation->state->pending_player_position;
    _npc_keyword_conversation->state->has_pending_player_position = false;
    _player->map_position = target;
    _player->last_attempted_position = target;
    _update_game_state_local_position();
}

void CityController::_set_active_interaction(String npc_id, bool active) {
    _active_interaction_npc_id = active ? npc_id : ""_s;
    for (Ref<CityNPCRuntimeState> state : _npc_states) {
        if (state->npc_id == npc_id) {
            state->active_interaction = active;
            break;
        }
    }
}

void CityController::_clear_active_interaction() {
    if (_active_interaction_npc_id.is_empty()) {
        return;
    }
    _set_active_interaction(_active_interaction_npc_id, false);
}

// KORRIGIERT 2026-08-12: hier stand die volle Inventuranzeige. **Kein
// einziger Stadttreiber hat sie.** `twnc`-`twnl` Z. 131 lauten wortgleich
//
//     131 IFU$="I"THENPRINT"INVENTUR{13}":GOTO191
//     191 SYS5681:PRINT"{9E}MACH DAS{13}":SYS5681:PRINT"DRAUSSEN!{13}":GOTO100
//
// -- also Befehlszeile, dann zwei gelbe Zeilen und zurueck in die
// Eingabeschleife OHNE Zug (`GOTO100`, nicht `GOTO4`). Dasselbe Muster
// haben Feuerburg und Schaedelfeste schon laenger
// (`FireCastleController.OUTSIDE_ONLY_LINES`), nur die Staedte nicht.
// `{9E}` ist Gelb, hier IngameScreen.PROMPT_COLOR.
// Z. 190 `PRINT"WIE BITTE..?{13}":GOTO100` -- die Sammelantwort auf jede
// Taste, die keine der belegten ist. Ohne Farbbyte, also weiss, und das
// schmucklose `PRINT` haengt sie an die stehende Cursorzeile an.
//
// **`GOTO100` ist der Rundenkopf, nicht der Schleifenkopf** (korrigiert
// 2026-08-17). Z. 100 lautet
// `POKE2,X:POKE182,Y:SYS6052:SYS4482:SYS4537:GOSUB7:SYS4361:SYS5440:SYS5681`
// -- `GOSUB7` bewegt die vier NPCs, `SYS5440` erhoeht den Zugzaehler. Erst
// Z. 105 setzt den Leerlaufzaehler auf 0. Die Sammelantwort kostet also sehr
// wohl einen Zug; die frueher hier stehende Gegenbehauptung verwechselte
// die beiden Zeilen und stand im Widerspruch zu Z. 214 ("BLOCKIERT!"), die
// im selben Controller schon immer einen Zug zog.
void CityController::_answer_unknown_key() {
    if (_ingame_screen == nullptr) {
        return;
    }
    _ingame_screen->append_movement_result(UNKNOWN_KEY_TEXT);
    _process_city_turn(CityTurnProcessor::ACTION_NON_MOVING_KEY);
    _draw();
    _ingame_screen->show_idle_cursor();
    _round_timer->reset(WAIT_ORIGIN_ACTION);
    _update_debug_text();
}

// Z. 129-131 -> 191: die Aktion wird zuerst benannt, dann abgelehnt. Z. 191
// endet wie Z. 190 auf `GOTO100` -- derselbe Rundenkopf, derselbe Zug.
void CityController::_reject_outside_only_action(String action_text) {
    if (_ingame_screen == nullptr) {
        return;
    }
    _ingame_screen->append_movement_result(action_text);
    for (String line : OUTSIDE_ONLY_LINES()) {
        _ingame_screen->append_message_line(line, IngameScreen::PROMPT_COLOR());
    }
    _process_city_turn(CityTurnProcessor::ACTION_NON_MOVING_KEY);
    _draw();
    _ingame_screen->show_idle_cursor();
    _round_timer->reset(WAIT_ORIGIN_ACTION);
    _update_debug_text();
}

Vector2i CityController::_direction_from_input(Ref<InputEvent> event) {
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

// Der getippte Buchstabe -- **das Zeichen auf der Taste**, nicht die
// US-QWERTY-Position (Abweichung Nr. 264). Bis zum 2026-09-06 stand hier
// `char(key_event.physical_keycode)`, und auf einem deutschen Layout wurde
// daraus bei `Z` ein `Y`.
String CityController::_letter_from_key_event(Ref<InputEventKey> key_event) {
    return KeyboardLayout::letter_from(key_event);
}

// Original liest Ziffern per GETU$ (0-9) fuer den Ruestungsquiz-Ablauf
// (Ruestungsmacher Damraskan, Keyword HELD) -- keine andere Systemstelle
// braucht bislang Zifferneingabe im Stadtkontext.
String CityController::_digit_from_key_event(Ref<InputEventKey> key_event) {
    if (key_event->physical_keycode >= KEY_0 && key_event->physical_keycode <= KEY_9) {
        return chr(key_event->physical_keycode);
    }
    return ""_s;
}

// Original-Taste Leertaste fuer die manuelle WARTEN-Aktion (Z. 122).
bool CityController::_is_wait_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return key_event->physical_keycode == KEY_SPACE;
}

bool CityController::_is_talk_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    return key_event != nullptr && key_event->pressed && !key_event->echo && KeyboardLayout::matches(key_event, KEY_K);
}

// BEWUSSTE ABWEICHUNG vom Original (Entscheidung des Nutzers, 2026-08-09):
// kein Stadttreiber kennt die Taste `Z` -- `U$="Z"` kommt in twnd-twnj
// nicht vor, die Taste faellt dort in den `WIE BITTE..?`-Zweig.
// Gegen die G64 nachgeprueft 2026-08-28 (Nr. 222): auch dort null
// Fundstellen in `twnd` und `twnj`. Die Projektregel "im Zweifel gilt die
// G64" laesst die Entscheidung also unberuehrt -- der Vermerk stammte aus
// der Zeit vor der Regel und war bis dahin nur an einer Auflage geprueft.
//
// Der Port behaelt das Stadt-Zaubermenue trotzdem, weil sein Wegfall ein sichtbarer
// Funktionsverlust waere (kein Heilzauber mehr in der Stadt). Belege und
// Begruendung: docs/non_combat_spell_world_effects_analysis.md
// Abschnitt 1.1 und
// docs/non_combat_spell_world_effects_implementation.md Abschnitt 4.
bool CityController::_is_spell_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    // Nr. 264: der Buchstabe auf der Taste, nicht die US-QWERTY-Position --
    // dort liegt auf einem deutschen Layout das `Y`.
    return KeyboardLayout::matches(key_event, KEY_Z);
}

Task<void> CityController::_handle_non_combat_spell_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo || _non_combat_spell_conversation == nullptr) {
        co_return;
    }
    TypedArray<String> messages = _non_combat_spell_conversation->handle_keycode(KeyboardLayout::command_keycode(key_event));
    _show_non_combat_spell_answer(_non_combat_spell_conversation->state->pending_echo, messages);
    if (!co_await _hold_for_concentration(messages)) {
        co_return;
    }
    if (!_non_combat_spell_conversation->is_active) {
        Ref<GameStateData> game_state = _get_game_state();
        if (game_state != nullptr && game_state->character != nullptr) {
            game_state->character_updated.emit(game_state->character);
        }
        _input_mode = InputMode::MOVEMENT;
        _update_status();
    }
    _replay_typed_keys();
}

// Nr. 558: haelt nach `DU KONZENTRIERST DICH...` inne. `false`: der Ort wurde
// waehrenddessen verlassen.
Task<bool> CityController::_hold_for_concentration(TypedArray<String> messages) {
    double seconds = ConcentrationPause::seconds_in(messages, _ingame_screen);
    if (seconds <= 0.0) {
        co_return true;
    }
    _is_concentrating = true;
    if (!co_await ConcentrationPause::wait(Ref<CityController>(this), seconds)) {
        co_return false;
    }
    _is_concentrating = false;
    co_return true;
}

void CityController::_start_non_combat_spell_conversation(String usage_context, String special_location_id) {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr || _ingame_screen == nullptr) {
        return;
    }
    _non_combat_spell_conversation = make<NonCombatSpellConversation>();
    _input_mode = InputMode::NON_COMBAT_MAGIC;
    _show_spell_menu_head(_non_combat_spell_conversation->start(game_state->character, usage_context, special_location_id));
    _update_debug_text();
}

// Nr. 314: `twna` Z. 291 `PRINT"ZAUBERSPRUCH":SYS5681:PRINT"{9E}-WELCHER? "…`
// -- vor dem Kopf steht kein `SYS5681`, er haengt an der Cursorzeile
// (`▶ZAUBERSPRUCH`), wie im Dungeon (`Dungeon3DController._echo_action_lines()`).
// Hier stand `show_message()`, das den Cursor ersetzte.
void CityController::_show_spell_menu_head(TypedArray<String> messages) {
    if (_ingame_screen == nullptr || messages.is_empty()) {
        return;
    }
    _ingame_screen->append_movement_result(messages[0]);
    if (messages.size() > 1) {
        _ingame_screen->append_new_lines(messages.slice(1));
    }
    _mark_heal_amount_digit_field();
}

void CityController::_show_non_combat_spell_messages(TypedArray<String> messages) {
    if (_ingame_screen == nullptr || messages.is_empty()) {
        return;
    }
    _ingame_screen->show_message("\n"_s.join(PackedStringArray(messages)));
    _mark_heal_amount_digit_field();
}

// `twna` Z. 314/315 `PRINT"{9E}-WIEVIEL? ";:PRINT"{1F}000{9D}{9D}{9D}";` --
// Aufforderung gelb, Schablone blau, getippte Ziffern weiss (Nr. 253).
// Hier war bis 2026-09-04 die GANZE Zeile weiss: `_color_for_line()` sucht
// den Text wortgleich in `_LINE_COLOR_OVERRIDES`, und `-WIEVIEL? 000`
// steht dort nicht.
void CityController::_mark_heal_amount_digit_field() {
    if (_ingame_screen == nullptr || _non_combat_spell_conversation == nullptr) {
        return;
    }
    // Nr. 305: auch die fertige Zeile nach der dritten Ziffer -- dann ist
    // die Abfrage schon geschlossen, die Farben gelten aber weiter.
    if (!_non_combat_spell_conversation->shows_heal_amount_line()) {
        return;
    }
    _ingame_screen->mark_last_line_as_digit_field(
        NonCombatSpellConversation::HEAL_AMOUNT_LABEL.length(), _non_combat_spell_conversation->heal_amount_placeholder_length(),
        IngameScreen::PROMPT_COLOR());
}

// Der gedrueckte Zauberbuchstabe haengt sich im Original an die STEHENDE
// Eingabezeile (`twna` Z. 295 / `twnm` Z. 4040 `PRINTU$;`), erst danach
// folgen neue Zeilen. `show_message()` wuerde die Eingabezeile stattdessen
// ersetzen -- der Buchstabe waere sofort wieder weg.
void CityController::_show_non_combat_spell_answer(String echo, TypedArray<String> messages) {
    if (_ingame_screen == nullptr) {
        return;
    }
    if (echo.is_empty()) {
        _show_non_combat_spell_messages(messages);
        return;
    }
    _ingame_screen->append_movement_result(echo);
    if (!messages.is_empty()) {
        _ingame_screen->append_new_lines(messages);
        _mark_heal_amount_digit_field();
    }
}

// Z. 129-131: die drei Ausruestungstasten, die eine Stadt nicht anbietet.
bool CityController::_is_outside_only_action(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return OUTSIDE_ONLY_ACTION_TEXTS().has(KeyboardLayout::command_keycode(key_event));
}

// Original-Taste S (Z. 132 `IFU$="S"GOTO3200`) -- in sechs der sieben
// Staedte liegt genau eine Tontafel, an genau einer Stelle (Z. 3202).
// Z. 132 `IFU$="S"GOTO3200` -- die SUCHEN-Taste steht in den **sieben
// Staedten** (`twnd`-`twnj`), aber NICHT im Schloss: `twnc` hat gar keine
// Zeile 132, die Taste faellt dort in Z. 190 ("WIE BITTE..?"). Die beiden
// Magierorden benutzen dieselbe Zeilennummer fuer etwas anderes
// (`twnk`/`twnl` Z. 132 `IFU$="Z"GOTO3000`, der BANNBRECHER-Dialog) und
// haben ohnehin einen eigenen Controller.
//
// Der Port hat `S` bis 2026-08-16 auch im Schloss angeboten.
bool CityController::_is_search_input(Ref<InputEvent> event) {
    if (city_id == CASTLE_CITY_ID) {
        return false;
    }
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    return key_event != nullptr && key_event->pressed && !key_event->echo && KeyboardLayout::matches(key_event, KEY_S);
}

// Z. 3200-3206. **Kostet einen Zug** (Abweichung Nr. 137). Alle Zweige
// enden auf `GOTO100`, und Z. 100 ist der Rundenkopf, nicht bloss der
// Schleifenkopf:
//
//   100 POKE2,X:POKE182,Y:SYS6052:SYS4482:SYS4537:GOSUB7:SYS4361:SYS5440:SYS5681
//
// `GOSUB7` bewegt die vier Statisten, `SYS5440` erhoeht den Zugzaehler --
// dieselbe Zeile, die `_process_city_turn()` an jeder anderen Stelle
// nachbildet. Ein Sprungziel IST der Zug.
//
// KORRIGIERT 2026-08-21: hier stand "Verbraucht wie auf der Weltkarte
// keinen Zug: alle Zweige enden mit `GOTO100`, ohne die Zug-Subroutine
// anzulaufen". Beide Haelften waren falsch -- die Weltkarte zaehlt seit der
// Korrektur von Abweichung Nr. 95 (2026-08-20) ebenfalls mit, und `GOTO100`
// IST die Subroutine. Vierzig Zeilen tiefer steht in derselben Datei die
// richtige Erklaerung (siehe _process_city_turn()).
Task<void> CityController::_perform_search() {
    co_await _run_search();
    _replay_typed_keys();
}

// Die waehrend Suche oder Zauberpause getippten Tasten, der Reihe nach.
void CityController::_replay_typed_keys() {
    while (!_typed_keys->is_empty() && !_is_searching && !_is_concentrating) {
        if (!is_inside_tree() || _is_transitioning) {
            _typed_keys->clear();
            return;
        }
        _unhandled_input(_typed_keys->take());
    }
}

Task<void> CityController::_run_search() {
    if (_ingame_screen == nullptr || _map_data == nullptr) {
        co_return;
    }
    // Z. 3200: "SUCHEN" ohne Zeilenumbruch, danach fuenf einzeln angehaengte
    // Punkte mit Wartezeit -- die Suche laeuft sichtbar ab.
    _is_searching = true;
    // Nr. 308e: vor Z. 3200 kein `SYS5681`, die Stadtschleife druckt den
    // Cursor in Z. 105 wie die Weltkarte (`PRINT"{05}@{C7}{9D}";`) --
    // "SUCHEN" haengt also an der Cursorzeile: `▶SUCHEN.....`. Die
    // Weltkartenfassung derselben Zeile ist am Original gemessen (Nr. 308a).
    _ingame_screen->append_movement_result("SUCHEN"_s);
    for (Int i = 0; i < SEARCH_DOT_COUNT; ++i) {
        if (search_dot_delay_seconds > 0.0) {
            co_await get_tree()->create_timer(search_dot_delay_seconds)->timeout;
            if (_ingame_screen == nullptr || !is_inside_tree()) {
                _is_searching = false;
                co_return;
            }
        }
        _ingame_screen->append_movement_result("."_s);
    }
    _is_searching = false;
    // Z. 3201 `SYS5681:PRINT"{9E}DU FINDEST{13}":SYS5681` -- EIN Zeilenwechsel
    // vor dem Text, einer danach. append_message_line() ist bereits das Paar
    // aus `SYS5681` und `PRINT`; der zweite `SYS5681` steckt im naechsten
    // append_message_line() ("EINE TONTAFEL:" bzw. "NICHTS.").
    //
    // KORRIGIERT 2026-08-22: hier stand ein zusaetzliches
    // `push_blank_line()`, also drei Zeilenwechsel statt zwei -- die ganze
    // Suchausgabe stand eine Zeile zu hoch. Dieselbe Zeile zu viel hatte die
    // zweite Umsetzung derselben Originalzeile (`WorldMapView`, twna Z. 426).
    _ingame_screen->append_message_line("DU FINDEST"_s, IngameScreen::PROMPT_COLOR());
    Dictionary tablet = CityTabletCatalog::find_at(_map_data->city_id, _player->map_position);
    if (tablet.is_empty()) {
        // Z. 3202.
        // Nr. 421: das `{9E}` aus Z. 3201 gilt weiter, auch hier gelb.
        _ingame_screen->append_message_line("NICHTS."_s, IngameScreen::PROMPT_COLOR());
        // `GOTO100` steht am Ende der Zeile, also NACH der Meldung.
        _process_city_turn(CityTurnProcessor::ACTION_NON_MOVING_KEY);
        _ingame_screen->show_idle_cursor();
        _update_status();
        co_return;
    }
    // Z. 3204/3206: Ueberschrift, eine Leerzeile, dann der 4x2-Zeichenblock
    // in Orange, um sechs Zeichen eingerueckt.
    _ingame_screen->append_message_line("EINE TONTAFEL:"_s, IngameScreen::PROMPT_COLOR());
    _ingame_screen->push_blank_line();
    _show_tablet_picture(tablet);
    // Z. 3206 schliesst mit `:SYS5681:SYS5681:GOTO100` -- zwei weitere
    // Zeilenwechsel, die den eben gezeichneten Block noch zweimal nach
    // oben schieben. Ohne sie stuende die Tafel zwei Zeilen zu tief.
    for (Int _row = 0; _row < TABLET_TRAILING_LINE_COUNT; ++_row) {
        _ingame_screen->push_blank_line();
    }
    // Z. 3206 endet ebenfalls auf `GOTO100`.
    _process_city_turn(CityTurnProcessor::ACTION_NON_MOVING_KEY);
    _ingame_screen->show_idle_cursor();
    _update_status();
}

// Die Tafel ist im Original kein Text, sondern ein Block aus vier Zeichen
// der zweiten Fonthaelfte des ORTSzeichensatzes -- also nicht mit dem
// Textfenster-Font darstellbar. Deshalb ein vorgerendertes Bild, gesetzt
// wie der Schaedelfeste-Abspann (SkullKeepController._show_credits_picture).
//
// Sie ist damit Grafik ueber einem Textfenster -- im Original aber
// Fensterinhalt. Beides zur Deckung bringt `_on_message_log_scrolled()`:
// das Bild wandert mit jedem `SYS5681` eine Zeichenzeile nach oben und
// verlaesst das Fenster erst dort, genau wie der Spieltisch des
// Croupiers (GamblingTableView, dieselbe Ueberlegung).
void CityController::_show_tablet_picture(Dictionary tablet) {
    Ref<Texture2D> texture = CityTabletCatalog::texture_for(tablet);
    if (texture == nullptr) {
        return;
    }
    Ref<Control> container = _ingame_screen->get_message_area_container();
    if (container == nullptr) {
        return;
    }
    // Die Tafel belegt zwei FRISCH hochgescrollte Zeilen -- ohne diesen
    // Vorschub laege sie ueber noch sichtbarem Text (dieselbe Ueberlegung
    // wie bei SkullKeepController._show_credits_picture).
    for (Int _row = 0; _row < TABLET_LINE_COUNT; ++_row) {
        _ingame_screen->push_blank_line();
    }
    Ref<Sprite2D> sprite = make<Sprite2D>();
    sprite->name = "TabletPicture"_s;
    sprite->centered = false;
    sprite->texture = texture;
    sprite->modulate = TABLET_COLOR();
    sprite->z_index = TABLET_PICTURE_Z_INDEX;
    // Waagerecht der Original-Einzug (sechs {1D} in Z. 3204/3206),
    // senkrecht die beiden untersten Zeilen des Meldungslogs -- dorthin
    // sind sie eben hochgescrollt worden.
    Int top = IngameScreen::CHAR_SIZE.y * (1 + maxi(IngameScreen::MESSAGE_LOG_LINE_COUNT - TABLET_LINE_COUNT, 0));
    sprite->position = Vector2(double(to_int(tablet.get("text_indent"_s, 6)) * IngameScreen::CHAR_SIZE.x), double(top));
    container->add_child(sprite);
    _tablet_sprites.append(sprite);
    if (!_ingame_screen->message_log_scrolled.is_connected(
            method(this, &CityController::_on_message_log_scrolled, "_on_message_log_scrolled"_s))) {
        _ingame_screen->message_log_scrolled.connect(method(this, &CityController::_on_message_log_scrolled, "_on_message_log_scrolled"_s));
    }
}

// Nur fuer Tests: das juengste eingeblendete Tafelbild.
Ref<Sprite2D> CityController::get_tablet_sprite() {
    if (_tablet_sprites.is_empty()) {
        return nullptr;
    }
    return _tablet_sprites[_tablet_sprites.size() - 1];
}

// Nur fuer Tests: alle noch sichtbaren Tafelbilder.
TypedArray<Ref<Sprite2D>> CityController::get_tablet_sprites() {
    return _tablet_sprites.duplicate();
}

// An IngameScreen.message_log_scrolled: ein `SYS5681` hat das Fenster um
// eine Zeile hochgeschoben, also wandert auch die Tafel eine Zeichenzeile
// nach oben. Wer die Fensteroberkante vollstaendig verlassen hat, ist im
// Original aus dem Textfenster gescrollt und wird entfernt; der Rest
// bleibt teilweise sichtbar, weil der Meldungsbereich clippt
// (MessageArea.clip_contents).
void CityController::_on_message_log_scrolled() {
    if (_tablet_sprites.is_empty()) {
        return;
    }
    TypedArray<Ref<Sprite2D>> surviving;
    for (Ref<Sprite2D> sprite : _tablet_sprites) {
        if (sprite == nullptr || !is_instance_valid(sprite)) {
            continue;
        }
        sprite->position.y -= double(IngameScreen::CHAR_SIZE.y);
        if (sprite->position.y + _tablet_sprite_height(sprite) <= 0.0) {
            sprite->queue_free();
            continue;
        }
        surviving.append(sprite);
    }
    _tablet_sprites = surviving;
    if (_tablet_sprites.is_empty()) {
        _disconnect_tablet_scroll();
    }
}

// Hoehe des Bildes in Pixeln; ohne Textur die zwei Zeichenzeilen des
// Originalblocks.
double CityController::_tablet_sprite_height(Ref<Sprite2D> sprite) {
    if (sprite->texture == nullptr) {
        return double(IngameScreen::CHAR_SIZE.y * TABLET_LINE_COUNT);
    }
    return double(sprite->texture->get_height());
}

// Raeumt alle Tafelbilder weg. Anders als bis zum 2026-08-22 ist das KEIN
// Aufraeumen bei jeder neuen Zeile mehr -- das erledigt jetzt
// `_on_message_log_scrolled()` originalgetreu. Uebrig bleibt der harte
// Fall: das Meldungsfenster wird als Ganzes verworfen.
void CityController::_clear_tablet_picture() {
    for (Ref<Sprite2D> sprite : _tablet_sprites) {
        if (sprite != nullptr && is_instance_valid(sprite)) {
            sprite->queue_free();
        }
    }
    _tablet_sprites.clear();
    _disconnect_tablet_scroll();
}

void CityController::_disconnect_tablet_scroll() {
    if (_ingame_screen == nullptr || !is_instance_valid(_ingame_screen)) {
        return;
    }
    if (_ingame_screen->message_log_scrolled.is_connected(
            method(this, &CityController::_on_message_log_scrolled, "_on_message_log_scrolled"_s))) {
        _ingame_screen->message_log_scrolled.disconnect(
            method(this, &CityController::_on_message_log_scrolled, "_on_message_log_scrolled"_s));
    }
}

bool CityController::_is_debug_toggle_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    return key_event != nullptr && key_event->pressed && !key_event->echo && key_event->physical_keycode == KEY_F3;
}

void CityController::_toggle_debug_overlay() {
    if (_ingame_screen == nullptr) {
        return;
    }
    _ingame_screen->set_debug_visible(!_ingame_screen->is_debug_visible());
    _update_debug_text();
}

void CityController::_update_game_state_local_position() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr) {
        game_state->player_local_position = _player->map_position;
    }
}

// Z. 6000, in allen acht Treibern (`twnc`-`twnj`) dieselbe Bauart, nur mit
// eigenem zweitem Wort:
//
//     6000 SYS5681:PRINT"{96}DU VERLÄSST{13}":SYS5681:PRINT"DAS SCHLOSS.{13}"   (twnc)
//     6000 SYS5681:PRINT"{96}DU VERLÄSST{13}":SYS5681:PRINT"DIE STADT.{13}"     (twnd-twnj)
//
// `{96}` ist Hellrot, hier IngameScreen.BLOCKED_MESSAGE_COLOR -- dasselbe
// Muster wie FireCastleController und DruidCottageController. Die
// Warteschleife in Z. 6010 ist LocationFarewellPause (Nr. 403).
void CityController::_leave_to_overworld() {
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
        // Z. 6015: der Stallausgang von Ackbah/Gaht setzt die
        // Fortbewegungsart, bevor DDD.KONJ nachgeladen wird -- er ist der
        // einzige Weg, beritten aus einer Stadt zu kommen. Der Galoppmerker
        // 49346 bleibt unangetastet, Z. 6015 fasst ihn nicht an.
        Int travel_mode = _map_data->get_exit_travel_mode(_player->map_position);
        if (travel_mode != 0 && game_state->travel_state != nullptr) {
            game_state->travel_state->mode = travel_mode;
        }
        game_state->leave_location();
    }
    _is_transitioning = true;
    LocationFarewellPause::change_scene_after_pause(Ref<CityController>(this), WORLD_MAP_SCENE_PATH);
}

// Das Schloss ist der einzige Ort dieser Gruppe mit abweichendem Wortlaut
// (`twnc` gegen `twnd`-`twnj`).
Array CityController::_leave_message_lines() {
    if (city_id == CASTLE_CITY_ID) {
        return LEAVE_MESSAGE_LINES_CASTLE();
    }
    return LEAVE_MESSAGE_LINES_CITY();
}

void CityController::_bind_status_panel(Ref<GameStateData> game_state) {
    if (_ingame_screen == nullptr) {
        return;
    }
    Ref<DddPlayerStatusPanel> status_panel = _ingame_screen->get_status_panel();
    if (status_panel != nullptr) {
        status_panel->bind_game_state(game_state);
    }
}

// `movement_line_written` meldet, dass `_handle_movement_input()` bereits
// eine Zeile geschrieben hat (Richtungsname, ggf. "BLOCKIERT!"). Der
// Rundenkopf setzt danach seinen Cursor -- Z. 105 tut das bei JEDEM
// Durchlauf, unabhaengig davon, ob der Schritt gelungen ist.
void CityController::_update_status(bool movement_line_written) {
    if (_ingame_screen == nullptr) {
        return;
    }
    if (_input_mode == InputMode::AWAITING_PAGE_KEY || _input_mode == InputMode::MERCHANT_CONVERSATION
        || _input_mode == InputMode::KING_CONVERSATION || _input_mode == InputMode::TRAINING_CONVERSATION
        || _input_mode == InputMode::HEALING_CONVERSATION || _input_mode == InputMode::INNKEEPER_CONVERSATION
        || _input_mode == InputMode::HERBALIST_CONVERSATION || _input_mode == InputMode::OLD_SAILOR_CONVERSATION
        || _input_mode == InputMode::PEEP_SHOW_CONVERSATION || _input_mode == InputMode::CITY_GATE_CONVERSATION
        || _input_mode == InputMode::NON_COMBAT_MAGIC || _input_mode == InputMode::NPC_KEYWORD_CONVERSATION
        || _input_mode == InputMode::GAMBLING_CONVERSATION || _input_mode == InputMode::AWAITING_DELAY
        || _input_mode == InputMode::EXIT_CONFIRMATION) {
        // EXIT_CONFIRMATION seit 2026-09-06 (Abweichung Nr. 265): die
        // Ausgangsfrage bringt ihren eigenen INLINE-Cursor mit (Z. 970),
        // ein zusaetzlicher Zugkopf darunter gehoert nicht dorthin.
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
    // Hier haette er ausserdem bei jedem spaeteren Statuslauf erneut
    // angeschlagen, denn `last_move_result` bleibt stehen.
    if (had_outcome) {
        _ingame_screen->show_idle_cursor();
        // Original Z. 105: jeder Hauptschleifendurchlauf setzt den
        // Leerlaufzaehler auf 0.
        _round_timer->reset(WAIT_ORIGIN_ACTION);
    }
    _update_debug_text();
}

void CityController::_update_debug_text() {
    if (_ingame_screen == nullptr || !_ingame_screen->is_debug_visible() || _map_data == nullptr) {
        return;
    }
    Ref<GameStateData> game_state = _get_game_state();
    Vector2i saved = game_state != nullptr ? game_state->saved_world_position : Vector2i(-1, -1);
    Vector2i world = game_state != nullptr ? game_state->player_map_position : Vector2i(-1, -1);
    Int tile_id = _map_data->is_inside(_player->map_position) ? _map_data->get_tile(_player->map_position) : -1;
    Dictionary npc = _map_data->get_npc_at(_player->map_position);
    _ingame_screen->set_debug_text("\n"_s.join(
        PackedStringArray::of(
            {"DEBUG (F3)"_s, BootDebugFormatter::format_block(game_state), "city_id: %s"_s % _map_data->city_id,
             "Area-ID: %d"_s % _map_data->area_id, "Karte: %dx%d"_s % array({_map_data->width, _map_data->height}),
             "Spieler: %s"_s % _player->map_position, "Tile-ID: %d"_s % tile_id,
             "Kollision: %s"_s % _map_data->get_collision(_player->map_position), "Viewport: %s"_s % _renderer->viewport_origin,
             "Ausgang: %s"_s % _map_data->is_exit(_player->map_position), "NPC-ID: %s"_s % to_string(npc.get("npc_id"_s, ""_s)),
             "NPC-Pos: %s"_s % to_string(npc.get("local_position"_s, Dictionary())),
             "Interaction-ID: %s"_s % to_string(npc.get("merchant_id"_s, npc.get("king_id"_s, npc.get("innkeeper_id"_s, ""_s)))),
             "king_id: %s"_s % to_string(npc.get("king_id"_s, ""_s)), "king_last: %s"_s % _format_king_debug(),
             "trainer_id: %s"_s % to_string(npc.get("trainer_id"_s, ""_s)), "trainer_last: %s"_s % _format_training_debug(),
             "innkeeper_id: %s"_s % to_string(npc.get("innkeeper_id"_s, ""_s)), "innkeeper_last: %s"_s % _format_innkeeper_debug(),
             "Weltposition: %s"_s % world, "Gespeichert: %s"_s % saved, "Eingabemodus: %s"_s % _input_mode,
             "selected_spell_id: %s"_s
                 % (_non_combat_spell_conversation != nullptr ? _non_combat_spell_conversation->state->selected_spell_id : -1),
             "usage_context: %s"_s
                 % (_non_combat_spell_conversation != nullptr ? _non_combat_spell_conversation->state->usage_context : ""_s),
             "variable Zaubereingabe: %s"_s
                 % (_non_combat_spell_conversation != nullptr ? _non_combat_spell_conversation->state->variable_amount : -1),
             "astral_cost: %s"_s
                 % (_non_combat_spell_conversation != nullptr && _non_combat_spell_conversation->state->last_quote != nullptr
                        ? _non_combat_spell_conversation->state->last_quote->astral_cost
                        : -1),
             "blocked_reason: %s"_s
                 % (_non_combat_spell_conversation != nullptr && _non_combat_spell_conversation->state->last_result != nullptr
                        ? _non_combat_spell_conversation->state->last_result->blocked_reason
                        : ""_s),
             "keyword_buffer: %s"_s % (_king_conversation != nullptr ? _king_conversation->input_buffer : ""_s),
             "normalized_keyword: %s"_s
                 % (_king_conversation != nullptr ? KeywordCatalog::normalize_keyword(_king_conversation->input_buffer) : ""_s),
             "matched_keyword_id: %s"_s % _format_keyword_result_field("keyword_id"_s),
             "quest_blocked_reason: %s"_s % _format_keyword_result_field("blocked_reason"_s),
             "mubrak_flag: %s"_s
                 % (game_state != nullptr ? game_state->game_flag_state->has_flag("original_49352_mubrak_reported_to_king"_s) : false),
             "npc_keyword_npc_id: %s"_s % (_npc_keyword_conversation != nullptr ? _npc_keyword_conversation->state->npc_id : ""_s),
             "npc_keyword_location_id: %s"_s
                 % (_npc_keyword_conversation != nullptr ? _npc_keyword_conversation->state->location_id : ""_s),
             "npc_keyword_mode: %s"_s % (_npc_keyword_conversation != nullptr ? _npc_keyword_conversation->state->mode : -1),
             "npc_keyword_buffer: %s"_s % (_npc_keyword_conversation != nullptr ? _npc_keyword_conversation->input_buffer : ""_s),
             "npc_keyword_last_id: %s"_s % _format_npc_keyword_result_field("keyword_id"_s),
             "npc_keyword_blocked_reason: %s"_s % _format_npc_keyword_result_field("blocked_reason"_s),
             "blasrohr_flag: %s"_s
                 % (game_state != nullptr ? game_state->game_flag_state->has_flag("original_49260_blasrohr_obtained"_s) : false),
             "magic_armor_flag: %s"_s
                 % (game_state != nullptr ? game_state->game_flag_state->has_flag("original_49272_magic_armor_obtained"_s) : false),
             "dragon_claw_flag: %s"_s
                 % (game_state != nullptr ? game_state->game_flag_state->has_flag("original_49358_dragon_claw_obtained_from_princess"_s)
                                          : false),  // MAG. LICHT gibt es nur im Ego-3D-Dungeon (twna Z. 295 sperrt ID 1
                                                     // auf der Weltkarte); der Lichtzaehler liegt dort in
                                                     // DungeonRuntimeState.light_remaining und wird im F3-Feld
                                                     // "light_remaining" von Dungeon3DController angezeigt.

             "aktiver Lichtstatus: %s"_s
                 % (game_state != nullptr && game_state->dungeon_runtime_state != nullptr ? game_state->dungeon_runtime_state->has_light()
                                                                                          : false),
             "Lichtdauer: %s"_s
                 % (game_state != nullptr && game_state->dungeon_runtime_state != nullptr
                        ? game_state->dungeon_runtime_state->light_remaining
                        : 0),
             "benoetigte Zutaten: %s"_s
                 % array(
                     {_non_combat_spell_conversation != nullptr && _non_combat_spell_conversation->state->last_quote != nullptr
                          ? Variant(_non_combat_spell_conversation->state->last_quote->ingredients_required)
                          : Variant(Array())}),
             "letzter SpellCastResult: %s"_s
                 % (_non_combat_spell_conversation != nullptr && _non_combat_spell_conversation->state->last_result != nullptr
                        ? _non_combat_spell_conversation->state->last_result->blocked_reason
                        : ""_s)})));
}

String CityController::_format_keyword_result_field(String field_name) {
    if (_king_conversation == nullptr) {
        return ""_s;
    }
    Variant keyword_result = _king_conversation->state->get("last_keyword_result"_s);
    if (keyword_result == nullptr) {
        return ""_s;
    }
    return to_string(invoke(keyword_result, "get"_s, field_name));
}

String CityController::_format_npc_keyword_result_field(String field_name) {
    if (_npc_keyword_conversation == nullptr || _npc_keyword_conversation->state->last_result == nullptr) {
        return ""_s;
    }
    return to_string(_npc_keyword_conversation->state->last_result->get(field_name));
}

String CityController::_format_king_debug() {
    if (_king_conversation == nullptr || _king_conversation->state->last_result == nullptr) {
        return ""_s;
    }
    Ref<KingLevelUpResult> result = _king_conversation->state->last_result;
    return "%s %d->%d avail %d/%d"_s
           % array({result->king_id, result->level_before, result->level_after, result->available_before, result->available_after});
}

String CityController::_format_training_debug() {
    if (_trainer_conversation == nullptr || _trainer_conversation->state->last_result == nullptr) {
        return ""_s;
    }
    Ref<TrainingResult> result = _trainer_conversation->state->last_result;
    return "%s %s %d->%d success=%s capped=%s points %d->%d"_s
           % array(
               {result->trainer_id, result->rule_id, result->value_before, result->value_after, result->success, result->capped,
                result->points_before, result->points_after});
}

String CityController::_format_innkeeper_debug() {
    if (_innkeeper_conversation == nullptr || _innkeeper_conversation->state->last_result == nullptr) {
        return ""_s;
    }
    Ref<InnkeeperResult> result = _innkeeper_conversation->state->last_result;
    return "%s %s gold %d->%d food %d->%d success=%s blocked=%s"_s
           % array(
               {result->innkeeper_id, result->rule_id, result->gold_before, result->gold_after, result->food_before, result->food_after,
                result->success, result->blocked_reason});
}

Ref<CityNPCRuntimeState> CityController::_first_visible_npc_state() {
    for (Ref<CityNPCRuntimeState> state : _npc_states) {
        if (_renderer->viewport_origin.x <= state->current_position.x && _renderer->viewport_origin.y <= state->current_position.y
            && state->current_position.x < _renderer->viewport_origin.x + CityMapRenderer::VIEWPORT_SIZE.x
            && state->current_position.y < _renderer->viewport_origin.y + CityMapRenderer::VIEWPORT_SIZE.y) {
            return state;
        }
    }
    return nullptr;
}

Int CityController::_count_visible_npcs() {
    Int count = 0;
    for (Ref<CityNPCRuntimeState> state : _npc_states) {
        if (_renderer->viewport_origin.x <= state->current_position.x && _renderer->viewport_origin.y <= state->current_position.y
            && state->current_position.x < _renderer->viewport_origin.x + CityMapRenderer::VIEWPORT_SIZE.x
            && state->current_position.y < _renderer->viewport_origin.y + CityMapRenderer::VIEWPORT_SIZE.y) {
            count += 1;
        }
    }
    return count;
}

String CityController::_format_npc_state(Ref<CityNPCRuntimeState> state) {
    if (state == nullptr) {
        return ""_s;
    }
    return "%s start=%s pos=%s dir=%s type=%s rolls=%s blocked=%s"_s
           % array(
               {state->npc_id, state->start_position, state->current_position, state->current_direction,
                _movement_type_to_string(state->movement_type), state->last_rolls, state->blocked_last_turn});
}

String CityController::_movement_type_to_string(Int value) {
    switch (value) {
        case CityNPCMovementType::STATIC: {
            return "static"_s;
        }
        case CityNPCMovementType::RANDOM_WALK_CARDINAL_ONCE: {
            return "random_walk_cardinal_once"_s;
        }
    }
    return "unknown"_s;
}

String CityController::_format_last_move_result(Ref<CityNPCRuntimeState> state) {
    if (state == nullptr || state->last_move_result == nullptr) {
        return ""_s;
    }
    return "%s moved=%s blocked=%s reason=%s"_s
           % array(
               {state->last_move_result->npc_id, state->last_move_result->moved, state->last_move_result->blocked,
                state->last_move_result->blocked_reason});
}

Ref<GameStateData> CityController::_get_game_state() {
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

void CityController::_consume_input() {
    Ref<Viewport> viewport = get_viewport();
    if (viewport != nullptr) {
        viewport->set_input_as_handled();
    }
}

void CityController::_show_error(String message) {
    _last_error = message;
    push_error(message);
    if (_ingame_screen != nullptr) {
        _ingame_screen->show_message(message);
    }
}

static const ClassBinder<CityController> binder_CityController(
    "CityController", "res://scripts/cities/city_controller.gd", [](ClassInfo& c) {
        c.field("city_id", &CityController::city_id);
        c.constant("InputMode", [] { return Variant(CityController::InputMode::dictionary()); });
        c.field("_ingame_screen", &CityController::_ingame_screen);
        c.field("_tile_layer", &CityController::_tile_layer);
        c.field("_map_data", &CityController::_map_data);
        c.field("_player", &CityController::_player);
        c.field("_held_step", &CityController::_held_step);
        c.field("_typed_keys", &CityController::_typed_keys);
        c.field("_turn_processor", &CityController::_turn_processor);
        c.field("_gambling_conversation", &CityController::_gambling_conversation);
        c.field("_is_showing_peep_show", &CityController::_is_showing_peep_show);
        c.field("search_dot_delay_seconds", &CityController::search_dot_delay_seconds);
        c.field("_is_searching", &CityController::_is_searching);
        c.field("_is_concentrating", &CityController::_is_concentrating);
        c.field("_npc_keyword_conversation", &CityController::_npc_keyword_conversation);
        c.field("_non_combat_spell_conversation", &CityController::_non_combat_spell_conversation);
        c.field("_input_mode", &CityController::_input_mode);
        c.field("_last_message", &CityController::_last_message);
        c.field("_step_renderer", &CityController::_step_renderer);
        c.field("_is_transitioning", &CityController::_is_transitioning);
        c.method("get_map_data", &CityController::get_map_data);
        c.method("get_player", &CityController::get_player);
        c.method("get_input_mode", &CityController::get_input_mode);
        c.method("get_ingame_screen", &CityController::get_ingame_screen);
        c.method("get_keyword_abort", &CityController::get_keyword_abort);
        c.method("get_round_timer", &CityController::get_round_timer);
        c.method("_advance_round_timer", &CityController::_advance_round_timer);
        c.method("_play_dialogue_effect", &CityController::_play_dialogue_effect);
        c.method("_begin_training_conversation", &CityController::_begin_training_conversation);
        c.method("_begin_npc_keyword_conversation", &CityController::_begin_npc_keyword_conversation);
        c.method("_npc_by_id", &CityController::_npc_by_id);
        c.method("_redraw_npc_keyword_input", &CityController::_redraw_npc_keyword_input, [] { return array({""_s}); });
        c.method("_perform_search", &CityController::_perform_search);
        c.method("_replay_typed_keys", &CityController::_replay_typed_keys);
        c.method("get_tablet_sprite", &CityController::get_tablet_sprite);
        c.method("get_tablet_sprites", &CityController::get_tablet_sprites);
        c.method("_leave_to_overworld", &CityController::_leave_to_overworld);
        c.method("_update_debug_text", &CityController::_update_debug_text);
        c.method("_get_game_state", &CityController::_get_game_state);
    });

}  // namespace ddd
