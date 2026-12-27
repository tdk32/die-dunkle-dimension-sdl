#include "game/locations/skull_keep_controller.h"

#include "game/audio/original_audio_controller.h"
#include "game/boot/boot_debug_formatter.h"
#include "game/character/character_data.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/cities/city_map_renderer.h"
#include "game/cities/city_player_controller.h"
#include "game/core/game_state.h"
#include "game/core/held_step_pacer.h"
#include "game/core/keyboard_layout.h"
#include "game/death/death_cause_data.h"
#include "game/death/death_viewport_snapshot.h"
#include "game/dialogue/location_dialogue_renderer.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/dragon_lair/dragon_lair_combat_service.h"
#include "game/locations/location_farewell_pause.h"
#include "game/locations/skull_keep_archdemon_picture.h"
#include "game/locations/skull_keep_archdemon_service.h"
#include "game/locations/skull_keep_combat_beat.h"
#include "game/locations/skull_keep_combat_playback.h"
#include "game/locations/skull_keep_combat_service.h"
#include "game/locations/skull_keep_credits.h"
#include "game/locations/skull_keep_crystal_conversation.h"
#include "game/locations/skull_keep_guardian.h"
#include "game/locations/skull_keep_tile_catalog.h"
#include "game/locations/tile_atlas_catalog.h"
#include "game/magic/bannbrecher_animation.h"
#include "game/magic/bannbrecher_effect_service.h"
#include "game/magic/concentration_pause.h"
#include "game/magic/non_combat_spell_conversation.h"
#include "game/magic/non_combat_spell_conversation_state.h"
#include "game/magic/spell_cast_result.h"
#include "game/map/map_tileset_builder.h"
#include "game/progression/progression_service.h"
#include "game/quests/quest_item_state.h"
#include "game/turns/round_timer_result.h"
#include "game/turns/round_timer_state.h"
#include "game/ui/c64_palette.h"
#include "game/ui/ddd_player_status_panel.h"
#include "game/ui/held_key.h"
#include "game/ui/paced_wait.h"
#include "game/world/turn_counter_state.h"

namespace ddd {

const Dictionary& SkullKeepController::InputMode::dictionary() {
    static const Dictionary value = dict(
        {{"MOVEMENT"_s, MOVEMENT},
         {"EXIT_CONFIRMATION"_s, EXIT_CONFIRMATION},
         {"GUARDIAN_COMBAT"_s, GUARDIAN_COMBAT},
         {"AWAITING_ATTACK_DIRECTION"_s, AWAITING_ATTACK_DIRECTION},
         {"CRYSTAL_CONVERSATION"_s, CRYSTAL_CONVERSATION},
         {"CREDITS"_s, CREDITS},
         {"BANNBRECHER"_s, BANNBRECHER},
         {"AWAITING_FLIGHT_KEY"_s, AWAITING_FLIGHT_KEY}});
    return value;
}

SkullKeepController::SkullKeepController() {
    location_id = SkullKeepTileCatalog::LOCATION_ID;
    _catalog = make<SkullKeepTileCatalog>();
    _renderer = make<CityMapRenderer>();
    _player = make<CityPlayerController>();
    _round_timer = make<RoundTimerService>(IDLE_WAIT_SECONDS);
    _held_step = make<HeldStepPacer>("skull_keep"_s);
    _rng = make<RandomNumberGenerator>();
    _step_renderer = make<LocationDialogueRenderer>();
    _paced_wait = make<PacedWait>();
}

const TypedArray<Int>& SkullKeepController::BANNBRECHER_FADE_COLOR_INDICES() {
    static const TypedArray<Int> value = BannbrecherAnimation::FADE_COLOR_INDICES();
    return value;
}

const TypedArray<Int>& SkullKeepController::LANDSCAPE_TILE_IDS() {
    static const TypedArray<Int> value = array_of<Int>({4, 8});
    return value;
}

const TypedArray<Int>& SkullKeepController::DOOM_BLINK_COLOR_INDICES() {
    static const TypedArray<Int> value = array_of<Int>({2, 9, 11, 0});
    return value;
}

const TypedArray<Vector2i>& SkullKeepController::DOOM_LAVA_OFFSETS() {
    static const TypedArray<Vector2i> value = array_of<Vector2i>({Vector2i(-2, 0), Vector2i(-1, 0), Vector2i(-2, 1), Vector2i(-1, 1)});
    return value;
}

const TypedArray<String>& SkullKeepController::DOOM_FIGURE_PATHS() {
    static const TypedArray<String> value = array_of<String>(
        {"res://assets/generated/skull_keep/credits_flier_block_15.png"_s,
         "res://assets/generated/skull_keep/credits_flier_block_63.png"_s});
    return value;
}

const TypedArray<String>& SkullKeepController::TALK_REJECTION_LINES() {
    static const TypedArray<String> value = array_of<String>({"KOMMUNIZIERE"_s, "DAS HAT HIER"_s, "KEINEN SINN!"_s});
    return value;
}

const TypedArray<String>& SkullKeepController::OUTSIDE_ONLY_LINES() {
    static const TypedArray<String> value = array_of<String>({"MACH DAS"_s, "DRAUSSEN!"_s});
    return value;
}

const Dictionary& SkullKeepController::OUTSIDE_ONLY_ACTION_TEXTS() {
    static const Dictionary value = dict({{KEY_R, "RÜSTUNG"_s}, {KEY_I, "INVENTUR"_s}});
    return value;
}

const TypedArray<String>& SkullKeepController::UNKNOWN_KEY_LINES() {
    static const TypedArray<String> value = array_of<String>({"WIE BITTE..?"_s});
    return value;
}

const Dictionary& SkullKeepController::ATTACK_DIRECTION_NAMES() {
    static const Dictionary value =
        dict({{Vector2i::UP, "NORD"_s}, {Vector2i::DOWN, "SÜD"_s}, {Vector2i::LEFT, "WEST"_s}, {Vector2i::RIGHT, "OST"_s}});
    return value;
}

const TypedArray<String>& SkullKeepController::WEAPON_EQUIP_READY_LINES() {
    static const TypedArray<String> value = array_of<String>({"ZAUBERSCHWINGE"_s, "BEREIT!"_s});
    return value;
}

const TypedArray<String>& SkullKeepController::WEAPON_EQUIP_NOT_OWNED_LINES() {
    static const TypedArray<String> value =
        array_of<String>({"DIE EINZIGE"_s, "WAFFE, DIE DIR"_s, "JETZT HELFEN"_s, "KÖNNTE, HAST DU"_s, "NOCH NICHT!"_s});
    return value;
}

const TypedArray<String>& SkullKeepController::LEAVE_MESSAGE_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU VERLÄSST"_s, "DIE FESTUNG."_s});
    return value;
}

// Die Gespraechsklassen des Ortes melden ihre Klaenge als
// `LocationDialogueStep.Kind.EFFECT` an und kennen selbst kein Audio --
// derselbe Weg wie in Stadt und Druidenhuette. Gesetzt wird der Handler im
// Konstruktor, weil das Kristall-Raetsel in Tests auch ohne `_ready()`
// laeuft.
void SkullKeepController::_init() {
    _step_renderer->effect_handler = method(this, &SkullKeepController::_play_dialogue_effect, "_play_dialogue_effect"_s);
}

// Z. 2324 / 2401-2404 und die vier Klaenge des Abspanns.
//
// Die Abspannschritte tragen ihren Ereignisnamen bereits (er steht in
// data/skull_keep/skull_keep_credits.json), das Kristall-Raetsel eine eigene
// Kennung -- was nicht zugeordnet ist, wird durchgereicht. Angehaengt statt
// abgeschnitten: Explosion (Z. 5030) und Druckwelle (Z. 5042) stehen im
// Abspann unmittelbar hintereinander.
// Rueckgabe `true` heisst: dieser Effekt hat die Ausgabe UEBERNOMMEN, der
// Renderer haelt an (`LocationDialogueRenderer.Pause.EXTERNAL`). Nur der
// Sturz ins Nichts tut das; alles andere spielt oder zeichnet und gibt
// nichts zurueck.
bool SkullKeepController::_play_dialogue_effect(String effect_id) {
    if (effect_id == FALL_EFFECT_ID) {
        _fall_pending = true;
        return true;
    }
    if (effect_id.begins_with(SHOCKWAVE_ROW_PREFIX)) {
        _run_shockwave_row(to_int(effect_id.trim_prefix(SHOCKWAVE_ROW_PREFIX)));
        return false;
    }
    if (effect_id.begins_with(TILES_PREFIX)) {
        _change_tiles_around_the_hero(effect_id.trim_prefix(TILES_PREFIX));
        return false;
    }
    if (effect_id == EFFECT_HERO_VANISHES) {
        _change_tiles_around_the_hero("0,0,%d"_s % SHOCKWAVE_TO_TILE);
        _hero_has_vanished = true;
        _draw();
    } else if (effect_id == EFFECT_MAP_OFF) {
        _switch_the_map_off();
    } else if (effect_id == SkullKeepCrystalConversation::EFFECT_WRONG_WORD) {
        OriginalAudioController::enqueue_shared_event("skull_keep_crystal_wrong_word"_s);
    } else if (effect_id == SkullKeepCrystalConversation::EFFECT_CURSE_KILLS) {
        // Z. 2401-2428: der Klang steht am Anfang einer sechs Sekunden
        // langen Bildsequenz, nicht fuer sich. Der Schritt uebernimmt
        // deshalb die Ausgabe (Abweichung Nr. 254.2).
        _doom_pending = true;
        return true;
    } else {
        OriginalAudioController::enqueue_shared_event(effect_id);
    }
    return false;
}

const TypedArray<Int>& SkullKeepController::CRYSTAL_TILE_IDS() {
    static const TypedArray<Int> value = array_of<Int>({30, 23, 51, 34});
    return value;
}

// `$C15A`: ein Wirbelschritt. Elf Durchlaeufe, in jedem eine Zeile von oben
// (`$D828` abwaerts) und eine von unten (`$DB70` aufwaerts), jede einfarbig
// mit dem Tabellenwert an ihrem Zeigerstand. Die Zeiger zaehlen pro Zeile
// um eins zurueck und springen von 1 auf 24.
//
// Gibt die Farbindizes je Bildschirmzeile 1..22 zurueck; oeffentlich, damit
// Tests den Algorithmus ohne Szene pruefen koennen.
Dictionary SkullKeepController::fall_row_colours(Array table, Int top, Int bottom) {
    Dictionary colours;
    Int t = top;
    Int b = bottom;
    Int row_top = 1;
    Int row_bottom = 22;
    for (Int _pair = 0; _pair < 11; ++_pair) {
        t = t - 1 == 0 ? 24 : t - 1;
        b = b - 1 == 0 ? 24 : b - 1;
        colours.set(row_top, t - 1 < table.size() ? to_int(table[t - 1]) : 0);
        colours.set(row_bottom, b - 1 < table.size() ? to_int(table[b - 1]) : 0);
        row_top += 1;
        row_bottom -= 1;
    }
    return colours;
}

// Die Pause des `I`-ten Schritts aus Z. 5230, in Sekunden.
double SkullKeepController::fall_shrinking_seconds(Int index, double from_value, double step_value) {
    double iterations = maxf(from_value - double(index) * step_value, 0.0);
    return (FALL_JIFFY_BASE + FALL_JIFFY_PER_ITERATION * iterations + FALL_JIFFY_PER_CALL) / 60.0;
}

void SkullKeepController::_change_tiles_around_the_hero(String changes) {
    if (_map_data == nullptr) {
        return;
    }
    for (String change : changes.split(";"_s)) {
        PackedStringArray numbers = change.split(","_s);
        Vector2i position = _player->map_position + Vector2i(to_int(numbers[0]), to_int(numbers[1]));
        if (_map_data->is_inside(position)) {
            _map_data->set_tile(position, to_int(numbers[2]));
        }
    }
    if (_tile_layer != nullptr && _actor_layer != nullptr) {
        _draw();
    }
}

void SkullKeepController::_switch_the_map_off() {
    _map_is_off = true;
    if (_tile_layer != nullptr && _actor_layer != nullptr) {
        _draw();
    }
}

void SkullKeepController::_run_shockwave_row(Int index) {
    if (_map_data == nullptr) {
        return;
    }
    Vector2i origin = _player->map_position;
    Int y = origin.y + 1 - index;
    for (Int column = 0; column < SHOCKWAVE_COLUMN_COUNT; ++column) {
        Vector2i position = Vector2i(origin.x + SHOCKWAVE_COLUMN_OFFSET + column, y);
        if (!_map_data->is_inside(position)) {
            continue;
        }
        if (_map_data->get_tile(position) != SHOCKWAVE_FROM_TILE) {
            continue;
        }
        _map_data->set_tile(position, SHOCKWAVE_TO_TILE);
    }
    // `SYS4361` in Z. 5046 -- ohne den Redraw bliebe das alte Bild stehen.
    if (_tile_layer != nullptr && _actor_layer != nullptr) {
        _draw();
    }
}

void SkullKeepController::_ready() {
    _ingame_screen = cast<IngameScreen>(get_node_or_null("IngameScreen"_s));
    if (_ingame_screen != nullptr) {
        Ref<Node2D> container = _ingame_screen->get_game_viewport_container();
        _tile_layer = cast<TileMapLayer>(container->get_node_or_null("TileLayer"_s));
        _actor_layer = cast<TileMapLayer>(container->get_node_or_null("ActorLayer"_s));
    }
    _load_and_render();
    _round_timer->start();
}

Ref<CityMapData> SkullKeepController::get_map_data() {
    return _map_data;
}

Ref<CityPlayerController> SkullKeepController::get_player() {
    return _player;
}

Ref<RoundTimerService> SkullKeepController::get_round_timer() {
    return _round_timer;
}

// Wie in FireCastleController lebt hier nur der Editor-Hint-Schutz; die
// Logik steht in _advance_round_timer(), damit Tests sie ohne echten
// Engine-Frame aufrufen koennen.
void SkullKeepController::_process(double delta) {
    if (Engine::is_editor_hint()) {
        return;
    }
    _advance_round_timer(delta);
}

// Der Ort hat DREI Eingabeschleifen mit eigenem Zaehler und eigener Dauer:
// die Erkundung (Z. 110), der Kampfbefehl (Z. 501) und die
// Angriffsrichtung (Z. 602). Sie koennen nie gleichzeitig laufen, deshalb
// reicht ein Timer -- er bekommt beim Moduswechsel die passende Dauer und
// einen Reset, so wie im Original jede Schleife ihr eigenes `Z=0` hat.
//
// Alle anderen Modi (Ausgangsfrage, Kristallraetsel, Abspann,
// Bannbrecher) zaehlen nicht: ihre Vorbilder sind `GETU$`-Schleifen ohne
// Zaehler.
void SkullKeepController::_advance_round_timer(double delta) {
    double duration = _timer_duration_for_mode(_input_mode);
    bool counting = !_is_transitioning && duration > 0.0;
    if (!counting) {
        _round_timer->pause(WAIT_PAUSE_MODAL);
        return;
    }
    if (_round_timer->pause_reasons.has(WAIT_PAUSE_MODAL)) {
        _round_timer->resume(WAIT_PAUSE_MODAL);
        _timer_mode = _input_mode;
        _round_timer->duration_seconds = duration;
        _round_timer->reset(WAIT_ORIGIN_RESUMED_FROM_MODAL);
        return;
    }
    // Der Wechsel zwischen zwei ZAEHLENDEN Schleifen ist ebenfalls ein
    // Neuanfang -- Z. 500 und Z. 601 setzen `Z` auf 0, sie erben nichts
    // von der Schleife davor.
    if (_timer_mode != _input_mode) {
        _timer_mode = _input_mode;
        _round_timer->duration_seconds = duration;
        _round_timer->reset(WAIT_ORIGIN_ACTION);
        return;
    }
    _round_timer->duration_seconds = duration;
    if (_round_timer->state == RoundTimerState::State::IDLE) {
        _round_timer->start();
        return;
    }
    Ref<RoundTimerResult> result = _round_timer->advance(delta);
    if (!result->auto_wait_requested) {
        return;
    }
    _round_timer->acknowledge_auto_wait();
    switch (_input_mode) {
        case InputMode::GUARDIAN_COMBAT: {
            // Z. 519 "WARTEN..." -> `GOTO1000`: derselbe Ausgang wie die
            // Leertaste (Z. 503), die Waechter sind danach dran.
            _finish_combat_turn(TypedArray<String>(), TypedArray<String>(), WAIT_MESSAGE);
            _round_timer->reset(WAIT_ORIGIN_IDLE_TIMER);
            break;
        }
        case InputMode::AWAITING_ATTACK_DIRECTION: {
            // Z. 607 "KEINE" -> `GOTO1000`: der abgelaufene Zaehler bricht
            // den Angriff ab und kostet trotzdem den Zug.
            _finish_combat_turn(TypedArray<String>(), TypedArray<String>(), ATTACK_NO_DIRECTION_MESSAGE);
            _round_timer->reset(WAIT_ORIGIN_IDLE_TIMER);
            break;
        }
        default: {
            _perform_wait(WAIT_ORIGIN_IDLE_TIMER);
            break;
        }
    }
}

// Die gemessene Dauer der Schleife, die zu diesem Eingabemodus gehoert --
// 0.0 fuer jeden Modus ohne Zaehler im Original.
double SkullKeepController::_timer_duration_for_mode(Int mode) {
    switch (mode) {
        case InputMode::MOVEMENT: {
            return IDLE_WAIT_SECONDS;
        }
        case InputMode::GUARDIAN_COMBAT: {
            return COMBAT_WAIT_SECONDS;
        }
        case InputMode::AWAITING_ATTACK_DIRECTION: {
            return ATTACK_PROMPT_WAIT_SECONDS;
        }
    }
    return 0.0;
}

// Z. 200: derselbe Block fuer die Leertaste (Z. 122) und den Zaehlerablauf
// (Z. 110) -- "WARTEN..." und dann `GOTO100`, also ein voller Zug samt
// Erzdaemonpruefung und Hinterhaltwurf.
void SkullKeepController::_perform_wait(String origin) {
    // Z. 200/519 `PRINT"WARTEN...{13}"` -- ohne eigenes `SYS5681`, also auf
    // der Cursorzeile (Nr. 280).
    _answer_and_end_turn(array({WAIT_MESSAGE}));
    _round_timer->reset(origin);
}

Int SkullKeepController::get_input_mode() {
    return _input_mode;
}

String SkullKeepController::get_last_error() {
    return _last_error;
}

Ref<IngameScreen> SkullKeepController::get_ingame_screen() {
    return _ingame_screen;
}

// Nur fuer Tests: erlaubt einen geseedeten Wuerfel.
void SkullKeepController::set_rng(Ref<RandomNumberGenerator> rng) {
    if (rng != nullptr) {
        _rng = rng;
    }
}

TypedArray<Ref<SkullKeepGuardian>> SkullKeepController::get_guardians() {
    return _guardians;
}

bool SkullKeepController::is_in_combat() {
    return SkullKeepCombatService::living_count(_guardians) > 0;
}

Ref<SkullKeepCrystalConversation> SkullKeepController::get_crystal_conversation() {
    return _crystal;
}

void SkullKeepController::_unhandled_input(Ref<InputEvent> event) {
    if (_is_transitioning) {
        if (_combat_playback != nullptr && _combat_playback->is_running) {
            _combat_playback->hold_key(event);
        } else {
            _held_key = HeldKey::newest(event, _held_key);
        }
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
        case InputMode::GUARDIAN_COMBAT: {
            _handle_combat_input(event);
            _consume_input();
            break;
        }
        case InputMode::AWAITING_ATTACK_DIRECTION: {
            _handle_attack_direction_input(event);
            _consume_input();
            break;
        }
        case InputMode::CRYSTAL_CONVERSATION: {
            _handle_crystal_input(event);
            _consume_input();
            break;
        }
        case InputMode::CREDITS: {
            _handle_credits_input(event);
            _consume_input();
            break;
        }
        case InputMode::BANNBRECHER: {
            _handle_bannbrecher_input(event);
            _consume_input();
            break;
        }
        case InputMode::AWAITING_FLIGHT_KEY: {
            _handle_flight_key_input(event);
            _consume_input();
            break;
        }
        case InputMode::MOVEMENT: {
            event = _held_step->filter(event);
            if (event == nullptr) {
                return;
            }
            Ref<InputEventKey> key_event = cast<InputEventKey>(event);
            if (key_event != nullptr && key_event->pressed && !key_event->echo) {
                // Z. 120 hat eine Taste gelesen und verlaesst damit die
                // Zaehlschleife; Z. 105 setzt beim naechsten Durchlauf
                // `Z=0`. Das gilt fuer JEDE Taste, auch fuer die
                // abgewiesenen -- sie alle enden auf `GOTO100`.
                _round_timer->reset(WAIT_ORIGIN_ACTION);
                // Nr. 264: das Zeichen auf der Taste, nicht die Position.
                switch (KeyboardLayout::command_keycode(key_event)) {
                    case KEY_K: {
                        // Z. 240-241: der Ort hat keine Gespraechspartner.
                        // Z. 240 `PRINT"KOMMUNIZIERE";:SYS5681:...` -- der Befehl
                        // steht auf der Cursorzeile, die Absage darunter (Nr. 280).
                        _answer_and_end_turn(TALK_REJECTION_LINES(), IngameScreen::BLOCKED_MESSAGE_COLOR());
                        _consume_input();
                        return;
                    }
                    case KEY_R:
                    case KEY_I: {
                        // Z. 130-131 -> 191: Ruestung und Inventur sind hier
                        // gesperrt -- das Original NENNT die Aktion aber
                        // zuerst, auf der Cursorzeile, und lehnt sie erst
                        // dann ab (Nr. 280):
                        //
                        //   130 IFU$="R"THENPRINT"RUESTUNG{13}":GOTO191
                        //   131 IFU$="I"THENPRINT"INVENTUR{13}":GOTO191
                        //   191 SYS5681:PRINT"{9E}MACH DAS{13}":SYS5681:PRINT"DRAUSSEN!{13}"
                        //
                        // Der Echo-Schritt fehlte hier ganz; der Magierorden
                        // hat ihn seit jeher (OUTSIDE_ONLY_ACTION_TEXTS).
                        Array rejection = array({OUTSIDE_ONLY_ACTION_TEXTS()[KeyboardLayout::command_keycode(key_event)].to<String>()});
                        for (String line : OUTSIDE_ONLY_LINES()) {
                            rejection.append(line);
                        }
                        _answer_and_end_turn(rejection, IngameScreen::YELLOW_MESSAGE_COLOR());
                        _consume_input();
                        return;
                    }
                    case KEY_W: {
                        // Z. 129 -> 3500.
                        _use_zauberschwinge();
                        _consume_input();
                        return;
                    }
                    case KEY_SPACE: {
                        // Z. 122 -> 200 "WARTEN..." -- bewusstes Abwarten,
                        // derselbe Ausgang wie der Leerlaufzaehler in Z. 110.
                        _perform_wait(WAIT_ORIGIN_MANUAL);
                        _consume_input();
                        return;
                    }
                    case KEY_B: {
                        // Z. 133 -> 2000: "BENUTZE - WAS?".
                        begin_crystal_conversation();
                        _consume_input();
                        return;
                    }
                    case KEY_Z: {
                        // Z. 132 -> 3000: BANNBRECHER-Dialog.
                        begin_bannbrecher_conversation();
                        _consume_input();
                        return;
                    }
                    default: {
                        // Z. 190: jede uebrige Taste, die keine Bewegungstaste
                        // ist. Der Zweig steht bewusst NACH der Pruefung auf
                        // eine Richtung -- sonst schluckt er die Pfeiltasten.
                        if (_direction_from_input(event) == Vector2i::ZERO) {
                            // Z. 190 `PRINT"WIE BITTE..?{13}"` (Nr. 280).
                            _answer_and_end_turn(UNKNOWN_KEY_LINES());
                            _consume_input();
                            return;
                        }
                        break;
                    }
                }
            }
            _handle_movement_input(event);
            break;
        }
    }
}

void SkullKeepController::_load_and_render() {
    if (_tile_layer == nullptr || _actor_layer == nullptr) {
        _show_error("SkullKeepController: TileLayer oder ActorLayer fehlt."_s);
        return;
    }
    if (!_catalog->load_default()) {
        _show_error(_catalog->last_error);
        return;
    }
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    _map_data = loader->load_path("%s/%s.json"_s % array({SkullKeepTileCatalog::LOCATION_ROOT, location_id}));
    if (_map_data == nullptr) {
        _show_error(loader->last_error);
        return;
    }
    Ref<TileSet> tile_set = _renderer->build_tileset(
        _map_data->tile_size, SkullKeepTileCatalog::ATLAS_PATH, SkullKeepTileCatalog::TILE_COUNT, TileAtlasCatalog::ANIMATED_ROWS_PER_BLOCK,
        MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS());
    if (tile_set == nullptr) {
        _show_error(_renderer->last_error);
        return;
    }
    _add_golem_growth_source(tile_set);
    // Abweichung Nr. 256: die Kacheln, deren Farbe `twnq` zur Laufzeit
    // umschreibt, liegen WEISS im Atlas -- ihre Grundfarbe kommt von hier.
    // Ohne diesen Aufruf steht die halbe Karte weiss.
    _catalog->apply_base_colors(tile_set, location_id, CityMapRenderer::SOURCE_ID);
    _tile_layer->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    _actor_layer->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    _tile_layer->tile_set = tile_set;
    _actor_layer->tile_set = tile_set;
    _tile_layer->position = Vector2(CityMapRenderer::SCREEN_ORIGIN);
    _actor_layer->position = Vector2(CityMapRenderer::SCREEN_ORIGIN);
    _actor_layer->z_index = 10;
    _player->configure(_map_data, _resolve_start_position());
    _bind_status_panel(_get_game_state());
    // `twnq` Z. 25 faellt auf Z. 100 durch: der Rundenkopf laeuft EINMAL,
    // bevor die erste Taste gelesen wird. Die beiden Ereigniszeilen
    // dahinter (Z. 101 Erzdaemon, Z. 102 Waechterwurf) laufen im Original
    // damit ebenfalls -- beide koennen am Eingang aber nicht greifen: Z. 101
    // verlangt `Y<9` (der Eingang liegt bei Y=36) und Z. 102 eine
    // Gangkachel, die dort nicht liegt. Der Aufruf wuerfelt hier also
    // nichts und macht die Suite nicht vom RNG-Zeitpunkt abhaengig.
    _run_turn_head();
    _draw();
    _update_status();
}

Vector2i SkullKeepController::_resolve_start_position() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr && game_state->is_in_location() && game_state->current_area_id == _map_data->area_id) {
        if (_map_data->is_inside(game_state->player_local_position)) {
            return game_state->player_local_position;
        }
    }
    return _map_data->get_entry_position();
}

void SkullKeepController::_draw() {
    if (_map_is_off) {
        _tile_layer->clear();
        _actor_layer->clear();
        return;
    }
    _renderer->draw(_tile_layer, _actor_layer, _map_data, _player->map_position, _catalog);
    if (_is_combat_field_open) {
        _draw_combat_field();
    }
    _draw_guardians();
    if (_player_has_fallen) {
        prepare_death_viewport();
    }
    if (_hero_has_vanished) {
        _actor_layer->erase_cell(_player->map_position - _renderer->viewport_origin);
    }
}

// Der Schrittklang am Ort (`twnq Z. 6100`, wortgleich in zwoelf Treibern):
//
//   6100 POKES+4,0:POKES+5,16:POKES+1,12:POKES+4,129:GOTO100
//
// Dasselbe Rauschen wie der Weltkartenschritt zu Fuss (`twna` Z. 584), nur
// ohne `SYS6041` davor. Ausgeloest wird er vom AUSGEFUEHRTEN Schritt, nicht
// von der Zugverarbeitung: ein blockierter Schritt geht im Original direkt
// zur Hauptschleife zurueck und ist stumm.
void SkullKeepController::_play_step_sound() {
    OriginalAudioController::play_shared_event("location_step"_s);
}

const Dictionary& SkullKeepController::MOVEMENT_DIRECTION_NAMES() {
    static const Dictionary value =
        dict({{Vector2i::UP, "NORDEN"_s}, {Vector2i::DOWN, "SÜDEN"_s}, {Vector2i::LEFT, "WESTEN"_s}, {Vector2i::RIGHT, "OSTEN"_s}});
    return value;
}

void SkullKeepController::_handle_movement_input(Ref<InputEvent> event) {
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
        _draw();
        if (_run_turn_head()) {
            _consume_input();
            return;
        }
    } else if (result == CityPlayerController::RESULT_EXIT_REACHED) {
        // Z. 222 `GOTO6100` -- auch der Schritt auf den Ausgang klingt (Nr. 523).
        _play_step_sound();
        _update_game_state_local_position();
        _draw();
        // Z. 222 -> 6100 -> 100: der Schritt auf den Ausgang ist selbst schon
        // ein Zug, erst Z. 105 fragt (Nr. 469). Auf Kachel 10 ueberfaellt niemand.
        _run_turn_head();
        // Z. 105 setzt den Cursor auf eine frische Zeile, bevor die
        // Ausgangsfrage dessen Dreieck loescht und darunter schreibt --
        // sonst wuerde `show_message()` den Richtungsnamen ersetzen.
        if (_ingame_screen != nullptr) {
            _ingame_screen->show_idle_cursor();
        }
        _start_exit_confirmation();
    } else if (result == CityPlayerController::RESULT_BLOCKED) {
        _draw();
        // Z. 214 `SYS5681:PRINT"{96}BLOCKIERT!{13}":SYS5681` -- eine eigene
        // hellrote Zeile und eine Leerzeile dahinter. Der Richtungsname
        // darueber bleibt stehen.
        if (_ingame_screen != nullptr) {
            _ingame_screen->append_message_line(IngameScreen::BLOCKED_MESSAGE_TEXT, IngameScreen::BLOCKED_MESSAGE_COLOR());
            _ingame_screen->push_blank_line();
        }
        // Z. 214 endet auf `GOTO100` wie jede andere Taste (Nr. 469).
        if (_run_turn_head()) {
            _consume_input();
            return;
        }
    }
    _update_status(true);
    _consume_input();
}

// Der Rundenkopf, Z. 100-102. Jede Taste der Bewegungsschleife endet auf
// `GOTO100` und laeuft damit hier durch -- nicht nur ein tatsaechlicher
// Schritt, sondern auch `K`, `R`, `I`, `W` und jede unbekannte Taste
// (Z. 190/191/240 enden alle auf `GOTO100`). Der Port hat bis 2026-08-16
// nur nach einer Bewegung gewuerfelt; wer in einem Gang stehen blieb und
// Tasten drueckte, war dort sicher, im Original nicht.
//
// Q0 (`PEEK(892)`) ist die Kachel UNTER dem Spieler und wird in Z. 100 neu
// gelesen -- bei einer Taste ohne Schritt ist es dieselbe wie im Zug davor.
//
// Rueckgabe: true, wenn der Rundenkopf den Zug an ein Ereignis abgegeben hat.
bool SkullKeepController::_run_turn_head() {
    if (_map_data == nullptr) {
        return false;
    }
    // Z. 100 endet auf `SYS5440` -- der eine Zugzaehler des Spiels. Die
    // Schaedelfeste LIEST ihn beim Tod (Z. 12920) und hat ihn bis
    // 2026-08-17 trotzdem nie erhoeht: Nr. 69 hatte die Schreibstelle nur in
    // `twna`/`twnm`/`twnp` gesucht, weil die Belegliste ueber `PEEK(49208)`
    // erhoben war.
    Ref<GameStateData> counter_owner = _get_game_state();
    if (counter_owner != nullptr) {
        counter_owner->turn_counter_state->advance();
    }
    Int tile = _map_data->get_tile(_player->map_position);
    // Z. 101: das Erzdaemon-Ereignis wird VOR dem Waechterwurf geprueft und
    // trifft ohne Zufall -- die beiden Ausloeser schliessen sich ueber die
    // Kachel ohnehin aus (10 gegen 11).
    if (SkullKeepArchdemonService::should_trigger(tile, _player->map_position)) {
        trigger_archdemon_event();
        return true;
    }
    // Z. 102: ein Wurf je Zug, nur auf Gangkacheln.
    if (SkullKeepCombatService::should_ambush(tile, _rng)) {
        begin_guardian_combat();
        _update_status();
        return true;
    }
    return false;
}

// Z. 129 -> 3500-3552. Keine Auswahl, keine Rueckfrage: entweder die
// Zauberschwinge liegt vor (Waffenslot 18) und wird angelegt, oder der Ort
// sagt, dass sie fehlt. Z. 3544 legt zusaetzlich den Schild ab
// (`SH=0:POKE49167,0`) -- die Zauberschwinge ist eine Zweihandwaffe.
void SkullKeepController::_use_zauberschwinge() {
    TypedArray<String> lines = _zauberschwinge_lines();
    // Z. 3500 `PRINT"WAFFE BENUTZEN{13}":SYS5681` -- der Kopf steht auf der
    // Cursorzeile (Nr. 280).
    if (_weapon_refusal(lines)) {
        _show_lines_at_cursor(lines, IngameScreen::BLOCKED_MESSAGE_COLOR());
        _begin_weapon_flight();
        return;
    }
    _answer_and_end_turn(lines, IngameScreen::YELLOW_MESSAGE_COLOR());
}

// Z. 3550/3552 fallen auf Z. 3560 durch -- erkennbar an der Absage.
bool SkullKeepController::_weapon_refusal(TypedArray<String> lines) {
    return lines.has(WEAPON_EQUIP_NOT_OWNED_LINES()[0]);
}

// Z. 3560 `GOSUB990:PRINT"{9E}DU FLIEHST...{13}":FORI=0TO3E3:NEXT:RUN`.
// `GOSUB990` ist der Wartepunkt; die Meldung und der Neustart folgen erst
// auf einen Tastendruck. Die Warteschleife am Zeilenende bildet der Port
// nicht nach -- wie bei Z. 6000 (`DU VERLÄSST DIE FESTUNG.`).
//
// Abweichung Nr. 332: der Wartepunkt ist die Eckmarke (Z. 990), und Z. 990
// faellt in Z. 999 durch -- nach der Taste schiebt das Fenster zweimal, und
// `DU FLIEHST...` steht gelb (`{9E}`) eine Zeile unter `NOCH NICHT!`. Der
// Port hatte keine Marke und ueberschrieb mit `show_message()` die letzte
// Zeile.
void SkullKeepController::_begin_weapon_flight() {
    _input_mode = InputMode::AWAITING_FLIGHT_KEY;
    if (_ingame_screen != nullptr) {
        _ingame_screen->show_corner_wait_marker();
    }
}

void SkullKeepController::_handle_flight_key_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    _input_mode = InputMode::MOVEMENT;
    if (_ingame_screen != nullptr) {
        _ingame_screen->clear_corner_wait_marker();
        _ingame_screen->push_blank_line();
        _ingame_screen->append_message_line(WEAPON_FLIGHT_MESSAGE, IngameScreen::YELLOW_MESSAGE_COLOR());
    }
    _restart_location();
}

// Der Port-Gegenwert von `RUN`: Z. 1-25 bauen den Ort neu auf, Z. 25 setzt
// `X=17:Y=36`. Die Charakterwerte bleiben, weil sie in den Spielstandzellen
// ab 49152 stehen und `RUN` sie nicht anfasst -- im Port also im GameState.
void SkullKeepController::_restart_location() {
    _guardians.clear();
    _is_combat_field_open = false;
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr && _map_data != nullptr) {
        game_state->player_local_position = _map_data->get_entry_position();
    }
    if (_player != nullptr && _map_data != nullptr) {
        _player->configure(_map_data, _map_data->get_entry_position());
    }
    _round_timer->reset(WAIT_ORIGIN_ACTION);
    _draw();
    _update_status();
}

// Das Unterprogramm selbst (Z. 3500-3552). Wird aus beiden Schleifen
// gerufen -- draussen (Z. 129 `GOTO100`) und im Waechterkampf (Z. 508
// `GOTO1000`); es unterscheidet sich nur darin, WER danach am Zug ist.
TypedArray<String> SkullKeepController::_zauberschwinge_lines() {
    TypedArray<String> lines = array_of<String>({WEAPON_HEADER});
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr) {
        return lines;
    }
    Ref<CharacterData> character = game_state->character;
    if (character->owned_weapon_ids.has(DragonLairCombatService::ZAUBERSCHWINGE_WEAPON_ID)) {
        character->equipped_weapon_id = DragonLairCombatService::ZAUBERSCHWINGE_WEAPON_ID;
        // `-1` ist im Port "kein Schild" (CharacterData), im Original `SH=0`.
        character->equipped_shield_id = -1;
        game_state->character_updated.emit(character);
        for (String line : WEAPON_EQUIP_READY_LINES()) {
            lines.append(line);
        }
    } else {
        for (String line : WEAPON_EQUIP_NOT_OWNED_LINES()) {
            lines.append(line);
        }
    }
    return lines;
}

// Z. 105 -> 3300-3301.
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
void SkullKeepController::_start_exit_confirmation() {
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

void SkullKeepController::_handle_exit_confirmation(Ref<InputEvent> event) {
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
    // Z. 3301: `IFU$="N"THENY=Y-1:GOTO100` -- und `GOTO100` ist der
    // Rundenkopf (Abweichung Nr. 140).
    _player->step_back_from_exit();
    _update_game_state_local_position();
    _input_mode = InputMode::MOVEMENT;
    if (_ingame_screen != nullptr) {
        // Z. 999 rueckt zweimal vor, der Zugkopf noch einmal (Nr. 470).
        _ingame_screen->push_blank_line();
    }
    bool stopped = _run_turn_head();
    _draw();
    _update_status(!stopped);
}

// `ddd.twnq.prg` Z. 6000, hellrot wie in allen anderen Ortstreibern:
//
//     6000 SYS5681:POKE2,0:PRINT"{96}DU VERLÄSST{13}":SYS5681:PRINT"DIE FESTUNG.{13}":FORI=1TO3E3:NEXT
//
// Die Meldung fehlte hier als einzige. `_show_lines()`/`_last_message`
// laufen ueber `IngameScreen.show_message()` und kennen keine Farbe --
// deshalb hier direkt `append_message_line()` mit BLOCKED_MESSAGE_COLOR,
// genau wie FireCastleController und DruidCottageController.
//
// Die Warteschleife am Zeilenende ist LocationFarewellPause (Nr. 403).
void SkullKeepController::_leave_to_overworld() {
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
    LocationFarewellPause::change_scene_after_pause(Ref<SkullKeepController>(this), WORLD_MAP_SCENE_PATH);
}

Vector2i SkullKeepController::_direction_from_input(Ref<InputEvent> event) {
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

void SkullKeepController::_show_lines(Array lines) {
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
//
// Die Zeilen darunter tragen die Farbe des Befehls (Nr. 466). Die naechste
// Cursorzeile setzt erst der Zugkopf, siehe _answer_and_end_turn().
void SkullKeepController::_show_lines_at_cursor(Array lines, Color color) {
    if (_ingame_screen == nullptr || lines.is_empty()) {
        _show_lines(lines);
        return;
    }
    _ingame_screen->append_movement_result(to_string(lines[0]));
    TypedArray<String> rest;
    for (Int i = 1, i_end = lines.size(); i < i_end; ++i) {
        rest.append(to_string(lines[i]));
    }
    if (!rest.is_empty()) {
        _ingame_screen->append_new_lines(rest, color);
    }
    _update_debug_text();
}

// Antwort und `GOTO100`: erst laeuft der Rundenkopf, dann setzt Z. 105 die
// Cursorzeile. Erzdaemon (Z. 300) und Ueberfall (Z. 400) schreiben direkt
// unter die Antwort und bringen ihren eigenen Cursor mit (Nr. 467).
void SkullKeepController::_answer_and_end_turn(Array lines, Color color) {
    _show_lines_at_cursor(lines, color);
    if (!_run_turn_head() && _ingame_screen != nullptr) {
        _ingame_screen->show_idle_cursor();
    }
}

void SkullKeepController::_bind_status_panel(Ref<GameStateData> game_state) {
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
void SkullKeepController::_update_status(bool movement_line_written) {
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

void SkullKeepController::_update_debug_text() {
    if (_ingame_screen == nullptr || !_ingame_screen->is_debug_visible() || _map_data == nullptr) {
        return;
    }
    Ref<GameStateData> game_state = _get_game_state();
    Int tile_id = _map_data->is_inside(_player->map_position) ? _map_data->get_tile(_player->map_position) : -1;
    _ingame_screen->set_debug_text("\n"_s.join(
        PackedStringArray::of(
            {"DEBUG (F3)"_s, BootDebugFormatter::format_block(game_state), "location_id: %s"_s % location_id,
             "Area-ID: %d"_s % _map_data->area_id, "Karte: %dx%d"_s % array({_map_data->width, _map_data->height}),
             "Spieler: %s"_s % _player->map_position, "Eintritt: %s"_s % _map_data->get_entry_position(), "Tile-ID: %d"_s % tile_id,
             "Kollision: %s"_s % _map_data->get_collision(_player->map_position), "Viewport: %s"_s % _renderer->viewport_origin,
             "Ausgang: %s"_s % _map_data->is_exit(_player->map_position), "Eingabemodus: %s"_s % _input_mode,
             "Leerlauf: %.1f/%.1f"_s % array({_round_timer->elapsed_seconds, _round_timer->duration_seconds})})));
}

bool SkullKeepController::_is_debug_toggle_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    return key_event != nullptr && key_event->pressed && !key_event->echo && key_event->physical_keycode == KEY_F3;
}

void SkullKeepController::_toggle_debug_overlay() {
    if (_ingame_screen == nullptr) {
        return;
    }
    _ingame_screen->set_debug_visible(!_ingame_screen->is_debug_visible());
    _update_debug_text();
}

void SkullKeepController::_update_game_state_local_position() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr) {
        game_state->player_local_position = _player->map_position;
    }
}

Ref<GameStateData> SkullKeepController::_get_game_state() {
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

void SkullKeepController::_consume_input() {
    Ref<Viewport> viewport = get_viewport();
    if (viewport != nullptr) {
        viewport->set_input_as_handled();
    }
}

void SkullKeepController::_show_error(String message) {
    _last_error = message;
    push_error(message);
    if (_ingame_screen != nullptr) {
        _ingame_screen->show_message(message);
    }
}

// --- Waechterkampf (Z. 400-664) -----------------------------------------

// Z. 400-424. Oeffentlich, damit Tests den Kampf ohne Zufallswurf starten
// koennen.
Task<void> SkullKeepController::begin_guardian_combat() {
    // Ohne geladene Karte gibt es keinen Kampf.
    // Der Zweig ist nicht theoretisch: headless bekommt die Suite keine
    // Szene, und ohne ihn liefen 200 Startfeldversuche je Aufruf in einen
    // Nullzugriff -- ein Testlauf schrieb dadurch sechs Megabyte
    // Rueckverfolgungsbloecke und dauerte ein Vielfaches.
    if (_map_data == nullptr) {
        co_return;
    }
    _guardians.clear();
    _guardians_are_placed = false;
    _guardians =
        SkullKeepCombatService::spawn_group(_rng, method(this, &SkullKeepController::_is_free_combat_cell, "_is_free_combat_cell"_s));
    if (_guardians.is_empty()) {
        // Kein gueltiges Startfeld gefunden -- lieber kein Kampf als einer
        // ohne Gegner.
        co_return;
    }
    _input_mode = InputMode::GUARDIAN_COMBAT;
    _is_transitioning = true;
    if (!co_await _play_ambush()) {
        co_return;
    }
    _is_transitioning = false;
    if (_ingame_screen != nullptr) {
        _ingame_screen->show_idle_cursor();
    }
    _replay_held_key();
}

// Z. 400-428 Bild fuer Bild (Nr. 516): die Warnung und der Klang noch ueber
// der alten Karte, dann das Kampffeld, dann der Text, zuletzt wachsen die
// Golems. Rueckgabe `false`, wenn die Szene unterwegs verschwunden ist.
//
// Zeilenmodell (Nr. 331): Z. 100 setzt kein `SYS5681` -- "DU WIRST" steht
// direkt unter `▶NORDEN`. Um "--- KONFLIKT ---" je eine Leerzeile
// (`GOSUB999` = `SYS5681:SYS5681`), danach ohne Leerzeile der Cursor.
Task<bool> SkullKeepController::_play_ambush() {
    _append_yellow_lines(SkullKeepCombatService::AMBUSH_LINES());
    // Z. 401/402: zwei Stimmen, gegenlaeufige Rampe.
    OriginalAudioController::play_shared_event("skull_keep_encounter_starts"_s);
    if (!co_await _ambush_wait(AMBUSH_SOUND_SECONDS)) {
        co_return false;
    }
    // Z. 402 `POKE2,11:SYS5782:SYS4537:SYS4361`.
    _is_combat_field_open = true;
    _golem_growth_frame = -1;
    _draw();
    if (_ingame_screen != nullptr) {
        _ingame_screen->push_blank_line();
        _ingame_screen->append_message_line(SkullKeepCombatService::CONFLICT_LINE);
        _ingame_screen->push_blank_line();
    }
    if (!co_await _ambush_wait(CONFLICT_SECONDS)) {
        co_return false;
    }
    _append_yellow_lines(SkullKeepCombatService::announcement_lines(_guardians[0]->kind));
    if (!co_await _ambush_wait(PLACE_ONE_GUARDIAN_SECONDS * _guardians.size())) {
        co_return false;
    }
    // Z. 424 `POKE198,0`: was bis hier getippt wurde, gilt nicht.
    _held_key = nullptr;
    _guardians_are_placed = true;
    // Fuer Phantome bleibt es bei der Gangkachel (`IFMA=.GOTO500`); nur
    // Golems wachsen in 16 Schritten heraus.
    if (SkullKeepCombatService::is_visible(_guardians[0])) {
        _golem_growth_frame = 0;
        _draw();
        co_await _play_golem_growth();
    }
    co_return is_inside_tree();
}

Task<bool> SkullKeepController::_ambush_wait(double seconds) {
    double scaled = seconds * ambush_delay_scale;
    if (scaled <= 0.0) {
        co_return true;
    }
    Ref<SceneTree> tree = is_inside_tree() ? get_tree() : Ref<SceneTree>(nullptr);
    if (tree == nullptr) {
        co_return false;
    }
    co_await tree->create_timer(scaled)->timeout;
    co_return is_inside_tree() && _ingame_screen != nullptr;
}

void SkullKeepController::_append_yellow_lines(Array lines) {
    if (_ingame_screen == nullptr) {
        return;
    }
    for (Variant line : lines) {
        _ingame_screen->append_message_line(to_string(line), IngameScreen::YELLOW_MESSAGE_COLOR());
    }
}

// Z. 500-519: Bewegung verschiebt die Waechter, A greift an, Z wird
// abgewiesen. Eine Flucht gibt es nicht.
//
// **Jeder** Zweig dieser Schleife endet auf `GOTO1000`, dem Waechterzug --
// auch das Warten (Z. 519), der Waffenwechsel (Z. 508) und die unbekannte
// Taste (Z. 518). Nur eine blockierte Bewegung ist die Ausnahme, und auch
// sie nur scheinbar: Z. 536 endet ebenfalls auf `GOTO1000`.
void SkullKeepController::_handle_combat_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event != nullptr && key_event->pressed && !key_event->echo) {
        // Z. 502 hat gelesen und verlaesst die Zaehlschleife; Z. 500 setzt
        // beim naechsten Durchlauf `Z=0`.
        _round_timer->reset(WAIT_ORIGIN_ACTION);
        if (KeyboardLayout::matches(key_event, KEY_A)) {
            _start_attack_direction();
            return;
        }
        // Nr. 264: `Z` ist der Buchstabe auf der Taste, nicht die Position.
        if (KeyboardLayout::matches(key_event, KEY_Z)) {
            // Z. 521-522: im Waechterkampf wirkt kein Zauber -- und Z. 522
            // endet auf `GOTO1000`, der Zug ist also verbraucht.
            TypedArray<String> refused;
            for (String line : SkullKeepCombatService::MAGIC_ABSORBED_LINES()) {
                refused.append(line);
            }
            // Nr. 317: Z. 521 `PRINT"ZAUBERSPRUCH"` an der Cursorzeile.
            _finish_combat_turn(refused, TypedArray<String>(), "ZAUBERSPRUCH"_s);
            return;
        }
        if (KeyboardLayout::matches(key_event, KEY_W)) {
            // Z. 508 `IFU$="W"THENGOSUB3500:GOTO1000` -- dasselbe
            // Unterprogramm wie draussen, danach sind die Waechter dran.
            TypedArray<String> weapon_lines = _zauberschwinge_lines();
            if (_weapon_refusal(weapon_lines)) {
                // Z. 3552 faellt auf Z. 3560 durch und startet den Ort neu
                // (Abweichung Nr. 153) -- der Waechterkampf ist damit
                // abgebrochen, die Waechter sind es auch. `GOSUB3500` kehrt
                // in diesem Fall nie zurueck, `GOTO1000` wird nie erreicht.
                _show_lines(weapon_lines);
                _begin_weapon_flight();
                return;
            }
            // Nr. 317: Z. 3500 `PRINT"WAFFE BENUTZEN"` an der Cursorzeile.
            _finish_combat_turn(weapon_lines.slice(1), TypedArray<String>(), weapon_lines[0]);
            return;
        }
        if (key_event->physical_keycode == KEY_SPACE) {
            // Z. 503 -> 519 "WARTEN...". Fehlte im Port.
            _finish_combat_turn(TypedArray<String>(), TypedArray<String>(), WAIT_MESSAGE);
            return;
        }
    }
    Vector2i direction = _direction_from_input(event);
    if (direction == Vector2i::ZERO) {
        // Z. 518 "WIE BITTE..?" -- ebenfalls ein voller Zug. Fehlte im Port.
        if (key_event != nullptr && key_event->pressed && !key_event->echo) {
            _finish_combat_turn(TypedArray<String>(), TypedArray<String>(), UNKNOWN_KEY_LINES()[0]);
        }
        return;
    }
    step_in_combat(direction);
}

// Z. 530-564: der Spieler bleibt ortsfest, die Waechter wandern entgegen
// der Laufrichtung.
//
// Der Klang dieser Bewegung (`skull_keep_step`, Z. 535) ist NICHT der
// Ortsschritt: die Feste hat zwei Bewegungsschleifen, die aeussere (Z. 210-236
// -> 6100, `location_step`) und diese innere im Kampf. Beide Zeilen tragen
// dieselben Register, stehen aber an verschiedenen Stellen -- und Z. 535 wird
// nur erreicht, wenn der Schritt durchgeht: Z. 530 springt bei Kachel > 11
// nach Z. 536 ("BLOCKIERT!") und ist dort stumm.
void SkullKeepController::step_in_combat(Vector2i direction) {
    if (SkullKeepCombatService::guardian_at(_guardians, direction) != nullptr) {
        // Nr. 382: `PEEK(881)>11` trifft nur Waechter -- sie stehen als
        // Kachel 40 im Bildpuffer, das unsichtbare Phantom ebenso. Waende gibt
        // es auf dem Kampffeld nicht (Nr. 395).
        // Z. 536 endet ebenfalls auf `GOTO1000`: ein blockierter Schritt ist
        // stumm, kostet den Zug aber trotzdem.
        _finish_combat_turn(
            array_of<String>({"BLOCKIERT!"_s}), TypedArray<String>(), to_string(MOVEMENT_DIRECTION_NAMES().get(direction, ""_s)));
        return;
    }
    SkullKeepCombatService::shift_guardians(_guardians, direction);
    // Nr. 317: Z. 530-560 drucken den Richtungsnamen an die Cursorzeile.
    _finish_combat_turn(
        TypedArray<String>(), array_of<String>({"skull_keep_step"_s}), to_string(MOVEMENT_DIRECTION_NAMES().get(direction, ""_s)));
}

// Z. 600-601.
void SkullKeepController::_start_attack_direction() {
    // Nr. 317: Z. 600 `PRINT"ATTACKE"` -- an der Cursorzeile, vor der
    // Waffenpruefung (am G64-Original gemessen: `▶ATTACKE`).
    if (!SkullKeepCombatService::can_attack(_get_character())) {
        // Z. 600 -> 570-571: die Absage endet auf `GOTO1000`, die Waechter
        // sind danach am Zug. Der Port hat sie bis 2026-08-16 folgenlos
        // gemeldet.
        TypedArray<String> refused;
        for (String line : SkullKeepCombatService::WEAPON_TOO_WEAK_LINES()) {
            refused.append(line);
        }
        _finish_combat_turn(refused, TypedArray<String>(), ATTACK_HEADER);
        return;
    }
    _input_mode = InputMode::AWAITING_ATTACK_DIRECTION;
    // Nr. 317: Z. 601 `PRINT"{9E}-RICHTUNG? {05}{C7}{9D}";` -- gelb, mit
    // Leerzeichen und dem Cursor dahinter; die Antwort haengt an dieser Zeile.
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(ATTACK_HEADER);
        _ingame_screen->show_input_prompt(ATTACK_DIRECTION_PROMPT, IngameScreen::PROMPT_COLOR());
    }
    _update_debug_text();
}

// Z. 602-607. Anders als die Richtungsabfrage der Feuerburg (twno Z. 250/252,
// deren Zaehler nie hochlaeuft) zaehlt diese hier mit: Z. 602
// `Z=Z+1:GETU$:IFU$=""ANDZ<599GOTO602`. Laeuft sie ab oder kommt eine andere
// Taste, faellt der Ablauf auf Z. 607 "KEINE" -- und auch das endet auf
// `GOTO1000`, kostet also den Zug.
void SkullKeepController::_handle_attack_direction_input(Ref<InputEvent> event) {
    _round_timer->reset(WAIT_ORIGIN_ACTION);
    Vector2i direction = _direction_from_input(event);
    if (direction == Vector2i::ZERO) {
        Ref<InputEventKey> key_event = cast<InputEventKey>(event);
        if (key_event != nullptr && key_event->pressed && !key_event->echo) {
            _finish_combat_turn(TypedArray<String>(), TypedArray<String>(), ATTACK_NO_DIRECTION_MESSAGE);
        }
        return;
    }
    // Nr. 317: Z. 610-618 haengen die Kurzform an die Abfrage
    // (`-RICHTUNG? NORD`, gemessen).
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_movement_result(to_string(ATTACK_DIRECTION_NAMES().get(direction, ""_s)));
    }
    attack_in_direction(direction);
}

// Z. 602-664. Oeffentlich fuer Tests.
//
// Der Klang eines Angriffs ist zweiteilig: erst der Hieb (Z. 580/582), dann
// das Ergebnis (Parade Z. 626, Treffer Z. 630, Golemzerfall Z. 662). Zwischen
// Rampenende und dem naechsten `SYS6041` liegt im Original keine
// Warteschleife, deshalb laeuft beides als Klangfolge und nicht gleichzeitig
// (siehe OriginalAudioController.play_event_chain()).
void SkullKeepController::attack_in_direction(Vector2i direction) {
    _input_mode = InputMode::GUARDIAN_COMBAT;
    TypedArray<Ref<SkullKeepCombatBeat>> beats = array_of<Ref<SkullKeepCombatBeat>>({SkullKeepCombatBeat::marker(
        _guardians, direction, SkullKeepCombatBeat::TILE_STRIKE, SkullKeepCombatBeat::COLOR_PLAYER_STRIKE,
        SkullKeepCombatService::SOUND_PLAYER_ATTACKS, SkullKeepCombatBeat::PLAYER_STRIKE_SECONDS)});
    Ref<SkullKeepGuardian> guardian = SkullKeepCombatService::guardian_at(_guardians, direction);
    if (guardian == nullptr) {
        // Z. 610: `GOSUB580` steht VOR der Pruefung -- der Hieb klingt auch
        // ins Leere. Z. 612: auf dem Nachbarfeld steht kein Waechter.
        beats.append(
            SkullKeepCombatBeat::pause(_guardians, SkullKeepCombatBeat::MISS_PAUSE_SECONDS)
                ->say(array_of<String>({SkullKeepCombatService::MISSED_DIRECTION_LINE})));
        _finish_combat_turn(TypedArray<String>(), TypedArray<String>(), ""_s, beats);
        return;
    }
    Dictionary result = SkullKeepCombatService::resolve_attack(guardian, _get_character(), _rng, _guardians);
    beats.append_array(result["beats"_s].to<TypedArray<Ref<SkullKeepCombatBeat>>>());
    if (!guardian->is_alive()) {
        Ref<SkullKeepCombatBeat> reward = SkullKeepCombatBeat::pause(_guardians, SkullKeepCombatBeat::MISS_PAUSE_SECONDS);
        reward->say(_grant_experience(guardian));
        reward->vitality = _get_character()->vitality;
        beats.append(reward);
    }
    _finish_combat_turn(TypedArray<String>(), TypedArray<String>(), ""_s, beats);
}

// Z. 1000-1236: der Zug der Waechter, nach JEDER Spieleraktion. Er entscheidet
// auch ueber Sieg (Z. 1010) und Tod (Z. 1234) -- deshalb laeuft jede
// Kampfaktion hier zusammen.
//
// `lines`/`sounds` sind Text und Klaenge der Spieleraktion; die des Gegenzugs
// kommen dahinter. Die Klaenge laufen als Folge: im Original schlaegt jeder
// Waechter seinen eigenen an, einer nach dem anderen.
// Nr. 317: die Farben des Waechterkampfs, am G64-Original gemessen. Ein
// Farbbyte gilt bis zum naechsten -- `SCHWER`/`LEICHT` und `GETROFFEN!`
// erben das `{96}` von `GOLEM HAT DICH` (Z. 1222-1230), der Zustand das
// `{99}` von `GOLEM IST` (Z. 644).
//
//   {96} hellrot  VERFEHLT! (623), DANEBEN! (612), BLOCKIERT! (536),
//                 <NAME> HAT DICH (1222), MIT DIESER WAFFE (570)
//   {9C} lila     PARIERT! (627), DU PARIERST! (1214)
//   {9F} cyan     GLUECKSTREFFER!/GUTER TREFFER! (632/633)
//   {99} hellgruen <NAME> IST (644)
//   {9E} gelb     DER ERZDAEMON (521)
//   {05} weiss    ---- SIEG! ---- (1010)
TypedArray<Color> SkullKeepController::_combat_line_colours(TypedArray<String> lines) {
    TypedArray<Color> colours;
    Color current = IngameScreen::DEFAULT_MESSAGE_COLOR;
    // Z. 3542 `{9E}ZAUBERSCHWINGE` gelb, Z. 3550 `{96}DIE EINZIGE` hellrot.
    Array red_heads = array(
        {SkullKeepCombatService::MISSED_LINE, SkullKeepCombatService::MISSED_DIRECTION_LINE, "BLOCKIERT!"_s,
         SkullKeepCombatService::WEAPON_TOO_WEAK_LINES()[0], WEAPON_EQUIP_NOT_OWNED_LINES()[0]});
    for (String line : lines) {
        if (line == WEAPON_EQUIP_READY_LINES()[0]) {
            current = IngameScreen::YELLOW_MESSAGE_COLOR();
        } else if (red_heads.has(line) || line.ends_with(" HAT DICH"_s)) {
            current = IngameScreen::BLOCKED_MESSAGE_COLOR();
        } else if (one_of(line, {SkullKeepCombatService::PARRIED_LINE, SkullKeepCombatService::PLAYER_PARRIES_LINE})) {
            current = IngameScreen::PARRY_MESSAGE_COLOR();
        } else if (one_of(line, {SkullKeepCombatService::LUCKY_HIT_LINE, SkullKeepCombatService::GOOD_HIT_LINE})) {
            current = IngameScreen::CYAN_MESSAGE_COLOR();
        } else if (line.ends_with(" IST"_s)) {
            current = IngameScreen::LIGHT_GREEN_MESSAGE_COLOR();
        } else if (line == SkullKeepCombatService::MAGIC_ABSORBED_LINES()[0]) {
            current = IngameScreen::YELLOW_MESSAGE_COLOR();
        } else if (line == SkullKeepCombatService::VICTORY_LINE) {
            current = IngameScreen::DEFAULT_MESSAGE_COLOR;
        }
        colours.append(current);
    }
    return colours;
}

// Nr. 508: `beats` sind die Bilder der Spieleraktion. `lines`/`sounds` stehen
// fuer Aktionen ohne eigenes Bild (Schritt, Warten, Absagen).
Task<void> SkullKeepController::_finish_combat_turn(
    TypedArray<String> lines, TypedArray<String> sounds, String head, TypedArray<Ref<SkullKeepCombatBeat>> beats) {
    _input_mode = InputMode::GUARDIAN_COMBAT;
    for (String sound : sounds) {
        Ref<SkullKeepCombatBeat> beat = SkullKeepCombatBeat::pause(_guardians, SkullKeepCombatBeat::MISS_PAUSE_SECONDS);
        beat->sound = sound;
        beats.append(beat);
    }
    if (!lines.is_empty()) {
        beats.append(SkullKeepCombatBeat::pause(_guardians, 0.0)->say(lines));
    }
    Ref<CharacterData> character = _get_character();
    Dictionary turn = SkullKeepCombatService::resolve_guardian_turn(
        _guardians, character, _rng, method(this, &SkullKeepController::_is_free_combat_cell, "_is_free_combat_cell"_s));
    beats.append_array(turn["beats"_s].to<TypedArray<Ref<SkullKeepCombatBeat>>>());
    if (truthy(turn["victory"_s])) {
        // Z. 1010 `GOSUB999:PRINT"{05}---- SIEG! ----":SYS5681:GOTO100`, dann
        // Z. 105 `SYS5681` vor dem Cursor -- eine Leerzeile davor (999), eine
        // danach (Nr. 318, gemessen).
        beats.append(
            SkullKeepCombatBeat::pause(_guardians, 0.0)
                ->say(array_of<String>({BLANK_COMBAT_LINE, SkullKeepCombatService::VICTORY_LINE, BLANK_COMBAT_LINE})));
        _guardians.clear();
        _is_combat_field_open = false;
        _input_mode = InputMode::MOVEMENT;
    }
    // Nr. 317, am G64-Original gemessen: `head` haengt an der stehenden Zeile
    // (Cursor oder Richtungsabfrage), alles Weitere -- Spieleraktion und
    // Waechterzug -- steht auf eigenen Zeilen, ohne Leerzeilen, danach der
    // Cursor. Hier stand `_last_message`/`show_message()`, das die stehende
    // Zeile ersetzte.
    if (_ingame_screen != nullptr && !head.is_empty()) {
        _ingame_screen->append_movement_result(head);
    }
    if (!co_await _play_combat_beats(beats)) {
        co_return;
    }
    _draw();
    // Nr. 468: der Sieg endet auf `GOTO100`, also im Rundenkopf der
    // Erkundung: er zaehlt als Zug, und Z. 102 kann gleich wieder ueberfallen.
    bool ambushed = truthy(turn["victory"_s]) && _run_turn_head();
    if (_ingame_screen != nullptr && !truthy(turn["player_killed"_s]) && !ambushed) {
        _ingame_screen->show_idle_cursor();
    }
    _update_debug_text();
    if (to_int(turn["damage"_s]) > 0 && character != nullptr) {
        Ref<GameStateData> game_state = _get_game_state();
        if (game_state != nullptr) {
            game_state->character_updated.emit(character);
        }
    }
    // Z. 1234: `IFHP=.GOTO13000` mit `K=MA+1` -- die Todesursache haengt am
    // Typ des Waechters, der den letzten Treffer gesetzt hat.
    if (truthy(turn["player_killed"_s])) {
        _kill_by_guardian(to_int(turn["killer_kind"_s]));
        co_return;
    }
    Ref<InputEvent> held = _combat_playback != nullptr ? _combat_playback->take_held_key() : Ref<InputEvent>(nullptr);
    if (held != nullptr) {
        _unhandled_input(held);
    }
}

// Nr. 508: ein Bild nach dem anderen. Bis zum letzten gilt keine Taste.
Task<bool> SkullKeepController::_play_combat_beats(TypedArray<Ref<SkullKeepCombatBeat>> beats) {
    if (_combat_playback == nullptr) {
        _combat_playback = make<SkullKeepCombatPlayback>();
        _combat_playback->name = "CombatPlayback"_s;
        add_child(_combat_playback);
    }
    _combat_playback->delay_scale = combat_delay_scale;
    TypedArray<Color> colours = _combat_line_colours(SkullKeepCombatBeat::all_lines(beats));
    _is_transitioning = true;
    bool completed =
        co_await _combat_playback->play(beats, method(this, &SkullKeepController::_show_combat_beat, "_show_combat_beat"_s).bind(colours));
    _is_transitioning = false;
    _combat_beat = nullptr;
    co_return completed;
}

void SkullKeepController::_show_combat_beat(Ref<SkullKeepCombatBeat> beat, TypedArray<Color> colours) {
    _combat_beat = beat;
    _draw();
    _draw_combat_marker(beat);
    if (!beat->sound.is_empty()) {
        OriginalAudioController::play_shared_event(beat->sound);
    }
    if (beat->vitality >= 0) {
        _show_vitality(beat->vitality);
    }
    for (String line : beat->lines) {
        Color colour = colours.pop_front();
        if (_ingame_screen == nullptr) {
            continue;
        }
        if (line == BLANK_COMBAT_LINE) {
            _ingame_screen->push_blank_line();
            continue;
        }
        _ingame_screen->append_message_line(line, colour);
        // Z. 536 `PRINT"BLOCKIERT!":SYS5681` -- eine Leerzeile dahinter.
        if (line == "BLOCKIERT!"_s) {
            _ingame_screen->push_blank_line();
        }
    }
}

void SkullKeepController::_draw_combat_marker(Ref<SkullKeepCombatBeat> beat) {
    if (beat->tile == SkullKeepCombatBeat::TILE_NONE || _actor_layer == nullptr) {
        return;
    }
    Ref<TileData> tile_data = _tile_data(beat->tile);
    if (tile_data != nullptr && beat->color_index != SkullKeepCombatBeat::COLOR_KEEP) {
        tile_data->modulate = C64Palette::color(beat->color_index);
    }
    _actor_layer->set_cell(
        _player->map_position + beat->offset - _renderer->viewport_origin, CityMapRenderer::SOURCE_ID,
        _catalog->get_atlas_coords(_map_data->city_id, beat->tile));
}

// Z. 1232 `GOSUB10000` nach jedem einzelnen Treffer. Der Zug ist schon
// gerechnet, angezeigt wird der Stand nach DIESEM Treffer.
void SkullKeepController::_show_vitality(Int vitality) {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr) {
        return;
    }
    Ref<CharacterData> character = game_state->character;
    Int final_vitality = character->vitality;
    character->vitality = vitality;
    game_state->character_updated.emit(character);
    character->vitality = final_vitality;
}

// Z. 1111-1114 und 1320-1350 pruefen alle dieselbe Bedingung: `PEEK(...)=11`.
// Auf dem Bildschirm traegt der Spieler Kachel 27 und jeder Waechter Kachel
// 40 -- besetzte Felder sind damit von selbst ausgeschlossen. Alle uebrigen
// Felder des Fensters sind Gang (Nr. 395).
bool SkullKeepController::_is_free_combat_cell(Vector2i offset) {
    if (offset == Vector2i::ZERO) {
        return false;
    }
    Vector2i cell = CityMapRenderer::VIEWPORT_SIZE / 2 + offset;
    if (!Rect2i(Vector2i::ZERO, CityMapRenderer::VIEWPORT_SIZE).has_point(cell)) {
        return false;
    }
    return SkullKeepCombatService::guardian_at(_guardians, offset) == nullptr;
}

// Z. 13000-13026 mit `K=MA+1`: "EIN PHANTOM HAT / DICH GETÖTET." bzw.
// "EIN GOLEM ...".
void SkullKeepController::_kill_by_guardian(Int kind) {
    Ref<CharacterData> character = _get_character();
    if (character == nullptr) {
        return;
    }
    character->vitality = 0;
    prepare_death_viewport();
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr) {
        return;
    }
    game_state->character_updated.emit(character);
    game_state->request_death(
        DeathCauseData::Cause::MONSTER, SkullKeepCombatService::death_source_name(kind), "skull_keep"_s,
        game_state->turn_counter_state->turns);
}

// Nr. 504: Z. 13000 `POKE892,26:SYS4361` -- die Figur liegt auf ihrem Feld,
// der Ausschnitt bleibt hinter der Todesmeldung stehen. Kachel 26 ist hier
// dunkelgrau (Z. 4 `POKE51226,11`); nur der Waechterkampf faerbt sie vorher
// auf 15 um (Z. 1231).
Dictionary SkullKeepController::prepare_death_viewport() {
    if (_actor_layer == nullptr || _map_data == nullptr) {
        return Dictionary();
    }
    Ref<TileData> tile_data = _tile_data(FALLEN_PLAYER_TILE);
    if (tile_data != nullptr && _is_combat_field_open) {
        tile_data->modulate = C64Palette::color(DeathViewportSnapshot::CORPSE_COLOR_INDEX);
    }
    _actor_layer->set_cell(
        _player->map_position - _renderer->viewport_origin, CityMapRenderer::SOURCE_ID,
        _catalog->get_atlas_coords(_map_data->city_id, FALLEN_PLAYER_TILE));
    return Dictionary();
}

// Z. 13100-13110.
TypedArray<String> SkullKeepController::_grant_experience(Ref<SkullKeepGuardian> guardian) {
    Int points = SkullKeepCombatService::experience_for(guardian->kind);
    Ref<CharacterData> character = _get_character();
    if (character != nullptr) {
        // Z. 13130 deckelt bei 999999 (Nr. 481).
        ProgressionService::grant_experience(character, points);
    }
    // Nr. 318, gemessen: Z. 13100 `SYS5681:SYS5681:PRINT"DU ERHÄLST"` -- eine
    // Leerzeile davor; Z. 13130 `SYS5681` plus das `SYS5681` der naechsten
    // Ausgabe (Waechterzug, Cursor oder Sieg) -- eine dahinter.
    TypedArray<String> lines =
        array_of<String>({BLANK_COMBAT_LINE, SkullKeepCombatService::EXPERIENCE_LINE, "%d PUNKTE."_s % points, BLANK_COMBAT_LINE});
    return lines;
}

Ref<CharacterData> SkullKeepController::_get_character() {
    Ref<GameStateData> game_state = _get_game_state();
    return game_state != nullptr ? game_state->character : Ref<CharacterData>(nullptr);
}

// Nur fuer Tests: der Charakter, auf den der Ort gerade wirkt.
Ref<CharacterData> SkullKeepController::get_character() {
    return _get_character();
}

// Z. 402 `POKE2,11:SYS5782`: Boden im ganzen Fenster, auch auf Feldern, die
// die Sichtlinie auf der Karte verdeckt.
void SkullKeepController::_draw_combat_field() {
    if (_tile_layer == nullptr || _map_data == nullptr) {
        return;
    }
    Vector2i floor_tile = _catalog->get_atlas_coords(_map_data->city_id, SkullKeepCombatService::CORRIDOR_TILE);
    for (Int y = 0, y_end = CityMapRenderer::VIEWPORT_SIZE.y; y < y_end; ++y) {
        for (Int x = 0, x_end = CityMapRenderer::VIEWPORT_SIZE.x; x < x_end; ++x) {
            _tile_layer->set_cell(Vector2i(x, y), CityMapRenderer::SOURCE_ID, floor_tile);
        }
    }
}

// Z. 424 + 426-428: nur Golems sind sichtbar, Phantome behalten die
// Bodendarstellung und bleiben damit unsichtbar.
void SkullKeepController::_draw_guardians() {
    if (_actor_layer == nullptr || _map_data == nullptr || !_guardians_are_placed) {
        return;
    }
    bool has_growth =
        _golem_growth_frame_count > 0 && _actor_layer->tile_set != nullptr && _actor_layer->tile_set->has_source(GOLEM_GROWTH_SOURCE_ID);
    // `-1` heisst "fertiger Golem", also das letzte Bild der Folge.
    Int frame = _golem_growth_frame >= 0 ? _golem_growth_frame : _golem_growth_frame_count - 1;
    TypedArray<Vector2i> offsets =
        _combat_beat != nullptr ? _combat_beat->visible_offsets : SkullKeepCombatBeat::pause(_guardians, 0.0)->visible_offsets;
    for (Vector2i offset : offsets) {
        Vector2i position = _player->map_position + offset;
        Vector2i cell = position - _renderer->viewport_origin;
        if (cell.x < 0 || cell.y < 0 || cell.x >= CityMapRenderer::VIEWPORT_SIZE.x || cell.y >= CityMapRenderer::VIEWPORT_SIZE.y) {
            continue;
        }
        if (has_growth) {
            _actor_layer->set_cell(cell, GOLEM_GROWTH_SOURCE_ID, Vector2i(frame, 0));
            continue;
        }
        // Notnagel ohne Wachstumsfolge: der Atlaseintrag der Kachel 40, der
        // das uninitialisierte Zeichenrauschen traegt. Besser als nichts,
        // aber nicht originaltreu -- siehe GOLEM_GROWTH_CATALOG_PATH.
        _actor_layer->set_cell(
            cell, CityMapRenderer::SOURCE_ID, _catalog->get_atlas_coords(_map_data->city_id, SkullKeepGuardian::MAP_TILE));
    }
}

// Die 17 Bilder der Wachstumsfolge als eigene Atlasquelle. Ohne sie faellt
// `_draw_guardians()` auf den (falschen) Kachelatlaseintrag zurueck.
void SkullKeepController::_add_golem_growth_source(Ref<TileSet> tile_set) {
    _golem_growth_frame_count = 0;
    if (tile_set == nullptr || !FileAccess::file_exists(GOLEM_GROWTH_CATALOG_PATH)) {
        return;
    }
    Ref<FileAccess> file = FileAccess::open(GOLEM_GROWTH_CATALOG_PATH, FileAccess::READ);
    if (file == nullptr) {
        return;
    }
    String text = file->get_as_text();
    file->close();
    Ref<JSON> json = make<JSON>();
    if (json->parse(text) != OK) {
        return;
    }
    Variant root = json->get_data();
    if (!is<Dictionary>(root)) {
        return;
    }
    Dictionary catalog = root.to<Dictionary>();
    String atlas_path = to_string(catalog.get("atlas_path"_s, ""_s));
    if (atlas_path.is_empty() || !ResourceLoader::exists(atlas_path)) {
        return;
    }
    Ref<Texture2D> texture = cast<Texture2D>(load(atlas_path));
    if (texture == nullptr) {
        return;
    }
    Int frame_count = to_int(catalog.get("frame_count"_s, 0));
    if (frame_count <= 0) {
        return;
    }
    Int tile_size = to_int(catalog.get("tile_size"_s, 16));
    Ref<TileSetAtlasSource> source = make<TileSetAtlasSource>();
    source->texture = texture;
    source->texture_region_size = Vector2i(tile_size, tile_size);
    for (Int frame = 0, frame_end = frame_count; frame < frame_end; ++frame) {
        source->create_tile(Vector2i(frame, 0));
    }
    tile_set->add_source(source, GOLEM_GROWTH_SOURCE_ID);
    _golem_growth_frame_count = frame_count;
}

// Z. 426/428: die 16 Kopierschritte, jeder mit `FORK=0TO5:NEXTK,J,I`
// dahinter. Bild 0 steht schon (Z. 424 `SYS4361`), gezeigt werden also die
// Bilder 1 bis 16 -- und die Pause steht HINTER dem Schritt, nicht davor.
Task<void> SkullKeepController::_play_golem_growth() {
    _golem_growth_run += 1;
    Int run = _golem_growth_run;
    if (_golem_growth_frame_count <= 0) {
        _golem_growth_frame = -1;
        co_return;
    }
    for (Int frame = 1, frame_end = _golem_growth_frame_count; frame < frame_end; ++frame) {
        _golem_growth_frame = frame;
        _draw_guardians();
        if (golem_growth_step_seconds <= 0.0) {
            continue;
        }
        Ref<SceneTree> tree = is_inside_tree() ? get_tree() : Ref<SceneTree>(nullptr);
        if (tree == nullptr) {
            break;
        }
        co_await tree->create_timer(golem_growth_step_seconds)->timeout;
        if (!is_instance_valid(Ref<SkullKeepController>(this)) || run != _golem_growth_run) {
            co_return;
        }
    }
    _golem_growth_frame = -1;
    _draw_guardians();
}

// --- Kristall-Raetsel (Z. 2000-2454) ------------------------------------

// Z. 133 -> 2000. Oeffentlich, damit Tests es ohne Tastendruck starten
// koennen.
void SkullKeepController::begin_crystal_conversation() {
    Ref<GameStateData> game_state = _get_game_state();
    bool has_shard = false;
    if (game_state != nullptr && game_state->quest_item_state != nullptr) {
        has_shard = game_state->quest_item_state->has_quest_item(SkullKeepCrystalConversation::SHARD_ITEM_ID);
    }
    _crystal = make<SkullKeepCrystalConversation>(_player->map_position, has_shard);
    _input_mode = InputMode::CRYSTAL_CONVERSATION;
    _render_crystal_steps(_crystal->start());
}

// Z. 132 -> 3000-3030. Kein Zauberauswahlmenue: der Ort bietet
// ausschliesslich den BANNBRECHER an und fragt nur nach einer Bestaetigung.
void SkullKeepController::begin_bannbrecher_conversation() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr) {
        return;
    }
    _non_combat_spell_conversation = make<NonCombatSpellConversation>();
    _input_mode = InputMode::BANNBRECHER;
    _non_combat_spell_conversation->start_bannbrecher_special(
        game_state->character, BannbrecherEffectService::LOCATION_SKULL_KEEP, _map_data, game_state->map_mutation_service,
        _player->map_position);
    // Z. 3000-3004: Kopf auf der Cursorzeile, zwei Leerzeilen, Rumpf cyan,
    // Frage gelb, Inline-Cursor (Abweichung Nr. 284). Die Routine steht in
    // NonCombatSpellConversation, damit sie nicht wieder je Ort abdriftet.
    NonCombatSpellConversation::render_bannbrecher_prompt(_ingame_screen);
    _update_debug_text();
}

Ref<NonCombatSpellConversation> SkullKeepController::get_bannbrecher_conversation() {
    return _non_combat_spell_conversation;
}

Task<void> SkullKeepController::_handle_bannbrecher_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        co_return;
    }
    if (_non_combat_spell_conversation == nullptr) {
        _input_mode = InputMode::MOVEMENT;
        co_return;
    }
    _non_combat_spell_conversation->handle_keycode(KeyboardLayout::command_keycode(key_event));
    if (!_non_combat_spell_conversation->is_active) {
        _non_combat_spell_conversation->render_bannbrecher_answer(_ingame_screen);
        _input_mode = InputMode::MOVEMENT;
        if (!co_await _hold_for_concentration(_non_combat_spell_conversation->state->last_messages)) {
            co_return;
        }
        Ref<GameStateData> game_state = _get_game_state();
        if (game_state != nullptr && game_state->character != nullptr) {
            game_state->character_updated.emit(game_state->character);
        }
        Ref<SpellCastResult> result = _non_combat_spell_conversation->state->last_result;
        if (result != nullptr && result->success) {
            // Bis der Fels weg ist, gilt keine Taste; die letzte gilt danach.
            _is_transitioning = true;
            if (!co_await _play_bannbrecher_wall_fade(result->sound_event_id)) {
                co_return;
            }
            _is_transitioning = false;
            _draw();
        }
        // Alle sechs Ausgaenge des Blocks enden auf `GOTO100`: die Absage
        // (Z. 3004), der ungelernte Spruch (3006), zu wenig Astralenergie
        // (3008), zu wenig Zutaten (3010), der misslungene Wurf (3018) und
        // der Erfolg (3030). Der Rundenkopf laeuft also in jedem Fall.
        if (!_run_turn_head() && _ingame_screen != nullptr) {
            _ingame_screen->show_idle_cursor();
        }
        _update_debug_text();
        _replay_held_key();
    }
}

// Nr. 558: haelt nach `DU KONZENTRIERST DICH...` inne. `false`: der Ort wurde
// waehrenddessen verlassen.
Task<bool> SkullKeepController::_hold_for_concentration(TypedArray<String> messages) {
    double seconds = ConcentrationPause::seconds_in(messages, _ingame_screen);
    if (seconds <= 0.0) {
        co_return true;
    }
    _is_transitioning = true;
    if (!co_await ConcentrationPause::wait(Ref<SkullKeepController>(this), seconds)) {
        co_return false;
    }
    _is_transitioning = false;
    co_return true;
}

// Die Farbtabellenzelle des Felses. Godots `TileData.modulate` gilt fuer
// ALLE Zellen einer Kachel -- genau wie `$C800 + tile_id` im Original, das
// ebenfalls nicht eine Zelle faerbt, sondern die Kachelart. Der Fels ist
// weiss gezeichnet, deshalb trifft eine Multiplikation die Zielfarbe exakt
// (weiss * X = X, schwarz bleibt schwarz -- der C64 faerbt ebenfalls nur
// den Vordergrund). Seit Abweichung Nr. 256 gilt das fuer alle elf
// Kacheln, die `twnq` zur Laufzeit umfaerbt, und nicht nur fuer diese.
Ref<TileData> SkullKeepController::_rock_tile_data() {
    if (_tile_layer == nullptr || _tile_layer->tile_set == nullptr) {
        return nullptr;
    }
    Ref<TileSetAtlasSource> source = cast<TileSetAtlasSource>(_tile_layer->tile_set->get_source(0));
    if (source == nullptr) {
        return nullptr;
    }
    return _tile_data(ROCK_TILE_ID);
}

// Dieselbe Nachschlagerei fuer eine beliebige Kachelart -- die Explosion des
// Abspanns faerbt die Arten 4 und 8 (Nr. 240.7).
Ref<TileData> SkullKeepController::_tile_data(Int tile_id) {
    if (_tile_layer == nullptr || _tile_layer->tile_set == nullptr) {
        return nullptr;
    }
    Ref<TileSetAtlasSource> source = cast<TileSetAtlasSource>(_tile_layer->tile_set->get_source(0));
    if (source == nullptr) {
        return nullptr;
    }
    Vector2i coords = Vector2i(tile_id, 0);
    if (!source->has_tile(coords)) {
        return nullptr;
    }
    return source->get_tile_data(coords, 0);
}

// `twnq` Z. 3020-3030 (Nr. 511): Blitz, dann blendet der Fels in vier Stufen
// aus und steht danach wieder weiss. Gezeichnet wird der freie Boden erst
// vom Rundenkopf dahinter.
Task<bool> SkullKeepController::_play_bannbrecher_wall_fade(String sound_event_id) {
    if (!co_await BannbrecherAnimation::play(
            Ref<SkullKeepController>(this), _ingame_screen, method(this, &SkullKeepController::_rock_tile_data, "_rock_tile_data"_s),
            sound_event_id, BANNBRECHER_LEAD_SECONDS, bannbrecher_fade_step_seconds)) {
        co_return false;
    }
    // Z. 3030 stellt ohne Pause zurueck.
    Ref<TileData> tile_data = _rock_tile_data();
    if (tile_data != nullptr) {
        tile_data->modulate = C64Palette::color(ROCK_COLOR_INDEX);
    }
    co_return true;
}

void SkullKeepController::_handle_crystal_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    if (_crystal == nullptr) {
        _input_mode = InputMode::MOVEMENT;
        return;
    }
    if (_step_renderer->pause == LocationDialogueRenderer::Pause::PAGE_KEY) {
        // Hier KEINE Leerzeile (Abweichung Nr. 270). Die Schaedelfeste wartet
        // nicht mit `GOSUB960`, sondern mit `GOSUB990` -- `twnq` kennt keine
        // Zeile 960:
        //   990 POKE56295,1:POKE2023,71:POKE198,0:WAIT198,1:POKE2023,32:POKE198,0
        // Das ist die Eckmarke aus Zelle 2023. Z. 990 faellt aber in Z. 999
        // (`SYS5681:SYS5681`) durch, und diese zwei Vorschuebe stehen in der
        // Schrittliste (`_wait_point_steps()`, Abweichung Nr. 332) -- nicht
        // hier im Tastendruck.
        TypedArray<Ref<LocationDialogueStep>> empty;
        _render_crystal_steps(empty);
        return;
    }
    if (_crystal->mode == SkullKeepCrystalConversation::Mode::AWAITING_SHOUT) {
        if (key_event->physical_keycode == KEY_BACKSPACE) {
            _crystal->handle_shout_backspace();
            _redraw_shout_input();
            return;
        }
        if (key_event->physical_keycode == KEY_ENTER || key_event->physical_keycode == KEY_KP_ENTER) {
            _render_crystal_steps(_crystal->handle_shout_enter());
            return;
        }
        String shout_letter = _letter_from_key_event(key_event);
        if (!shout_letter.is_empty()) {
            _crystal->handle_shout_letter(shout_letter);
            _redraw_shout_input();
        }
        return;
    }
    String letter = _letter_from_key_event(key_event);
    if (letter.is_empty()) {
        return;
    }
    // Z. 2030 `PRINTU$;` schreibt den Buchstaben mit, Z. 2010 setzt den
    // Cursor dahinter neu. `handle_letter()` leert den Puffer beim
    // vierten Buchstaben, deshalb wird das Echo VORHER gebildet
    // (Abweichung Nr. 183).
    String echo = _crystal->input_buffer + letter;
    TypedArray<Ref<LocationDialogueStep>> steps = _crystal->handle_letter(letter);
    _redraw_item_input(echo);
    if (steps.is_empty()) {
        return;
    }
    _render_crystal_steps(steps);
}

// Z. 2010/2030: die vier Buchstaben stehen in einer eigenen Zeile ab
// Spalte 0, ohne Cursordreieck -- Z. 2010 druckt nur `{C7}{9D}`.
void SkullKeepController::_redraw_item_input(String text) {
    if (_ingame_screen == nullptr) {
        return;
    }
    _ingame_screen->set_input_line(text);
}

// Z. 2250 `A$=A$+U$:PRINTU$;` bzw. Z. 2260 `PRINT" {9D}{9D}";` -- die
// getippten Zeichen erscheinen sofort, die Ruecktaste nimmt eines zurueck.
//
// **Abweichung Nr. 291:** hier stand `set_input_line(MOVEMENT_CURSOR + …)`
// -- EIN Dreieck, und die ganze Zeile weiss. Das Original setzt in Z. 2200
// **drei** Marken (`{9E}@@@`) und schaltet erst danach mit `{05}` auf
// Weiss; die Marken bleiben beim Tippen stehen, weil Z. 2250 nur anhaengt.
// `update_input_prompt()` trifft genau diese Aufteilung und faengt -- anders
// als `set_input_line()` -- keine neue Zeile an.
void SkullKeepController::_redraw_shout_input() {
    if (_ingame_screen == nullptr || _crystal == nullptr) {
        return;
    }
    _ingame_screen->update_input_prompt(
        LocationDialogueRenderer::TEXT_INPUT_MARK(), _crystal->shout_buffer,
        C64Palette::petscii(LocationDialogueRenderer::TEXT_INPUT_MARK_COLOR_CODE));
}

// Wie `_render_credits_steps()`: die Schleife faehrt eine uebernommene
// Sequenz (`Pause.EXTERNAL`) zu Ende und macht danach mit dem Text weiter.
// Bis zum 2026-09-04 stand hier ein `match` ohne Schleife -- ein
// uebernehmender Effektschritt haette das Gespraech stehenlassen.
Task<void> SkullKeepController::_render_crystal_steps(TypedArray<Ref<LocationDialogueStep>> steps) {
    _pending_steps.append_array(steps);
    while (true) {
        Int pause = _step_renderer->render(_ingame_screen, _pending_steps);
        if (pause == LocationDialogueRenderer::Pause::EXTERNAL) {
            if (_doom_pending) {
                _doom_pending = false;
                co_await _run_doom_sequence();
                if (!is_inside_tree() || _ingame_screen == nullptr) {
                    co_return;
                }
            }
            continue;
        }
        if (pause == LocationDialogueRenderer::Pause::ENDED) {
            _finish_crystal_conversation();
            co_return;
        }
        _input_mode = InputMode::CRYSTAL_CONVERSATION;
        co_return;
    }
}

// `twnq` Z. 2400-2428 -- die Untergangssequenz nach `TROFNIH`.
//
// Sie ist wie der Sturz ins Nichts KEINE Schrittfolge: sie mischt
// Hintergrundfarben, zwei Kachelwechsel, zwei Sprites und zwanzig
// Blinkschritte, und keiner davon ist Text. Der Effektschritt
// `EFFECT_CURSE_KILLS` uebergibt hier, der Text ab Z. 2428 laeuft danach
// weiter.
Task<void> SkullKeepController::_run_doom_sequence() {
    // Z. 2401-2404: drei Stimmen gleichzeitig, unmittelbar hinter `HP=0`.
    OriginalAudioController::enqueue_shared_event("skull_keep_crystal_curse_kills"_s);
    _set_doom_background(DOOM_BACKGROUND_WHITE);
    if (!co_await _doom_wait(DOOM_WAIT_LONG_SECONDS)) {
        co_return;
    }
    // Z. 2404 `POKE892,26` legt die Figur auf ihr Feld, gezeichnet wird
    // erst mit dem `SYS4361` in Z. 2408. Dazwischen wechselt die Farbe.
    _player_has_fallen = true;
    _set_doom_background(DOOM_BACKGROUND_YELLOW);
    _draw();
    if (!co_await _doom_wait(DOOM_WAIT_SHORT_SECONDS)) {
        co_return;
    }
    // Z. 2410/2411: hellrot, der Kristall wird Lava, und BEIDE Sprites
    // stehen an -- eine halbe Sekunde lang uebereinander.
    _set_doom_background(DOOM_BACKGROUND_LIGHT_RED);
    for (Vector2i offset : DOOM_LAVA_OFFSETS()) {
        _set_doom_tile(offset, DOOM_LAVA_TILE);
    }
    _draw();
    // Z. 2410 `POKEV+21,3` -- BEIDE Sprites, und sie stehen uebereinander.
    _show_doom_figures(3);
    if (!co_await _doom_wait(DOOM_WAIT_SHORT_SECONDS)) {
        co_return;
    }
    // Z. 2420-2426. `K=2` steht am Ende von Z. 2411, der Rumpf rechnet als
    // Erstes `K=3-K` -- sichtbar ist also zuerst Sprite 0 (Block 15), dann
    // abwechselnd. Fuenf Schritte je Farbe sind eine ungerade Zahl, die
    // Farbwechsel kippen die Reihenfolge deshalb nicht.
    Int enable_mask = 2;
    for (Int color_index : DOOM_BLINK_COLOR_INDICES()) {
        _set_doom_background(color_index);
        for (Int _index = 0; _index < DOOM_BLINK_STEPS_PER_COLOR; ++_index) {
            // `K=3-K` und `POKEV+21,K`: 2 -> 1 -> 2 -> 1 …
            enable_mask = 3 - enable_mask;
            _show_doom_figures(enable_mask);
            if (!co_await _doom_wait(DOOM_BLINK_STEP_SECONDS)) {
                co_return;
            }
        }
    }
    // Z. 2428 `POKEV+21,0`.
    _show_doom_figures(0);
}

Task<bool> SkullKeepController::_doom_wait(double seconds) {
    double scaled = seconds * doom_delay_scale;
    if (scaled <= 0.0) {
        co_return is_inside_tree() && _ingame_screen != nullptr;
    }
    Ref<SceneTree> tree = is_inside_tree() ? get_tree() : Ref<SceneTree>(nullptr);
    if (tree == nullptr) {
        co_return false;
    }
    co_await tree->create_timer(scaled)->timeout;
    co_return is_inside_tree() && _ingame_screen != nullptr;
}

void SkullKeepController::_set_doom_background(Int color_index) {
    if (_ingame_screen != nullptr) {
        _ingame_screen->set_background_color(C64Palette::color(color_index));
    }
}

// Die POKEs zielen in den Kachelpuffer, nicht ins Farb-RAM -- derselbe
// Puffer, den die Druckwelle des Abspanns beschreibt (Nr. 246). Im Port ist
// das ein gewoehnlicher Kachelwechsel. Dass er die geladene Karte aendert
// und nicht nur ihre Anzeige, faellt nicht auf: Z. 2454 endet auf Spieltod.
void SkullKeepController::_set_doom_tile(Vector2i offset, Int tile_id) {
    if (_map_data == nullptr) {
        return;
    }
    Vector2i position = _player->map_position + offset;
    if (!_map_data->is_inside(position)) {
        return;
    }
    _map_data->set_tile(position, tile_id);
}

// **Zwei Knoten, nicht einer mit gewechselter Textur.** Der Abspann kommt
// mit einem aus, weil er den ZEIGER eines Sprites umschaltet (Z. 5132
// `POKE2040,K`); hier stehen zwei Sprites uebereinander, und Z. 2410 zeigt
// sie mit `POKEV+21,3` eine halbe Sekunde lang GEMEINSAM. `mask` ist genau
// das Registerbyte: Bit 0 = Sprite 0 (Block 15), Bit 1 = Sprite 1
// (Block 63).
//
// Beide sind 32x32 gross, weil Z. 2406 sie doppelt hoch UND doppelt breit
// stellt (`POKEV+23,3:POKEV+29,3`), und beide sind gelb (`POKEV+39,7` /
// `POKEV+40,7` aus Z. 11) -- deshalb ist ihre Ueberlagerung schlicht die
// Vereinigung der zwei Bitmaps.
void SkullKeepController::_show_doom_figures(Int mask) {
    if (_ingame_screen == nullptr) {
        return;
    }
    for (Int index = 0, index_end = DOOM_FIGURE_PATHS().size(); index < index_end; ++index) {
        Ref<Sprite2D> sprite = _doom_figure_node(index);
        if (sprite == nullptr) {
            continue;
        }
        sprite->visible = (mask & (Int(1) << index)) != 0;
    }
}

Ref<Sprite2D> SkullKeepController::_doom_figure_node(Int index) {
    while (_doom_figures.size() <= index) {
        _doom_figures.append(nullptr);
    }
    Ref<Sprite2D> sprite = _doom_figures[index];
    if (sprite != nullptr && is_instance_valid(sprite)) {
        return sprite;
    }
    String path = DOOM_FIGURE_PATHS()[index];
    if (!ResourceLoader::exists(path)) {
        return nullptr;
    }
    Ref<Texture2D> texture = cast<Texture2D>(load(path));
    if (texture == nullptr) {
        return nullptr;
    }
    Ref<Node> container = _ingame_screen->get_game_viewport_container();
    if (container == nullptr) {
        return nullptr;
    }
    sprite = make<Sprite2D>();
    sprite->name = "DoomFigure%d"_s % index;
    sprite->centered = false;
    sprite->z_index = CREDITS_PICTURE_Z_INDEX;
    sprite->texture = texture;
    sprite->position = DOOM_FIGURE_POSITION;
    sprite->visible = false;
    container->add_child(sprite);
    _doom_figures.set(index, sprite);
    return sprite;
}

// Nur fuer Tests: die zwei Figuren der Untergangssequenz.
TypedArray<Ref<Sprite2D>> SkullKeepController::get_doom_figures() {
    return _doom_figures;
}

// Z. 2321 -> 5000 bzw. Z. 2454 -> 13000.
//
// Alle vier Abbruchausgaenge des BENUTZE-Prompts enden dagegen auf
// `GOTO100` und ziehen damit einen Zug: Z. 2060 ("DAS HAT HIER KEINEN
// SINN!"), Z. 2102 ("DU HAST DEN SPLITTER NICHT!"), Z. 2114 ("DU BIST ZU
// WEIT ...") und Z. 2124 ("DU STEHST NICHT NEBEN DER SCHARTE ..."). Sieg
// und Untergang erreichen Z. 100 nie.
void SkullKeepController::_finish_crystal_conversation() {
    Int result = _crystal != nullptr ? _crystal->outcome : SkullKeepCrystalConversation::Outcome::NONE;
    _crystal = nullptr;
    _input_mode = InputMode::MOVEMENT;
    switch (result) {
        case SkullKeepCrystalConversation::Outcome::VICTORY: {
            _start_credits();
            return;
        }
        case SkullKeepCrystalConversation::Outcome::DOOM: {
            _apply_doom();
            return;
        }
    }
    // `GOTO100`: Z. 102 kann ueberfallen (dann setzt der Kampf seinen
    // Cursor selbst), sonst setzt Z. 105 die Cursorzeile -- mit EINEM
    // Vorschub direkt unter die Antwort (Abweichung Nr. 333). Bis dahin
    // stand hier keine, und eine Leerzeile aus `_end_steps()` vertrat sie.
    if (!_run_turn_head()) {
        _update_status(true);
    }
}

// Z. 2321 springt nach 5000 -- den Abspann. Er laeuft im Ortsbildschirm
// weiter, nicht in einer eigenen Szene: von seinen sichtbaren Schritten sind
// 97 Textfensterzeilen und nur vier Bilder (Analyse Abschnitt 10).
void SkullKeepController::_start_credits() {
    _credits = make<SkullKeepCredits>();
    if (!_credits->is_loaded()) {
        // Ohne Daten bleibt wenigstens der Sieg sichtbar.
        _credits = nullptr;
        _last_message = "GESCHAFFT!"_s;
        _update_status();
        return;
    }
    _input_mode = InputMode::CREDITS;
    _step_renderer->picture_handler = method(this, &SkullKeepController::_show_credits_picture, "_show_credits_picture"_s);
    _step_renderer->screen_color_handler = method(this, &SkullKeepController::_apply_credits_screen_color, "_apply_credits_screen_color"_s);
    _render_credits_steps(_credits->build_steps());
}

// **Der Abspann wartet jetzt auch auf ZEIT, nicht nur auf Tasten**
// (Abweichung Nr. 240.7).
//
// Bis 2026-09-03 verwarf diese Funktion den Rueckgabewert von `render()`;
// ein `Pause.DELAY` blieb damit liegen, und die Farbanimation der Explosion
// waere ohne Wirkung durchgelaufen. Der Mechanismus musste NICHT gebaut
// werden -- `LocationDialogueRenderer` kennt `Pause.DELAY` seit den
// Alraunen-Pausen, und `CityController._render_steps()` macht dasselbe vor.
// Die Uebergabe der 76. Sitzung hielt dafuer einen Umbau des Renderers auf
// Coroutinen fuer noetig; noetig war diese Schleife.
Task<void> SkullKeepController::_render_credits_steps(TypedArray<Ref<LocationDialogueStep>> steps) {
    _pending_steps.append_array(steps);
    // Der Abspann kehrt nie in die Bewegungsschleife zurueck: Z. 5256 ist
    // `GOTO 5256`. Der Eingabemodus bleibt deshalb auf CREDITS stehen.
    _input_mode = InputMode::CREDITS;
    while (true) {
        Int pause = _step_renderer->render(_ingame_screen, _pending_steps);
        // Z. 5220 übergibt an den Sturz ins Nichts -- er ist ein eigener
        // Zustand, kein Schritt (Abweichung Nr. 248). Danach läuft die
        // Sequenz mit Z. 5240 weiter.
        if (pause == LocationDialogueRenderer::Pause::EXTERNAL) {
            if (_fall_pending) {
                _fall_pending = false;
                co_await _run_fall_into_nothing();
                if (!is_inside_tree() || _ingame_screen == nullptr) {
                    co_return;
                }
            }
            continue;
        }
        if (pause != LocationDialogueRenderer::Pause::DELAY) {
            co_return;
        }
        double seconds = _step_renderer->delay_seconds * credits_delay_scale;
        if (seconds > 0.0) {
            Ref<SceneTree> tree = is_inside_tree() ? get_tree() : Ref<SceneTree>(nullptr);
            if (tree == nullptr) {
                co_return;
            }
            co_await _paced_wait->wait(tree, seconds);
            // Szenenwechsel waehrend der Pause: nicht in einen
            // freigegebenen Bildschirm weiterschreiben.
            if (!is_inside_tree() || _ingame_screen == nullptr) {
                co_return;
            }
        }
    }
}

// `twnq` Z. 5030-5050: die Explosion faerbt Hintergrund und Landschaft.
//
//   `background`  `POKEV+33` ($D021) -- der Bildschirmhintergrund.
//   `landscape`   `POKE51204`/`POKE51208`, also die Farbtabellenzellen
//                 `$C800+4` und `$C800+8`. Das faerbt im Original die
//                 KACHELARTEN 4 und 8, nicht einzelne Zellen -- genau das,
//                 was `TileData.modulate` im Port tut (siehe
//                 `_rock_tile_data()`). Die Schaedelfeste-Karte hat von
//                 jeder Art genau eine Zelle.
//
// `POKEV+32` ($D020, Rahmen) steht in denselben Zeilen und wird NICHT
// nachgebaut -- Auftraggeberentscheidung, Abweichung Nr. 223.
void SkullKeepController::_apply_credits_screen_color(String payload) {
    PackedStringArray parts = payload.split(":"_s);
    if (parts.size() != 2) {
        return;
    }
    Int color_index = to_int(parts[1]);
    const String subject = parts[0];
    if (subject == "background"_s) {
        if (_ingame_screen != nullptr) {
            _ingame_screen->set_background_color(C64Palette::color(color_index));
        }
    } else if (subject == "landscape"_s) {
        _color_tiles(LANDSCAPE_TILE_IDS(), color_index);
    } else if (subject == "crystal"_s) {
        _color_tiles(CRYSTAL_TILE_IDS(), color_index);
    }
}

void SkullKeepController::_color_tiles(TypedArray<Int> tile_ids, Int color_index) {
    for (Int tile_id : tile_ids) {
        Ref<TileData> tile_data = _tile_data(tile_id);
        if (tile_data != nullptr) {
            tile_data->modulate = C64Palette::color(color_index);
        }
    }
}

void SkullKeepController::_handle_credits_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    // Z. 5222 `GETU$:IFU$=""GOTO5222` -- waehrend der ersten Sturzstufe
    // beendet JEDE Taste den Wirbel, und der Abspann laeuft weiter.
    if (!_fall_rows.is_empty()) {
        _fall_key_pressed = true;
        return;
    }
    if (_step_renderer->pause != LocationDialogueRenderer::Pause::PAGE_KEY) {
        return;
    }
    // Hier KEINE Leerzeile (Abweichung Nr. 270) -- der Abspann wartet wie
    // der Kristall mit `GOSUB990`, der Eckmarke. Die zwei Vorschuebe, mit
    // denen Z. 990 in Z. 999 durchfaellt, schreibt der Extraktor als BLANK
    // in `data/skull_keep/skull_keep_credits.json` (Abweichung Nr. 332).
    TypedArray<Ref<LocationDialogueStep>> empty;
    _paced_wait->reset();
    _render_credits_steps(empty);
}

// Die Bilder liegen als PNG vor, weil der Ingame-Bitmapfont ihre Zeichen
// nicht kennt (Analyse Abschnitt 10). Der Abspann mischt zwei Ausgabearten,
// und die brauchen zwei verschiedene Elternknoten:
//
// `screen` -- echte Cursorpositionierung ab {HOME}. Der GameViewportContainer
//     hat keinen Offset, sitzt also auf Bildschirmspalte 0 / Zeile 0; `origin`
//     laesst sich deshalb direkt in Pixel umrechnen.
// `window` -- Textfensterausgabe. Der Schriftzug ist 16 Zeichen breit und
//     damit genau so breit wie die MessageArea (Spalte 24, 128 px). Er gehoert
//     dorthin, nicht ueber die Karte, und steht wie im Original unten im
//     Fenster -- dort, wo ihn SYS5681 hingescrollt hat.
void SkullKeepController::_show_credits_picture(String picture_id) {
    if (_credits == nullptr || _ingame_screen == nullptr) {
        return;
    }
    Dictionary record = _credits->picture(picture_id);
    Ref<Texture2D> texture = cast<Texture2D>(record.get("texture"_s, Variant()));
    if (texture == nullptr) {
        return;
    }
    if (truthy(record.get("backdrop"_s, false))) {
        _show_credits_backdrop(record);
        return;
    }
    bool in_window = to_string(record.get("mode"_s, "screen"_s)) == "window"_s;
    Ref<Node> container =
        in_window ? Ref<Node>(_ingame_screen->get_message_area_container()) : Ref<Node>(_ingame_screen->get_game_viewport_container());
    if (container == nullptr) {
        return;
    }
    if (_credits_sprite != nullptr && is_instance_valid(_credits_sprite) && _credits_sprite->get_parent() != container) {
        _credits_sprite->queue_free();
        _credits_sprite = nullptr;
    }
    if (_credits_sprite == nullptr || !is_instance_valid(_credits_sprite)) {
        _credits_sprite = make<Sprite2D>();
        _credits_sprite->name = "CreditsPicture"_s;
        _credits_sprite->centered = false;
        _credits_sprite->z_index = CREDITS_PICTURE_Z_INDEX;
        container->add_child(_credits_sprite);
    }
    if (in_window) {
        // Der Schriftzug belegt im Original fuenf FRISCH hochgescrollte
        // Zeilen (Z. 5020-5022, je ein SYS5681 pro PRINT). Ohne diesen
        // Vorschub laege das Bild ueber noch sichtbarem Text -- "BRUELLT EIN
        // VERZWEIFELTES" gehoert daneben, nicht darunter.
        for (Int _row = 0, row_end = to_int(record.get("rows"_s, 0)); _row < row_end; ++_row) {
            _ingame_screen->push_blank_line();
        }
    }
    _credits_sprite->texture = texture;
    _credits_sprite->position = _credits_picture_position(record, in_window);
    _credits_sprite->visible = true;
    // Abweichung Nr. 335: der Schriftzug ist Fensterinhalt und scrollt mit
    // jedem `SYS5681` weiter -- erst NACH den eigenen fuenf Zeilen anmelden.
    if (in_window
        && !_ingame_screen->message_log_scrolled.is_connected(
            method(this, &SkullKeepController::_on_credits_window_scrolled, "_on_credits_window_scrolled"_s))) {
        _ingame_screen->message_log_scrolled.connect(
            method(this, &SkullKeepController::_on_credits_window_scrolled, "_on_credits_window_scrolled"_s));
    }
}

// Z. 5066-5114: das Meer, darauf Zeile um Zeile die Festung. Beides bleibt
// stehen, waehrend Figur und Strahlenkranz darueber erscheinen; die
// Wasserzeichen laufen weiter (die Phasen liegen nebeneinander im Bild).
void SkullKeepController::_show_credits_backdrop(Dictionary record) {
    Int frames = maxi(to_int(record.get("frames"_s, 1)), 1);
    if (_credits_backdrop == nullptr) {
        _credits_backdrop = make<Sprite2D>();
        _credits_backdrop->name = "CreditsBackdrop"_s;
        _credits_backdrop->centered = false;
        _credits_backdrop->z_index = CREDITS_BACKDROP_Z_INDEX;
        _credits_backdrop->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
        _ingame_screen->get_game_viewport_container()->add_child(_credits_backdrop);
        _credits_backdrop->hframes = frames;
        if (frames > 1 && is_inside_tree()) {
            _backdrop_tween = create_tween()->set_loops();
            _backdrop_tween->tween_callback(method(this, &SkullKeepController::_advance_the_backdrop, "_advance_the_backdrop"_s))
                ->set_delay(to_float(record.get("frame_seconds"_s, 0.2)));
        }
    }
    _credits_backdrop->texture = record["texture"_s].to<Texture2D>();
    _credits_backdrop->position = _credits_picture_position(record, false);
}

void SkullKeepController::_advance_the_backdrop() {
    _credits_backdrop->frame = imod(_credits_backdrop->frame + 1, _credits_backdrop->hframes);
}

void SkullKeepController::_remove_credits_backdrop() {
    if (_backdrop_tween != nullptr) {
        _backdrop_tween->kill();
        _backdrop_tween = nullptr;
    }
    if (_credits_backdrop != nullptr) {
        _credits_backdrop->queue_free();
        _credits_backdrop = nullptr;
    }
}

// Nur fuer Tests: Meer und Festung hinter der Figur.
Ref<Sprite2D> SkullKeepController::get_credits_backdrop() {
    return _credits_backdrop;
}

// An `IngameScreen.message_log_scrolled`. Am Original gemessen: an
// Wartepunkt Z. 5024 steht der Schriftzug in Zeile 17-21, zwei Zeilen ueber
// dem Fensterboden -- die zwei Vorschuebe von `GOSUB999` haben ihn
// mitgenommen. Der Port liess ihn am Boden stehen, und `DANN EXPLODIERT`
// lief darueber. Wie die Tafeln der Staedte (CityController
// `_on_message_log_scrolled()`): eine Zeichenzeile hoch je Vorschub, weg,
// sobald er das Fenster verlassen hat; den Rest schneidet der
// Meldungsbereich ab.
void SkullKeepController::_on_credits_window_scrolled() {
    Ref<Sprite2D> sprite = _credits_sprite;
    if (sprite == nullptr || !is_instance_valid(sprite) || sprite->get_parent() != _ingame_screen->get_message_area_container()) {
        _disconnect_credits_window_scroll();
        return;
    }
    sprite->position.y -= double(IngameScreen::CHAR_SIZE.y);
    double height = sprite->texture != nullptr ? double(sprite->texture->get_height()) : 0.0;
    if (sprite->position.y + height <= 0.0) {
        sprite->visible = false;
        _disconnect_credits_window_scroll();
    }
}

void SkullKeepController::_disconnect_credits_window_scroll() {
    if (_ingame_screen != nullptr
        && _ingame_screen->message_log_scrolled.is_connected(
            method(this, &SkullKeepController::_on_credits_window_scrolled, "_on_credits_window_scrolled"_s))) {
        _ingame_screen->message_log_scrolled.disconnect(
            method(this, &SkullKeepController::_on_credits_window_scrolled, "_on_credits_window_scrolled"_s));
    }
}

Vector2 SkullKeepController::_credits_picture_position(Dictionary record, bool in_window) {
    if (!in_window) {
        Vector2i origin = record.get("origin"_s, Vector2i::ZERO).to<Vector2i>();
        return Vector2(origin * IngameScreen::CHAR_SIZE);
    }
    // Untere Kante des Meldungslogs: die PromptLabel-Zeile steht davor, danach
    // folgen MESSAGE_LOG_LINE_COUNT Zeilen. Das Bild belegt die letzten davon.
    Int rows = to_int(record.get("rows"_s, 0));
    Int top = IngameScreen::CHAR_SIZE.y * (1 + maxi(IngameScreen::MESSAGE_LOG_LINE_COUNT - rows, 0));
    return Vector2(0.0, double(top));
}

// Nur fuer Tests: das eingeblendete Abspannbild.
Ref<Sprite2D> SkullKeepController::get_credits_sprite() {
    return _credits_sprite;
}

// Nur fuer Tests: die 22 Farbzeilen und die Figur des Sturzes.
TypedArray<Ref<ColorRect>> SkullKeepController::get_fall_rows() {
    return _fall_rows;
}

Ref<Sprite2D> SkullKeepController::get_fall_figure() {
    return _fall_figure;
}

// `SYS49440` ($C120): das 22x22-Feld aus Vollbloecken in Farbe 0. Im Port
// sind das 22 `ColorRect`s, eine je Bildschirmzeile -- der Vollblock fuellt
// seine Zelle ganz aus, also ist die Zeile ein Rechteck.
void SkullKeepController::_build_fall_field(Dictionary record) {
    if (_ingame_screen == nullptr) {
        return;
    }
    Ref<Node2D> container = _ingame_screen->get_game_viewport_container();
    if (container == nullptr) {
        return;
    }
    _clear_fall_field();
    Dictionary field = record.get("field"_s, Dictionary()).to<Dictionary>();
    Int column = to_int(field.get("column"_s, 1));
    Int row = to_int(field.get("row"_s, 1));
    Int width = to_int(field.get("width"_s, 22));
    Int height = to_int(field.get("height"_s, 22));
    for (Int index = 0, index_end = height; index < index_end; ++index) {
        Ref<ColorRect> rect = make<ColorRect>();
        rect->name = "FallRow%d"_s % index;
        rect->color = C64Palette::color(0);
        rect->position = Vector2(double(column * IngameScreen::CHAR_SIZE.x), double((row + index) * IngameScreen::CHAR_SIZE.y));
        rect->set_size(Vector2(double(width * IngameScreen::CHAR_SIZE.x), double(IngameScreen::CHAR_SIZE.y)));
        rect->z_index = FALL_FIELD_Z_INDEX;
        container->add_child(rect);
        _fall_rows.append(rect);
    }
    // `$C1DA` setzt vier Bildschirmzellen -- im Port ein eigener Knoten, weil
    // die Figur ihre Zellen dem Feld WEGNIMMT: ihre Zeichen ersetzen den
    // Vollblock, und was nicht zur Gestalt gehoert, zeigt den
    // Bildschirmgrund, nicht die Bandfarbe (am Original nachgesehen).
    Dictionary figure = record.get("figure"_s, Dictionary()).to<Dictionary>();
    _fall_figure = make<Sprite2D>();
    _fall_figure->name = "FallFigure"_s;
    _fall_figure->centered = false;
    _fall_figure->z_index = FALL_FIGURE_Z_INDEX;
    _fall_figure->position = Vector2(
        double(to_int(figure.get("column"_s, 11)) * IngameScreen::CHAR_SIZE.x),
        double(to_int(figure.get("row"_s, 11)) * IngameScreen::CHAR_SIZE.y));
    container->add_child(_fall_figure);
}

void SkullKeepController::_clear_fall_field() {
    for (Ref<ColorRect> rect : _fall_rows) {
        if (is_instance_valid(rect)) {
            rect->queue_free();
        }
    }
    _fall_rows.clear();
    if (_fall_figure != nullptr && is_instance_valid(_fall_figure)) {
        _fall_figure->queue_free();
    }
    _fall_figure = nullptr;
}

// Ein Wirbelschritt: die 22 Zeilen neu faerben und die Zeiger rotieren
// lassen (`DEC $CFFF` / `DEC $CFFE` am Ende von `$C15A`).
void SkullKeepController::_fall_step(Array table, bool with_figure, Int colour_index) {
    Dictionary colours = fall_row_colours(table, _fall_top, _fall_bottom);
    for (Int index = 0, index_end = _fall_rows.size(); index < index_end; ++index) {
        if (!is_instance_valid(_fall_rows[index])) {
            continue;
        }
        _fall_rows[index]->color = C64Palette::color(to_int(colours.get(index + 1, 0)));
    }
    _fall_top = _fall_top - 1 == 0 ? 24 : _fall_top - 1;
    _fall_bottom = _fall_bottom - 1 == 0 ? 24 : _fall_bottom - 1;
    if (_fall_figure == nullptr || !is_instance_valid(_fall_figure)) {
        return;
    }
    if (!with_figure) {
        _fall_figure->visible = false;
        return;
    }
    // `$C1DD`: `INC $CFFD:AND #$03` -- die Phase zaehlt VOR dem Zeichnen hoch.
    _fall_phase = (_fall_phase + 1) % 4;
    Array textures = _credits->fall_into_nothing.get("figure"_s, Dictionary()).to<Dictionary>().get("textures"_s, Array()).to<Array>();
    if (_fall_phase < textures.size() && textures[_fall_phase] != nullptr) {
        _fall_figure->texture = cast<Texture2D>(textures[_fall_phase]);
    }
    // Die Textur ist weiss auf schwarz; `modulate` setzt die Farbe aus
    // `$C201`, und Schwarz bleibt dabei Schwarz.
    _fall_figure->modulate = C64Palette::color(colour_index);
    _fall_figure->visible = true;
}

// Der Sturz als Ganzes -- die sechs Stufen aus Z. 5220-5232.
//
// **Er ist bewusst KEINE Schrittfolge.** Z. 5222 wirbelt, bis eine Taste
// kommt; eine feste Schrittzahl gibt es dort nicht, und die 226 Schritte
// aus Z. 5230/5232 haetten die Sequenz von 283 auf ueber 700 Eintraege
// gebracht. Der Abspann uebergibt hier per `Pause.EXTERNAL` und setzt fort,
// sobald diese Funktion zurueckkehrt (Abweichung Nr. 248).
Task<void> SkullKeepController::_run_fall_into_nothing() {
    if (_credits == nullptr || _ingame_screen == nullptr) {
        co_return;
    }
    Dictionary record = _credits->fall_into_nothing;
    if (record.is_empty()) {
        co_return;
    }
    // Der Strahlenkranz aus Z. 5136 steht noch -- `$C120` ueberschreibt im
    // Original den ganzen Kartenbereich.
    if (_credits_sprite != nullptr && is_instance_valid(_credits_sprite)) {
        _credits_sprite->visible = false;
    }
    _remove_credits_backdrop();
    _switch_the_map_off();
    _fall_top = to_int(record.get("pointer_top"_s, 1));
    _fall_bottom = to_int(record.get("pointer_bottom"_s, 13));
    _fall_phase = 0;
    _fall_key_pressed = false;
    _build_fall_field(record);
    Array table = record.get("colour_table"_s, Array()).to<Array>();
    for (Variant entry : record.get("stages"_s, Array()).to<Array>()) {
        Dictionary stage = entry.to<Dictionary>();
        if (!co_await _run_fall_stage(stage, table)) {
            co_return;
        }
    }
    _clear_fall_field();
}

// Eine Stufe. Rueckgabe `false`, wenn die Szene unterwegs verschwunden ist.
Task<bool> SkullKeepController::_run_fall_stage(Dictionary stage, Array table) {
    bool with_figure = truthy(stage.get("figure"_s, false));
    Int colour_index = to_int(stage.get("colour_index"_s, 1));
    bool until_key = truthy(stage.get("until_key"_s, false));
    Int steps = to_int(stage.get("steps"_s, 0));
    double seconds = to_float(stage.get("seconds"_s, 0.0));
    bool shrinking = stage.has("shrinking_from"_s);
    Int index = 0;
    while (true) {
        if (until_key) {
            // Z. 5222 `GETU$:IFU$=""GOTO5222`.
            if (_fall_key_pressed) {
                break;
            }
            if (fall_key_after_steps > 0 && index >= fall_key_after_steps) {
                break;
            }
        } else if (index >= steps) {
            break;
        }
        _fall_step(table, with_figure, colour_index);
        double wait = seconds;
        if (shrinking) {
            wait =
                fall_shrinking_seconds(index, to_float(stage.get("shrinking_from"_s, 25.0)), to_float(stage.get("shrinking_step"_s, 0.2)));
        }
        index += 1;
        if (!co_await _fall_wait(wait)) {
            co_return false;
        }
    }
    // `SYS49440` am Ende von Z. 5228: Feld schwarz, Figur weg.
    if (truthy(stage.get("clear_after"_s, false))) {
        for (Ref<ColorRect> rect : _fall_rows) {
            if (is_instance_valid(rect)) {
                rect->color = C64Palette::color(0);
            }
        }
        if (_fall_figure != nullptr && is_instance_valid(_fall_figure)) {
            _fall_figure->visible = false;
        }
    }
    co_return true;
}

Task<bool> SkullKeepController::_fall_wait(double seconds) {
    double scaled = seconds * fall_delay_scale;
    if (scaled <= 0.0) {
        co_return is_inside_tree() && _ingame_screen != nullptr;
    }
    Ref<SceneTree> tree = is_inside_tree() ? get_tree() : Ref<SceneTree>(nullptr);
    if (tree == nullptr) {
        co_return false;
    }
    co_await _paced_wait->wait(tree, scaled);
    co_return is_inside_tree() && _ingame_screen != nullptr;
}

// Z. 2400: `POKE49231,0:POKE49230,0` setzt die Vitalitaet auf 0, Z. 2454
// endet mit `K=3:GOTO13000` -- also Spielende ohne Wiederbelebung.
void SkullKeepController::_apply_doom() {
    _kill_by_demon();
}

// --- Erzdaemon-Ereignis (Z. 290-322) -------------------------------------

// Z. 300-322. Oeffentlich, damit Tests das Ereignis ohne Bewegung ausloesen
// koennen. Kein Kampf: der Text erscheint, der Daemon tritt auf (Nr. 507),
// dann erst faellt der Schaden, und die Bewegungsschleife laeuft weiter
// (Z. 320: `IFHPGOTO105`). Bis dahin nimmt der Ort keine Taste an.
Task<void> SkullKeepController::trigger_archdemon_event() {
    String shout = SkullKeepArchdemonService::pick_shout(_rng);
    _render_archdemon_steps(SkullKeepArchdemonService::build_lines(shout));
    _is_transitioning = true;
    if (!co_await _play_archdemon_picture()) {
        co_return;
    }
    _is_transitioning = false;
    _draw();
    Ref<CharacterData> character = _get_character();
    if (character == nullptr) {
        co_return;
    }
    Int damage = SkullKeepArchdemonService::compute_damage(character->equipped_armor_id, _rng);
    // Z. 318: `IFHP<1THENHP=0`.
    character->vitality = maxi(character->vitality - damage, 0);
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr) {
        game_state->character_updated.emit(character);
    }
    // Z. 320/322: `IFHPGOTO105`, sonst `K=3:GOTO13000`.
    if (character->vitality <= 0) {
        _kill_by_demon();
        co_return;
    }
    // Z. 105 zeichnet den Eingabecursor neu -- das Ereignis unterbricht die
    // Bewegungsschleife nicht.
    if (_ingame_screen != nullptr) {
        _ingame_screen->show_idle_cursor();
    }
    _update_debug_text();
    _replay_held_key();
}

void SkullKeepController::_replay_held_key() {
    if (_is_transitioning || _held_key == nullptr) {
        return;
    }
    Ref<InputEventKey> held = _held_key;
    _held_key = nullptr;
    if (!is_in_combat()) {
        _unhandled_input(held);
    }
}

// Rueckgabe `false`: der Ort wurde waehrend der Bilder verlassen.
Task<bool> SkullKeepController::_play_archdemon_picture() {
    if (_actor_layer == nullptr || _map_data == nullptr) {
        co_return true;
    }
    Ref<SkullKeepArchdemonPicture> picture = make<SkullKeepArchdemonPicture>();
    picture->delay_scale = archdemon_delay_scale;
    picture->position = _actor_layer->position;
    _actor_layer->get_parent()->add_child(picture);
    bool completed = co_await picture->play(
        _ingame_screen, _actor_layer, method(this, &SkullKeepController::_tile_data, "_tile_data"_s),
        _catalog->get_atlas_coords(_map_data->city_id, SkullKeepArchdemonPicture::MARKER_TILE),
        _player->map_position - _renderer->viewport_origin, _renderer->viewport_origin);
    picture->queue_free();
    co_return completed;
}

// Die drei Zeilen aus Z. 300-301 in Hellgruen (`{99}` = Role.SPEECH).
void SkullKeepController::_render_archdemon_steps(TypedArray<String> lines) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String line : lines) {
        steps.append(LocationDialogueStep::line(line, LocationDialogueStep::Role::SPEECH));
    }
    _pending_steps.append_array(steps);
    _step_renderer->render(_ingame_screen, _pending_steps);
}

// Z. 13000-13026 mit `K=3`: "DER DÄMON HAT DICH GETÖTET." Denselben Weg
// nimmt der falsche Ruf des Kristall-Raetsels (Z. 2454).
void SkullKeepController::_kill_by_demon() {
    Ref<CharacterData> character = _get_character();
    if (character == nullptr) {
        return;
    }
    character->vitality = 0;
    prepare_death_viewport();
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr) {
        return;
    }
    game_state->character_updated.emit(character);
    game_state->request_death(
        DeathCauseData::Cause::MONSTER, SkullKeepArchdemonService::DEATH_SOURCE_NAME, "skull_keep"_s,
        game_state->turn_counter_state->turns);
}

String SkullKeepController::_letter_from_key_event(Ref<InputEventKey> key_event) {
    Int unicode = key_event->unicode;
    if (unicode <= 0) {
        return ""_s;
    }
    String typed = String::chr(unicode).to_upper();
    if (typed.length() != 1) {
        return ""_s;
    }
    // Z. 2240: `IFU$<"A"ORU$>"Ü"` -- Buchstaben inklusive Umlaute.
    if (typed >= "A"_s && typed <= "Z"_s) {
        return typed;
    }
    if (array({"Ä"_s, "Ö"_s, "Ü"_s}).has(typed)) {
        return typed;
    }
    return ""_s;
}

static const ClassBinder<SkullKeepController> binder_SkullKeepController(
    "SkullKeepController", "res://scripts/locations/skull_keep_controller.gd", [](ClassInfo& c) {
        c.constant("InputMode", [] { return Variant(SkullKeepController::InputMode::dictionary()); });
        c.constant("LEAVE_MESSAGE_LINES", [] { return Variant(SkullKeepController::LEAVE_MESSAGE_LINES()); });
        c.field("location_id", &SkullKeepController::location_id);
        c.field("_ingame_screen", &SkullKeepController::_ingame_screen);
        c.field("bannbrecher_fade_step_seconds", &SkullKeepController::bannbrecher_fade_step_seconds);
        c.field("_tile_layer", &SkullKeepController::_tile_layer);
        c.field("_map_data", &SkullKeepController::_map_data);
        c.field("_player", &SkullKeepController::_player);
        c.field("_input_mode", &SkullKeepController::_input_mode);
        c.field("_last_message", &SkullKeepController::_last_message);
        c.field("_is_transitioning", &SkullKeepController::_is_transitioning);
        c.field("_held_step", &SkullKeepController::_held_step);
        c.field("_rng", &SkullKeepController::_rng);
        c.field("_step_renderer", &SkullKeepController::_step_renderer);
        c.field("_non_combat_spell_conversation", &SkullKeepController::_non_combat_spell_conversation);
        c.method("_play_dialogue_effect", &SkullKeepController::_play_dialogue_effect);
        c.method("get_map_data", &SkullKeepController::get_map_data);
        c.method("get_player", &SkullKeepController::get_player);
        c.method("get_round_timer", &SkullKeepController::get_round_timer);
        c.method("_advance_round_timer", &SkullKeepController::_advance_round_timer);
        c.method("get_input_mode", &SkullKeepController::get_input_mode);
        c.method("get_ingame_screen", &SkullKeepController::get_ingame_screen);
        c.method("is_in_combat", &SkullKeepController::is_in_combat);
        c.method("_leave_to_overworld", &SkullKeepController::_leave_to_overworld);
        c.method("_show_lines_at_cursor", &SkullKeepController::_show_lines_at_cursor, [] {
            return array({IngameScreen::DEFAULT_MESSAGE_COLOR});
        });
        c.method("_answer_and_end_turn", &SkullKeepController::_answer_and_end_turn, [] {
            return array({IngameScreen::DEFAULT_MESSAGE_COLOR});
        });
        c.method("_update_debug_text", &SkullKeepController::_update_debug_text);
        c.method("_get_game_state", &SkullKeepController::_get_game_state);
        c.method("prepare_death_viewport", &SkullKeepController::prepare_death_viewport);
        c.method("begin_bannbrecher_conversation", &SkullKeepController::begin_bannbrecher_conversation);
        c.method("_play_bannbrecher_wall_fade", &SkullKeepController::_play_bannbrecher_wall_fade, [] { return array({""_s}); });
    });

}  // namespace ddd
