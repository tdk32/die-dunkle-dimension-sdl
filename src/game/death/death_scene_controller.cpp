#include "game/death/death_scene_controller.h"

#include "game/audio/death_screen_music_renderer.h"
#include "game/audio/original_audio_controller.h"
#include "game/core/game_state.h"
#include "game/death/death_animation_player.h"
#include "game/death/death_cause_data.h"
#include "game/death/death_result.h"
#include "game/death/death_state.h"
#include "game/death/death_viewport_snapshot.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ddd_player_status_panel.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

void DeathSceneController::_onready() {
    Node2D::_onready();
    _ingame_screen = cast<IngameScreen>(get_node_or_null("IngameScreen"_s));
    _box_label = cast<DddBitmapLabel>(get_node_or_null("IngameScreen/ContentRoot/MessageArea/BoxLabel"_s));
    _turns_label = cast<DddBitmapLabel>(get_node_or_null("IngameScreen/ContentRoot/MessageArea/TurnsLabel"_s));
    _cause_header_label = cast<DddBitmapLabel>(get_node_or_null("IngameScreen/ContentRoot/MessageArea/CauseHeaderLabel"_s));
    _cause_label = cast<DddBitmapLabel>(get_node_or_null("IngameScreen/ContentRoot/MessageArea/CauseLabel"_s));
    _overflow_label = cast<DddBitmapLabel>(get_node_or_null("IngameScreen/ContentRoot/StatusLine/CauseOverflowLabel"_s));
    _viewport_container = cast<Node2D>(get_node_or_null("IngameScreen/ContentRoot/GameViewportContainer"_s));
    _skull_image = cast<Sprite2D>(get_node_or_null("IngameScreen/ContentRoot/GameViewportContainer/SkullImage"_s));
    _skull_message_label = cast<DddBitmapLabel>(get_node_or_null("IngameScreen/ContentRoot/MessageArea/SkullMessageLabel"_s));
}

const Color& DeathSceneController::COLOR_TURNS() {
    static const Color value = IngameScreen::YELLOW_MESSAGE_COLOR();
    return value;
}

const Color& DeathSceneController::COLOR_CAUSE() {
    static const Color value = IngameScreen::CYAN_MESSAGE_COLOR();
    return value;
}

const Color& DeathSceneController::COLOR_CAUSE_POISON() {
    static const Color value = IngameScreen::LIGHT_GREEN_MESSAGE_COLOR();
    return value;
}

const Color& DeathSceneController::COLOR_CAUSE_MONSTER() {
    static const Color value = IngameScreen::BLOCKED_MESSAGE_COLOR();
    return value;
}

const Dictionary& DeathSceneController::MONSTER_CAUSE_COLOURS() {
    static const Dictionary value = dict(
        {{"EIN PHANTOM"_s, COLOR_CAUSE_POISON()},
         {"EIN GOLEM"_s, COLOR_CAUSE()},
         {"DER DÄMON"_s, COLOR_CAUSE()},
         {"GRAF KROLOC"_s, COLOR_CAUSE()}});
    return value;
}

const Color& DeathSceneController::SKULL_MESSAGE_COLOR() {
    static const Color value = IngameScreen::LIGHT_GREEN_MESSAGE_COLOR();
    return value;
}

void DeathSceneController::_ready() {
    _load_death_result();
    _bind_status_panel();
    // Nr. 500: die Todesmeldung fuellt das Fenster allein.
    if (_ingame_screen != nullptr) {
        _ingame_screen->clear_start_cursor();
        // Nr. 501: Z. 534 `POKE56295,1:POKE2023,71`, dann `WAIT198,1`.
        _ingame_screen->show_corner_wait_marker();
    }
    _restore_death_viewport();
    _render();
    _awaiting_input = true;
}

void DeathSceneController::_load_death_result() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr && game_state->death_state != nullptr) {
        death_result = game_state->death_state->last_death_result;
    }
}

// Live bestaetigt (siehe Klassendoku): das Charakter-Statuspanel bleibt
// waehrend der Todesanzeige sichtbar (zeigt u.a. Vitalitaet 000).
void DeathSceneController::_bind_status_panel() {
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

// Abweichung Nr. 290 -- der Kartenausschnitt, den das Original beim Tod nie
// verlaesst. `twna` Z. 530 schreibt ausschliesslich ins Meldungsfenster
// (Nr. 289) und faerbt mit `POKE51226,15` die Leichenkachel auf hellgrau um;
// der Ausschnitt selbst bleibt bis Z. 534 stehen. Der Port muss die Szene
// wechseln und setzt deshalb hier den Abzug wieder auf, den
// DeathFlowController vor dem Abbau gezogen hat.
//
// Ohne Abzug (Tests ohne GameState)
// bleibt der Bereich leer -- der bisherige Stand, kein Fehlerfall.
void DeathSceneController::_restore_death_viewport() {
    if (_viewport_container == nullptr) {
        return;
    }
    Ref<DeathViewportSnapshot> snapshot = _death_viewport_snapshot();
    if (snapshot == nullptr || snapshot->is_empty()) {
        return;
    }
    Int before = _viewport_container->get_child_count();
    snapshot->rebuild_into(_viewport_container);
    _ingame_screen->set_map_name_banner(snapshot->map_name);
    _ingame_screen->set_compass_banner(snapshot->compass);
    for (Int index = before, index_end = _viewport_container->get_child_count(); index < index_end; ++index) {
        _viewport_layers.append(_viewport_container->get_child(index));
    }
}

Ref<DeathViewportSnapshot> DeathSceneController::_death_viewport_snapshot() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->death_state == nullptr) {
        return nullptr;
    }
    return game_state->death_state->death_viewport_snapshot;
}

// Phase 2 (`twnr`): erst hier ersetzt der Totenkopf den Ausschnitt.
void DeathSceneController::_clear_death_viewport() {
    for (Ref<Node> layer : _viewport_layers) {
        if (is_instance_valid(layer)) {
            layer->queue_free();
        }
    }
    _viewport_layers.clear();
    if (_ingame_screen != nullptr) {
        _ingame_screen->set_map_name_banner(""_s);
        _ingame_screen->set_compass_banner(""_s);
    }
}

void DeathSceneController::_render() {
    if (_box_label != nullptr) {
        _box_label->set_text(build_box_text());
    }
    if (_turns_label != nullptr) {
        _turns_label->set_text(build_turns_text(death_result));
        _turns_label->set_font_color(COLOR_TURNS());
    }
    if (_cause_header_label != nullptr) {
        _cause_header_label->set_text(CAUSE_HEADER);
    }
    if (_cause_label != nullptr) {
        _cause_label->set_font_color(cause_color(death_result));
        _print_cause(build_cause_text(death_result));
        _align_box_to_window_bottom(_cause_label->text.count("\n"_s) + 1);
    }
}

// Nr. 503: `PRINTM$(M)" HAT{13}"` kennt keinen Zeilenumbruch. Ab dreizehn
// Zeichen laeuft der Name ueber den rechten Bildrand hinaus, der Rest steht
// in der untersten Bildschirmzeile ganz links, und `DICH GETÖTET.` folgt an
// seinem Platz.
void DeathSceneController::_print_cause(String text) {
    PackedStringArray lines = text.split("\n"_s);
    String rest = lines[0].substr(WINDOW_COLUMNS);
    lines.set(0, lines[0].left(WINDOW_COLUMNS));
    _cause_label->set_text("\n"_s.join(lines));
    if (_overflow_label != nullptr) {
        _overflow_label->set_text(rest);
        _overflow_label->set_font_color(cause_color(death_result));
    }
}

// Nr. 424: der Block waechst von unten -- jede Zeile kommt mit `SYS5681` in
// Fensterzeile 12 herein. Mit zweizeiliger Ursache (`<NAME> HAT / DICH
// GETOETET.`) fuellt er alle zwoelf Zeilen, mit `GIFT`, `VERHUNGERT` oder
// `VERBRANNT` steht er eine Zeile tiefer und laesst die oberste leer.
void DeathSceneController::_align_box_to_window_bottom(Int cause_line_count) {
    double shift = double(CAUSE_LINES_IN_FULL_WINDOW - cause_line_count) * WINDOW_LINE_HEIGHT;
    for (Ref<Control> label : array_of<Ref<Control>>({_box_label, _turns_label, _cause_header_label, _cause_label})) {
        if (label != nullptr) {
            label->position.y += shift - _box_shift;
        }
    }
    _box_shift = shift;
}

// Oeffentlich/statisch fuer direkte Testbarkeit ohne SceneTree-Autoload.
// Weiss: Rahmen + Kopfzeile (siehe Klassendoku fuer die live bestaetigten
// Farben).
String DeathSceneController::build_box_text() {
    TypedArray<String> lines =
        array_of<String>({BOX_BORDER, BOX_SIDE, "*"_s + " "_s + DEATH_HEADLINE + " "_s + "*"_s, BOX_SIDE, BOX_BORDER});
    return "\n"_s.join(PackedStringArray(lines));
}

// Gelb (siehe Klassendoku).
String DeathSceneController::build_turns_text(Ref<DeathResult> result) {
    Int turns = result != nullptr ? result->turns_played : -1;
    return "DU HAST %d\nZÜGE GESPIELT."_s % maxi(turns, 0);
}

// Cyan (siehe Klassendoku).
String DeathSceneController::build_cause_text(Ref<DeathResult> result) {
    Int cause = result != nullptr ? result->cause : DeathCauseData::Cause::NONE;
    String source_id = result != nullptr ? result->source_id : ""_s;
    return DeathCauseData::get_display_text(cause, source_id);
}

// Nr. 320, siehe MONSTER_CAUSE_COLOURS.
Color DeathSceneController::cause_color(Ref<DeathResult> result) {
    if (result == nullptr) {
        return COLOR_CAUSE();
    }
    switch (result->cause) {
        case DeathCauseData::Cause::POISON: {
            return COLOR_CAUSE_POISON();
        }
        case DeathCauseData::Cause::DRAGON_FIRE: {
            return COLOR_CAUSE_MONSTER();
        }
        case DeathCauseData::Cause::MONSTER: {
            return MONSTER_CAUSE_COLOURS().get(result->source_id.to_upper(), COLOR_CAUSE_MONSTER()).to<Color>();
        }
    }
    return COLOR_CAUSE();
}

void DeathSceneController::_unhandled_input(Ref<InputEvent> event) {
    if (!_awaiting_input || _continue_emitted) {
        return;
    }
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    // Original: WAIT198,1 (Analyse Abschnitt 3) -- reagiert auf JEDE Taste,
    // nicht auf eine spezifische. `echo` (Taste-halten-Wiederholung) darf
    // keinen zweiten Wechsel ausloesen (Aufgabenstellung "Key-Repeat").
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    begin_skull_phase();
    _consume_input();
}

// Live per vice-mcp auf Golden_Disk_89-05_s1.d64 verifiziert (siehe
// Klassendoku): nach der Bestaetigungstaste ersetzt der Totenkopf (Kachel-
// Mosaik aus dem Original-Zeichensatz dieser Szene, siehe
// docs/death_scene_implementation.md) die Sternchen-Todesmeldung im
// Kartenviewport; das Statuspanel zeigt "TOT" statt der Gift-/
// Betaeubungsanzeige; "DU BIST TOT!" erscheint (unverrahmt) im
// Meldungsbereich. Oeffentlich fuer Tests (simuliert den Tastendruck ohne
// echten InputEvent).
void DeathSceneController::begin_skull_phase() {
    if (_skull_phase_active || _continue_emitted) {
        return;
    }
    _skull_phase_active = true;
    _awaiting_input = false;
    if (_ingame_screen != nullptr) {
        _ingame_screen->clear_corner_wait_marker();
    }
    if (_overflow_label != nullptr) {
        _overflow_label->set_text(""_s);
    }
    if (_box_label != nullptr) {
        _box_label->visible = false;
    }
    if (_turns_label != nullptr) {
        _turns_label->visible = false;
    }
    if (_cause_header_label != nullptr) {
        _cause_header_label->visible = false;
    }
    if (_cause_label != nullptr) {
        _cause_label->visible = false;
    }
    // Der uebernommene Kartenausschnitt gehoert zu Phase 1 und weicht hier
    // dem Totenkopf (Abweichung Nr. 290).
    _clear_death_viewport();
    if (_skull_image != nullptr) {
        _skull_image->visible = true;
    }
    _configure_animation();
    if (_skull_message_label != nullptr) {
        _skull_message_label->set_text(SKULL_MESSAGE_TEXT);
        _skull_message_label->set_font_color(SKULL_MESSAGE_COLOR());
        _skull_message_label->visible = true;
    }
    Ref<DddPlayerStatusPanel> status_panel = _get_status_panel();
    if (status_panel != nullptr) {
        status_panel->show_dead_condition();
    }
    // twnr Z. 40 endet auf `GOTO3000` -- die Musik setzt unmittelbar nach
    // "DU BIST TOT!" ein, nicht erst spaeter.
    _play_dirge();
    if (_animation != nullptr && !Engine::is_editor_hint()) {
        _animation->start();
    } else if (_animation == nullptr) {
        _start_skull_hold_timer();
    }
}

// Abweichung Nr. 338: `twnr` Z. 3021-3046 und 50/60. Die Ereignisse haengen
// an den Teilen der Trauermusik, die Bilder an
// `data/death/death_animation.json`. Der Totenkopf ist danach erst einmal
// UNSICHTBAR -- er blendet mit Z. 3021 ein.
void DeathSceneController::_configure_animation() {
    Dictionary data = DeathAnimationPlayer::load_data();
    Ref<DeathScreenMusicRenderer> renderer = make<DeathScreenMusicRenderer>();
    if (data.is_empty() || !renderer->load_default() || _viewport_container == nullptr) {
        return;
    }
    Dictionary sprites = data.get("sprites"_s, Dictionary()).to<Dictionary>();
    _soul_sprite = _make_animation_sprite("DeathSoul"_s, sprites.get("soul"_s, Dictionary()).to<Dictionary>(), 2);
    _bar_sprite = _make_animation_sprite("DeathBar"_s, sprites.get("bar"_s, Dictionary()).to<Dictionary>(), 1);
    _animation = make<DeathAnimationPlayer>();
    _animation->name = "DeathAnimation"_s;
    add_child(_animation);
    // Rise: Teil 2 ist die Schlusspassage (Z. 3040-3046).
    bool ok = [&] {
        const Dictionary part1 = data;
        const TypedArray<double> part2 = renderer->section_start_seconds();
        const TypedArray<double> part3 = renderer->cycle_end_seconds(2);
        const Ref<Sprite2D> part4 = _skull_image;
        const Ref<Sprite2D> part5 = _soul_sprite;
        const Ref<Sprite2D> part6 = _bar_sprite;
        const Ref<DddBitmapLabel> part7 = _skull_message_label;
        return _animation->configure(part1, part2, part3, part4, part5, part6, part7);
    }();
    if (!ok) {
        _animation->queue_free();
        _animation = nullptr;
        return;
    }
    _animation->finished.connect(method(this, &DeathSceneController::confirm_continue, "confirm_continue"_s));
}

// Sprite 1 vor Sprite 2 vor dem Totenkopf -- beim VIC liegt die kleinere
// Nummer vorn, und beide liegen vor den Zeichen.
Ref<Sprite2D> DeathSceneController::_make_animation_sprite(String node_name, Dictionary record, Int layer) {
    String path = to_string(record.get("path"_s, ""_s));
    if (path.is_empty() || !ResourceLoader::exists(path)) {
        return nullptr;
    }
    Ref<Sprite2D> sprite = make<Sprite2D>();
    sprite->name = node_name;
    sprite->centered = false;
    sprite->texture = cast<Texture2D>(load(path));
    sprite->z_index = (_skull_image != nullptr ? _skull_image->z_index : 0) + layer;
    sprite->visible = false;
    _viewport_container->add_child(sprite);
    return sprite;
}

// Nur fuer Tests.
Ref<DeathAnimationPlayer> DeathSceneController::get_animation() {
    return _animation;
}

Ref<Sprite2D> DeathSceneController::get_soul_sprite() {
    return _soul_sprite;
}

Ref<Sprite2D> DeathSceneController::get_bar_sprite() {
    return _bar_sprite;
}

Ref<DddPlayerStatusPanel> DeathSceneController::_get_status_panel() {
    if (_ingame_screen == nullptr) {
        return nullptr;
    }
    return _ingame_screen->get_status_panel();
}

// Timer statt fester Wartezeit im selben Frame, damit ein Live-Lauf die
// Totenkopf-Anzeige tatsaechlich sichtbar haelt (siehe SKULL_HOLD_SECONDS).
// Die Trauermusik. Erzeugt hier KEINEN eigenen AudioStreamPlayer -- das
// verbietet die Architekturregel aus OriginalAudioController; die Szene
// fragt die Wiedergabe nur an.
void DeathSceneController::_play_dirge() {
    if (Engine::is_editor_hint()) {
        return;
    }
    OriginalAudioController::play_shared_death_screen_music();
}

// Wie lange der Totenkopf steht: die Spielzeit der Musik, sonst der
// Rueckfallwert (siehe SKULL_HOLD_SECONDS).
double DeathSceneController::_skull_hold_seconds() {
    if (Engine::is_editor_hint()) {
        return SKULL_HOLD_SECONDS;
    }
    double seconds = OriginalAudioController::shared_death_screen_music_seconds();
    return seconds > 0.0 ? seconds : SKULL_HOLD_SECONDS;
}

void DeathSceneController::_start_skull_hold_timer() {
    if (Engine::is_editor_hint()) {
        return;
    }
    _skull_hold_timer = make<Timer>();
    _skull_hold_timer->wait_time = _skull_hold_seconds();
    _skull_hold_timer->one_shot = true;
    _skull_hold_timer->timeout.connect(method(this, &DeathSceneController::confirm_continue, "confirm_continue"_s));
    add_child(_skull_hold_timer);
    _skull_hold_timer->start();
}

// Oeffentlich fuer Tests (simuliert den automatischen Ablauf des
// Haltetimers ohne echte Wartezeit). Original: vollautomatische Rueckkehr
// zum Startmenue, kein zweiter Tastendruck noetig (live bestaetigt).
void DeathSceneController::confirm_continue() {
    // Die Musik endet mit dem Bildschirm -- im Original laedt Z. 610 das
    // naechste Programm, der SID verstummt dabei.
    if (!Engine::is_editor_hint()) {
        OriginalAudioController::stop_shared_music();
    }
    if (_continue_emitted) {
        return;
    }
    _continue_emitted = true;
    _awaiting_input = false;
    continue_requested.emit();
}

void DeathSceneController::_consume_input() {
    Ref<Viewport> viewport = get_viewport();
    if (viewport != nullptr) {
        viewport->set_input_as_handled();
    }
}

Ref<GameStateData> DeathSceneController::_get_game_state() {
    Ref<SceneTree> tree = cast<SceneTree>(Engine::get_main_loop());
    if (tree == nullptr) {
        return nullptr;
    }
    return cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
}

static const ClassBinder<DeathSceneController> binder_DeathSceneController(
    "DeathSceneController", "res://scripts/death/death_scene_controller.gd", [](ClassInfo& c) {
        c.field("_ingame_screen", &DeathSceneController::_ingame_screen);
        c.field("_cause_label", &DeathSceneController::_cause_label);
        c.method("_get_game_state", &DeathSceneController::_get_game_state);
    });

}  // namespace ddd
