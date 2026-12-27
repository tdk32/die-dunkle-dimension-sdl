#include "game/map/world_map_view.h"

#include "game/audio/original_audio_controller.h"
#include "game/boot/boot_debug_formatter.h"
#include "game/character/character_data.h"
#include "game/combat/combat_enemy_stats.h"
#include "game/combat/enemy_group_composition_service.h"
#include "game/core/game_state.h"
#include "game/core/held_step_pacer.h"
#include "game/core/keyboard_layout.h"
#include "game/core/typed_ahead_keys.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/items/equipment_change_lines.h"
#include "game/items/equipment_result.h"
#include "game/items/equipment_service.h"
#include "game/items/inventory_overview_menu.h"
#include "game/items/inventory_overview_service.h"
#include "game/locations/location_registry.h"
#include "game/magic/concentration_pause.h"
#include "game/magic/non_combat_spell_conversation.h"
#include "game/magic/non_combat_spell_conversation_state.h"
#include "game/magic/spell_cast_result.h"
#include "game/magic/spell_casting_service.h"
#include "game/map/map_data.h"
#include "game/map/map_loader.h"
#include "game/map/map_tile_palette.h"
#include "game/map/map_tileset_builder.h"
#include "game/map/world_map_wrap_service.h"
#include "game/map/world_player.h"
#include "game/map/world_search_result.h"
#include "game/map/world_search_service.h"
#include "game/map/world_tile_types.h"
#include "game/map/world_viewport_renderer.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/quest_item_state.h"
#include "game/savegame/save_game_data.h"
#include "game/savegame/save_game_operation_result.h"
#include "game/savegame/save_game_repository.h"
#include "game/savegame/save_load_controller.h"
#include "game/turns/round_timer_result.h"
#include "game/turns/round_timer_service.h"
#include "game/turns/round_timer_state.h"
#include "game/ui/ddd_player_status_panel.h"
#include "game/ui/ingame_screen.h"
#include "game/ui/pause_banner_sequence.h"
#include "game/world/travel_state.h"
#include "game/world/world_catapult_result.h"
#include "game/world/world_catapult_service.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_encounter_roller.h"
#include "game/world/world_flight_service.h"
#include "game/world/world_gallop_service.h"
#include "game/world/world_lava_result.h"
#include "game/world/world_lava_service.h"
#include "game/world/world_monster_service.h"
#include "game/world/world_monster_slot.h"
#include "game/world/world_monster_state.h"
#include "game/world/world_position_reading.h"
#include "game/world/world_turn_processor.h"
#include "game/world/world_turn_result.h"

namespace ddd {

const Dictionary& WorldMapView::EquipmentPrompt::dictionary() {
    static const Dictionary value = dict({{"NONE"_s, NONE}, {"WEAPON"_s, WEAPON}, {"ARMOR"_s, ARMOR}, {"SHIELD"_s, SHIELD}});
    return value;
}

WorldMapView::WorldMapView() {
    tileset_mode = MapTilesetBuilder::Mode::ORIGINAL_TILES;
    _player = make<WorldPlayer>();
    _viewport_renderer = make<WorldViewportRenderer>();
    _last_travel_slot = TravelState::Mode::ON_FOOT;
    _turn_processor = make<WorldTurnProcessor>();
    _encounter_roller = make<WorldEncounterRoller>();
    _monster_rng = make<RandomNumberGenerator>();
    _fallback_monster_state = make<WorldMonsterState>();
    _save_load_controller = make<SaveLoadController>();
    _round_timer = make<RoundTimerService>();
    _held_step = make<HeldStepPacer>("world"_s);
    _typed_keys = make<TypedAheadKeys>();
    _search_rng = make<RandomNumberGenerator>();
    _flight_direction = WorldFlightService::INITIAL_DIRECTION;
    flight_step_delay_seconds = WorldFlightService::STEP_INTERVAL_SECONDS;
    gallop_step_delay_seconds = WorldGallopService::STEP_INTERVAL_SECONDS;
    _catapult_rng = make<RandomNumberGenerator>();
}

const String& WorldMapView::UNKNOWN_COMMAND_TEXT() {
    static const String value = WorldFlightService::UNKNOWN_COMMAND_TEXT;
    return value;
}

void WorldMapView::_ready() {
    _ingame_screen = cast<IngameScreen>(get_node_or_null("IngameScreen"_s));
    if (_ingame_screen != nullptr) {
        Ref<Node2D> container = _ingame_screen->get_game_viewport_container();
        _tile_layer = cast<TileMapLayer>(container->get_node_or_null("TileLayer"_s));
        _actor_layer = cast<TileMapLayer>(container->get_node_or_null("ActorLayer"_s));
        _effect_layer = cast<TileMapLayer>(container->get_node_or_null("WorldEffectLayer"_s));
    } else {
        // Alte flache Struktur, weiterhin genutzt von WorldMapDebugView /
        // world_map_debug.tscn (Vollkartenansicht, siehe Klassendoku).
        _tile_layer = cast<TileMapLayer>(get_node_or_null("TileLayer"_s));
        _actor_layer = cast<TileMapLayer>(get_node_or_null("ActorLayer"_s));
        _player_marker = cast<Node2D>(get_node_or_null("WorldPlayerMarker"_s));
        _camera = cast<Camera2D>(get_node_or_null("Camera2D"_s));
        _status_label = cast<Label>(get_node_or_null("StatusLayer/StatusLabel"_s));
    }
    _load_and_render();
    // `ddd.twna.prg` Z. 0-2 rechnen die Spawnrate der wandernden Gegner beim
    // `RUN` des Weltkartentreibers einmalig aus der Charakterstufe und poken
    // sie in den Maschinencode -- nicht pro Zug. Der Szenenwechsel hierher
    // ist genau dieser Moment: Spielstart, Rueckkehr aus einem Ort oder
    // Kampf, und Laden eines Spielstands.
    Ref<GameStateData> monster_owner = _get_game_state();
    WorldMonsterService::begin_world_map_session(
        get_monster_state(), monster_owner != nullptr ? monster_owner->character : Ref<CharacterData>(nullptr));
    // Nr. 69: der Zugzaehler ist im Original EINE Adresse (49208) fuer alle
    // Treiber. Ohne diese Zeile faengt jede Rueckkehr auf die Weltkarte --
    // aus einer Stadt, einem Kampf, einem Dungeon -- wieder bei 0 an, und der
    // 32er-Nahrungstakt kommt im Normalspiel praktisch nie zum Zug.
    if (monster_owner != nullptr) {
        _turn_processor->use_shared_counter(monster_owner->turn_counter_state);
    }
    // Nr. 262: die Abschlusszeilen des Kampfes stehen im Original noch im
    // Fenster, wenn die Weltkartenschleife weiterlaeuft (`twna` Z. 258
    // `GOTO3` wechselt keinen Bildschirm). Der Port wechselt die Szene, holt
    // sie also hier herueber -- VOR dem Eintrittszug, dessen eigene
    // Meldungen im Original ebenfalls darunter erscheinen.
    _show_carried_screen_messages();
    _process_world_entry_turn();
    _round_timer->start();
}

// Uebernimmt die Textfensterzeilen, die eine vorherige Szene abgelegt hat
// (Abweichung Nr. 262, siehe `GameStateData.carried_screen_messages`) --
// derzeit der Kampfabschluss mit Siegzeile und Beuteblock.
void WorldMapView::_show_carried_screen_messages() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || _ingame_screen == nullptr) {
        return;
    }
    Array carried = game_state->take_carried_screen_messages();
    if (carried.is_empty()) {
        return;
    }
    _ingame_screen->restore_message_lines(carried, true);
}

// Abweichung Nr. 79.4 -- der Eintrittszug der Weltkarte.
//
// `twna` Z. 3 (`FORI=0TO6:POKE49279+I,1:NEXT:GOSUB275`) endet ohne Sprung und
// faellt auf Z. 4 durch. Der komplette Rundenkopf laeuft also EINMAL, bevor
// die erste Taste gelesen wird -- genau wie bei den Ortstreibern (Nr. 79):
//
//   4 SYS5966:SYS5440:WH=PEEK(49157):KP=.:IFPEEK(49245)THENIFFNR(3)=1THENGOSUB259
//   5 GOSUB268:IFPEEK(49244)=.THENGOSUB262
//   6 IFPEEK(2)=10GOTO284
//   7 IF(PEEK(49208)AND31)=.THENIFPEEK(49244)THENGOSUB581
//   8 IFPEEK(2)=6THENGOSUB264
//
// Das sind Gift (259), Astralregeneration (268), Hungerschaden (262), Lava
// (284) und der 32er-Nahrungstakt (581) -- samt Todespruefungen. Der
// Eintritt kann also toeten. Die wandernden Gegner ziehen ebenfalls mit:
// `SYS5966` in Z. 4 ruft `l14C3` (bewegen) und `l16A1` (spawnen), siehe
// docs/world_map_monster_pursuit_analysis.md Abschnitt 2.
//
// Der Begegnungswurf aus Z. 10-12 laeuft mit -- er haengt am Rundenkopf,
// nicht am Schritt (siehe _process_turn_and_encounter()).
void WorldMapView::_process_world_entry_turn() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr) {
        return;
    }
    // **Auch nach einem Kampf** (Abweichung Nr. 94). Hier stand bis zum
    // 2026-08-20 eine Ausnahme: "Z. 57 ff. kehren per `GOTO` zurueck, nicht
    // per `RUN`". Der erste Halbsatz stimmt, der Schluss nicht -- das Ziel
    // dieses `GOTO` ist Z. 3 (Z. 151 Flucht, Z. 255/258 Sieg), und Z. 3 ist
    // genau die Zeile, die auf Z. 4 durchfaellt. Der Rundenkopf laeuft also
    // nach jedem Kampfausgang ausser dem Tod.
    //
    // Nr. 439: der Eintrittszug meldet sich wie jeder andere. Erst kommen
    // seine Zeilen (Z. 4-8), dann das Dreieck (Z. 9). Hier fehlte die
    // Ausgabe ganz -- Gift und Hunger zogen nach dem Kampf stumm ab.
    if (_ingame_screen != nullptr) {
        _ingame_screen->withdraw_idle_cursor();
    }
    _finish_turn();
}

// Fortschreibung des Rundentimers (siehe RoundTimerService-Klassendoku).
// Nur der Editor-Hint-Schutz lebt hier -- die eigentliche Logik steht in
// _advance_round_timer(), damit Tests sie ohne echten Engine-Frame und
// ohne den (im MCP-Testrunner immer wahren) is_editor_hint()-Zustand
// direkt aufrufen koennen.
void WorldMapView::_process(double delta) {
    if (Engine::is_editor_hint()) {
        return;
    }
    _advance_round_timer(delta);
}

// Pausiert automatisch, sobald ein Modus mit eigener Eingabeschleife aktiv
// ist, und wird beim Verlassen eines solchen Modus zurueckgesetzt --
// originalgetreu laeuft der Timer ausschliesslich im Aussenwelt-Leerlauf
// (siehe docs/original_round_timer_and_auto_wait_analysis.md Abschnitt 4).
void WorldMapView::_advance_round_timer(double delta) {
    // `_is_searching`: waehrend der WAIT-Schleife von Z. 426 steht im
    // Original das ganze Programm, also auch die Z-Zaehlschleife. Ohne diese
    // Sperre schiebt der Leerlaufcursor eine Zeile zwischen die Punkte.
    // `_is_flying`: die Flugschleife (Z. 45-54) enthaelt den Leerlaufzaehler
    // aus Z. 13 nicht -- im Flug gibt es kein "WARTEN...".
    // `_is_galloping`: Z. 583 springt auf Z. 15, also ebenfalls an Z. 13
    // vorbei.
    // `_awaiting_save_confirmation`: Z. 461 ist ein `GETU$`-Rueckspruenglauf
    // OHNE Zaehler (`GETU$:IFU$<>CHR$(13)GOTO461`) -- anders als die
    // Katapultabfrage laeuft hier keine Uhr, das Original wartet unbegrenzt.
    // Die Zauber-BUCHSTABENabfrage laeuft dagegen mit -- Z. 292 zaehlt
    // (`Z=Z+1` steht in derselben Zeile wie das Sprungziel) und faellt nach
    // 600 Durchlaeufen in Z. 294 "KEINER". Nur ihre Folgeabfragen (Menge der
    // WUNDERHEILUNG, Ja/Nein des Bannbrechers) warten unbegrenzt; das
    // entscheidet _spell_letter_prompt_open() (Abweichung Nr. 100).
    // Dasselbe gilt fuer die Ausruestungsabfrage (Z. 233/248, Abweichung
    // Nr. 101): sie zaehlt mit und steht deshalb NICHT in der Sperrliste.
    // Bis zum 2026-08-21 stand hier `is_inventory_open()` -- das
    // Inventarmenue hatte keinen Zaehler und musste ihn anhalten.
    bool spell_letter_prompt = _spell_letter_prompt_open();
    bool blocked = _is_transitioning || is_encounter_in_progress() || _player_is_dead || is_inventory_overview_open() || _is_searching
                   || _is_concentrating || is_paused() || _is_flying || _is_galloping || _awaiting_save_confirmation
                   || is_shield_prompt_open()
                   || (_non_combat_spell_conversation != nullptr && truthy(prop(_non_combat_spell_conversation, "is_active"_s))
                       && !spell_letter_prompt);
    if (blocked) {
        _round_timer->pause(WAIT_PAUSE_MODAL);
        return;
    }
    if (_round_timer->pause_reasons.has(WAIT_PAUSE_MODAL)) {
        _round_timer->resume(WAIT_PAUSE_MODAL);
        _round_timer->reset(WAIT_ORIGIN_RESUMED_FROM_MODAL);
        return;
    }
    if (_round_timer->state == RoundTimerState::State::IDLE) {
        _round_timer->start();
        return;
    }
    // Z. 13 zaehlt bis 600 in der Erkundungsschleife, Z. 292 ebenfalls bis
    // 600 -- aber langsamer, weil die Zeile 279 Zeilen tiefer im Programm
    // liegt (gemessen, siehe RoundTimerService.LETTER_PROMPT_*).
    //
    // Die Ausruestungsabfrage teilt sich diesen Wert: er ist an genau ihrer
    // Zeile gemessen worden (`233 Z=Z+1:GETU$:IFZ<600ANDU$=""GOTO233`,
    // 2,056 Jiffies je Schritt, 1233 Jiffies fuer 600 Schritte = 20,6 s).
    bool letter_prompt = spell_letter_prompt || is_equipment_prompt_open();
    _round_timer->duration_seconds =
        letter_prompt ? RoundTimerService::LETTER_PROMPT_DURATION_SECONDS : RoundTimerService::DEFAULT_DURATION_SECONDS;
    Ref<RoundTimerResult> result = _round_timer->advance(delta);
    if (result->auto_wait_requested) {
        _round_timer->acknowledge_auto_wait();
        // Z. 292 -> 294: "KEINER", dann `RETURN` nach Z. 25 und `GOTO4`.
        if (spell_letter_prompt) {
            _resolve_spell_letter_timeout();
            return;
        }
        // Z. 233/248 verlassen die Schleife mit leerem `U$`; Z. 234/249
        // setzen daraufhin die getragene Ausruestung ein. Kein "WARTEN..."
        // -- die Abfrage hat ihren eigenen Ausgang.
        if (is_equipment_prompt_open()) {
            _resolve_equipment_timeout();
            return;
        }
        // Die Katapultabfrage hat ihren EIGENEN Zaehler (Z. 441 setzt `Z=0`,
        // Z. 442 zaehlt bis 600) und ihr eigenes Ende: sie meldet "KEINE"
        // und faellt in die Hauptschleife, statt "WARTEN..." zu drucken.
        // Ohne diese Abzweigung zog der Port hier einen stillen Wartezug,
        // waehrend die Abfrage offen stehen blieb. Die DAUER ist die der
        // Weltkarte -- selber Treiber, gleiche zweizeilige Bauform, aber
        // nicht eigens gemessen (siehe RoundTimerService).
        if (_awaiting_catapult_direction) {
            _abort_catapult_prompt();
            return;
        }
        _perform_wait(WAIT_ORIGIN_ROUND_TIMER);
    }
}

// Zentrale WARTEN-Aktion (Original-Taste Leertaste, `ddd.twna.prg` Z. 20/34:
// `IFU$=" "GOTO34` / `PRINT"WARTEN...":GOTO4`). Der Rundentimer (Auto-Wait,
// Z. 13) loest denselben Codepfad aus -- siehe
// docs/original_round_timer_and_auto_wait_analysis.md Abschnitt 1. `origin`
// dient ausschliesslich der Debug-/Testunterscheidung (siehe
// _update_debug_text()), nicht der Spiellogik selbst: beide Ausloeser
// verarbeiten exakt denselben Zug.
//
// append_movement_result() statt show_message() (Nutzerhinweis, per
// Live-VICE-Referenzscreenshot bestaetigt): "WARTEN..." haengt wie eine
// Bewegungsmeldung an die bereits stehende Cursor-Zeile an ("▶WARTEN..."),
// das Dreieck bleibt erhalten -- show_message() wuerde die Zeile komplett
// ersetzen und das Dreieck loeschen (nur "BLOCKIERT!" und aehnliche echte
// Ersetzungsmeldungen tun das im Original tatsaechlich).
void WorldMapView::_perform_wait(String origin) {
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result("WARTEN..."_s);
    }
    // Die abschliessende Cursorzeile druckt _update_status_ingame_screen()
    // -- erst hinter den Zugmeldungen, siehe _non_movement_action_pending.
    _non_movement_action_pending = true;
    _process_turn_and_encounter();
    _update_status();
    _round_timer->reset(origin);
}

Ref<RoundTimerService> WorldMapView::get_round_timer() {
    return _round_timer;
}

Int WorldMapView::get_tiles_drawn_count() {
    return _tiles_drawn;
}

String WorldMapView::get_last_error() {
    return _last_error;
}

Ref<WorldPlayer> WorldMapView::get_player() {
    return _player;
}

Ref<MapData> WorldMapView::get_map_data() {
    return _map_data;
}

Ref<WorldViewportRenderer> WorldMapView::get_viewport_renderer() {
    return _viewport_renderer;
}

TypedArray<PackedInt32Array> WorldMapView::get_last_viewport_cells() {
    return _last_viewport_cells;
}

Ref<TileMapLayer> WorldMapView::get_tile_layer() {
    return _tile_layer;
}

Ref<TileMapLayer> WorldMapView::get_actor_layer() {
    return _actor_layer;
}

Ref<IngameScreen> WorldMapView::get_ingame_screen() {
    return _ingame_screen;
}

// Abweichung Nr. 290 -- der letzte Bildbefehl vor dem Todestext. Gerufen von
// DeathFlowController.capture_death_viewport(), unmittelbar bevor die Szene
// faellt.
//
//   259 …POKE892,H:SYS4361:K=1                      Gift: Marker weg
//   260 IFHP<1THENHP=0:POKE892,26:SYS4361:GOTO530   die Leiche, dann Z. 530
//   263 …K=2:GOTO260                                Hunger nimmt denselben Weg
//   285 …HP=HP-30:…:IFHP<1THENK=4:GOTO530           Lava: KEIN POKE 26
//
// Zelle 892 ist die Pufferzelle des Spielerfelds -- im Port die Mitte des
// 11x11-Ausschnitts (WorldViewportRenderer.CENTER), auf der Akteurebene.
//
// **Der Lavatod legt die Figur nicht.** Z. 285 springt ohne `POKE…,26`
// direkt zu Z. 530; die Zelle traegt dort noch den Ereignismarker (Zeichen
// 23, Farbe 10), den Z. 285 selbst gesetzt und -- anders als Z. 259/263 --
// nie zurueckgenommen hat. Wer verbrennt, sieht deshalb den orangen Marker
// auf seinem Feld und keine Leiche. Kein Versehen dieses Baus, sondern der
// Unterschied zwischen den beiden Zeilen; `POKE51226,15` in Z. 530 faerbt
// dann eine Kachel um, die gar nicht im Bild ist.
Dictionary WorldMapView::prepare_death_viewport() {
    if (_actor_layer == nullptr || _viewport_renderer == nullptr) {
        return Dictionary();
    }
    Int cause = _last_death_result != nullptr ? _last_death_result->death_cause : WorldTurnResult::DeathCause::NONE;
    if (cause == WorldTurnResult::DeathCause::BURNED) {
        _set_event_marker(LAVA_MARKER_COLOR_INDEX);
    }
    if (cause != WorldTurnResult::DeathCause::POISON && cause != WorldTurnResult::DeathCause::STARVATION) {
        return Dictionary();
    }
    Int atlas_x = MapTilesetBuilder::get_actor_atlas_x_for_graphic_id(MapTilesetBuilder::PLAYER_DOWN_GRAPHIC_ID);
    if (atlas_x < 0) {
        return Dictionary();
    }
    Vector2i cell = _viewport_renderer->get_center();
    _actor_layer->set_cell(cell, MapTilesetBuilder::SOURCE_ID, Vector2i(atlas_x, 0));
    return dict({{"corpse_layer"_s, _actor_layer->name}, {"corpse_cell"_s, cell}});
}

Ref<WorldEncounterRoller> WorldMapView::get_encounter_roller() {
    return _encounter_roller;
}

// Erlaubt Tests, einen deterministisch geseedeten Roller einzusetzen (siehe
// tests/test_game_state.gd Begegnungstests). Nicht fuer Produktionscode
// gedacht -- der Standard-Roller mit echtem Zufall bleibt sonst aktiv.
void WorldMapView::set_encounter_roller(Ref<WorldEncounterRoller> roller) {
    _encounter_roller = roller;
}

// Der Zustand lebt im GameState -- ohne GameState (reine Renderer-Tests)
// wird ein leerer Ersatz geliefert, damit das Zeichnen nicht abstuerzt.
Ref<WorldMonsterState> WorldMapView::get_monster_state() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr) {
        return _fallback_monster_state;
    }
    if (game_state->world_monster_state == nullptr) {
        game_state->world_monster_state = make<WorldMonsterState>();
    }
    return game_state->world_monster_state;
}

// Fuer Tests/Debug: deterministischen Wuerfel fuer Spawn und Startkante
// einsetzen (siehe set_encounter_roller() fuer dasselbe Testmuster).
void WorldMapView::set_monster_rng(Ref<RandomNumberGenerator> rng) {
    _monster_rng = rng;
}

// Trefferwurf des Katapults (`FNR(20)`, Z. 450) -- bewusst getrennt vom
// Gegner- und Begegnungswuerfel, damit Tests nur diesen festlegen koennen.
void WorldMapView::set_catapult_rng(Ref<RandomNumberGenerator> rng) {
    _catapult_rng = rng;
}

Ref<WorldTurnProcessor> WorldMapView::get_turn_processor() {
    return _turn_processor;
}

// Erlaubt Tests, einen deterministisch geseedeten Zugprozessor einzusetzen
// (siehe set_encounter_roller() fuer dasselbe Testmuster).
void WorldMapView::set_turn_processor(Ref<WorldTurnProcessor> processor) {
    _turn_processor = processor;
}

// Erlaubt Tests, einen deterministisch geseedeten RNG fuer den Alraune-Fund
// einzusetzen (siehe set_encounter_roller() fuer dasselbe Testmuster).
void WorldMapView::set_search_rng(Ref<RandomNumberGenerator> rng) {
    _search_rng = rng;
}

// true, sobald ein WorldTurnProcessor-Ergebnis den Charakter als tot meldet
// (Vitalitaet <= 0). Einzige Quelle der Wahrheit ist dieses Flag; es gibt
// bewusst keinen Game-Over-Bildschirm, siehe Klassendoku zu _player_is_dead.
bool WorldMapView::is_player_dead() {
    return _player_is_dead;
}

bool WorldMapView::is_transitioning_to_location() {
    return _is_transitioning;
}

// true, sobald GameState eine laufende Zufallsbegegnung fuehrt (siehe
// docs/turn_and_encounter_system_analysis.md Abschnitt 3.2: "WorldMapView
// muss weitere Bewegung sperren"). Einzige Quelle der Wahrheit ist
// GameState.has_pending_encounter() -- kein doppelt gefuehrter lokaler Zustand.
bool WorldMapView::is_encounter_in_progress() {
    Ref<GameStateData> game_state = _get_game_state();
    return game_state != nullptr && game_state->has_pending_encounter();
}

// Welche Buchstabenabfrage offen steht -- fuer Tests und fuer die
// Timerweiche (Z. 233/248 zaehlen langsamer als die Hauptschleife).
Int WorldMapView::get_equipment_prompt() {
    return _equipment_prompt;
}

bool WorldMapView::is_equipment_prompt_open() {
    return _equipment_prompt == EquipmentPrompt::WEAPON || _equipment_prompt == EquipmentPrompt::ARMOR;
}

// Steht die Schildrueckfrage aus Z. 240 offen? (Abweichung Nr. 202)
//
// Getrennt von is_equipment_prompt_open(), weil die beiden Abfragen
// verschieden ticken: die Buchstabenabfrage laeuft in eine Zeitgrenze
// (Z. 233 `IFZ<600`), die Schildfrage nicht (Z. 241/243 ohne Zaehler). Der
// Rundentimer wird deshalb pausiert, solange sie offen steht.
bool WorldMapView::is_shield_prompt_open() {
    return _equipment_prompt == EquipmentPrompt::SHIELD;
}

// Fuer Tests, die die schreibgeschuetzte Original-Inventuranzeige direkt
// ansprechen wollen, ohne selbst Tasten zu simulieren.
Ref<InventoryOverviewMenu> WorldMapView::get_inventory_overview_menu() {
    return _inventory_overview_menu.to<InventoryOverviewMenu>();
}

bool WorldMapView::is_inventory_overview_open() {
    return _inventory_overview_menu != nullptr && truthy(prop(_inventory_overview_menu, "is_open"_s));
}

void WorldMapView::_unhandled_input(Ref<InputEvent> event) {
    // Z. 426 (fuenf WAIT-Schritte), Z. 583 (springt auf Z. 15 zurueck, ohne
    // ein neues `GETU$`) und die Flugbahn des Katapults fragen keine Taste
    // ab. Der KERNAL merkt sie sich, das naechste `GETU$` liest sie (Nr. 537).
    if (_is_busy_with_a_loop()) {
        _typed_keys->push(event);
        _consume_input();
        return;
    }
    // Z. 461 `GETU$:IFU$<>CHR$(13)GOTO461` -- der Speicherdialog nimmt bis
    // zum RETURN gar nichts anderes an, auch keinen Abbruch.
    if (_awaiting_save_confirmation) {
        _handle_save_confirmation_input(event);
        _consume_input();
        return;
    }
    // Z. 442-448: waehrend die Richtungsabfrage laeuft, nimmt das Original
    // ausschliesslich die vier Richtungstasten an -- jede andere Taste
    // beendet sie mit "KEINE".
    if (_awaiting_catapult_direction) {
        _handle_catapult_direction_input(event);
        _consume_input();
        return;
    }
    // Z. 45-49: waehrend des Fluges kennt das Original nur fuenf Tasten --
    // `L` und die vier Richtungen. Jede andere faellt durch alle IF-Zeilen
    // und bewirkt nichts; die Hauptschleife wird gar nicht erreicht.
    if (_is_flying) {
        _handle_flight_input(event);
        _consume_input();
        return;
    }
    // Z. 458 `GETU$:IFU$=""GOTO458`: waehrend die Anzeige blinkt, beendet
    // JEDE Taste die Pause -- und tut sonst nichts.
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
    if (_non_combat_spell_conversation != nullptr && truthy(prop(_non_combat_spell_conversation, "is_active"_s))) {
        _handle_non_combat_spell_input(event);
        _consume_input();
        return;
    }
    if (is_inventory_overview_open()) {
        invoke(_inventory_overview_menu, "handle_input"_s, event);
        _consume_input();
        return;
    }
    // Z. 233/248 `GETU$`: waehrend die Buchstabenabfrage laeuft, nimmt das
    // Original JEDE Taste an -- eine ausserhalb der Spanne waehlt die
    // getragene Ausruestung (Z. 234/249). Es gibt hier kein Warten auf eine
    // gueltige Eingabe.
    // Z. 241/243 `GETU$` -- nur "J" und "N" kommen hier heraus, jede andere
    // Taste faellt ueber Z. 243 zurueck in die Schleife (Nr. 202).
    if (is_shield_prompt_open()) {
        _handle_shield_prompt_input(event);
        _consume_input();
        return;
    }
    if (is_equipment_prompt_open()) {
        _handle_equipment_letter_input(event);
        _consume_input();
        return;
    }
    // Z. 32 `IFU$="Q"GOTO460` steht in der Hauptschleife: solange eine
    // Abfrage offen ist, gehoert das `Q` ihr. Stand diese Pruefung weiter
    // oben, oeffnete `Q` mitten in "-WELCHER?" den Speicherdialog, und die
    // MAGISCHE AXT (Buchstabe Q der Waffenliste) war nicht waehlbar (Nr. 355).
    if (_is_save_input(event)) {
        _save_current_game();
        _consume_input();
        return;
    }
    if (_is_spell_input(event)) {
        if (!_is_transitioning && !is_encounter_in_progress() && !_player_is_dead) {
            _start_non_combat_spell_conversation(SpellCastingService::CONTEXT_WORLD, ""_s);
        }
        _consume_input();
        return;
    }
    if (_is_inventory_toggle_input(event)) {
        if (!_is_transitioning && !is_encounter_in_progress() && !_player_is_dead) {
            _open_inventory_overview();
        }
        _consume_input();
        return;
    }
    if (_is_equip_weapon_input(event)) {
        if (!_is_transitioning && !is_encounter_in_progress() && !_player_is_dead) {
            _start_equipment_prompt(EquipmentPrompt::WEAPON);
        }
        _consume_input();
        return;
    }
    if (_is_search_input(event)) {
        if (!_is_transitioning && !is_encounter_in_progress() && !_player_is_dead) {
            _perform_search();
        }
        _consume_input();
        return;
    }
    if (_is_catapult_input(event)) {
        if (!_is_transitioning && !is_encounter_in_progress() && !_player_is_dead) {
            _begin_catapult();
        }
        _consume_input();
        return;
    }
    if (_is_position_input(event)) {
        if (!_is_transitioning && !is_encounter_in_progress() && !_player_is_dead) {
            _show_position_reading();
        }
        _consume_input();
        return;
    }
    if (_is_equip_armor_input(event)) {
        if (!_is_transitioning && !is_encounter_in_progress() && !_player_is_dead) {
            _start_equipment_prompt(EquipmentPrompt::ARMOR);
        }
        _consume_input();
        return;
    }
    if (_is_gallop_input(event)) {
        if (!_is_transitioning && !is_encounter_in_progress() && !_player_is_dead) {
            _toggle_gallop();
        }
        _consume_input();
        return;
    }
    if (_is_pause_input(event)) {
        if (!_is_transitioning && !is_encounter_in_progress() && !_player_is_dead) {
            _begin_pause();
        }
        _consume_input();
        return;
    }
    if (_is_takeoff_input(event)) {
        if (!_is_transitioning && !is_encounter_in_progress() && !_player_is_dead) {
            _begin_flight();
        }
        _consume_input();
        return;
    }
    if (_is_enter_location_input(event)) {
        _handle_travel_or_enter_input();
        _process_enter_result_turn();
        _update_status();
        _consume_input();
        return;
    }
    if (_is_transitioning || is_encounter_in_progress() || _player_is_dead) {
        return;
    }
    if (_is_wait_input(event)) {
        _perform_wait(WAIT_ORIGIN_MANUAL);
        _consume_input();
        return;
    }
    event = _held_step->filter(event);
    if (event == nullptr) {
        return;
    }
    Vector2i direction = _direction_from_input(event);
    if (direction == Vector2i::ZERO) {
        // Z. 33 `PRINT"WIE BITTE..?":GOTO4` -- jede Taste, die keine der
        // Befehlszeilen Z. 15-32 trifft, meldet sich UND zieht eine Runde.
        // Der Port hat sie bisher stillschweigend verworfen; Gift, Hunger und
        // Sumpfgas kamen dadurch seltener als im Original.
        //
        // Nur echte Tastendruecke zaehlen: Mausereignisse und
        // Loslass-Ereignisse erreichen die Original-Schleife gar nicht
        // (Z. 14 `GETU$`).
        Ref<InputEventKey> key_event = cast<InputEventKey>(event);
        if (key_event == nullptr || !key_event->pressed || key_event->echo) {
            return;
        }
        _consume_input();
        if (_ingame_screen != nullptr) {
            _ingame_screen->append_movement_result(UNKNOWN_COMMAND_TEXT());
        }
        _finish_turn();
        _round_timer->reset(WAIT_ORIGIN_MANUAL);
        return;
    }
    if (_map_data == nullptr) {
        return;
    }
    _consume_input();
    // Wie _perform_search() bewusst OHNE `await` aufgerufen: die Methode ist
    // nur dann eine Koroutine, wenn der Galopp mehrere Schritte macht.
    _perform_move(direction);
}

// Ein Bewegungszug (Z. 15-19, danach Z. 582/583). Mit Galopp sind das
// mehrere Schritte in dieselbe Richtung, mit einer gemessenen Pause
// dazwischen -- deshalb kann die Methode warten.
//
// Die Richtungszeile druckt Z. 15 VOR der Begehbarkeitspruefung und einmal
// je Versuch; sie entsteht deshalb hier und nicht in
// _update_status_ingame_screen(). Nur der erste Versuch haengt sich an das
// `▶` aus Z. 9 -- alle weiteren beginnen nach dem `SYS5681` am Ende von
// Z. 583 eine eigene, dreiecklose Zeile.
Task<void> WorldMapView::_perform_move(Vector2i direction) {
    // Z. 582 liest `PEEK(2)`, und `$02` beschreibt nur `SYS5966` in Z. 4 --
    // also das Feld, VON dem der Zug ausgeht, nicht das Ziel.
    Int origin_tile_id = _round_terrain_id >= 0 ? _round_terrain_id : _player->get_current_tile_id();
    Ref<GameStateData> game_state = _get_game_state();
    bool gallop_active = game_state != nullptr && game_state->travel_state != nullptr && game_state->travel_state->gallop_active;
    Int planned_steps = WorldGallopService::steps_per_turn(_travel_mode(), gallop_active, origin_tile_id);
    for (Int step = 0, step_end = planned_steps; step < step_end; ++step) {
        if (step > 0) {
            // Z. 583 zeichnet zwischen zwei Schritten alles neu; gemessen
            // sind das 0,219 s. Bei Dauer 0 (Tests) laeuft die Schleife
            // synchron durch -- ohne diesen Zweig gaebe es kein `await` und
            // damit keinen Rueckgabepunkt.
            if (gallop_step_delay_seconds > 0.0) {
                _is_galloping = true;
                co_await get_tree()->create_timer(gallop_step_delay_seconds)->timeout;
                if (!is_inside_tree() || _map_data == nullptr || _ingame_screen == nullptr) {
                    _is_galloping = false;
                    co_return;
                }
            }
        }
        // `$12EC CMP #$1C`: alles ab 28 im Kartenpuffer sperrt, und Z. 35-38
        // geben nur Fahrzeuge wieder frei -- ein Gegner nie (Nr. 482).
        Ref<WorldMonsterState> monsters = get_monster_state();
        String result =
            monsters != nullptr && monsters->has_slot_at(direction) ? _player->refuse_move(direction) : _player->try_move(direction);
        _move_result_pending = true;
        _show_direction_line(step == 0, result);
        if (result != WorldPlayer::RESULT_MOVED) {
            break;
        }
        _play_step_sound();
        _update_game_state_after_move();
        // Die Gegner-Offsets sind relativ zum Spieler -- jede der vier
        // Schrittroutinen des Originals rechnet den eigenen Schritt aus
        // allen zehn Slots heraus (siehe
        // WorldMonsterService.shift_offsets_after_player_step()). Das gilt
        // pro EINZELSCHRITT, ein Galoppzug verschiebt also dreimal.
        WorldMonsterService::shift_offsets_after_player_step(get_monster_state(), direction);
        if (use_original_viewport) {
            _draw_original_viewport(step < planned_steps - 1);
        }
        _update_player_marker();
        _follow_player();
    }
    if (_is_galloping) {
        _held_step->restart();
    }
    _is_galloping = false;
    // Z. 4-14 laufen erst, wenn ALLE Schritte des Zuges gemacht sind:
    // Z. 583 kennt weder Gift noch Hunger noch einen Begegnungswurf.
    //
    // Ein BLOCKIERTER Schritt zieht die Runde trotzdem: Z. 19 springt nach
    // Z. 35, und Z. 39 ("BLOCKIERT!") endet auf `GOTO4` wie jede andere
    // Taste. Nur der Begegnungswurf bleibt dem echten Schritt vorbehalten --
    // deshalb wandert das Bewegungsergebnis als Parameter mit.
    _process_turn_and_encounter();
    if (use_original_viewport) {
        _draw_original_viewport();
    }
    _update_player_marker();
    _follow_player();
    _update_status();
    _round_timer->reset(WAIT_ORIGIN_MOVEMENT);
    _replay_typed_keys();
}

bool WorldMapView::_is_busy_with_a_loop() {
    return _is_searching || _is_galloping || _is_firing_catapult || _is_concentrating;
}

// Die waehrend einer Schleife getippten Tasten, der Reihe nach. Ein Ueberfall
// leert den Puffer (Z. 58 `POKE198,0`).
void WorldMapView::_replay_typed_keys() {
    while (!_typed_keys->is_empty() && !_is_busy_with_a_loop()) {
        if (!is_inside_tree() || _is_transitioning || is_encounter_in_progress() || _player_is_dead) {
            _typed_keys->clear();
            return;
        }
        _unhandled_input(_typed_keys->take());
    }
}

// Z. 15-18: `PRINT"NORDEN{13}"`, unabhaengig davon, ob der Schritt gelingt.
// `RESULT_UNKNOWN` ist dagegen eine Porterfindung der Zugangstabelle und
// bekommt wie bisher keine Richtungszeile -- die Meldung "NICHT HIER!"
// stammt im Original allein aus der Landepruefung des Fluges (Z. 56).
void WorldMapView::_show_direction_line(bool is_first_step, String result) {
    if (_ingame_screen == nullptr || result == WorldPlayer::RESULT_UNKNOWN) {
        return;
    }
    String name = _direction_name(_player->last_move_direction);
    if (is_first_step) {
        _ingame_screen->append_movement_result(name);
        return;
    }
    _ingame_screen->show_idle_cursor();
    _ingame_screen->show_message(name);
}

// Ein erfolgreicher Szenenwechsel kann diesen Knoten bereits aus dem Baum
// geloest haben, wodurch der Viewport hier schon null ist.
void WorldMapView::_consume_input() {
    Ref<Viewport> viewport = get_viewport();
    if (viewport != nullptr) {
        viewport->set_input_as_handled();
    }
}

// Original-Taste B zum Betreten eines Ortes (docs/location_entry_analysis.md
// Abschnitt 3). Enter/Kp-Enter ist eine zusaetzliche, moderne Alternative;
// B bleibt die verbindliche Originaltaste.
bool WorldMapView::_is_enter_location_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return KeyboardLayout::matches(key_event, KEY_B) || key_event->physical_keycode == KEY_ENTER
           || key_event->physical_keycode == KEY_KP_ENTER;
}

// Original-Taste Leertaste fuer die manuelle WARTEN-Aktion (`ddd.twna.prg`
// Z. 20: `IFU$=" "GOTO34`) -- derselbe Codepfad wie der automatische
// Rundentimer-Ablauf (siehe _perform_wait()).
bool WorldMapView::_is_wait_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return key_event->physical_keycode == KEY_SPACE;
}

// Original-Taste I zum Oeffnen der schreibgeschuetzten Inventuranzeige
// (docs/inventory_system_analysis.md Abschnitt 2, Z. 26).
bool WorldMapView::_is_spell_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    // Nr. 264: der Buchstabe auf der Taste, nicht die US-QWERTY-Position --
    // dort liegt auf einem deutschen Layout das `Y`.
    return KeyboardLayout::matches(key_event, KEY_Z);
}

Task<void> WorldMapView::_handle_non_combat_spell_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        co_return;
    }
    // Stand die BUCHSTABENabfrage offen? Nur deren Eingabezeile hat kein
    // Zeilenende (Z. 291 endet auf `;`) -- die Mengenabfrage der
    // WUNDERHEILUNG und die Ja/Nein-Abfrage des Bannbrechers sind eigene
    // Zeilen. Vor `handle_keycode()` gefragt, weil der Aufruf das Menue
    // schliesst.
    bool continues_prompt_line =
        prop(prop(_non_combat_spell_conversation, "state"_s), "mode"_s) == NonCombatSpellConversationState::Mode::AWAITING_SPELL;
    TypedArray<String> messages =
        invoke(_non_combat_spell_conversation, "handle_keycode"_s, KeyboardLayout::command_keycode(key_event)).to<TypedArray<String>>();
    _show_non_combat_spell_answer(
        prop(prop(_non_combat_spell_conversation, "state"_s), "pending_echo"_s).to<String>(), messages, continues_prompt_line);
    _mark_heal_amount_digit_field();
    if (!co_await _hold_for_concentration(messages)) {
        co_return;
    }
    if (!truthy(prop(_non_combat_spell_conversation, "is_active"_s))) {
        // Z. 309 und Geschwister: `GOSUB306:GOSUB270:SYS6041:...` -- der Klang
        // steht auf derselben Zeile wie "ES GELINGT!", also unmittelbar nach
        // der Meldung. Der Fehlschlag (Z. 304) genauso.
        //
        // **Erst beim Schliessen** (Abweichung Nr. 305). Die WUNDERHEILUNG
        // bleibt nach "ES GELINGT!" offen und fragt drei Ziffern ab; ihr
        // Klang steht in Z. 319 HINTER der dritten. Vorher lief er bei jedem
        // Tastendruck mit gesetztem `last_result` -- bei `D` und bei jeder
        // Ziffer, viermal, und der gruene Blitz aus demselben Ereignis mit.
        // Fuer jeden anderen Zauber schliesst das Menue mit seiner Meldung,
        // dort aendert sich nichts.
        Ref<SpellCastResult> cast_result = prop(prop(_non_combat_spell_conversation, "state"_s), "last_result"_s).to<SpellCastResult>();
        if (cast_result != nullptr) {
            _play_sound_events(array({cast_result->sound_event_id}));
        }
        Ref<GameStateData> game_state = _get_game_state();
        if (game_state != nullptr && game_state->character != nullptr) {
            game_state->character_updated.emit(game_state->character);
        }
        // Z. 25 `IFU$="Z"THENH=0:GOSUB291:GOTO4` -- die Runde haengt an der
        // TASTE, nicht am Ausgang des Menues. Auch "KEINER" (Z. 294) und
        // jede Abweisung kehren mit demselben `GOTO4` zurueck.
        _finish_turn();
        // `GOTO4` -> Z. 9 `Z=0` (Nr. 356).
        _round_timer->reset(WAIT_ORIGIN_MANUAL);
    }
    _replay_typed_keys();
}

// Nr. 558: haelt nach `DU KONZENTRIERST DICH...` inne. `false`: der Ort wurde
// waehrenddessen verlassen.
Task<bool> WorldMapView::_hold_for_concentration(TypedArray<String> messages) {
    double seconds = ConcentrationPause::seconds_in(messages, _ingame_screen);
    if (seconds <= 0.0) {
        co_return true;
    }
    _is_concentrating = true;
    if (!co_await ConcentrationPause::wait(Ref<WorldMapView>(this), seconds)) {
        co_return false;
    }
    _is_concentrating = false;
    co_return true;
}

// `twna` Z. 314/315 `PRINT"{9E}-WIEVIEL? ";:PRINT"{1F}000{9D}{9D}{9D}";` --
// Aufforderung gelb, Schablone blau, getippte Ziffern weiss (Nr. 253).
//
// **Die Weltkarte hatte das nie** (Abweichung Nr. 305): Nr. 253 zaehlte
// "vier Portsysteme" und baute Stadt und Dungeon, der Weltkartenpfad blieb
// ganz weiss -- obwohl `twna` Z. 315 die Originalzeile ist, von der die
// Abweichung ausging. Am Farb-RAM gemessen: `-WIEVIEL? ` gelb (7), `000`
// blau (6), jede getippte Ziffer weiss (1).
void WorldMapView::_mark_heal_amount_digit_field() {
    if (_ingame_screen == nullptr || _non_combat_spell_conversation == nullptr) {
        return;
    }
    if (!truthy(invoke(_non_combat_spell_conversation, "shows_heal_amount_line"_s))) {
        return;
    }
    _ingame_screen->mark_last_line_as_digit_field(
        NonCombatSpellConversation::HEAL_AMOUNT_LABEL.length(),
        invoke(_non_combat_spell_conversation, "heal_amount_placeholder_length"_s).to<Int>(), IngameScreen::PROMPT_COLOR());
}

// Steht gerade die Buchstabenabfrage aus Z. 291/292 offen? Nur sie zaehlt.
bool WorldMapView::_spell_letter_prompt_open() {
    if (_non_combat_spell_conversation == nullptr || !truthy(prop(_non_combat_spell_conversation, "is_active"_s))) {
        return false;
    }
    return prop(prop(_non_combat_spell_conversation, "state"_s), "mode"_s) == NonCombatSpellConversationState::Mode::AWAITING_SPELL;
}

// Z. 294 `PRINT"{9E}KEINER{13}":RETURN` -- und der `RETURN` landet in Z. 25,
// die auf `GOTO4` endet. Der Zeitablauf kostet also einen Zug, genau wie
// jeder andere Ausgang der Abfrage.
void WorldMapView::_resolve_spell_letter_timeout() {
    if (_non_combat_spell_conversation == nullptr) {
        return;
    }
    TypedArray<String> messages = invoke(_non_combat_spell_conversation, "timeout"_s).to<TypedArray<String>>();
    // `timeout()` liefert nur im Buchstabenmodus etwas -- die Eingabezeile
    // steht also, und `KEINER` gehoert an ihr Ende (Nr. 303).
    _show_non_combat_spell_answer(""_s, messages, true);
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr && game_state->character != nullptr) {
        game_state->character_updated.emit(game_state->character);
    }
    _finish_turn();
    _round_timer->reset(WAIT_ORIGIN_ROUND_TIMER);
}

void WorldMapView::_start_non_combat_spell_conversation(String usage_context, String special_location_id) {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr || _ingame_screen == nullptr) {
        return;
    }
    Ref<Script> conversation_script = cast<Script>(load("res://scripts/magic/non_combat_spell_conversation.gd"_s));
    if (conversation_script == nullptr) {
        return;
    }
    _non_combat_spell_conversation = conversation_script->new_();
    _show_spell_menu_head(invoke(_non_combat_spell_conversation, "start"_s, game_state->character, usage_context, special_location_id)
                              .to<TypedArray<String>>());
    // Z. 291 endet auf `Z=0`: die Abfrage zaehlt ab null, nicht ab der schon
    // verstrichenen Leerlaufzeit der Karte (Nr. 356).
    _round_timer->reset(WAIT_ORIGIN_MANUAL);
    _update_debug_text();
}

// Nr. 314: `twna` Z. 291 `PRINT"ZAUBERSPRUCH":SYS5681:PRINT"{9E}-WELCHER? "…`
// -- vor dem Kopf steht kein `SYS5681`, er haengt an der Cursorzeile
// (`▶ZAUBERSPRUCH`), wie im Dungeon (`Dungeon3DController._echo_action_lines()`).
// Hier stand `show_message()`, das den Cursor ersetzte.
void WorldMapView::_show_spell_menu_head(TypedArray<String> messages) {
    if (_ingame_screen == nullptr || messages.is_empty()) {
        return;
    }
    _ingame_screen->append_movement_result(messages[0]);
    if (messages.size() > 1) {
        _ingame_screen->append_new_lines(messages.slice(1));
    }
}

void WorldMapView::_show_non_combat_spell_messages(TypedArray<String> messages) {
    if (_ingame_screen == nullptr || messages.is_empty()) {
        return;
    }
    _ingame_screen->show_message("\n"_s.join(PackedStringArray(messages)));
}

// Der gedrueckte Zauberbuchstabe haengt sich im Original an die STEHENDE
// Eingabezeile (`twna` Z. 295 / `twnm` Z. 4040 `PRINTU$;`), erst danach
// folgen neue Zeilen. `show_message()` wuerde die Eingabezeile stattdessen
// ersetzen -- der Buchstabe waere sofort wieder weg.
// **Abweichung Nr. 303 -- die Eingabezeile hat kein Zeilenende.**
//
//   291 PRINT"ZAUBERSPRUCH{13}":SYS5681:PRINT"{9E}-WELCHER? {05}{C7}{9D}";:Z=0
//   293 IFU$=>"A"ANDU$<="P"GOTO295
//   294 PRINT"{9E}KEINER{13}":RETURN
//   295 PRINTU$;:SYS5681:...
//
// Z. 291 endet auf `;`. **Alles**, was danach kommt, laeuft auf derselben
// Zeile weiter -- der Buchstabe aus Z. 295 ebenso wie das `KEINER` aus
// Z. 294. Und Z. 293 echot die ungueltige Taste NICHT, deshalb steht
// `KEINER` unmittelbar hinter dem Fragezeichen.
//
// Am laufenden Original gemessen (2026-09-14, Ablaufvergleich J):
//
//     ▶ZAUBERSPRUCH
//     -WELCHER? KEINER
//
// Der Port haengte bis dahin nur MIT Echo an; ohne Echo lief es ueber
// `show_message()`, und das ERSETZT die unterste Zeile -- aus
// `-WELCHER? KEINER` wurde ein blankes `KEINER`, und die Frage, auf die es
// antwortet, war weg.
//
// `continues_prompt_line` sagt, ob die stehende Zeile wirklich die
// Buchstabenabfrage ist; die Mengen- und die Ja/Nein-Abfrage des
// Bannbrechers fuehren eigene Zeilen.
void WorldMapView::_show_non_combat_spell_answer(String echo, TypedArray<String> messages, bool continues_prompt_line) {
    if (_ingame_screen == nullptr) {
        return;
    }
    if (!echo.is_empty()) {
        _ingame_screen->append_movement_result(echo);
        if (!messages.is_empty()) {
            _ingame_screen->append_new_lines(messages);
        }
        return;
    }
    if (messages.is_empty()) {
        return;
    }
    if (!continues_prompt_line) {
        _show_non_combat_spell_messages(messages);
        return;
    }
    // Z. 294: die erste Meldung haengt an der Eingabezeile, alles Weitere
    // sind echte neue Zeilen.
    _ingame_screen->append_movement_result(messages[0], _ingame_screen->color_for_message_line(messages[0]));
    if (messages.size() > 1) {
        _ingame_screen->append_new_lines(messages.slice(1));
    }
}

bool WorldMapView::_is_inventory_toggle_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return KeyboardLayout::matches(key_event, KEY_I);
}

// Original-Taste W ("WAFFE BENUTZEN", GOSUB232, siehe
// docs/equipment_system_analysis.md Abschnitt 1) -- oeffnet hier das
// bestehende interaktive Menue direkt bei den Waffen (Korrekturauftrag:
// sauber getrennt von der reinen Anzeige unter `I`).

// Originaltaste Q: DDD-Quellcode.bas Hauptloop Zeile 32 springt zur
// Speicherroutine ab Zeile 460. Kein Load-Hotkey: L ist im Original mit
// Flug/Landen belegt.
bool WorldMapView::_is_save_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return KeyboardLayout::matches(key_event, KEY_Q);
}

// Z. 460: der Kopf des Speicherdialogs. Kopfzeile, Zugzahl, EINE Leerzeile
// (`SYS5681:SYS5681` -- jedes `SYS5681` beginnt eine neue Zeile, das `{13}`
// davor zaehlt nicht), dann die Aufforderung -- und Z. 461 wartet auf
// RETURN, BEVOR ueberhaupt geschrieben wird:
//
//   460 PRINT"ABSPEICHERN":…PRINT"{99}BISHER";:GOSUB529:…PRINT"ZÜGE GESPIELT."
//       …PRINT"{9E}DRÜCKE RETURN.…"
//   461 GETU$:IFU$<>CHR$(13)GOTO461
//
// `GOSUB529` druckt `PEEK(49208)+256*PEEK(49209)+65536*PEEK(49210)` -- den
// Zugzaehler, seit Nr. 69 im GameState. Die Zahl steht in der Zeile mit
// "BISHER", das Wort "ZÜGE GESPIELT." in der naechsten; BASIC setzt vor eine
// positive Zahl ein Leerzeichen, deshalb "BISHER 128" mit Abstand.
//
// **Dokumentierte Abweichung (Nutzerentscheidung 2026-08-16):** Das Original
// rahmt die Aufforderung mit zwei Diskettensymbolen und bittet zweimal um
// einen Diskettenwechsel ("LEG BITTE EINE SPEICHERDISKETTE EIN", Z. 460, und
// "BITTE LEGE JETZT WIEDER DIE SPIEL-DISKETTE EIN", Z. 462). Beides entfaellt
// hier: es gibt kein Laufwerk, und der Spieler kann der Anweisung nicht
// folgen. Der RETURN-Wartepunkt aus Z. 461 bleibt, der zweite aus Z. 464
// entfaellt mit dem Text, zu dem er gehoert.
//
// Eine Kleinigkeit ist dabei bewusst hinzugefuegt: der Leerlaufcursor unter
// der Aufforderung. Z. 460 endet OHNE `{C7}` -- dort zeigen die vier
// Diskettensymbole an, dass etwas erwartet wird; das `{C7}` steht erst in
// Z. 463. Ohne Symbole und ohne Cursor saehe die Zeile aus, als sei der
// Dialog stehen geblieben.
void WorldMapView::_save_current_game() {
    if (_is_transitioning || is_equipment_prompt_open() || is_inventory_overview_open() || is_encounter_in_progress() || _player_is_dead) {
        if (_ingame_screen != nullptr) {
            _ingame_screen->show_message(SAVE_BLOCKED_MESSAGE);
            _ingame_screen->show_idle_cursor();
        }
        return;
    }
    if (_ingame_screen == nullptr) {
        return;
    }
    _awaiting_save_confirmation = true;
    // Farben aus Z. 460: "ABSPEICHERN" erbt das {05} der Eingabezeile (weiss),
    // "BISHER n"/"ZÜGE GESPIELT." stehen hinter {99} (hellgruen -- eine
    // PETSCII-Farbe gilt bis zur naechsten, deshalb erbt die zweite Zeile
    // sie), die Aufforderung hinter {9E} (gelb).
    //
    // **Nr. 307a:** Vor Z. 460 steht kein `SYS5681` -- die Kopfzeile haengt
    // sich an die Cursorzeile aus Z. 9, wie "WARTEN..." und "WIE BITTE..?".
    // Am Original (G64) gemessen: `▶ABSPEICHERN`. Hier stand
    // `show_message()`, das den Cursor ersetzte.
    _ingame_screen->append_movement_result(SAVE_PROMPT_HEADLINE);
    _ingame_screen->append_message_line(
        "%s %d"_s % array({SAVE_PROMPT_TURNS_PREFIX, _turn_processor->get_turn_count()}), IngameScreen::LIGHT_GREEN_MESSAGE_COLOR());
    _ingame_screen->append_message_line(SAVE_PROMPT_TURNS_SUFFIX, IngameScreen::LIGHT_GREEN_MESSAGE_COLOR());
    // G64 Z. 610 `PRINT"ZÜGE GESPIELT.":SYS5681:SYS5681:PRINT…` -- EINE
    // Leerzeile vor der Aufforderung (Nr. 307b, am Original gemessen; hier
    // standen zwei). Die drei Diskettenzeilen der G64 (Z. 610/611) entfallen;
    // die Leerzeile davor bleibt.
    _ingame_screen->append_message_line(""_s);
    _ingame_screen->append_message_line(SAVE_PROMPT_SLOT_QUESTION, IngameScreen::YELLOW_MESSAGE_COLOR());
    _ingame_screen->append_message_line(SAVE_PROMPT_SLOT_RANGE, IngameScreen::YELLOW_MESSAGE_COLOR());
    _ingame_screen->show_idle_cursor();
    _round_timer->reset(WAIT_ORIGIN_MANUAL);
    _update_debug_text();
}

// G64 Z. 613 `GETU$:IFU$<"0"ORU$>"9"GOTO613`: **nur** eine Ziffer bringt den
// Dialog weiter, jede andere Taste laeuft in den Rueckspruenglauf. Ein
// Abbruch ist nicht vorgesehen -- weder unsere Auflage (dort RETURN) noch
// die G64 kennen hier einen.
void WorldMapView::_handle_save_confirmation_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    Int slot = SaveGameRepository::slot_from_keycode(key_event->physical_keycode);
    if (slot < 0) {
        return;
    }
    _awaiting_save_confirmation = false;
    _save_load_controller->current_slot_id = slot;
    _write_save_game(slot);
}

// Z. 462-465: schreiben, melden -- und `GOTO4`. Das Sprungziel IST der Zug
// (siehe [[feedback_a_jump_target_is_the_turn]]), Speichern kostet im
// Original also einen Rundenkopf mit Gift, Astral, Hunger und dem
// 32er-Nahrungstakt. Seit Nr. 69 hat das echte Wirkung, weil der Zugzaehler
// nicht mehr bei jedem Szenenwechsel neu anfaengt.
void WorldMapView::_write_save_game(Int slot) {
    Ref<GameStateData> game_state = _get_game_state();
    Ref<SaveGameOperationResult> result = _save_load_controller->save_game(game_state, "world"_s);
    if (_ingame_screen != nullptr) {
        if (result->success) {
            // G64 Z. 614 `SYS5681:SYS5681:PRINT"   SPEICHERE":SYS5681:
            // PRINT"  SPIEL NR. "U$` -- eine Leerzeile, dann beide Zeilen.
            // Ohne eigenes Farbbyte: die Meldung erbt das `{05}` vom Ende
            // der Z. 612 und ist damit WEISS, nicht rot wie das
            // `{96}OK, SPEICHERE...` unserer Auflage (Nr. 194).
            //
            // **Nr. 307c:** die Leerzeile ERSETZT den Wartecursor, den
            // _save_current_game() unter die Abfrage setzt -- das Original hat
            // dort gar keinen (Z. 612 ohne `{C7}`), seine Zeile unter
            // `VON 0 BIS 9` ist die leere. Gemessen: `VON 0 BIS 9` / leer /
            // `   SPEICHERE`. Hier blieb ein verwaister `▶` darueber stehen.
            _ingame_screen->show_message(""_s);
            _ingame_screen->append_message_line(SAVE_IN_PROGRESS_MESSAGE);
            if (slot >= 0) {
                _ingame_screen->append_message_line("%s%d"_s % array({SAVE_SLOT_MESSAGE_PREFIX, slot}));
            }
        } else {
            _ingame_screen->show_message(SAVE_FAILED_MESSAGE);
        }
    }
    // Z. 465 `PRINT" ":GOTO4`.
    _finish_turn();
    _round_timer->reset(WAIT_ORIGIN_MANUAL);
    _update_debug_text();
}

bool WorldMapView::_is_equip_weapon_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return KeyboardLayout::matches(key_event, KEY_W);
}

// Original-Taste S ("SUCHEN", DDD-Quellcode.bas Z. 426ff., siehe
// WorldSearchService-Klassendoku) -- vier feste Weltkoordinaten mit
// besonderem Fund (Gold/Flavourtext/Zutat).
bool WorldMapView::_is_search_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return KeyboardLayout::matches(key_event, KEY_S);
}

// Z. 439 endet auf `GOTO4` -- und `GOTO4` IST der Zug (Nr. 79). SUCHEN
// kostet also einen, der Aufruf steht unten hinter den fuenf Punkten.
//
// KORRIGIERT 2026-08-20: hier stand "Original verbraucht fuer SUCHEN selbst
// keinen Zug (Z. 439 `GOTO4` ohne GOSUB584/Zug-Subroutine)". Der Aufruf war
// laengst da, nur dieser Kommentar und die WorldSearchService-Klassendoku
// nicht -- und ein Test hielt die widerlegte Aussage fest, ohne sie zu
// messen (siehe test_world_map_search.gd).
Task<void> WorldMapView::_perform_search() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr) {
        co_return;
    }
    Ref<WorldSearchResult> result =
        WorldSearchService::search(game_state->character, game_state->game_flag_state, _player->map_position, _search_rng);
    game_state->character_updated.emit(game_state->character);
    _update_debug_text();
    if (_ingame_screen == nullptr) {
        co_return;
    }
    // Z. 426 druckt "SUCHEN" ohne Zeilenumbruch und haengt die fuenf Punkte
    // einzeln an, mit einer Wartezeit dazwischen -- die Suche laeuft
    // sichtbar ab, statt fertig zu erscheinen.
    _is_searching = true;
    // Nr. 308a: vor Z. 426 kein `SYS5681` -- "SUCHEN" haengt an der
    // Cursorzeile, am Original gemessen `▶SUCHEN.....`. Hier stand
    // `show_message()`, das den Cursor ersetzte.
    _ingame_screen->append_movement_result("SUCHEN"_s);
    TypedArray<double> delays = WorldSearchDotCadence::delays_seconds(_search_animation_phase());
    for (Int i = 0; i < SEARCH_DOT_COUNT; ++i) {
        double delay = delays[i] * search_dot_delay_scale;
        if (delay > 0.0) {
            co_await get_tree()->create_timer(delay)->timeout;
            if (_ingame_screen == nullptr || !is_inside_tree()) {
                _is_searching = false;
                co_return;
            }
        }
        _ingame_screen->append_movement_result("."_s);
    }
    _is_searching = false;
    // Z. 426 setzt hinter den Punkten mit `SYS5681` eine neue Zeile auf,
    // ersetzt die Punktzeile also nicht:
    //
    //     SYS5681:PRINT"{9E}DU FINDEST{13}":SYS5681
    //
    // Das ist EIN Zeilenwechsel vor dem Text und einer danach.
    // append_message_line() ist bereits das Paar aus `SYS5681` und `PRINT`;
    // der zweite `SYS5681` steckt im ersten Eintrag aus `result.messages`
    // (Z. 430/432/434/436/438 drucken ohne eigenen Zeilenwechsel in die
    // bereits frisch aufgeschobene Zeile).
    //
    // KORRIGIERT 2026-08-22: hier stand ein zusaetzliches
    // `push_blank_line()`, also drei Zeilenwechsel statt zwei. Und `{9E}` ist
    // Gelb -- die Stadtvariante derselben Originalzeile faerbte laengst,
    // diese nicht (zwei Umsetzungen, eine Regel).
    _ingame_screen->append_message_line("DU FINDEST"_s, IngameScreen::PROMPT_COLOR());
    // Nr. 421: das `{9E}` aus Z. 426 gilt weiter -- Z. 430-438 tragen kein
    // eigenes Farbbyte, auch `NICHTS.` ist gelb.
    for (String message : result->messages) {
        _ingame_screen->append_message_line(message, IngameScreen::PROMPT_COLOR());
    }
    // Z. 439 `GOTO4`.
    _finish_turn();
    _replay_typed_keys();
}

// Phase des Wasser-Animations-IRQ zum Suchbeginn. Das Original hat keine
// definierte Startphase -- deshalb aus der laufenden Zeit abgeleitet, sofern
// nicht per search_animation_phase_override gepinnt.
Int WorldMapView::_search_animation_phase() {
    if (search_animation_phase_override >= 0) {
        return search_animation_phase_override;
    }
    return WorldSearchDotCadence::phase_at(double(Time::get_ticks_msec()) / 1000.0);
}

// Original-Taste `H` fuer den Galopp (Z. 21 `IFU$="H"GOTO40`).
bool WorldMapView::_is_gallop_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return KeyboardLayout::matches(key_event, KEY_H);
}

// Z. 40-42: der Umschalter selbst. Ohne Pferd oder Einhorn faellt die Taste
// in Z. 33 ("WIE BITTE..?"). Beide Meldungen haengen sich wie "WARTEN..."
// an die Cursorzeile an -- keine der drei Zeilen ruft vorher `SYS5681`.
void WorldMapView::_toggle_gallop() {
    if (_ingame_screen == nullptr) {
        return;
    }
    Ref<GameStateData> game_state = _get_game_state();
    Ref<TravelState> travel_state = game_state != nullptr ? game_state->travel_state : Ref<TravelState>(nullptr);
    // Beide Ausgaenge enden auf `GOTO4`: Z. 41/42 nach dem Umschalten,
    // Z. 40 -> 33 ("WIE BITTE..?") ohne Reittier.
    if (travel_state == nullptr || !WorldGallopService::can_toggle(travel_state->mode)) {
        _ingame_screen->append_movement_result(UNKNOWN_COMMAND_TEXT());
        _finish_turn();
        _round_timer->reset(WAIT_ORIGIN_MANUAL);
        return;
    }
    travel_state->gallop_active = !travel_state->gallop_active;
    _ingame_screen->append_movement_result(_quoted(WorldGallopService::toggle_message(travel_state->gallop_active)));
    _finish_turn();
    _update_debug_text();
    _round_timer->reset(WAIT_ORIGIN_MANUAL);
}

// Reisemodus in der Fuenferskala des Originals (`$C005`), nicht in der
// Viererskala des Kachelkatalogs -- der Galopp unterscheidet Pferd (2) und
// Einhorn (3), die dort beide auf MOUNTED fallen.
Int WorldMapView::_travel_mode() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->travel_state == nullptr) {
        return TravelState::Mode::ON_FOOT;
    }
    return game_state->travel_state->mode;
}

// Original-Taste `_` fuer die Pause (Z. 31 `IFU$="_"THENGOSUB457:GOTO4`).
//
// Auf der C64-Tastatur ist das die Pfeil-nach-links-Taste; auf einer
// PC-Tastatur die Taste mit `-` und `_`. Die Erkennung selbst steht
// layoutunabhaengig in PauseBannerSequence.is_pause_input() -- die reine
// Abfrage auf `physical_keycode` traf auf einem deutschen Layout die
// falsche Taste (Abweichung Nr. 263).
bool WorldMapView::_is_pause_input(Ref<InputEvent> event) {
    return PauseBannerSequence::is_pause_input(event);
}

// Laeuft die Pausenanzeige gerade?
bool WorldMapView::is_paused() {
    return _pause_banner != nullptr && is_instance_valid(_pause_banner);
}

// Nur fuer Tests: die Blinkflaeche.
Ref<PauseBannerView> WorldMapView::get_pause_banner() {
    return _pause_banner;
}

// Z. 457: Anzeige aufbauen und den Klang anschlagen. Der Klang steht VOR
// den sechs Leerzeilen (`GOSUB591` direkt hinter dem ersten `PRINT`).
void WorldMapView::_begin_pause() {
    if (is_paused() || _ingame_screen == nullptr) {
        return;
    }
    OriginalAudioController::play_shared_event("world_pause"_s);
    _pause_banner = PauseBannerSequence::open(_ingame_screen);
}

// Z. 458/459: jede Taste beendet die Pause.
void WorldMapView::_resume_from_pause(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    PauseBannerSequence::close(_ingame_screen, _pause_banner);
    _pause_banner = nullptr;
    // Z. 31 kehrt mit `GOTO4` in die Hauptschleife zurueck -- die ganze
    // Pause kostet also genau EINE Runde, egal wie lange sie gedauert hat.
    // Der Leerlaufcursor steht danach wieder da.
    _finish_turn();
}

// Original-Taste L fuer den Abflug (Z. 22 `IFU$="L"GOTO43`).
bool WorldMapView::_is_takeoff_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return KeyboardLayout::matches(key_event, KEY_L);
}

bool WorldMapView::is_flying() {
    return _is_flying;
}

// Nur fuer Tests/Debug: die Richtung, in die die Echse gerade fliegt.
Vector2i WorldMapView::get_flight_direction() {
    return _flight_direction;
}

// Z. 43/44: ohne Feuerechse "WIE BITTE..?", sonst Ansage, Klang und der
// Sprung in die eigene Flugschleife. Startrichtung ist Norden (`J=.`).
void WorldMapView::_begin_flight() {
    if (_is_flying || _ingame_screen == nullptr) {
        return;
    }
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->travel_state == nullptr) {
        return;
    }
    if (!WorldFlightService::can_take_off(game_state->travel_state->mode)) {
        // Z. 43 springt auf Z. 33; das hat kein `SYS5681` davor und haengt
        // sich deshalb an die Cursorzeile an, statt sie zu ersetzen.
        _ingame_screen->append_movement_result(UNKNOWN_COMMAND_TEXT());
        // Z. 43 springt nach Z. 33, und die endet auf `GOTO4`.
        _finish_turn();
        _round_timer->reset(WAIT_ORIGIN_MANUAL);
        return;
    }
    _flight_direction = WorldFlightService::INITIAL_DIRECTION;
    _flight_landing_requested = false;
    _show_flight_message(_quoted(WorldFlightService::TAKEOFF_TEXT));
    // Z. 44: `GOSUB589` steht hinter dem PRINT und VOR der Schleife -- der
    // Abflugklang faellt einmal und unbedingt, nicht ueber die
    // Achterschranke aus Z. 588.
    _play_sound_events(array({"world_takeoff"_s}));
    // Der Leerlauftimer hat im Flug nichts zu tun (Z. 13 ist nicht Teil der
    // Schleife) -- er wuerde sonst mitten im Flug "WARTEN..." schreiben.
    // `_advance_round_timer()` haelt ihn an, solange `_is_flying` steht.
    _is_flying = true;
    _run_flight_loop();
}

// Z. 45-49. `L` merkt nur den Landewunsch vor; ausgewertet wird er am
// Anfang des naechsten Schleifendurchlaufs, weil das Original `GETU$` am
// Schleifenkopf hat.
void WorldMapView::_handle_flight_input(Ref<InputEvent> event) {
    if (_is_takeoff_input(event)) {
        _flight_landing_requested = true;
        return;
    }
    Vector2i direction = _direction_from_input(event);
    if (direction == Vector2i::ZERO) {
        return;
    }
    _flight_direction = direction;
    // Z. 46-49 drucken den Richtungsnamen und sonst nichts -- kein Schritt,
    // keine Runde. Der naechste Schleifendurchlauf fliegt dann dorthin.
    // Nr. 308d: Z. 46-49 `PRINT"NORDEN":SYS5681:PRINT"@{C7}{9D}";` -- der
    // Name haengt an der Cursorzeile, gemessen `▶OSTEN`.
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(_direction_name(direction));
        _ingame_screen->show_idle_cursor();
    }
}

// Die Schleife aus Z. 45-54: sie laeuft OHNE Eingabe weiter (Z. 45 ist kein
// `IFU$=""GOTO45`) und endet nur durch eine gelungene Landung oder dadurch,
// dass die Szene verschwindet.
//
// `flight_step_delay_seconds <= 0.0` schaltet den Selbstlauf ab: dann treibt
// der Aufrufer die Schritte selbst (`_advance_flight_step()`), so wie es die
// Testsuite tut. **Ohne diese Bremse waere die Schleife bei Dauer 0 eine
// echte Endlosschleife ohne `await`** -- sie hat beim ersten Testlauf den
// Editor eingefroren. Die Katapultbahn kommt ohne den Sonderfall aus, weil
// sie eine endliche Feldliste abarbeitet; der Flug hat keine.
Task<void> WorldMapView::_run_flight_loop() {
    if (flight_step_delay_seconds <= 0.0) {
        co_return;
    }
    while (_is_flying) {
        co_await get_tree()->create_timer(flight_step_delay_seconds)->timeout;
        if (!is_inside_tree() || _ingame_screen == nullptr) {
            _is_flying = false;
            co_return;
        }
        if (_flight_landing_requested) {
            _flight_landing_requested = false;
            if (_try_land()) {
                co_return;
            }
        }
        _advance_flight_step();
    }
}

// Ein Flugfeld (Z. 50-54). Bewusst OHNE `WorldPlayer.try_move()`: die
// Original-Zeilen 51-54 rufen die Bewegungsroutinen direkt auf und umgehen
// die Begehbarkeitspruefung `SYS4877` -- geflogen wird ueber Wasser,
// Gebirge und Lava gleichermassen.
//
// Der Flug schlaegt am Kartenrand um wie jeder andere Schritt auch
// (`$11D3`/`$120D`/`$124D`/`$128F`, siehe WorldMapWrapService) -- die
// Flugschleife ruft in Z. 47 dieselben Bewegungsroutinen wie die
// Hauptschleife, sie ueberspringt nur die Begehbarkeitspruefung.
void WorldMapView::_advance_flight_step() {
    Vector2i target = WorldMapWrapService::wrap_for_map(_player->map_position + _flight_direction, _map_data);
    if (_map_data != nullptr && _map_data->is_in_bounds(target)) {
        _player->place_at(target);
        _update_game_state_after_move();
        // Z. 51-54: der Flug benutzt dieselben vier Schrittroutinen wie das
        // Laufen, also wandern die Gegner-Offsets genauso mit.
        WorldMonsterService::shift_offsets_after_player_step(get_monster_state(), _flight_direction);
    }
    // Z. 50: der Klang haengt am Zugzaehler VOR seiner Erhoehung
    // (`ONJ+1GOSUB51,…` steht links von `SYS5440`).
    if (WorldFlightService::is_wing_beat_step(_turn_processor->get_turn_count())) {
        _play_sound_events(array({"world_takeoff"_s}));
    }
    // `SYS5440` erhoeht den Zaehler -- ohne jede Rundenverarbeitung, siehe
    // WorldTurnProcessor.advance_turn_counter().
    _turn_processor->advance_turn_counter();
    if (use_original_viewport) {
        _draw_original_viewport();
    }
    _draw_world_monsters();
    _update_player_marker();
    _follow_player();
    _update_debug_text();
}

// Z. 55/56: "LANDE!" wird IMMER gedruckt, die Pruefung kommt danach.
// Liefert true, wenn die Landung geglueckt ist (Original `GOTO4`).
bool WorldMapView::_try_land() {
    _ingame_screen->append_movement_result(_quoted(WorldFlightService::LANDING_TEXT));
    Int tile_id = _player->get_current_tile_id();
    if (!WorldFlightService::can_land(tile_id)) {
        _ingame_screen->show_idle_cursor();
        // Z. 56 `SYS5681:PRINT"{96}NICHT HIER!":SYS5681:SYS5681:PRINT"▶"` --
        // die Meldung ersetzt die Cursorzeile aus _show_flight_message(),
        // dann EINE Leerzeile vor dem neuen Cursor (Nr. 308d; hier fehlte
        // sie).
        _ingame_screen->show_message(WorldFlightService::BLOCKED_LANDING_TEXT);
        _ingame_screen->append_message_line(""_s);
        _ingame_screen->show_idle_cursor();
        return false;
    }
    _is_flying = false;
    // Z. 55 kehrt mit `GOTO4` in die Hauptschleife zurueck -- der Spieler
    // sitzt weiterhin auf der Echse ($C005 bleibt 5), nur der Flug ist
    // vorbei. Z. 4 baut das Bild neu auf (`SYS5966`, wieder MIT Verschattung)
    // und rechnet einen vollen Zug (Nr. 401).
    _update_game_state_after_move();
    if (use_original_viewport) {
        _draw_original_viewport();
    }
    _finish_turn();
    _round_timer->reset(WAIT_ORIGIN_MANUAL);
    return true;
}

// Beide Flugansagen stehen im Original zwischen den Anfuehrungszeichen des
// Ortszeichensatzes (`%TEXT%`, siehe WorldFlightService.TAKEOFF_TEXT).
String WorldMapView::_quoted(String text) {
    return "%s%s%s"_s % array({LocationDialogueStep::QUOTE_GLYPH, text, LocationDialogueStep::QUOTE_GLYPH});
}

// Nr. 308d: beide Ansagen haengen an der Cursorzeile -- Z. 44
// `PRINT"%IN DIE LÜFTE!%"` und Z. 55 `PRINT"%LANDE!%"` haben kein `SYS5681`
// davor. Am Original gemessen: `▶%IN DIE LÜFTE!%`, `▶%LANDE!%`.
void WorldMapView::_show_flight_message(String text) {
    if (_ingame_screen == nullptr) {
        return;
    }
    _ingame_screen->append_movement_result(text);
    _ingame_screen->show_idle_cursor();
}

// Original-Taste P fuer die Positionsbestimmung (Z. 28
// `IFU$="P"GOTO424`) -- braucht den Sextanten des Seebaeren.
bool WorldMapView::_is_position_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return KeyboardLayout::matches(key_event, KEY_P);
}

// Z. 424-425: ohne Sextant "WIE BITTE..?", sonst vier Zeilen mit Laenge
// und Breite in der Buchstabennotation des Originals.
void WorldMapView::_show_position_reading() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || _ingame_screen == nullptr) {
        return;
    }
    // Z. 425 endet auf `GOTO4`, Z. 424 springt ohne Sextant nach Z. 33 --
    // und die endet ebenfalls dort.
    if (!WorldPositionReading::has_sextant(game_state->game_flag_state)) {
        // Nr. 308b: Z. 33 haengt an der Cursorzeile (`▶WIE BITTE..?`,
        // gemessen) -- wie an jeder anderen Stelle, die nach Z. 33 springt.
        _ingame_screen->append_movement_result(UNKNOWN_COMMAND_TEXT());
        _finish_turn();
        _round_timer->reset(WAIT_ORIGIN_MANUAL);
        return;
    }
    // Nr. 308b, am Original gemessen: `▶POSITION` an der Cursorzeile,
    // `BESTIMMEN` weiss, `LÄNGE`/`BREITE` hinter `{9F}` CYAN.
    TypedArray<String> lines = WorldPositionReading::format_lines(_player->map_position);
    _ingame_screen->append_movement_result(lines[0]);
    _ingame_screen->append_message_line(lines[1]);
    for (Int i = 2, i_end = lines.size(); i < i_end; ++i) {
        _ingame_screen->append_message_line(lines[i], IngameScreen::CYAN_MESSAGE_COLOR());
    }
    _finish_turn();
    _round_timer->reset(WAIT_ORIGIN_MANUAL);
}

// Original-Taste K fuer das Schiffskatapult (Z. 30 `IFU$="K"GOTO440`).
bool WorldMapView::_is_catapult_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return KeyboardLayout::matches(key_event, KEY_K);
}

// Z. 440-441: ohne Schiff "WIE BITTE..?", sonst die Richtungsabfrage.
void WorldMapView::_begin_catapult() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || _ingame_screen == nullptr) {
        return;
    }
    if (game_state->travel_state == nullptr || !game_state->travel_state->is_aboard_ship()) {
        // Nr. 308c: `▶WIE BITTE..?` an der Cursorzeile (gemessen).
        _ingame_screen->append_movement_result(UNKNOWN_COMMAND_TEXT());
        // Z. 440 springt ohne Schiff nach Z. 33 -> `GOTO4`.
        _finish_turn();
        _round_timer->reset(WAIT_ORIGIN_MANUAL);
        return;
    }
    _awaiting_catapult_direction = true;
    // Z. 441: `PRINT"KATAPULT":SYS5681:PRINT"{9E}-RICHTUNG? {05}{C7}{9D}";`
    // -- zwei Zeilen, die zweite bleibt ohne Zeilenwechsel stehen und wartet
    // auf die Taste.
    //
    // Nr. 308c, am Original gemessen: `▶KATAPULT` an der Cursorzeile (hier
    // stand `show_message()`), `-RICHTUNG? ` GELB mit dem Cursor dahinter
    // (hier: weiss, ohne Cursor), und die Antwort -- `KEINE` oder die
    // Richtung -- steht in DERSELBEN Zeile: `-RICHTUNG? KEINE`.
    _ingame_screen->append_movement_result("KATAPULT"_s);
    _ingame_screen->show_input_prompt(CATAPULT_PROMPT, IngameScreen::PROMPT_COLOR());
    _round_timer->reset(WAIT_ORIGIN_MANUAL);
}

// Z. 442-448: vier Richtungstasten, jede andere Taste bricht ab ("KEINE").
void WorldMapView::_handle_catapult_direction_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    _awaiting_catapult_direction = false;
    Vector2i direction = _direction_from_input(event);
    if (direction == Vector2i::ZERO) {
        // Z. 448 `Z=666:GOTO442`: der Zaehler springt ueber die Grenze, die
        // Abfrage endet sofort mit derselben Meldung wie ein Zeitablauf.
        _abort_catapult_prompt();
        return;
    }
    // Z. 444-447 drucken die KURZFORM der Richtung ("NORD" statt "NORDEN"),
    // anders als die Bewegungsmeldungen. Nr. 308c: an die Abfragezeile
    // angehaengt (`-RICHTUNG? NORD`), keine eigene Zeile.
    _ingame_screen->append_movement_result(_catapult_direction_name(direction));
    _fire_catapult(direction);
}

// Das Ende der Katapultabfrage ohne Richtung -- im Original **die einzige
// Stelle des Spiels mit einem echten Syntaxfehler**:
//
//   442 Z=Z+1:IFZ>600THENPRINT"KEINE":100
//
// Das `:100` ist eine nackte Zeilennummer ohne `GOTO` (byteweise geprueft:
// die Zeile endet auf `3A 31 30 30`, waehrend Z. 443 und 448 mit
// `89 34 34 32` = `GOTO442` enden). CBM-BASIC bricht dort mit
// `?SYNTAX ERROR` ab -- und Z. 448 (`Z=666:GOTO442`) fuehrt JEDE falsche
// Taste genau dorthin. Im Original endet die Katapultabfrage also auf zwei
// von drei Wegen im Programmabbruch.
//
// Der Herausgeber fuehrt den Fehler selbst als Korrektur
// (magicdisk64.com/ddd-fehler.html: `100` durch `GOTO 4` ersetzen), und
// **die G64 traegt die Korrektur** (2026-12-23 nachgelesen: G64 Z. 442
// `…PRINT"KEINE":GOTO4`) -- nach AGENTS.md ist die Frage damit ohnehin
// entschieden. Am G64-Original gemessen: `-RICHTUNG? KEINE`, danach die
// Cursorzeile. Dieser Port folgt der korrigierten Fassung -- einen Programmabbruch nachzubauen
// waere keine Originaltreue, sondern nur unspielbar. `GOTO 4` ist der
// Kopf der Hauptschleife und damit ein ZUG (siehe
// [[feedback_a_jump_target_is_the_turn]]), deshalb steht hier
// `_process_turn_and_encounter()`.
void WorldMapView::_abort_catapult_prompt() {
    _awaiting_catapult_direction = false;
    if (_ingame_screen == nullptr) {
        return;
    }
    // Nr. 308c, gemessen: `-RICHTUNG? KEINE` -- an die Abfragezeile.
    _ingame_screen->append_movement_result("KEINE"_s);
    _finish_turn();
    _round_timer->reset(WAIT_ORIGIN_MANUAL);
}

String WorldMapView::_catapult_direction_name(Vector2i direction) {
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

// Z. 449-456: das Geschoss wandert Feld fuer Feld, danach steht entweder
// "<GEGNER>" / "VERTRIEBEN!" oder "DANEBEN!" im Fenster. Der Schuss
// verbraucht keinen Zug (Z. 456/451 enden auf `GOTO4`).
Task<void> WorldMapView::_fire_catapult(Vector2i direction) {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr) {
        co_return;
    }
    Ref<WorldCatapultResult> result = WorldCatapultService::fire(
        game_state->travel_state, get_monster_state(), _map_data, _player->map_position, direction, game_state->character, _catapult_rng);
    last_catapult_result = result;
    // Z. 449 steht vor der Flugschleife -- der Abschuss klingt, bevor sich
    // das Geschoss bewegt.
    _play_sound_events(array({result->launch_sound_event_id}));
    _is_firing_catapult = true;
    for (Vector2i cell : result->path) {
        if (catapult_step_delay_seconds > 0.0) {
            co_await get_tree()->create_timer(catapult_step_delay_seconds)->timeout;
            if (_ingame_screen == nullptr || !is_inside_tree()) {
                _is_firing_catapult = false;
                co_return;
            }
        }
    }
    _is_firing_catapult = false;
    // Z. 453: der Einschlag klingt am Ende des Fluges, auf derselben Zeile,
    // auf der das Geschoss die Trefferkachel setzt.
    _play_sound_events(array({result->impact_sound_event_id}));
    // Ein vertriebener Gegner ist von der Karte verschwunden.
    if (result->is_hit()) {
        _draw_world_monsters();
    }
    // Nr. 421: `{96}` in Z. 451 und Z. 456, beide Ausgaenge hellrot.
    for (String line : result->messages()) {
        _ingame_screen->append_message_line(line, IngameScreen::BLOCKED_MESSAGE_COLOR());
    }
    // Z. 451 ("DANEBEN!") und Z. 456 ("VERTRIEBEN!") enden beide auf `GOTO4`
    // -- und Z. 4 beginnt mit `SYS5966:SYS5440`. `SYS5440` ist `$1540`, und
    // dort steht `INC $C038` mit Uebertrag auf $C039/$C03A: **der
    // Zugzaehler**, den Z. 529 als "ZÜGE GESPIELT" ausgibt. In `twna` kommt
    // `SYS5440` genau zweimal vor -- in Z. 4 und in der Flugschleife Z. 50,
    // die an Z. 4 vorbeilaeuft. Jeder Weg, der Z. 4 erreicht, zaehlt also
    // einen Zug. Der Katapultschuss kostet einen.
    _finish_turn();
    _update_debug_text();
    _round_timer->reset(WAIT_ORIGIN_MANUAL);
    _replay_typed_keys();
}

// Original-Taste R ("RÜSTUNG ANLEGEN", GOSUB247, siehe
// docs/equipment_system_analysis.md Abschnitt 2) -- oeffnet hier das
// bestehende interaktive Menue direkt bei der Ruestung.
bool WorldMapView::_is_equip_armor_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return KeyboardLayout::matches(key_event, KEY_R);
}

// Originalgetreue, schreibgeschuetzte Inventuranzeige (Taste `I`, siehe
// InventoryOverviewMenu-Klassendoku). Original zeigt sie auch im Kampf --
// WorldMapView ist ausschliesslich die Aussenwelt, ein Kampf hat hier
// ohnehin keine aktive Instanz im Baum.
void WorldMapView::_open_inventory_overview() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr || _ingame_screen == nullptr) {
        return;
    }
    if (_inventory_overview_menu == nullptr) {
        _inventory_overview_menu = make<InventoryOverviewMenu>();
        invoke(
            prop(_inventory_overview_menu, "closed"_s), "connect"_s,
            method(this, &WorldMapView::_on_inventory_overview_closed, "_on_inventory_overview_closed"_s));
    }
    // Z. 540 `PRINT"INVENTUR{13}"` -- ein schmuckloses PRINT an der
    // Cursorposition, also eine Befehlszeile im TEXTFENSTER wie
    // "WAFFE BENUTZEN" (Z. 232). Sie bleibt waehrend der ganzen Anzeige
    // stehen; die rechte Spalte zeigt nur den Seiteninhalt.
    // Ergaenzt 2026-08-12 nach einem Live-Vergleich im Original.
    _ingame_screen->append_movement_result(InventoryOverviewService::TITLE);
    invoke(
        _inventory_overview_menu, "open"_s, _ingame_screen, game_state->character, game_state->game_flag_state,
        game_state->quest_item_state, InventoryOverviewService::VARIANT_WORLD());
}

// Erzeugt die Inventarmenue-Instanz verzoegert (erst bei erster Nutzung,
// analog zum bestehenden Lazy-Muster fuer _turn_processor/_encounter_roller
// nicht noetig, da hier ein Szenenknoten gebraucht wird). Original erlaubt
// Ausruestungswechsel (`W`/`R`) auch im Kampf -- diese Implementierung
// blockiert das interaktive Menue dort vollstaendig, da Ausruestungswechsel
// im Kampf explizit ausserhalb dieses Auftrags liegt (siehe Analyse
// Abschnitt 10.3, dokumentierte Abweichung). WorldMapView ist
// ausschliesslich die Aussenwelt -- ein Kampf hat hier ohnehin keine aktive
// WorldMapView-Instanz im Baum, die Sperre betrifft daher
// DruidCottageController/CombatField.
// Z. 26 `IFU$="I"THENGOSUB540:GOTO4`: die geschlossene Inventuranzeige
// zieht genau eine Runde, egal wie lange geblaettert wurde.
//
// Hiess bis zum 2026-08-21 `_on_inventory_menu_closed()` und bediente zwei
// Aufrufer -- die Anzeige (Taste `I`) und das inzwischen entfernte
// Ausruestungsmenue (`W`/`R`, Abweichung Nr. 101).
void WorldMapView::_on_inventory_overview_closed() {
    _finish_turn();
    _update_debug_text();
}

// Z. 232/247: oeffnet die Buchstabenabfrage. Wortgleich mit `twnm`/`twnp`
// Z. 3000/3100 (siehe Dungeon3DController._start_equipment_prompt()) --
// der einzige Unterschied der Weltkartenfassung steht in Z. 251 und
// betrifft nicht die Anzeige, sondern die Magische-Ruestung-Ausnahme.
void WorldMapView::_start_equipment_prompt(Int kind) {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr || _ingame_screen == nullptr) {
        return;
    }
    _equipment_prompt = kind;
    bool is_weapon = kind == EquipmentPrompt::WEAPON;
    _ingame_screen->append_movement_result(is_weapon ? MSG_WEAPON_HEADER : MSG_ARMOR_HEADER);
    _ingame_screen->show_input_prompt(is_weapon ? WEAPON_LETTER_PROMPT : ARMOR_LETTER_PROMPT, IngameScreen::PROMPT_COLOR());
    // Z. 232/247 enden auf `Z=0`: der Zaehler startet neu, und zwar mit der
    // langsameren Rate der einzeiligen Abfrage (siehe _advance_round_timer()).
    _round_timer->reset(WAIT_ORIGIN_MANUAL);
}

// Z. 234 `IFU$<"A"ORU$>"S"THENU$=CHR$(PEEK(49246)+65)` bzw. Z. 249 mit
// `"G"`/`PEEK(49247)`: eine Taste ausserhalb der Spanne waehlt die AKTUELL
// getragene Ausruestung -- und beendet die Abfrage trotzdem. Es gibt hier
// kein Warten auf eine gueltige Eingabe.
void WorldMapView::_handle_equipment_letter_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    _resolve_equipment_prompt(KeyboardLayout::command_keycode(key_event));
}

// Z. 233/248 `IFZ<600ANDU$=""`: laeuft der Zaehler ab, verlaesst das
// Original die Schleife mit leerem `U$` -- und leer ist "ausserhalb A-S",
// also greift dieselbe Vorgabe wie bei einer ungueltigen Taste. Der
// Zeitablauf legt den getragenen Gegenstand erneut an.
void WorldMapView::_resolve_equipment_timeout() {
    _resolve_equipment_prompt(KEY_NONE);
}

// Gemeinsamer Ausgang beider Wege (Taste und Zeitablauf).
void WorldMapView::_resolve_equipment_prompt(Int keycode) {
    Int kind = _equipment_prompt;
    _equipment_prompt = EquipmentPrompt::NONE;
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr) {
        return;
    }
    Ref<CharacterData> character = game_state->character;
    Ref<EquipmentResult> result;
    TypedArray<String> lines;
    if (kind == EquipmentPrompt::WEAPON) {
        Int weapon_index = character->equipped_weapon_id;
        if (keycode >= WEAPON_LETTER_MIN && keycode <= WEAPON_LETTER_MAX) {
            weapon_index = keycode - WEAPON_LETTER_MIN;
        }
        _echo_equipment_letter(WEAPON_LETTER_MIN, weapon_index);
        // Nr. 202: bei Waffenindex 18 fragt Z. 240 nach dem Schild, statt ihn
        // selbst zu waehlen -- bis zur Antwort bleibt er weg (Z. 238 hat ihn
        // schon auf 0 gesetzt).
        bool asks_for_shield = EquipmentService::weapon_asks_for_shield(weapon_index);
        result = EquipmentService::equip_weapon(character, weapon_index, !asks_for_shield);
        lines = EquipmentChangeLines::weapon_lines(character, weapon_index, result, !asks_for_shield);
        if (result->success && asks_for_shield) {
            _open_shield_prompt(character, lines);
            return;
        }
    } else {
        Int armor_index = character->equipped_armor_id;
        if (keycode >= ARMOR_LETTER_MIN && keycode <= ARMOR_LETTER_MAX) {
            armor_index = keycode - ARMOR_LETTER_MIN;
        }
        _echo_equipment_letter(ARMOR_LETTER_MIN, armor_index);
        // Z. 251 `IFU$="G"ANDSR>9GOTO254` -- die Magische Ruestung darf ab
        // Staerke 10 auch dann angelegt werden, wenn die Staerkepruefung der
        // Z. 252/253 sie sonst abweisen wuerde. Diese Ausnahme gibt es NUR
        // auf der Weltkarte; die beiden Dungeontreiber haben keine
        // Entsprechung (siehe docs/dungeon_equipment_change_analysis.md).
        result = EquipmentService::equip_armor(character, armor_index, true);
        lines = EquipmentChangeLines::armor_lines(armor_index, result);
    }
    // Z. 235/250 `PRINT"{96}"W$(...)` -- das Farbbyte steht VOR dem
    // Gegenstandsnamen und gilt bis zum naechsten; es folgt keines mehr.
    if (_ingame_screen != nullptr && !lines.is_empty()) {
        _ingame_screen->append_new_lines(lines, IngameScreen::BLOCKED_MESSAGE_COLOR());
        // Nr. 306: der offene Zeilenwechsel des Unterprogramms bleibt vor
        // dem Cursor aus Z. 9 als Leerzeile stehen.
        for (Int _break = 0, break_end = EquipmentChangeLines::open_line_breaks(lines, result); _break < break_end; ++_break) {
            _ingame_screen->push_blank_line();
        }
    }
    if (result != nullptr && result->success) {
        game_state->character_updated.emit(character);
    }
    // Z. 23/24 `IFU$="W"THENGOSUB232:GOTO4` -- das `RETURN` des
    // Unterprogramms landet auf dem `GOTO4` derselben Zeile. Der Zug haengt
    // an der TASTE, nicht am Ausgang der Abfrage: auch "HAST DU NICHT!" und
    // der Zeitablauf kosten ihn.
    _finish_turn();
    _update_debug_text();
    _round_timer->reset(WAIT_ORIGIN_ROUND_TIMER);
}

// Z. 240 (Abweichung Nr. 202): die Frage steht zwischen "BEREIT." und den
// Schildzeilen der Z. 244/245. Der Zug wird dabei AUFGESCHOBEN -- Z. 23
// (`GOSUB232:GOTO4`) kommt erst, wenn das Unterprogramm mit RETURN endet,
// und das tut es in Z. 241 bzw. ueber Z. 244/245.
void WorldMapView::_open_shield_prompt(Ref<CharacterData> character, TypedArray<String> lines) {
    if (_ingame_screen != nullptr && !lines.is_empty()) {
        _ingame_screen->append_new_lines(lines, IngameScreen::BLOCKED_MESSAGE_COLOR());
    }
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr) {
        game_state->character_updated.emit(character);
    }
    _equipment_prompt = EquipmentPrompt::SHIELD;
    if (_ingame_screen != nullptr) {
        _ingame_screen->show_input_prompt(SHIELD_PROMPT, IngameScreen::PROMPT_COLOR());
    }
}

// Z. 241/242/243:
//
//   241 GETU$:IFU$="N"THENPRINT"N{13}":RETURN
//   242 IFU$="J"THENPRINT"J{13}":SYS5681:GOTO244
//   243 GOTO241
//
// Jede andere Taste wartet weiter. Erst mit "J" oder "N" endet das
// Unterprogramm -- und erst dann kostet Z. 23 seinen Zug.
void WorldMapView::_handle_shield_prompt_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    Int keycode = KeyboardLayout::command_keycode(key_event);
    if (keycode != KEY_J && keycode != KEY_N) {
        return;
    }
    bool accepted = keycode == KEY_J;
    _equipment_prompt = EquipmentPrompt::NONE;
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr) {
        return;
    }
    Ref<CharacterData> character = game_state->character;
    if (_ingame_screen != nullptr) {
        _ingame_screen->update_input_prompt(SHIELD_PROMPT, accepted ? "J"_s : "N"_s, IngameScreen::PROMPT_COLOR());
    }
    if (accepted) {
        // Z. 242 `GOTO244` -- erst jetzt laeuft die automatische Schildwahl.
        character->equipped_shield_id = EquipmentService::best_owned_shield_id(character);
        TypedArray<String> shield_lines = EquipmentChangeLines::shield_lines(character);
        if (_ingame_screen != nullptr) {
            // Nr. 306: KEINE Leerzeile vor den Schildzeilen -- `J{13}` und das
            // eine `SYS5681` aus Z. 242 sind ein einziger Umbruch.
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
    // Derselbe Ausgang wie nach der Buchstabenabfrage: Z. 23 `GOTO4`.
    _finish_turn();
    _update_debug_text();
    _round_timer->reset(WAIT_ORIGIN_ROUND_TIMER);
}

// Z. 235/250 `PRINTU$;` -- der gewaehlte Buchstabe erscheint hinter der
// Aufforderung, bevor der Gegenstandsname folgt. Bei einer ungueltigen
// Taste und beim Zeitablauf ist es der Buchstabe der VORGABE, nicht der
// gedrueckte: das Original hat `U$` in Z. 234/249 bereits ersetzt.
void WorldMapView::_echo_equipment_letter(Int letter_min, Int index) {
    if (_ingame_screen == nullptr) {
        return;
    }
    _ingame_screen->append_movement_result(chr(letter_min + maxi(index, 0)));
}

// Debugmodus-Taste (siehe docs/ingame_screen_implementation.md Abschnitt
// "Debugmodus"): zeigt Koordinaten/Terrain-ID/Area-ID/lokale Position/
// Pending-State, die im normalen Ingame-Bildschirm nicht sichtbar sind.
bool WorldMapView::_is_debug_toggle_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return key_event->physical_keycode == KEY_F3;
}

void WorldMapView::_toggle_debug_overlay() {
    if (_ingame_screen == nullptr) {
        return;
    }
    _ingame_screen->set_debug_visible(!_ingame_screen->is_debug_visible());
    _update_debug_text();
}

// Versucht, den Ort auf dem aktuellen Weltfeld zu betreten. Betreten ist
// nur erlaubt, wenn der aktuelle TravelMode dem von der Ortskachel
// verlangten Modus entspricht (Standardfall FOOT, siehe
// LocationRegistry.LookupResult.required_travel_mode) und LocationRegistry
// eine implementierte Zielszene liefert. Waehrend eines laufenden
// Szenenwechsels wird ein zweiter Versuch ignoriert, damit kein doppelter
// Szenenwechsel ausgeloest wird.
//
// Die Ortsauflösung laeuft bewusst VOR der Transportmittelpruefung (nicht
// umgekehrt wie im urspruenglichen FOOT-only-Bestandscode), damit ein
// Ort wie der Drachenhort einen abweichenden Pflichtmodus (FLIGHT statt
// FOOT) verlangen kann, siehe
// docs/dragon_lair_world_access_and_flight_analysis.md Abschnitt 5. Alle
// anderen Orte ohne Override verhalten sich exakt wie zuvor (FOOT-only).
// Taste `B`, Dreifachverzweigung des Originals (Z. 389-391, siehe
// docs/ship_system_analysis.md Abschnitt 1.1):
//
// ```
// 389 J=PEEK(49157):IFJ>1GOTO417            -> sitzt auf etwas: absteigen
// 390 FORJ=5TO2STEP-1:IF<Fahrzeug hier>GOTO419 -> aufsteigen
// 391 NEXT:PRINT"BETRETE ";...              -> sonst der Ortszugang
// ```
//
// Der Ortszugang ist damit der *Fallback*: wer auf dem Schiff sitzt, kann
// mit `B` keinen Ort betreten -- er steigt aus.
String WorldMapView::_handle_travel_or_enter_input() {
    _enter_result_pending = true;
    if (_is_transitioning) {
        last_enter_result = ENTER_RESULT_ALREADY_TRANSITIONING;
        return last_enter_result;
    }
    if (is_encounter_in_progress()) {
        last_enter_result = ENTER_RESULT_ENCOUNTER_IN_PROGRESS;
        return last_enter_result;
    }
    if (_player_is_dead) {
        last_enter_result = ENTER_RESULT_PLAYER_DEAD;
        return last_enter_result;
    }
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->travel_state == nullptr) {
        return _try_enter_current_location();
    }
    Ref<TravelState> travel_state = game_state->travel_state;
    // Z. 389/417-418: absteigen hat Vorrang vor allem anderen.
    if (!travel_state->is_on_foot()) {
        _last_travel_slot = travel_state->mode;
        travel_state->disembark(_player->map_position);
        _after_travel_mode_change(game_state);
        last_enter_result = ENTER_RESULT_DISEMBARKED;
        return last_enter_result;
    }
    // Z. 390/419-423: liegt hier ein Fahrzeug, wird aufgestiegen.
    Int slot = travel_state->vehicle_slot_at(_player->map_position);
    if (slot != 0 && travel_state->board(slot)) {
        _last_travel_slot = slot;
        _after_travel_mode_change(game_state);
        last_enter_result = ENTER_RESULT_BOARDED;
        return last_enter_result;
    }
    // Z. 391: kein Fahrzeug hier, zu Fuss -- der normale Ortszugang.
    return _try_enter_current_location();
}

// Die Runde, die ein `B` OHNE Ortswechsel kostet (Nr. 58.7). Drei der
// Ausgaenge aus `twna` Z. 389-423 enden auf `GOTO4` und laufen damit durch
// den Rundenkopf Z. 4-8 -- Gift, Hunger, Nahrungsverbrauch, Sumpfgas und die
// wandernden Gegner:
//
// ```
// 400 PRINT"{9D}...{9D}";:GOTO33   -> 33 PRINT"WIE BITTE..?":GOTO4
// 418 POKE49156+J,...:POKE49157,1:GOTO4          (absteigen)
// 423 POKE49157,J:POKE49156+J,255:...:GOTO4      (aufsteigen)
// ```
//
// Das Betreten selbst zieht KEINEN Zug: Z. 402 wartet und laedt den
// Ortstreiber nach, die Hauptschleife wird nie wieder erreicht.
//
// Die Meldung wird hier -- vor dem Zug -- gedruckt, nicht erst in
// _update_status_ingame_screen(). Genau so steht sie im Original: Z. 417/419
// drucken, DANN springt Z. 418/423 auf Z. 4, und die Zugmeldungen erscheinen
// darunter. Kaeme sie erst hinterher, wuerde ein Zug mit Begegnung oder
// Todesfall sie verdraengen (beide Zweige stehen dort vor dem Ortsergebnis).
//
// Die beiden Porterfindungen `not_implemented` und `wrong_travel_mode` ziehen
// bewusst keinen Zug: sie haben im Original kein Gegenstueck -- dort wird der
// Ort in beiden Faellen einfach betreten (Z. 396-409).
void WorldMapView::_process_enter_result_turn() {
    if (!_enter_result_costs_turn()) {
        return;
    }
    _append_enter_result_lines();
    _enter_result_pending = false;
    // Die abschliessende Cursorzeile (Z. 9) druckt
    // _update_status_ingame_screen() erst hinter den Zugmeldungen.
    _non_movement_action_pending = true;
    _process_turn_and_encounter();
    // Z. 9 setzt `Z=0` -- der Leerlaufzaehler beginnt nach jedem `GOTO4` von
    // vorn. Beim Auf-/Absteigen hat _after_travel_mode_change() das schon
    // getan, die Fehlanzeige braucht es hier.
    _round_timer->reset(WAIT_ORIGIN_MANUAL);
}

bool WorldMapView::_enter_result_costs_turn() {
    return last_enter_result == ENTER_RESULT_NOT_A_LOCATION || last_enter_result == ENTER_RESULT_DISEMBARKED
           || last_enter_result == ENTER_RESULT_BOARDED;
}

// Z. 400/417/419-420 drucken alle OHNE vorheriges `SYS5681`, haengen sich
// also an die stehende Cursorzeile. Nur die zweite Zeile des Aufsteigens
// (Z. 420 `SYS5681` + Reittiername) ist eine eigene.
void WorldMapView::_append_enter_result_lines() {
    if (_ingame_screen == nullptr) {
        return;
    }
    PackedStringArray enter_lines = _enter_result_message().to_upper().split("\n"_s);
    _ingame_screen->append_movement_result(enter_lines[0]);
    for (Int line_index = 1, line_index_end = enter_lines.size(); line_index < line_index_end; ++line_index) {
        _ingame_screen->append_message_line(enter_lines[line_index]);
    }
}

// Nach jedem Wechsel der Fortbewegungsart: die Passierbarkeitsregel des
// Spielers folgt dem neuen Modus, die Spielfigur im Sichtfenster wechselt
// ihre Grafik (26+Modus, siehe GameStateData.get_world_actor_graphic_id()),
// und der Leerlaufzaehler beginnt von vorn (Original: `GOTO4` fuehrt ueber
// Z. 9 mit `Z=0`).
void WorldMapView::_after_travel_mode_change(Ref<GameStateData> game_state) {
    _player->travel_mode = game_state->get_travel_mode();
    if (use_original_viewport) {
        _draw_original_viewport();
    }
    _update_player_marker();
    _round_timer->reset(WAIT_ORIGIN_TRAVEL_MODE_CHANGE);
}

String WorldMapView::_try_enter_current_location() {
    _enter_result_pending = true;
    if (_is_transitioning) {
        last_enter_result = ENTER_RESULT_ALREADY_TRANSITIONING;
        return last_enter_result;
    }
    if (is_encounter_in_progress()) {
        last_enter_result = ENTER_RESULT_ENCOUNTER_IN_PROGRESS;
        return last_enter_result;
    }
    if (_player_is_dead) {
        last_enter_result = ENTER_RESULT_PLAYER_DEAD;
        return last_enter_result;
    }
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || _map_data == nullptr) {
        last_enter_result = ENTER_RESULT_NOT_A_LOCATION;
        return last_enter_result;
    }
    Int tile_id = _player->get_current_tile_id();
    Ref<LocationRegistry::LookupResult> lookup = LocationRegistry::lookup(tile_id, _player->map_position);
    // `lookup.display_name` bleibt hier bewusst ungenutzt: das Original nennt
    // beim Betreten nur die Gattung (Z. 391-410), der Eigenname erscheint
    // allein als Stadtschild.
    _last_enter_kind = lookup->entry_kind;
    _last_enter_kind_on_own_line = lookup->entry_kind_on_own_line;
    _last_enter_sign = lookup->entry_sign;
    if (!lookup->is_location_tile) {
        last_enter_result = ENTER_RESULT_NOT_A_LOCATION;
        return last_enter_result;
    }
    Int required_travel_mode = lookup->required_travel_mode;
    if (required_travel_mode < 0) {
        required_travel_mode = WorldTileTypes::TravelMode::FOOT;
    }
    if (game_state->get_travel_mode() != required_travel_mode) {
        last_enter_result = ENTER_RESULT_WRONG_TRAVEL_MODE;
        return last_enter_result;
    }
    if (!lookup->is_implemented) {
        last_enter_result = ENTER_RESULT_NOT_IMPLEMENTED;
        return last_enter_result;
    }
    game_state->enter_location(lookup->area_id, lookup->local_start_position);
    game_state->has_started_new_game = true;
    _is_transitioning = true;
    last_enter_result = ENTER_RESULT_ENTERED;
    _begin_location_entry(lookup->scene_path);
    return last_enter_result;
}

// Z. 402: zwischen der Ortsansage und dem Nachladen liegt eine Wartezeit
// (`FORI=0TO2E3:NEXT`, siehe location_entry_delay_seconds). Der Port braucht
// sie, weil der Szenenwechsel sonst noch im selben Frame stattfaende und die
// Ansage nie zu sehen waere -- `_update_status()` schreibt sie erst, nachdem
// `_handle_travel_or_enter_input()` zurueckgekehrt ist.
//
// Bewusst ueber eine Signalverbindung statt ueber `await`: wird die Szene
// vorher freigegeben (Tests raeumen mit `queue_free()` auf), stirbt die
// Verbindung mit dem Knoten, waehrend eine wartende Koroutine auf einem
// freigegebenen Objekt fortgesetzt wuerde.
void WorldMapView::_begin_location_entry(String scene_path) {
    _pending_entry_timer = nullptr;
    Ref<SceneTree> tree = is_inside_tree() ? get_tree() : Ref<SceneTree>(nullptr);
    if (tree == nullptr || location_entry_delay_seconds <= 0.0) {
        _perform_scene_transition(scene_path);
        return;
    }
    _pending_entry_timer = tree->create_timer(location_entry_delay_seconds);
    _pending_entry_timer->timeout.connect(
        method(this, &WorldMapView::_perform_scene_transition, "_perform_scene_transition"_s).bind(scene_path));
}

// Der laufende Wartetimer aus _begin_location_entry(), sonst `null`. Nur zum
// Nachsehen da: das laufende Spiel friert bei fehlendem Fensterfokus ein und
// laesst den Timer nie ausloesen, der Ablauf ist dort also nicht live
// nachweisbar (siehe docs/location_entry_analysis.md Abschnitt 5.1).
Ref<SceneTreeTimer> WorldMapView::get_pending_entry_timer() {
    return _pending_entry_timer;
}

// Wechselt die laufende Szene nur, wenn dieser WorldMapView tatsaechlich
// die aktive Baumszene ist. In Tests wird die Szene lediglich als Kindknoten
// hinzugefuegt und ist nicht `current_scene` -- dort bleibt der reale
// Szenenwechsel bewusst aus, waehrend der GameState-Uebergang trotzdem
// vollstaendig und pruefbar ausgefuehrt wird.
void WorldMapView::_perform_scene_transition(String scene_path) {
    Ref<SceneTree> tree = is_inside_tree() ? get_tree() : Ref<SceneTree>(nullptr);
    if (tree == nullptr || tree->current_scene != Ref<WorldMapView>(this)) {
        return;
    }
    tree->change_scene_to_file(scene_path);
}

// Der Meldungstext des letzten `B`, als EIN String, dessen Zeilen mit einem
// Zeilenumbruch getrennt sind. Fuer das Debug-Overlay und als Grundlage von
// _show_enter_announcement() -- gezeichnet wird die Ansage dort, weil
// Z. 391 sich an die stehende Cursorzeile haengt und das Stadtschild eine
// eigene Farbe traegt.
String WorldMapView::_enter_result_message() {
    if (last_enter_result == ENTER_RESULT_ENTERED) {
        return _enter_announcement_text();
    } else if (last_enter_result == ENTER_RESULT_DISEMBARKED) {
        return _disembark_message();
    } else if (last_enter_result == ENTER_RESULT_BOARDED) {
        return _board_message();
    } else if (last_enter_result == ENTER_RESULT_NOT_A_LOCATION) {
        // Z. 400 nimmt die acht Zeichen von "BETRETE " mit acht `{9D}`
        // (CRSR LEFT) zurueck und springt auf Z. 33 -- sichtbar bleibt
        // allein "WIE BITTE..?", dieselbe Sammelantwort wie bei jeder
        // unbekannten Taste.
        return UNKNOWN_COMMAND_TEXT();
    } else if (last_enter_result == ENTER_RESULT_NOT_IMPLEMENTED) {
        // Porterfindung: eine Kachel 12 ohne bekannte Stadtkoordinate gibt
        // es auf der Originalkarte nicht (siehe LocationRegistry).
        return "Dieser Ort ist noch nicht implementiert"_s;
    } else if (last_enter_result == ENTER_RESULT_WRONG_TRAVEL_MODE) {
        // Porterfindung: Z. 389 laesst einen Ortszugang mit einem anderen
        // Modus als "zu Fuss" gar nicht erst zu -- wer faehrt, steigt ab.
        return "Nur zu Fuss betretbar"_s;
    } else if (last_enter_result == ENTER_RESULT_ALREADY_TRANSITIONING) {
        return ""_s;
    } else if (last_enter_result == ENTER_RESULT_ENCOUNTER_IN_PROGRESS) {
        return ""_s;
    } else if (last_enter_result == ENTER_RESULT_PLAYER_DEAD) {
        return ""_s;
    }
    return ""_s;
}

// Z. 417, byte-genau aus `ddd.twna.prg`:
//
// ```
// 417 PRINT"VON BORD";:IFJ<>4THENPRINT"{9D}{9D}{9D}{9D}{9D}{9D}{9D}{9D}ABSTEIGEN{13}
// ```
//
// **KORREKTUR 2026-08-14**: hier stand "VON BORDABSTEIGEN". Zwischen
// beiden Woertern stehen ACHT `{9D}` (CRSR LEFT) -- genau die Laenge von
// "VON BORD". Das Reittier meldet also nur "ABSTEIGEN"; "VON BORD" wird
// ueberschrieben und ist nur beim Schiff (J=4) das Endergebnis. Die
// fruehere Lesart stammt aus einem Detokenisat ohne Steuerzeichen (siehe
// [[reference_ddd_quellcode_bas_is_stripped]]).
String WorldMapView::_disembark_message() {
    if (_last_travel_slot == TravelState::Mode::SHIP) {
        return "VON BORD"_s;
    }
    return "ABSTEIGEN"_s;
}

// Die Ortsansage als Text, Zeilen umbruchgetrennt (Z. 391-416):
// "BETRETE " + Ortsart, bei Staedten darunter das Schild.
String WorldMapView::_enter_announcement_text() {
    if (_last_enter_kind == ""_s) {
        return ""_s;
    }
    String head = ENTER_ANNOUNCEMENT_PREFIX;
    if (_last_enter_kind_on_own_line) {
        head += "\n"_s;
    }
    head += _last_enter_kind;
    if (_last_enter_sign == ""_s) {
        return head;
    }
    return "%s\n%s"_s % array({head, _last_enter_sign});
}

// Zeichnet die Ortsansage aus `twna` Z. 391-416 ins Textfenster.
//
// ```
// 391 ...PRINT"BETRETE ";:IFPEEK(2)=14GOTO401
// 401 PRINT"HÜTTE{13}":POKE2,1
// 408 SYS5681:PRINT"DRACHENHORT{13}":POKE2,13:GOTO402
// 410 PRINT"STADT{9E}{13}":SYS5681:IF...THENPRINT"*** TRISDIC ***{13}"
// ```
//
// Drei Eigenheiten, die sich nicht aus dem Text allein ergeben:
//
// - Vor Z. 391 steht kein `SYS5681`, die Ansage haengt sich also an die
//   Cursorzeile aus Z. 9 (`append_movement_result()`), sie ersetzt sie
//   nicht.
// - Nur Z. 408/409 stellen ein `SYS5681` voran -- DRACHENHORT und
//   SCHÄDELFESTE bekommen dadurch eine eigene Zeile, alle uebrigen
//   Ortsarten stehen hinter "BETRETE " in derselben.
// - Das `{9E}` am Ende von Z. 410 faerbt nicht mehr "STADT", sondern
//   erst das darunter gedruckte Schild gelb (eine PETSCII-Farbe gilt bis
//   zur naechsten, siehe
//   [[reference_a_petscii_colour_lasts_until_the_next_one]]).
void WorldMapView::_show_enter_announcement() {
    if (_ingame_screen == nullptr || _last_enter_kind == ""_s) {
        return;
    }
    if (_last_enter_kind_on_own_line) {
        _ingame_screen->append_movement_result(ENTER_ANNOUNCEMENT_PREFIX);
        _ingame_screen->append_message_line(_last_enter_kind);
    } else {
        _ingame_screen->append_movement_result(ENTER_ANNOUNCEMENT_PREFIX + _last_enter_kind);
    }
    if (_last_enter_sign != ""_s) {
        _ingame_screen->append_message_line(_last_enter_sign, IngameScreen::YELLOW_MESSAGE_COLOR());
    }
}

// Z. 419-422: das Schiff meldet nur `AN BORD`, alles andere `BESTEIGE` und
// -- nach einem `SYS5681`, also auf einer eigenen Zeile -- den Namen des
// Reittiers (PFERD, M$(12)=EINHORN, M$(7)=FEUERECHSE).
String WorldMapView::_board_message() {
    if (_last_travel_slot == TravelState::Mode::SHIP) {
        return "AN BORD"_s;
    }
    String name = TravelState::vehicle_name(_last_travel_slot);
    if (name == ""_s) {
        return "BESTEIGE"_s;
    }
    return "BESTEIGE\n%s"_s % name;
}

void WorldMapView::_load_and_render() {
    if (_tile_layer == nullptr) {
        _show_error("TileLayer fehlt in der Weltkartenszene."_s);
        return;
    }
    if (_ingame_screen == nullptr && _status_label == nullptr) {
        push_error("StatusLabel fehlt in der Weltkartenszene."_s);
        return;
    }
    Ref<MapLoader> loader = make<MapLoader>();
    _map_data = loader->load_from_file(map_path);
    if (_map_data == nullptr) {
        _show_error("Weltkarte konnte nicht geladen werden: %s"_s % loader->last_error);
        return;
    }
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr) {
        _show_error("GameState-Autoload ist nicht verfuegbar."_s);
        return;
    }
    _tile_layer->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    _tile_layer->tile_set = MapTilesetBuilder::build_tileset(tile_size, tileset_mode);
    if (_tile_layer->tile_set == nullptr) {
        _show_error("Weltkarten-TileSet konnte nicht erstellt werden."_s);
        return;
    }
    _player->configure_from_game_state(_map_data, tile_size, game_state);
    if (use_original_viewport) {
        if (!_configure_actor_layer()) {
            return;
        }
        _tile_layer->position = Vector2(_viewport_renderer->get_screen_origin());
        _actor_layer->position = Vector2(_viewport_renderer->get_screen_origin());
        // Bewusst ohne Abbruch: die Debug-Vollkartenansicht
        // (world_map_debug.tscn) hat keine Effektebene, und ein fehlender
        // Marker darf die Weltkarte nicht am Zeichnen hindern.
        _configure_effect_layer();
        if (!_draw_original_viewport()) {
            return;
        }
    } else {
        _tile_layer->position = Vector2::ZERO;
        if (!_draw_all_tiles(_map_data)) {
            return;
        }
    }
    _update_player_marker();
    _configure_camera(_map_data->get_width(), _map_data->get_height());
    _follow_player();
    _bind_status_panel(game_state);
    _after_map_loaded();
    _update_status();
}

void WorldMapView::_bind_status_panel(Ref<GameStateData> game_state) {
    if (_ingame_screen == nullptr) {
        return;
    }
    Ref<DddPlayerStatusPanel> status_panel = _ingame_screen->get_status_panel();
    if (status_panel != nullptr) {
        status_panel->bind_game_state(game_state);
    }
}

void WorldMapView::_after_map_loaded() {}

bool WorldMapView::_draw_all_tiles(Ref<MapData> map_data) {
    _tile_layer->clear();
    _tiles_drawn = 0;
    for (Int y = 0, y_end = map_data->get_height(); y < y_end; ++y) {
        for (Int x = 0, x_end = map_data->get_width(); x < x_end; ++x) {
            Int tile_id = map_data->get_tile_id(Vector2i(x, y));
            if (tileset_mode == MapTilesetBuilder::Mode::ORIGINAL_TILES && !WorldTileTypes::is_valid_id(tile_id)) {
                _show_error("Unbekannte Weltkarten-Tile-ID %d bei x=%d y=%d."_s % array({tile_id, x, y}));
                return false;
            }
            Int atlas_index = MapTilePalette::get_atlas_index_for_tile(tile_id);
            _tile_layer->set_cell(Vector2i(x, y), MapTilesetBuilder::SOURCE_ID, Vector2i(atlas_index, 0));
            _tiles_drawn += 1;
        }
    }
    return true;
}

bool WorldMapView::_configure_actor_layer() {
    if (_actor_layer == nullptr) {
        _show_error("ActorLayer fehlt in der normalen Weltkartenszene."_s);
        return false;
    }
    _actor_layer->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    _actor_layer->tile_set = MapTilesetBuilder::build_actor_tileset(tile_size);
    if (_actor_layer->tile_set == nullptr) {
        _show_error("Aussenwelt-Akteur-TileSet konnte nicht erstellt werden."_s);
        return false;
    }
    _actor_layer->z_index = 10;
    return true;
}

// Die Ebene des Ereignismarkers. Nutzt denselben Atlas wie das Terrain --
// Zeichen 23 steht dort seit 2026-08-22 in drei Farben (siehe
// tools/extract_world_tiles.py::MARKER_TILE_IDS).
bool WorldMapView::_configure_effect_layer() {
    if (_effect_layer == nullptr) {
        return false;
    }
    _effect_layer->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    _effect_layer->tile_set = MapTilesetBuilder::build_original_tileset(tile_size);
    if (_effect_layer->tile_set == nullptr) {
        return false;
    }
    _effect_layer->z_index = 12;
    // Deckungsgleich mit dem Terrain. Nicht `get_screen_origin()` direkt,
    // sondern die Position der Terrainebene selbst -- so kann der Marker
    // nicht verrutschen, wenn sich der Bildursprung einmal aendert (die
    // Gegnerebene stand aus genau diesem Grund bis 2026-08-20 versetzt).
    if (_tile_layer != nullptr) {
        _effect_layer->position = _tile_layer->position;
    }
    return true;
}

// `twna` Z. 259/263/266/285: Zeichen 23 in der Farbe des Ereignisses auf das
// Feld des Spielers, danach wieder die urspruengliche Kachel
// (`H=PEEK(892)` … `POKE892,H:SYS4361`). Im Port liegt der Marker auf einer
// eigenen Ebene, deshalb genuegt Loeschen statt Wiederherstellen -- genau wie
// bei CombatFieldController._play_poison_marker(), dem Zwilling fuer Z. 273.
//
// Der Spieler steht immer in der Mitte des 11x11-Ausschnitts
// (WorldViewportRenderer.CENTER) -- im Original ist das die Pufferzelle 892.
//
// Rein dekorativ und deshalb nie awaited: der Zug ist zu diesem Zeitpunkt
// bereits vollstaendig abgeschlossen.
Task<void> WorldMapView::_play_event_marker(Int color_index) {
    if (!_set_event_marker(color_index)) {
        co_return;
    }
    // `0.0`: der Marker bleibt stehen, und es bleibt keine Coroutine offen --
    // siehe event_marker_display_seconds.
    if (event_marker_display_seconds <= 0.0) {
        co_return;
    }
    Ref<SceneTree> tree = is_inside_tree() ? get_tree() : Ref<SceneTree>(nullptr);
    if (tree == nullptr) {
        co_return;
    }
    co_await tree->create_timer(event_marker_display_seconds)->timeout;
    // `is_instance_valid()` allein reicht NICHT: ein Knoten kann gueltig und
    // trotzdem aus dem Baum genommen sein. Genau das passiert beim Gifttod --
    // `DeathFlowController` wechselt die Szene, waehrend der Marker noch an
    // seinem Timer haengt, und `erase_cell()` meldet dann
    // `Parameter "data.tree" is null`. Sichtbar ist davon nichts, die
    // Meldung stand aber bei jedem Gifttod in der Konsole.
    //
    // `is_inside_tree()` ist das Muster, das `_perform_gallop()` und
    // `_run_search_animation()` in dieser Datei schon benutzen.
    if (!is_inside_tree()) {
        co_return;
    }
    if (_effect_layer == nullptr || !is_instance_valid(_effect_layer)) {
        co_return;
    }
    if (!_effect_layer->is_inside_tree()) {
        co_return;
    }
    // Nr. 506: Z. 285 nimmt ihr Zeichen vor dem Tod nicht mehr zurueck.
    if (_player_is_dead && color_index == LAVA_MARKER_COLOR_INDEX) {
        co_return;
    }
    _effect_layer->erase_cell(_viewport_renderer->get_center());
}

bool WorldMapView::_set_event_marker(Int color_index) {
    if (_effect_layer == nullptr || _viewport_renderer == nullptr) {
        return false;
    }
    Int atlas_x = MapTilesetBuilder::get_marker_atlas_x_for_color(color_index);
    if (atlas_x < 0) {
        return false;
    }
    _effect_layer->set_cell(_viewport_renderer->get_center(), MapTilesetBuilder::SOURCE_ID, Vector2i(atlas_x, 0));
    return true;
}

// `between_steps`: Z. 50 (Flug) und Z. 583 (Galopp) setzen die Fahrzeuge NACH
// der Figur in den Puffer, `$174E` in der Hauptschleife davor (Nr. 493).
bool WorldMapView::_draw_original_viewport(bool between_steps) {
    if (_map_data == nullptr || _actor_layer == nullptr) {
        return false;
    }
    _tile_layer->clear();
    _actor_layer->clear();
    // Nr. 401: im Flug faellt die Verschattung weg. Die Flugschleife (Z. 50)
    // baut das Bild selbst auf und laesst `SYS4482` aus der Kette von Z. 583
    // weg -- man sieht ueber Wald und Gebirge hinweg.
    _last_viewport_cells = _viewport_renderer->build_cells(_map_data, _player->map_position, !_is_flying, _vehicle_positions());
    _tiles_drawn = 0;
    for (Int y = 0, y_end = _last_viewport_cells.size(); y < y_end; ++y) {
        PackedInt32Array row = _last_viewport_cells[y];
        for (Int x = 0, x_end = row.size(); x < x_end; ++x) {
            Int tile_id = row[x];
            Vector2i local_position = Vector2i(x, y);
            // Ausserhalb der Karte oder vom Original verschattet
            // (`SYS4482`, Tile 20 = schwarz) -- beides bleibt leer.
            if (!_viewport_renderer->is_cell_drawable(tile_id)) {
                continue;
            }
            if (tileset_mode == MapTilesetBuilder::Mode::ORIGINAL_TILES && !WorldTileTypes::is_valid_id(tile_id)) {
                _show_error("Unbekannte Weltkarten-Tile-ID %d bei Viewport %s."_s % array({tile_id, local_position}));
                return false;
            }
            Int atlas_index = MapTilePalette::get_atlas_index_for_tile(tile_id);
            _tile_layer->set_cell(local_position, MapTilesetBuilder::SOURCE_ID, Vector2i(atlas_index, 0));
            _tiles_drawn += 1;
        }
    }
    Ref<GameStateData> game_state = _get_game_state();
    Int actor_graphic_id = GameStateData::WORLD_ACTOR_FOOT_GRAPHIC_ID;
    if (game_state != nullptr) {
        actor_graphic_id = game_state->get_world_actor_graphic_id();
    }
    Int actor_atlas_x = MapTilesetBuilder::get_actor_atlas_x_for_graphic_id(actor_graphic_id);
    bool vehicles_on_top = _is_flying || between_steps;
    if (!vehicles_on_top) {
        _draw_parked_vehicles(game_state);
    }
    _actor_layer->set_cell(_viewport_renderer->get_center(), MapTilesetBuilder::SOURCE_ID, Vector2i(actor_atlas_x, 0));
    if (vehicles_on_top) {
        _draw_parked_vehicles(game_state);
    }
    _draw_world_monsters();
    return true;
}

TypedArray<Vector2i> WorldMapView::_vehicle_positions() {
    TypedArray<Vector2i> result;
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr && game_state->travel_state != nullptr) {
        result.assign(game_state->travel_state->vehicle_positions.values());
    }
    return result;
}

// Abgestellte Fahrzeuge erscheinen im Sichtfenster als `26 + Slot`
// (28 Pferd, 29 Reittier, 30 Schiff, 31 Flugtier) -- dieselben Grafiken,
// die auch die Spielfigur je nach Fortbewegungsart benutzt (`$11B9`, siehe
// docs/ship_system_analysis.md Abschnitt 2.2). Gezeichnet wird VOR der
// Spielfigur: steht der Spieler auf demselben Feld, gewinnt seine eigene
// Grafik. Nur im Flug und zwischen zwei Galoppschritten ist es umgekehrt.
//
// Fahrzeuge unterliegen der Sichtlinie: das Original setzt sie in `$16EC`
// in den Sichtpuffer, also **vor** `$1182` -- ein Schiff hinter einem Berg
// bleibt unsichtbar. Die wandernden Gegner kommen erst danach, pruefen die
// Zelle aber selbst -- siehe `_draw_world_monsters()`.
void WorldMapView::_draw_parked_vehicles(Ref<GameStateData> game_state) {
    if (game_state == nullptr || game_state->travel_state == nullptr) {
        return;
    }
    Dictionary positions = game_state->travel_state->vehicle_positions;
    // `$16EC` laeuft von Slot 5 nach 2: auf einem gemeinsamen Feld bleibt
    // das niedrigere Fahrzeug stehen (Nr. 490).
    for (Int slot = TravelState::LAST_VEHICLE_SLOT, slot_end = TravelState::FIRST_VEHICLE_SLOT - 1; slot > slot_end; --slot) {
        Vector2i world_position = positions.get(slot, TravelState::STOWED).to<Vector2i>();
        if (world_position == TravelState::STOWED) {
            continue;
        }
        Vector2i local_position = _viewport_renderer->world_to_viewport(world_position, _player->map_position);
        if (!_viewport_renderer->is_in_viewport(local_position)) {
            continue;
        }
        if (!_is_viewport_cell_in_sight(local_position)) {
            continue;
        }
        Int atlas_x = MapTilesetBuilder::get_actor_atlas_x_for_graphic_id(26 + slot);
        _actor_layer->set_cell(local_position, MapTilesetBuilder::SOURCE_ID, Vector2i(atlas_x, 0));
    }
}

// Ob das Sichtfenster an dieser Stelle etwas zeigt -- greift auf den zuletzt
// gebauten Ausschnitt zurueck, damit die Sichtlinie nicht zweimal pro Bild
// gerechnet wird. Die Spielerposition selbst ist immer sichtbar.
bool WorldMapView::_is_viewport_cell_in_sight(Vector2i local_position) {
    if (local_position == _viewport_renderer->get_center()) {
        return true;
    }
    if (local_position.y < 0 || local_position.y >= _last_viewport_cells.size()) {
        return false;
    }
    PackedInt32Array row = _last_viewport_cells[local_position.y];
    if (local_position.x < 0 || local_position.x >= row.size()) {
        return false;
    }
    return _viewport_renderer->is_cell_drawable(row[local_position.x]);
}

// Zeichnet die wandernden Gegner auf einer eigenen Ebene UNTER der
// Spielerfigur. Sichtbar sind nur Slots innerhalb +-5 Feldern (Original
// `l13DA`) -- weiter entfernte Gegner existieren weiter, werden aber nicht
// dargestellt (siehe Analyse Abschnitt 5).
//
// Und nur auf Feldern, die der Spieler sieht (Abweichung Nr. 371): `$13F3`
// laeuft zwar nach der Verschattung, endet aber auf `jmp $161F`, und dort
// steht `lda ($22),y : cmp #$14 : beq` -- ein schwarzes Feld bleibt schwarz.
void WorldMapView::_draw_world_monsters() {
    if (!_ensure_monster_layer()) {
        return;
    }
    _monster_layer->clear();
    Ref<WorldMonsterState> state = get_monster_state();
    if (state == nullptr) {
        return;
    }
    Vector2i center = _viewport_renderer->get_center();
    for (Ref<WorldMonsterSlot> slot : WorldMonsterService::visible_slots(state)) {
        Vector2i cell = center + slot->offset;
        if (use_original_viewport && !_is_viewport_cell_in_sight(cell)) {
            continue;
        }
        _monster_layer->set_cell(
            cell, MapTilesetBuilder::SOURCE_ID, Vector2i(MapTilesetBuilder::get_monster_atlas_x_for_enemy_index(slot->enemy_index), 0));
    }
}

// Der Gegner steht waehrend der Ansage auf dem SPIELERFELD (Nr. 301).
//
// Das Original schreibt ihn dort in die Mittelzelle des 11x11-Puffers und
// rendert neu, bevor Z. 57 die Ansage druckt:
//
//     490 K=22:POKE892,54:SYS4361:PRINT"{9D}{96}BRUECKENTROLLE{13}
//     492 K=26:POKE892,58:SYS4361:PRINT"{9D}{96}WALDSCHRATE{13}":GOTO491
//     493 K=28:POKE892,60:SYS4361:PRINT"{9D}{96}MOORLEICHEN{13}":GOTO491
//
// `892` ist das Zentrum des Puffers ab 832, also das Feld des Spielers, und
// der gepokte Wert ist `32 + Gegnerindex` (22/26/28 -- TROLL, WALDSCHRAT,
// ZOMBIE; genau die `original_id` der drei Sonderbegegnungen in
// `data/enemies/world_enemies.json`).
//
// Fuer die WANDERNDEN Gegner passiert dasselbe ohne eigene Zeile: der
// Verfolger ist bereits mit Offset (0|0) in den Puffer gezeichnet, und
// Z. 9 prueft genau diese Zelle (`IFPEEK(892)>31GOTO57`). Der Aufruf hier
// deckt beide Wege ab und schadet dem ersten nicht -- er setzt dieselbe
// Zelle noch einmal auf denselben Wert.
void WorldMapView::_draw_encounter_enemy_on_player_cell(Ref<WorldEncounterData> encounter) {
    if (encounter == nullptr || !_ensure_monster_layer()) {
        return;
    }
    Int enemy_index = encounter->world_monster_index;
    if (enemy_index < 0) {
        enemy_index = encounter->enemy_original_id;
    }
    if (enemy_index < 0) {
        return;
    }
    _monster_layer->set_cell(
        _viewport_renderer->get_center(), MapTilesetBuilder::SOURCE_ID,
        Vector2i(MapTilesetBuilder::get_monster_atlas_x_for_enemy_index(enemy_index), 0));
}

bool WorldMapView::_ensure_monster_layer() {
    if (_monster_layer != nullptr && is_instance_valid(_monster_layer)) {
        return true;
    }
    if (_actor_layer == nullptr || _actor_layer->get_parent() == nullptr) {
        return false;
    }
    _monster_layer = make<TileMapLayer>();
    _monster_layer->name = "WorldMonsterLayer"_s;
    _monster_layer->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    _monster_layer->tile_set = MapTilesetBuilder::build_monster_tileset(tile_size);
    if (_monster_layer->tile_set == nullptr) {
        _monster_layer->queue_free();
        _monster_layer = nullptr;
        return false;
    }
    // **UEBER der Spielerfigur** (z_index 10) -- Abweichung Nr. 301.
    //
    // Die Zeichenreihenfolge des Originals steht in `u174E`
    // (docs/world_map_monster_pursuit_analysis.md Abschnitt 2):
    //
    //     jsr u16EC   ; abgestellte FAHRZEUGE in den Puffer
    //     jsr u11B9   ; Spielerfigur ins Zentrum $037C
    //     ...
    //     jsr u13F3   ; Gegner in den Puffer zeichnen
    //     jmp u1109   ; Puffer auf den Bildschirm rendern
    //
    // Gezeichnet wird in **einen gemeinsamen Puffer**, und die Gegner
    // kommen darin NACH der Spielerfigur. Ein Gegner mit Offset (0|0)
    // ueberschreibt sie also -- und genau das ist der einzige Fall, in dem
    // sich beide je ein Feld teilen: der Spieler kann kein Gegnerfeld
    // betreten (`l12EC` sperrt jede Zielkachel >= 28), der Gegner laeuft in
    // IHN hinein, und `l16CB` raeumt den Kontakt zu Beginn des naechsten
    // Zuges wieder weg.
    //
    // Bis 2026-09-14 lag diese Ebene auf z_index 9 und damit UNTER der
    // Spielerfigur. Der Gegner wurde gezeichnet und war trotzdem nie zu
    // sehen -- am Geraet gemeldet: *"beim zug der gegnerfigur auf die
    // spielerfigur beim kampf [sollte] erst noch vor dem kampfbildschirm
    // der gegner auf dem spielerfeld kurz angezeigt werden."*
    _monster_layer->z_index = 11;
    // Derselbe Bildursprung wie Terrain- und Akteursebene. Fehlte bis
    // 2026-08-20 -- der Layer stand dadurch um SCREEN_ORIGIN (8|8 Pixel,
    // also eine halbe Kachel) versetzt zum Raster (Nutzerbeobachtung: "die
    // gegner werden versetzt zu den tiles gesetzt").
    _monster_layer->position = Vector2(_viewport_renderer->get_screen_origin());
    _actor_layer->get_parent()->add_child(_monster_layer);
    return true;
}

// Bewegung ausschliesslich ueber Pfeiltasten (Nutzerhinweis 2026-08-05: kein
// WASD-Fallback mehr) -- WASD-Buchstaben sind fuer die originalgetreuen
// Kommandotasten reserviert (W="Waffe anlegen", S="SUCHEN", siehe
// _is_equip_weapon_input()/_is_search_input()), die sonst mit einer
// WASD-Bewegung kollidieren wuerden.
Vector2i WorldMapView::_direction_from_input(Ref<InputEvent> event) {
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

void WorldMapView::_configure_camera(Int map_width, Int map_height) {
    if (_camera == nullptr) {
        return;
    }
    if (use_original_viewport) {
        _camera->zoom = Vector2::ONE * 2.0;
        _camera->position = Vector2(160.0, 100.0);
        _camera->limit_left = -10000000;
        _camera->limit_top = -10000000;
        _camera->limit_right = 10000000;
        _camera->limit_bottom = 10000000;
    } else {
        _camera->zoom = Vector2::ONE * 2.0;
        _camera->limit_left = 0;
        _camera->limit_top = 0;
        _camera->limit_right = map_width * tile_size;
        _camera->limit_bottom = map_height * tile_size;
    }
    _camera->make_current();
}

void WorldMapView::_update_game_state_after_move() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr) {
        return;
    }
    game_state->player_map_position = _player->map_position;
    game_state->set_travel_mode(_player->travel_mode);
    game_state->has_started_new_game = true;
}

// Schrittklang (`twna` Z. 582):
//
//   ONPEEK(49157)GOSUB584,585,585,586,584
//
// `PEEK(49157)` ist der Reisemodus ($C005), im Port `TravelState.mode` mit
// denselben Werten 1-5. Die Sprungliste ist die Verteilungstabelle: zu Fuss
// und auf der Feuerechse klingt es gleich (584), Pferd und Einhorn teilen
// sich 585, das Schiff hat mit 586 einen eigenen Klang.
//
// Die Zuordnung steht als `world_step` in data/audio/sound_effect_events.json
// und traegt die Liste in Originalreihenfolge -- der Modus waehlt hier also
// nur den Index, es gibt keinen `match`-Block ueber Reisemodi im Code.
//
// HAENGT AN DER BEWEGUNG, NICHT AN DER ZUGVERARBEITUNG. Im Original fuehren
// nur die vier Bewegungstasten nach Z. 582, und auch die nur bei
// erfolgreichem Schritt:
//
//   15 IFU$="@"THENPRINT"NORDEN":SYS4877:IFPEEK(182)=0THENSYS4563:GOTO582
//   20 IFU$=" "GOTO34            <- WARTEN geht NICHT ueber 582
//
// Der erste Anlauf hing den Aufruf an _process_turn_and_encounter(), und die
// Methode laeuft auch beim Warten und nach einem Zauber -- es tickte also bei
// Aktionen, die im Original stumm sind.
//
// GEKLAERT 2026-08-15 (Nr. 68; stand hier als "OFFEN: die Phase der
// Achtel-Regel beim Schiff"): Z. 586 wird ueber Z. 582 erreicht, also NACH
// dem Rundenkopf Z. 4 mit seinem `SYS5440` -- das Register enthaelt dort
// bereits den laufenden Zug. Der Port loest den Zug erst nach der Bewegung
// auf, deshalb liest diese Stelle current_turn_number() statt `turn_count`.
// Der Achtel-Abstand stimmte immer, der Versatz war um eins daneben.
// Aufrufort: ausschliesslich der RESULT_MOVED-Zweig in _unhandled_input().
void WorldMapView::_play_step_sound() {
    Ref<GameStateData> game_state = _get_game_state();
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    if (audio == nullptr || game_state == nullptr || game_state->travel_state == nullptr) {
        return;
    }
    Int mode = game_state->travel_state->mode;
    if (mode == TravelState::Mode::SHIP && (_turn_processor->current_turn_number() & SHIP_STEP_SOUND_MASK) != 0) {
        return;
    }
    audio->play_event_variant("world_step"_s, mode - 1);
}

// Klaenge, die nicht am Schritt haengen, sondern an einem Zugereignis:
// Giftschaden, Hungerschaden, Sumpfgasvergiftung, Lava. Die Ereignisnamen
// kommen aus dem jeweiligen Ergebnisobjekt (WorldTurnResult.sound_event_ids,
// WorldLavaResult.sound_event_id) -- hier steht bewusst kein `match` ueber
// Zustandsflaggen, sonst gaebe es zwei Wahrheiten darueber, was klingt.
//
// Eine leere Kennung ist kein Aufruf und warnt auch nicht (siehe
// OriginalAudioController.play_event()).
void WorldMapView::_play_sound_events(Array event_ids) {
    if (event_ids.is_empty()) {
        return;
    }
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    if (audio == nullptr) {
        return;
    }
    for (Variant event_id : event_ids) {
        audio->play_event(to_string(event_id));
    }
}

// Ein Durchlauf der Hauptschleife (Original Z. 4-8): Gift, Hunger,
// Nahrungsverbrauch, Sumpfgas, die wandernden Gegner und -- nach einem
// Schritt -- der Begegnungswurf.
//
// Der Begegnungswurf haengt an KEINER Schrittbedingung: Z. 10-12 stehen im
// Rundenkopf hinter Z. 4, und jedes `GOTO4` laeuft dort hindurch (siehe
// WorldEncounterRoller.roll()). Bis zum 2026-08-20 nahm diese Methode
// deshalb ein `movement_result` entgegen und gab es an den Wuerfel weiter --
// Warten, Blockiert, Zaubern, Suchen und Inventur loesten dadurch nie eine
// terraingebundene Sonderbegegnung aus.
void WorldMapView::_process_turn_and_encounter() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr) {
        return;
    }
    if (game_state->has_pending_encounter()) {
        return;
    }
    // Z. 4 beginnt mit `SYS5966`: Karte aufbauen, `$02` = Gelaende, Gegner
    // aufraeumen, bewegen, erscheinen lassen (siehe
    // docs/world_map_monster_pursuit_analysis.md). Erst danach folgen Gift,
    // Hunger, Lava und Sumpfgas -- und ein Erscheinversuch hat `$02` dann
    // schon ueberschrieben (Nr. 422).
    _round_terrain_id = _player->get_current_tile_id();
    Ref<WorldEncounterData> monster_encounter = _advance_world_monsters();
    Int terrain_id = _round_terrain_id;
    Ref<WorldTurnResult> turn_result =
        _turn_processor->process_turn(game_state->character, terrain_id, WorldLavaService::burns(terrain_id, game_state->game_flag_state));
    _last_turn_result = turn_result;
    // Der Statuskasten haengt allein an `character_updated` (siehe
    // DddPlayerStatusPanel) -- und der Zug ist die Stelle, an der das Original
    // ihn neu schreibt: Z. 261 (Gift) und Z. 260/263 (Hunger) enden auf
    // `GOTO466`, Z. 267 pokt die Giftziffer selbst ins Bildschirm-RAM
    // (`POKE1449,J+48:POKE55720,13` -- das gruene "G<n>"), Z. 269/270 die
    // Astralzahl, Z. 7 den Nahrungsvorrat.
    //
    // NUTZERMELDUNG 2026-08-11: nach einem Sumpfgaskontakt klang alles
    // richtig, aber die Anzeige blieb stehen -- weder das gruene "G1" noch
    // die sinkende Vitalitaet waren zu sehen. Ursache war genau dieser
    // fehlende Aufruf; die Werte SELBST stimmten die ganze Zeit.
    game_state->character_updated.emit(game_state->character);
    // Gift (Z. 259), Hunger (Z. 263) und Sumpfgasvergiftung (Z. 266) klingen
    // im Original, BEVOR der Schaden verrechnet wird -- also auch dann, wenn
    // dieser Zug toedlich war. Deshalb vor der Todesabfrage.
    _play_sound_events(turn_result->sound_event_ids);
    if (turn_result->is_dead) {
        _player_is_dead = true;
        _last_death_result = turn_result;
        // Zentrale Todesentscheidung (Aufgabenstufe "Tod- und Game-Over-System",
        // siehe docs/death_architecture.md) -- WorldTurnResult.DeathCause und
        // DeathCauseData.Cause sind absichtlich enumgleich (NONE/POISON/
        // STARVATION/MONSTER/BURNED), daher direkte Weitergabe ohne Mapping.
        //
        // Z. 529 druckt `PEEK(49208)` im Todesbildschirm -- dort steht der
        // toedliche Zug bereits mit drin, weil `SYS5440` (Z. 4) vor Gift-
        // und Hungerpruefung laeuft. Deshalb current_turn_number(): der
        // process_turn()-Aufruf ist auf dem Todespfad vor seinem eigenen
        // `turn_count += 1` zurueckgekehrt (Nr. 68).
        game_state->request_death(turn_result->death_cause, ""_s, "world_turn"_s, _turn_processor->current_turn_number());
        return;
    }
    // Z. 6 `IFPEEK(2)=10GOTO284`: steht der Spieler nach seinem Schritt auf
    // Lava, wird sie VOR jedem Begegnungswurf abgehandelt -- Z. 290 endet
    // auf `GOTO4`, in dieser Runde passiert also sonst nichts mehr.
    if (_process_world_lava(game_state, terrain_id)) {
        if (!_player_is_dead) {
            _begin_round_after_lava();
        }
        return;
    }
    // Z. 9 vor Z. 10-12: erreicht ein Wandergegner das Spielerfeld, hat sein
    // Kampf Vorrang vor dem Begegnungswuerfel.
    if (monster_encounter != nullptr) {
        _begin_encounter_transition(monster_encounter);
        return;
    }
    Ref<WorldEncounterData> encounter =
        _encounter_roller->roll(_player->map_position, terrain_id, game_state->character, _player->travel_mode);
    if (encounter == nullptr) {
        return;
    }
    _begin_encounter_transition(encounter);
}

// Z. 290 `GOSUB466:GOTO4`: hinter dem Rueckschub beginnt sofort die naechste
// Runde, ohne Taste und ohne Cursor -- der Schritt in die Lava kostet zwei
// Zuege (Nr. 486). Die Meldungen der ersten Runde stehen dann schon da.
void WorldMapView::_begin_round_after_lava() {
    // Ein abgebrochener Galopp hat vorher schon "BLOCKIERT!" gemeldet (Z. 39).
    _show_blocked_result();
    _move_result_pending = false;
    _non_movement_action_pending = true;
    _show_turn_messages();
    _last_turn_result = nullptr;
    _lava_message_pending = false;
    _process_turn_and_encounter();
}

// Lava auf der Weltkarte (Z. 284-290, siehe WorldLavaService -- NICHT die
// Fulgar-Lava aus LavaHazardService). Liefert `true`, wenn die Runde damit
// beendet ist: entweder war es ein toedlicher Schritt, oder der Spieler
// wurde zurueckgeschoben.
bool WorldMapView::_process_world_lava(Ref<GameStateData> game_state, Int terrain_id) {
    Ref<WorldLavaResult> result = WorldLavaService::evaluate(
        terrain_id, game_state->character, game_state->game_flag_state, _player->map_position, _player->last_move_direction);
    last_lava_result = result;
    _lava_message_pending = !result->messages().is_empty();
    if (!result->is_lava()) {
        return false;
    }
    // Z. 285: Klang, Meldung und Schaden stehen auf einer Zeile. Der Feuerring
    // (Z. 284) springt davor weg und bleibt deshalb stumm -- `sound_event_id`
    // ist dann leer, und eine leere Kennung ist gar kein Aufruf.
    _play_sound_events(array({result->sound_event_id}));
    game_state->character_updated.emit(game_state->character);
    // Z. 284: mit dem Feuerring laeuft die Runde ganz normal weiter.
    if (result->outcome == WorldLavaResult::Outcome::PROTECTED) {
        return false;
    }
    if (result->is_dead()) {
        _player_is_dead = true;
        Ref<WorldTurnResult> death_result = make<WorldTurnResult>();
        death_result->is_dead = true;
        death_result->death_cause = WorldTurnResult::DeathCause::BURNED;
        _last_death_result = death_result;
        // Z. 285 `K=4:GOTO530` -- derselbe Todesablauf wie Gift und Hunger,
        // nur mit anderer Ursache (Z. 533 "VERBRANNT").
        // Hier steht bewusst `turn_count` und NICHT current_turn_number():
        // die Lava wird erst nach einem vollstaendig durchgelaufenen
        // process_turn() geprueft (Z. 6 steht hinter Z. 4-5), der Zaehler ist
        // also bereits erhoeht. Auf dem Gift-/Hungerpfad oben ist er es
        // nicht, weil process_turn() dort vorzeitig zurueckkehrt (Nr. 68).
        game_state->request_death(WorldTurnResult::DeathCause::BURNED, ""_s, "world_lava"_s, _turn_processor->get_turn_count());
        return true;
    }
    // Z. 286-289: zurueck auf das Feld, von dem der Schritt ausging -- und
    // zwar ueber dieselben Schrittroutinen, nur mit vertauschter Richtung
    // (`U$="@"` ruft dort SYS4621, also Sueden). Die Gegner-Offsets wandern
    // deshalb auch hier mit.
    Vector2i lava_pushback = -_player->last_move_direction;
    _player->place_at(result->position_after);
    _update_game_state_after_move();
    WorldMonsterService::shift_offsets_after_player_step(get_monster_state(), lava_pushback);
    if (use_original_viewport) {
        _draw_original_viewport();
    }
    _update_player_marker();
    _follow_player();
    return true;
}

// `GOTO4` nach einer Taste: der Zug, seine Meldungen und der neue Cursor
// (Nr. 420). Zehn Befehle riefen den Zug auf und druckten sofort den
// Cursor -- Gift und Hunger zogen dort Vitalitaet ab und blieben stumm.
void WorldMapView::_finish_turn() {
    _non_movement_action_pending = true;
    _process_turn_and_encounter();
    _update_status();
}

// return_scene ist der Szenenpfad, zu dem NACH dem Kampf zurueckgekehrt
// werden soll (siehe WorldEncounterData-Klassendoku) -- die Weltkarte
// selbst, nicht die Kampfszene (die wird separat betreten).
// Abweichung Nr. 292 -- **die Ansage steht auf der WELTKARTE, und danach
// wird gewartet.**
//
// Am Geraet gemeldet (2026-09-09): *"zwischen gegner zieht auf spielfigur
// und kampf beginnt steht keine wartezeit. das geht zu schnell. ich sehe nie
// den gegnerzug auf die spielfigur."*
//
// Das Original braucht dafuer zwei ganze Zeilen, bevor der Kampfbildschirm
// aufgebaut wird:
//
//   9 Z=0:SYS5681:PRINT"{05}@{C7}{9D}";:IFPEEK(892)>31GOTO57
//  57 PRINT"{9D}  {13}{99}":SYS5681:K=PEEK(892)-32:PRINTM$(K)"{13}":
//     SYS5681:PRINT"GREIFT AN!{13}":SYS5681
//  58 SYS6041:…:FORI=5TO80:POKES+1,I:POKES+8,90-I:NEXT:…:Q=3:SYS4229:…
//
// Z. 57 druckt die Ansage, **waehrend der Kartenausschnitt noch die
// Weltkarte zeigt** -- mit dem Gegner auf dem Spielerfeld. Erst `SYS4229`
// am Ende von Z. 58 baut das Kampffeld auf, und davor laeuft die
// Sirenenschleife ueber 76 Durchlaeufe.
//
// Der Port schrieb die Ansage zwar auch, wechselte die Szene aber im
// **selben Frame**: am laufenden Port gemessen stand
// "SEESCHLANGE / GREIFT AN!" nach einem Frame im Puffer, und
// `get_tree().current_scene` war da bereits `null`. Sichtbar war davon
// nichts.
Task<void> WorldMapView::_begin_encounter_transition(Ref<WorldEncounterData> encounter) {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || encounter == nullptr) {
        co_return;
    }
    encounter->return_scene = scene_file_path;
    game_state->begin_encounter(encounter);
    _last_triggered_encounter = encounter;
    // Waehrend der Wartezeit nimmt die Weltkarte keine Taste an -- das
    // besorgt `is_encounter_in_progress()`, das `begin_encounter()` eine
    // Zeile darueber schon gesetzt hat (Z. 58 `POKE198,0` raeumt im Original
    // denselben Weg frei). Ein zusaetzliches `_is_transitioning` waere
    // dieselbe Sperre unter anderem Namen und wuerde nur die Kennung
    // verfaelschen, die `try_move()` zurueckgibt.
    //
    // Z. 490/492/493 bzw. der Verfolger im Puffer: der Gegner steht auf dem
    // Spielerfeld, **bevor** die Ansage gedruckt wird (Nr. 301).
    _draw_encounter_enemy_on_player_cell(encounter);
    // Z. 57: die Ansage gehoert auf die Weltkarte, nicht in den Kampf.
    _update_status_ingame_screen();
    // Z. 58: der Begegnungsklang laeuft schon hier -- er IST die Wartezeit.
    _play_sound_events(array({ENCOUNTER_SOUND_EVENT}));
    co_await _wait_encounter_announcement();
    if (!is_instance_valid(Ref<WorldMapView>(this)) || !is_inside_tree()) {
        co_return;
    }
    // Nr. 423: das Original wechselt keinen Bildschirm -- was im Fenster
    // steht, bleibt stehen, und "--- KONFLIKT ---" schiebt es weiter.
    if (_ingame_screen != nullptr) {
        game_state->carry_screen_messages(_ingame_screen->snapshot_message_lines());
    }
    _perform_scene_transition(COMBAT_FIELD_SCENE_PATH);
}

Task<void> WorldMapView::_wait_encounter_announcement() {
    if (Engine::is_editor_hint()) {
        co_return;
    }
    Ref<SceneTree> tree = is_inside_tree() ? get_tree() : Ref<SceneTree>(nullptr);
    if (tree == nullptr) {
        co_return;
    }
    co_await tree->create_timer(ENCOUNTER_ANNOUNCE_SECONDS)->timeout;
}

// Schreibt die Gegner-Slots einen Zug fort und liefert eine Begegnung,
// falls ein Gegner das Spielerfeld erreicht hat.
//
// Der Aufraeumschritt am Anfang von `WorldMonsterService.advance()`
// (Original `l16CB`) ist der Grund, warum eine Rueckkehr aus dem Kampf --
// auch der ESC-Abbruch von CombatFieldController -- nicht sofort erneut
// denselben Kampf ausloest: der Gegner auf dem Spielerfeld wird zu Beginn
// des naechsten Zuges entfernt, bevor auf Kontakt geprueft wird.
Ref<WorldEncounterData> WorldMapView::_advance_world_monsters() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || _map_data == nullptr || _player == nullptr) {
        return nullptr;
    }
    Ref<WorldMonsterService::TurnResult> result = [&] {
        const Ref<WorldMonsterState> part1 = get_monster_state();
        const Ref<MapData> part2 = _map_data;
        const Vector2i part3 = _player->map_position;
        const Ref<CharacterData> part4 = game_state->character;
        const Ref<RandomNumberGenerator> part5 = _monster_rng;
        const TypedArray<Vector2i> part6 =
            game_state->travel_state != nullptr ? game_state->travel_state->parked_cells() : TypedArray<Vector2i>();
        return WorldMonsterService::advance(part1, part2, part3, part4, part5, part6);
    }();
    if (result->spawn_attempt_movement_type >= 0) {
        _round_terrain_id = result->spawn_attempt_movement_type;
    }
    // `$174E` baut den ganzen Ausschnitt neu auf; die Sichtpruefung der
    // Gegner braucht ihn fuer die aktuelle Position.
    if (use_original_viewport) {
        _draw_original_viewport();
    } else {
        _draw_world_monsters();
    }
    if (!result->has_contact()) {
        return nullptr;
    }
    return _build_monster_encounter(result->contact_slot, game_state->character);
}

Ref<WorldEncounterData> WorldMapView::_build_monster_encounter(Ref<WorldMonsterSlot> slot, Ref<CharacterData> character) {
    Dictionary stats = CombatEnemyStats::get_stats_by_index(slot->enemy_index);
    if (stats.is_empty()) {
        return nullptr;
    }
    Ref<WorldEncounterData> encounter =
        make<WorldEncounterData>("world_monster_%d_%d"_s % array({slot->enemy_index, _monster_rng->randi()}));
    encounter->world_monster_index = slot->enemy_index;
    encounter->enemy_original_id = slot->enemy_index;
    encounter->enemy_name = to_string(stats.get("name"_s, ""_s));
    // Ein Slot ist genau EIN Gegner AUF DER KARTE (siehe
    // docs/world_map_monster_pursuit_analysis.md Abschnitt 9) -- der daraus
    // entstehende KAMPF ist trotzdem eine Gruppe: Z. 9 springt bei einem
    // Gegnertile auf dem Spielerfeld nach Z. 57, und dort liefert das Tile nur
    // den Leittyp `K=PEEK(892)-32`; die Gruppengroesse wuerfelt anschliessend
    // Z. 504 aus der Spielerstufe (siehe
    // docs/mixed_enemy_groups_analysis.md Abschnitt 1/2). Vorher stand hier
    // fest `1`, wodurch ein erwanderter Kampf nie eine Gruppe wurde.
    encounter->player_level = character != nullptr ? character->level : 1;
    encounter->enemy_count = EnemyGroupCompositionService::roll_group_size(encounter->player_level, _monster_rng);
    encounter->terrain_id = _player->get_current_tile_id();
    encounter->world_position = _player->map_position;
    encounter->travel_mode = _player->travel_mode;
    return encounter;
}

Ref<GameStateData> WorldMapView::_get_game_state() {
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

void WorldMapView::_update_player_marker() {
    if (_player_marker == nullptr) {
        return;
    }
    _player_marker->position = _player->get_pixel_position();
}

void WorldMapView::_follow_player() {
    if (_camera == nullptr || use_original_viewport) {
        return;
    }
    _camera->position = _player->get_pixel_position();
}

void WorldMapView::_update_status() {
    if (_map_data == nullptr) {
        return;
    }
    if (_ingame_screen != nullptr) {
        _update_status_ingame_screen();
    } else if (_status_label != nullptr) {
        _update_status_label_legacy();
    }
}

// Originalnahe Anzeige: Bewegungs-/Ortsmeldungen im Meldungsbereich.
// Koordinaten/Terrain/Reiseart sind im Original nicht als Text dauerhaft
// sichtbar (siehe docs/ingame_screen_layout_analysis.md Abschnitt 10.4:
// die Reiseart wird ausschliesslich ueber die Spielfigur-Grafik gezeigt,
// siehe get_world_actor_graphic_id()) und erscheinen deshalb nur im
// Debugmodus (siehe _update_debug_text()).
void WorldMapView::_update_status_ingame_screen() {
    // Nur nach einer tatsaechlichen Aktion eine neue Cursor-Zeile anhaengen
    // (siehe show_idle_cursor()-Dokumentation) -- beim initialen Laden
    // (_load_and_render(), noch keine Eingabe erfolgt) gibt es kein
    // Ergebnis und deshalb auch keine zusaetzliche Zeile, sonst zeigt das
    // Log faelschlich zwei Cursor-Zeilen statt einer.
    bool had_outcome = true;
    // Nach der Ortsansage folgt im Original kein frischer Cursor mehr --
    // Z. 402 wartet und laedt (siehe _begin_location_entry()), die
    // Hauptschleife wird nie wieder erreicht.
    bool suppress_idle_cursor = false;
    if (_enter_result_shown_without_turn()) {
        if (last_enter_result == ENTER_RESULT_ENTERED) {
            _show_enter_announcement();
            suppress_idle_cursor = true;
        } else {
            // Die drei Ergebnisse mit `GOTO4` (Fehlanzeige, Ab- und Aufsteigen)
            // kommen hier nicht mehr an: _process_enter_result_turn() hat ihre
            // Meldung schon VOR dem Zug gedruckt und das Flag geloescht. Uebrig
            // bleiben die beiden Porterfindungen ohne Originalgegenstueck.
            _ingame_screen->show_message(_enter_result_message().to_upper());
        }
    } else {
        // Nr. 420: die Reihenfolge ist im Original immer dieselbe -- erst die
        // Antwort auf die Taste (Z. 15-39), dann nach `GOTO4` die Zugmeldungen
        // (Z. 4-8), zuletzt Tod oder Begegnung (Z. 260/9-12). Hier standen die
        // vier Faelle als ENTWEDER-ODER: nach "BLOCKIERT!" und vor einem
        // Ueberfall zog das Gift Vitalitaet ab, ohne dass es jemand sagte.
        had_outcome = _show_blocked_result() || _non_movement_action_pending || _move_result_pending;
        had_outcome = _show_turn_messages() || had_outcome;
        if (_last_death_result != nullptr) {
            // Nr. 425: nach der Zugmeldung kommt nichts mehr in dieses Fenster.
            // Z. 530 baut sofort den Sterbekasten auf, siehe DeathFlowController.
            // Die Ursache bleibt stehen: prepare_death_viewport() braucht sie
            // erst am Ende des Zuges (Nr. 505).
            suppress_idle_cursor = true;
        } else if (_last_triggered_encounter != nullptr) {
            _ingame_screen->show_attack_announcement(
                _encounter_message(_last_triggered_encounter).split("\n"_s), _last_triggered_encounter->is_special_encounter);
            _last_triggered_encounter = nullptr;
            suppress_idle_cursor = true;
        }
    }
    _last_turn_result = nullptr;
    _lava_message_pending = false;
    _enter_result_pending = false;
    _move_result_pending = false;
    _non_movement_action_pending = false;
    if (had_outcome && !suppress_idle_cursor) {
        _ingame_screen->show_idle_cursor();
    }
    _update_debug_text();
}

// Nur "betreten" und die beiden Porterfindungen enden ohne Zug; Tod und
// Begegnung haben Vorrang.
bool WorldMapView::_enter_result_shown_without_turn() {
    if (_last_death_result != nullptr || _last_triggered_encounter != nullptr || !_enter_result_pending) {
        return false;
    }
    return !one_of(
        last_enter_result, {""_s, ENTER_RESULT_ALREADY_TRANSITIONING, ENTER_RESULT_ENCOUNTER_IN_PROGRESS, ENTER_RESULT_PLAYER_DEAD});
}

// Z. 39: auch ein blockierter Versuch zeigt zuerst die versuchte Richtung mit
// Dreieck ("▶NORDEN", _show_direction_line()), danach "BLOCKIERT!" auf einer
// eigenen, roten Zeile. Liefert `true`, wenn etwas gedruckt wurde.
bool WorldMapView::_show_blocked_result() {
    if (!_move_result_pending) {
        return false;
    }
    const String subject = _player->last_move_result;
    if (subject == WorldPlayer::RESULT_BLOCKED) {
        _ingame_screen->show_idle_cursor();
        _ingame_screen->show_message("BLOCKIERT!"_s);
        return true;
    } else if (subject == WorldPlayer::RESULT_UNKNOWN) {
        _ingame_screen->show_message("NICHT HIER!"_s);
        return true;
    }
    return false;
}

// Die Meldungen der Zugverarbeitung (siehe
// docs/world_turn_messages_analysis.md): "DAS GIFT WIRKT!" (Z. 259),
// "DU HUNGERST!" (Z. 263), "SUMPFGAS!" (Z. 265), "VERGIFTET!" (Z. 266) und
// die beiden Lavazeilen aus Z. 285. Liefert `true`, wenn etwas gedruckt
// wurde.
//
// Alle sechs Zeilen haben im Original dieselbe Bauform `SYS5681:PRINT"…"`:
// eine neue Zeile OHNE Dreieck und OHNE folgende Leerzeile. Die Leerzeile
// hinter "BLOCKIERT!" kommt nicht vom abschliessenden `{13}`, sondern von
// der ZWEITEN `SYS5681` in Z. 39 -- keine dieser sechs Zeilen hat eine.
// `append_new_lines()` bildet genau das ab und nimmt ausserdem die Farbe
// mit; `show_message()` koennte sie nur ueber `IngameScreen._color_for_line()`
// beziehen, und dort duerfen diese Texte nicht stehen ("VERGIFTET!" gibt es
// im Dungeon aus einer anderen Originalzeile, siehe
// DungeonTrapData.MSG_POISONED und CombatFieldController.POISON_MESSAGE_TEXT).
//
// Lava und Sumpfgas koennen nie im selben Zug erscheinen: Z. 6 verlaesst mit
// `GOTO284` die Kette, und Z. 290 endet auf `GOTO4`. Beide haengen im Port
// an derselben `terrain_id`, deshalb genuegt hier das simple Nacheinander
// statt einer Verzahnung (festgehalten in
// `test_world_turn_messages::test_lava_and_swamp_gas_can_never_share_a_turn`).
bool WorldMapView::_show_turn_messages() {
    if (_ingame_screen == nullptr) {
        return false;
    }
    bool printed = false;
    TypedArray<Int> marker_colors;
    if (_last_turn_result != nullptr) {
        for (String line : _last_turn_result->messages()) {
            _ingame_screen->append_new_lines(array_of<String>({line}), _turn_message_color(line));
            printed = true;
            Int marker_color = _event_marker_color_index(line);
            if (marker_color >= 0) {
                marker_colors.append(marker_color);
            }
        }
    }
    if (_lava_message_pending && last_lava_result != nullptr) {
        TypedArray<String> lava_lines = last_lava_result->messages();
        for (String line : lava_lines) {
            _ingame_screen->append_new_lines(array_of<String>({line}), _turn_message_color(line));
            printed = true;
        }
        // Z. 285 druckt zwei Zeilen, setzt den Marker aber nur EINMAL.
        if (!lava_lines.is_empty()) {
            marker_colors.append(LAVA_MARKER_COLOR_INDEX);
        }
    }
    if (!marker_colors.is_empty()) {
        // Nicht awaited -- siehe _play_event_markers().
        _play_event_markers(marker_colors);
    }
    return printed;
}

// Die Markerfarbe zu einer Zugmeldung, -1 wenn die Zeile keinen Marker hat.
Int WorldMapView::_event_marker_color_index(String line) {
    if (line == WorldTurnResult::POISON_DAMAGE_MESSAGE || line == WorldTurnResult::POISON_ACQUIRED_MESSAGE) {
        return POISON_MARKER_COLOR_INDEX;
    } else if (line == WorldTurnResult::HUNGER_DAMAGE_MESSAGE) {
        return HUNGER_MARKER_COLOR_INDEX;
    }
    return -1;
}

// Mehrere Ereignisse koennen denselben Zug treffen -- Gift (Z. 259) und
// Hunger (Z. 263) haengen an getrennten Zweigen desselben Rundenkopfs. Das
// Original zeigt ihre Marker nacheinander, weil jede Zeile ihr eigenes
// `POKE892,23 … POKE892,H` fuehrt; deshalb hier eine Kette statt vier
// gleichzeitiger Marker auf derselben Zelle.
//
// Der Aufrufer awaitet bewusst nicht: der Zug ist abgeschlossen, der Marker
// ist reine Dekoration (dasselbe Muster wie
// CombatFieldController._play_poison_marker()).
Task<void> WorldMapView::_play_event_markers(TypedArray<Int> color_indices) {
    for (Int color_index : color_indices) {
        co_await _play_event_marker(color_index);
    }
}

// Farbe je Zugmeldung, aus dem PETSCII-Steuerbyte der Originalzeile
// (`DDD-Quellcode.bas` ist entPETSCIIt, die Bytes stehen nur im PRG):
//
//   259 …PRINT"{99}DAS GIFT WIRKT!"      {99} = Farbe 13, Hellgruen
//   263 …PRINT"{9F}DU HUNGERST!"         {9F} = Farbe  3, Cyan
//   265 …PRINT"{99}SUMPFGAS!{13}"        {99} = Farbe 13, Hellgruen
//   266 …PRINT"{99}VERGIFTET!{13}"       {99} = Farbe 13, Hellgruen
//   285 …PRINT"{96}LAVA VERBRENNT{13}":SYS5681:PRINT"DICH!{13}"
//                                       {96} = Farbe 10, Hellrot
//
// Hunger ist die einzige der vier Zugmeldungen, die nicht gruen ist -- die
// Farbcodierung Gift=hellgruen/Hunger=cyan zieht sich bis in die
// Todesursache durch (Z. 530 `{99}GIFT`, Z. 531 `{9F}VERHUNGERT`).
//
// "DICH!" traegt kein eigenes Steuerbyte: eine PETSCII-Farbe gilt bis zur
// naechsten: Z. 285 setzt Hellrot, Z. 9 setzt zu Beginn des naechsten
// Hauptschleifendurchlaufs mit `{05}` wieder Weiss. Die zweite Lavazeile
// erbt deshalb die Farbe der ersten.
Color WorldMapView::_turn_message_color(String line) {
    if (line == WorldTurnResult::HUNGER_DAMAGE_MESSAGE) {
        return IngameScreen::CYAN_MESSAGE_COLOR();
    } else if (
        line == WorldTurnResult::POISON_DAMAGE_MESSAGE || line == WorldTurnResult::SWAMP_GAS_MESSAGE
        || line == WorldTurnResult::POISON_ACQUIRED_MESSAGE) {
        return IngameScreen::LIGHT_GREEN_MESSAGE_COLOR();
    }
    // Die beiden Lavazeilen. BLOCKED_MESSAGE_COLOR ist dieselbe, am Original
    // abgetastete Farbe wie fuer "BLOCKIERT!" (Z. 39, ebenfalls `{96}`).
    return IngameScreen::BLOCKED_MESSAGE_COLOR();
}

// Originaltext (docs/turn_and_encounter_system_analysis.md Abschnitt 2.1):
// Gegnername, dann das Angriffswort -- und das ist NICHT fuer alle
// Begegnungen dasselbe:
//
//    57 PRINT"{9D}  {13}{99}":SYS5681:K=PEEK(892)-32:PRINTM$(K)"{13}":
//       SYS5681:PRINT"GREIFT AN!{13}"
//   490 K=22:POKE892,54:SYS4361:PRINT"{9D}{96}BRÜCKENTROLLE{13}
//   491 SYS5681:POKE198,0:PRINT"ÜBERFALLEN DICH!{13}":SYS5681:GOTO58
//
// "ÜBERFALLEN DICH!" gehoert allein den drei terraingebundenen
// Sonderbegegnungen (Z. 490-493: Bruecke, Wald, Sumpf); die gewoehnliche
// Zufallsbegegnung meldet sich mit "GREIFT AN!" (Z. 57).
//
// KORREKTUR 2026-08-24 (Abweichung Nr. 178, im Durchspiellauf gefunden):
// hier stand "ÜBERFALLEN DICH!" fest verdrahtet, obwohl die Zeile darueber
// den Sonderfall bereits unterscheidet -- eine Sandviper auf Grasland
// meldete sich damit als Hinterhalt. CombatFieldController
// ._build_encounter_attack_lines() hatte es die ganze Zeit richtig; das
// ist dieselbe Fehlerklasse wie [[feedback_two_implementations_of_one_original_rule_drift_apart]].
String WorldMapView::_encounter_message(Ref<WorldEncounterData> encounter) {
    String label = encounter->is_special_encounter ? encounter->special_encounter_type : encounter->enemy_name;
    String attack_text = encounter->is_special_encounter ? "ÜBERFALLEN DICH!"_s : "GREIFT AN!"_s;
    return "%s\n%s"_s % array({label.to_upper(), attack_text});
}

String WorldMapView::_direction_name(Vector2i direction) {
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

void WorldMapView::_update_debug_text() {
    if (_ingame_screen == nullptr || !_ingame_screen->is_debug_visible()) {
        return;
    }
    Ref<GameStateData> game_state = _get_game_state();
    Int area_id = game_state != nullptr ? game_state->current_area_id : -1;
    Vector2i local_position = game_state != nullptr ? game_state->player_local_position : Vector2i(-1, -1);
    _ingame_screen->set_debug_text("\n"_s.join(
        PackedStringArray::of(
            {"DEBUG (F3)"_s, BootDebugFormatter::format_block(game_state),
             "Koordinate: x=%d y=%d"_s % array({_player->map_position.x, _player->map_position.y}),
             "Terrain-ID: %d (%s)"_s % array({_player->get_current_tile_id(), _player->get_current_tile_name()}), "Area-ID: %d"_s % area_id,
             "Lokale Position: %s"_s % local_position, "Bewegung: %s"_s % _player->last_move_result,
             "Pending-Transition: %s"_s % _is_transitioning, "Letzter Ortsversuch: %s"_s % last_enter_result, "Tod: %s"_s % _player_is_dead,
             "selected_spell_id: %s"_s
                 % (_non_combat_spell_conversation != nullptr
                        ? Variant(prop(prop(_non_combat_spell_conversation, "state"_s), "selected_spell_id"_s))
                        : Variant(-1)),
             "usage_context: %s"_s
                 % (_non_combat_spell_conversation != nullptr
                        ? Variant(prop(prop(_non_combat_spell_conversation, "state"_s), "usage_context"_s))
                        : Variant(""_s)),
             "Eingabemodus: %s"_s
                 % (_non_combat_spell_conversation != nullptr ? Variant(prop(prop(_non_combat_spell_conversation, "state"_s), "mode"_s))
                                                              : Variant(-1)),
             "variable Zaubereingabe: %s"_s
                 % (_non_combat_spell_conversation != nullptr
                        ? Variant(prop(prop(_non_combat_spell_conversation, "state"_s), "variable_amount"_s))
                        : Variant(-1)),
             "astral_cost: %s"_s
                 % (_non_combat_spell_conversation != nullptr
                            && prop(prop(_non_combat_spell_conversation, "state"_s), "last_quote"_s) != nullptr
                        ? Variant(prop(prop(prop(_non_combat_spell_conversation, "state"_s), "last_quote"_s), "astral_cost"_s))
                        : Variant(-1)),
             "blocked_reason: %s"_s
                 % (_non_combat_spell_conversation != nullptr
                            && prop(prop(_non_combat_spell_conversation, "state"_s), "last_result"_s) != nullptr
                        ? Variant(prop(prop(prop(_non_combat_spell_conversation, "state"_s), "last_result"_s), "blocked_reason"_s))
                        : Variant(""_s)),  // MAG. LICHT gibt es nur im Ego-3D-Dungeon (twna Z. 295 sperrt ID 1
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
                     {_non_combat_spell_conversation != nullptr
                              && prop(prop(_non_combat_spell_conversation, "state"_s), "last_quote"_s) != nullptr
                          ? Variant(prop(prop(prop(_non_combat_spell_conversation, "state"_s), "last_quote"_s), "ingredients_required"_s))
                          : Variant(Array())}),
             "letzter SpellCastResult: %s"_s
                 % (_non_combat_spell_conversation != nullptr
                            && prop(prop(_non_combat_spell_conversation, "state"_s), "last_result"_s) != nullptr
                        ? Variant(prop(prop(prop(_non_combat_spell_conversation, "state"_s), "last_result"_s), "blocked_reason"_s))
                        : Variant(""_s)),
             "Save-Slot: %d"_s % _save_load_controller->current_slot_id, "Letztes Save: %s"_s % _save_load_controller->last_save_time,
             "Letztes Load: %s"_s % _save_load_controller->last_load_time, "Saveformat: %s"_s % SaveGameData::FORMAT_NAME,
             "Formatversion: %d"_s % SaveGameData::FORMAT_VERSION,
             "Savepfad: %s"_s % _save_load_controller->repository->get_slot_path(_save_load_controller->current_slot_id),
             "Backup verwendet: %s"_s
                 % (_save_load_controller->last_result != nullptr ? _save_load_controller->last_result->used_backup : false),
             "Letzter SaveGameOperationResult: %s"_s
                 % (_save_load_controller->last_result != nullptr ? _save_load_controller->last_result->blocked_reason : ""_s),
             "geladene Weltposition: %s"_s % (game_state != nullptr ? game_state->player_map_position : Vector2i::ZERO),
             "geladene Location: %s"_s % (game_state != nullptr ? game_state->current_area_id : -1),
             "Flags: %d"_s % (game_state != nullptr ? game_state->game_flag_state->values.size() : 0),
             "Questitems: %d"_s % (game_state != nullptr ? game_state->quest_item_state->amounts.size() : 0),
             "Checksumme: %s"_s % _save_load_controller->repository->last_checksum_ok,
             "Timer-Zustand: %s"_s % RoundTimerState::name_for(_round_timer->state),
             "Timer verbleibend: %.1fs / %.1fs"_s % array({_round_timer->get_remaining_seconds(), _round_timer->duration_seconds}),
             "Timer-Pausegruende: %s"_s % array({_round_timer->pause_reasons.keys()}),
             "Letzter Timer-Reset: %s"_s % _round_timer->last_reset_reason})));
}

void WorldMapView::_update_status_label_legacy() {
    Ref<GameStateData> game_state = _get_game_state();
    String travel_name = "unbekannt"_s;
    if (game_state != nullptr) {
        travel_name = game_state->get_travel_mode_display_name();
    }
    Array lines = array(
        {"Koordinate: x=%d y=%d"_s % array({_player->map_position.x, _player->map_position.y}),
         "Terrain: %s"_s % _player->get_current_tile_name(), "Bewegung: %s"_s % _player->last_move_result, "Reiseart: %s"_s % travel_name});
    if (last_enter_result != ""_s) {
        lines.append("Ort: %s"_s % _enter_result_message());
    }
    _status_label->text = "\n"_s.join(PackedStringArray(lines));
}

void WorldMapView::_show_error(String message) {
    _last_error = message;
    push_error(message);
    if (_ingame_screen != nullptr) {
        _ingame_screen->show_message(message);
    } else if (_status_label != nullptr) {
        _status_label->text = message;
    }
}

static const ClassBinder<WorldMapView> binder_WorldMapView("WorldMapView", "res://scripts/map/world_map_view.gd", [](ClassInfo& c) {
    c.constant("MSG_WEAPON_HEADER", [] { return Variant(WorldMapView::MSG_WEAPON_HEADER); });
    c.constant("MSG_ARMOR_HEADER", [] { return Variant(WorldMapView::MSG_ARMOR_HEADER); });
    c.constant("EquipmentPrompt", [] { return Variant(WorldMapView::EquipmentPrompt::dictionary()); });
    c.field("map_path", &WorldMapView::map_path);
    c.field("tile_size", &WorldMapView::tile_size);
    c.field("tileset_mode", &WorldMapView::tileset_mode);
    c.field("use_original_viewport", &WorldMapView::use_original_viewport);
    c.field("_ingame_screen", &WorldMapView::_ingame_screen);
    c.field("_tile_layer", &WorldMapView::_tile_layer);
    c.field("_map_data", &WorldMapView::_map_data);
    c.field("_player", &WorldMapView::_player);
    c.field("_is_transitioning", &WorldMapView::_is_transitioning);
    c.field("_turn_processor", &WorldMapView::_turn_processor);
    c.field("_equipment_prompt", &WorldMapView::_equipment_prompt);
    c.field("_inventory_overview_menu", &WorldMapView::_inventory_overview_menu);
    c.field("_non_combat_spell_conversation", &WorldMapView::_non_combat_spell_conversation);
    c.field("_held_step", &WorldMapView::_held_step);
    c.field("_typed_keys", &WorldMapView::_typed_keys);
    c.field("search_dot_delay_scale", &WorldMapView::search_dot_delay_scale);
    c.field("_is_searching", &WorldMapView::_is_searching);
    c.field("_is_concentrating", &WorldMapView::_is_concentrating);
    c.field("_is_galloping", &WorldMapView::_is_galloping);
    c.method("_advance_round_timer", &WorldMapView::_advance_round_timer);
    c.method("get_round_timer", &WorldMapView::get_round_timer);
    c.method("get_player", &WorldMapView::get_player);
    c.method("get_map_data", &WorldMapView::get_map_data);
    c.method("get_ingame_screen", &WorldMapView::get_ingame_screen);
    c.method("prepare_death_viewport", &WorldMapView::prepare_death_viewport);
    c.method("set_turn_processor", &WorldMapView::set_turn_processor);
    c.method("is_player_dead", &WorldMapView::is_player_dead);
    c.method("_replay_typed_keys", &WorldMapView::_replay_typed_keys);
    c.method("_is_equip_weapon_input", &WorldMapView::_is_equip_weapon_input);
    c.method("_perform_search", &WorldMapView::_perform_search);
    c.method("_is_pause_input", &WorldMapView::_is_pause_input);
    c.method("is_paused", &WorldMapView::is_paused);
    c.method("get_pause_banner", &WorldMapView::get_pause_banner);
    c.method("_is_equip_armor_input", &WorldMapView::_is_equip_armor_input);
    c.method("_on_inventory_overview_closed", &WorldMapView::_on_inventory_overview_closed);
    c.method("_start_equipment_prompt", &WorldMapView::_start_equipment_prompt);
    c.method("_get_game_state", &WorldMapView::_get_game_state);
    c.method("_show_turn_messages", &WorldMapView::_show_turn_messages);
    c.method("_update_debug_text", &WorldMapView::_update_debug_text);
});

}  // namespace ddd
