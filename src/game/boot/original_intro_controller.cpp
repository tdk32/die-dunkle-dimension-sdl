#include "game/boot/original_intro_controller.h"

#include "game/audio/original_audio_controller.h"
#include "game/boot/original_intro_catalog.h"
#include "game/boot/original_intro_dissolve.h"
#include "game/boot/original_intro_phase.h"
#include "game/boot/original_intro_ring_logo.h"
#include "game/boot/original_intro_scroller.h"
#include "game/boot/original_intro_sparkle_star.h"
#include "game/boot/original_intro_state.h"
#include "game/boot/original_intro_twinkle_star.h"
#include "game/core/display_mode_toggle.h"
#include "game/core/original_timing.h"
#include "game/ui/ddd_bitmap_label.h"

namespace ddd {

OriginalIntroController::OriginalIntroController() {
    target_scene_path = BOOT_SCENE_PATH;
    state = OriginalIntroState::State::SHOWING_PHASE;
}

void OriginalIntroController::_onready() {
    Control::_onready();
    _phase_label = cast<DddBitmapLabel>(get_node_or_null("PhaseLabel"_s));
    _background = cast<ColorRect>(get_node_or_null("Background"_s));
    _background_graphic = cast<TextureRect>(get_node_or_null("BackgroundGraphic"_s));
    _overlay_graphic = cast<TextureRect>(get_node_or_null("OverlayGraphic"_s));
    _delayed_graphic = cast<TextureRect>(get_node_or_null("DelayedGraphic"_s));
    _scroller = cast<OriginalIntroScroller>(get_node_or_null("Scroller"_s));
    _stage2_timer = cast<Timer>(get_node_or_null("Stage2Timer"_s));
    _overlay_reveal_timer = cast<Timer>(get_node_or_null("OverlayRevealTimer"_s));
    _overlay_cycle_timer = cast<Timer>(get_node_or_null("OverlayCycleTimer"_s));
    _twinkle_star = cast<OriginalIntroTwinkleStar>(get_node_or_null("TwinkleStar"_s));
    _sparkle_star = cast<OriginalIntroSparkleStar>(get_node_or_null("SparkleStar"_s));
    _ring_logo = cast<OriginalIntroRingLogo>(get_node_or_null("RingLogo"_s));
    _ring_timer = cast<Timer>(get_node_or_null("DelayedCycleTimer"_s));
    _auto_advance_timer = cast<Timer>(get_node_or_null("AutoAdvanceTimer"_s));
    _reveal_graphic = cast<TextureRect>(get_node_or_null("RevealGraphic"_s));
    _reveal_step_timer = cast<Timer>(get_node_or_null("RevealStepTimer"_s));
}

void OriginalIntroController::_ready() {
    if (_background != nullptr) {
        _background->color = Color::BLACK;
    }
    phases = OriginalIntroCatalog::build_phases();
    current_phase_index = 0;
    state = OriginalIntroState::State::SHOWING_PHASE;
    // Anders als z.B. IngameScreens Cursor-Timer (siehe dortige Doku)
    // bewusst OHNE Engine.is_editor_hint()-Schutz erzeugt: ein
    // AudioStreamPlayer ohne Autoplay hat keine Editor-Vorschau-
    // Nebenwirkung (spielt nur auf expliziten play_music()-Aufruf), muss
    // aber fuer Tests und Laufzeit gleichermassen existieren.
    // Bleibt bewusst ein EIGENER Controller, obwohl es seit A4 das Autoload
    // `OriginalAudio` gibt.
    //
    // Das Autoload existiert, um den Renderzwischenspeicher der
    // synthetisierten Effekte zu teilen -- das Intro spielt aber keine
    // Effekte, sondern ein fertiges Musikstueck. Es haette davon nichts, und
    // es zahlte den Preis: `music_state` ist Zustand, und ein Singleton traegt
    // ihn ueber Szenen- UND Testgrenzen hinweg. Genau daran ist der erste
    // Umstellungsversuch aufgefallen -- `test_no_music_requested_before_title_
    // picture` fand die `current_audio_id` einer frueheren Suite vor.
    audio_controller = cast<OriginalAudioController>(get_node_or_null("OriginalAudioController"_s));
    if (audio_controller == nullptr) {
        audio_controller = make<OriginalAudioController>();
        audio_controller->name = "OriginalAudioController"_s;
        add_child(audio_controller);
    }
    if (_stage2_timer != nullptr
        && !_stage2_timer->timeout.is_connected(
            method(this, &OriginalIntroController::_on_stage2_timer_timeout, "_on_stage2_timer_timeout"_s))) {
        _stage2_timer->one_shot = true;
        _stage2_timer->timeout.connect(method(this, &OriginalIntroController::_on_stage2_timer_timeout, "_on_stage2_timer_timeout"_s));
    }
    if (_overlay_reveal_timer != nullptr
        && !_overlay_reveal_timer->timeout.is_connected(
            method(this, &OriginalIntroController::_on_overlay_reveal_timer_timeout, "_on_overlay_reveal_timer_timeout"_s))) {
        _overlay_reveal_timer->one_shot = true;
        _overlay_reveal_timer->timeout.connect(
            method(this, &OriginalIntroController::_on_overlay_reveal_timer_timeout, "_on_overlay_reveal_timer_timeout"_s));
    }
    if (_overlay_cycle_timer != nullptr
        && !_overlay_cycle_timer->timeout.is_connected(
            method(this, &OriginalIntroController::_on_overlay_cycle_timer_timeout, "_on_overlay_cycle_timer_timeout"_s))) {
        _overlay_cycle_timer->one_shot = false;
        _overlay_cycle_timer->timeout.connect(
            method(this, &OriginalIntroController::_on_overlay_cycle_timer_timeout, "_on_overlay_cycle_timer_timeout"_s));
    }
    if (_ring_timer != nullptr && _ring_logo != nullptr
        && !_ring_timer->timeout.is_connected(method(_ring_logo, &OriginalIntroRingLogo::advance, "advance"_s))) {
        _ring_timer->one_shot = false;
        _ring_timer->timeout.connect(method(_ring_logo, &OriginalIntroRingLogo::advance, "advance"_s));
    }
    if (_auto_advance_timer != nullptr
        && !_auto_advance_timer->timeout.is_connected(
            method(this, &OriginalIntroController::_on_auto_advance_timer_timeout, "_on_auto_advance_timer_timeout"_s))) {
        _auto_advance_timer->one_shot = true;
        _auto_advance_timer->timeout.connect(
            method(this, &OriginalIntroController::_on_auto_advance_timer_timeout, "_on_auto_advance_timer_timeout"_s));
    }
    if (_reveal_step_timer != nullptr
        && !_reveal_step_timer->timeout.is_connected(
            method(this, &OriginalIntroController::_on_reveal_step_timer_timeout, "_on_reveal_step_timer_timeout"_s))) {
        _reveal_step_timer->one_shot = false;
        _reveal_step_timer->timeout.connect(
            method(this, &OriginalIntroController::_on_reveal_step_timer_timeout, "_on_reveal_step_timer_timeout"_s));
    }
    _dissolve = make<OriginalIntroDissolve>();
    _dissolve->name = "Dissolve"_s;
    add_child(_dissolve);
    _dissolve->finished.connect(method(this, &OriginalIntroController::_on_dissolve_finished, "_on_dissolve_finished"_s));
    if (!phases.is_empty()) {
        _show_current_phase();
    }
}

void OriginalIntroController::_process(double _delta) {
    if (Engine::is_editor_hint()) {
        return;
    }
    hold_scroll_text(Input::is_key_pressed(KEY_SHIFT) || Input::is_key_pressed(KEY_CTRL));
}

// SHIFT haelt die G64-Laufschrift an, der Funkelstern flackert solange.
void OriginalIntroController::hold_scroll_text(bool held) {
    Ref<OriginalIntroPhase> phase = get_current_phase();
    if (_scroller == nullptr || phase == nullptr) {
        return;
    }
    bool frozen = held && phase->scroll_freezes_on_shift;
    if (frozen == _scroller->frozen) {
        return;
    }
    _scroller->frozen = frozen;
    if (_sparkle_star != nullptr) {
        _sparkle_star->flickering = frozen;
    }
    if (!frozen && _key_waiting) {
        _key_waiting = false;
        _leave_phase();
    }
}

Ref<OriginalIntroPhase> OriginalIntroController::get_current_phase() {
    if (current_phase_index < 0 || current_phase_index >= phases.size()) {
        return nullptr;
    }
    return phases[current_phase_index];
}

void OriginalIntroController::_show_current_phase() {
    Ref<OriginalIntroPhase> phase = get_current_phase();
    if (phase == nullptr) {
        return;
    }
    // Pixelgenaue Live-VICE-Grafik ersetzt den generischen Textlabel-
    // Fallback fuer diese Phase (Text ist bereits Teil der Zeichen-RAM-
    // Grafik, siehe docs/original_intro_gdg_logo_presents_screen_analysis.md)
    // -- fuer Phasen ohne extrahierte Grafik bleibt der bisherige reine
    // Textfallback aktiv.
    // Ein Phasenwechsel raeumt einen laufenden Kasten-Reveal ab -- sonst
    // bliebe eine schwarze Abdeckung ueber dem naechsten Bild stehen.
    _stop_box_reveal();
    _leaving = false;
    if (_dissolve != nullptr) {
        _dissolve->stop();
    }
    bool has_graphic = !phase->background_graphic_path.is_empty();
    if (_phase_label != nullptr) {
        _phase_label->visible = !has_graphic;
        _phase_label->set_text("\n"_s.join(PackedStringArray(phase->display_lines)));
    }
    if (_background_graphic != nullptr) {
        _background_graphic->visible = has_graphic;
        _background_graphic->texture = has_graphic ? cast<Texture2D>(load(phase->background_graphic_path)) : Ref<Texture2D>(nullptr);
    }
    // Overlay-Ebene (Dreieck) kann verzoegert erscheinen (siehe
    // OriginalIntroPhase.overlay_delay_sec, Original-Befund: Sprites noch
    // deaktiviert, waehrend der Text schon fast fertig getippt war).
    // Textur/Position werden immer sofort vorbereitet, nur `visible`
    // folgt der Verzoegerung.
    if (_overlay_reveal_timer != nullptr) {
        _overlay_reveal_timer->stop();
    }
    if (_overlay_graphic != nullptr) {
        bool has_overlay = !phase->overlay_graphic_path.is_empty();
        if (has_overlay) {
            _overlay_graphic->texture = cast<Texture2D>(load(phase->overlay_graphic_path));
            _overlay_graphic->position = Vector2(phase->overlay_position);
            _overlay_graphic->set_size(_overlay_graphic->texture != nullptr ? _overlay_graphic->texture->get_size() : Vector2::ZERO);
            if (phase->overlay_delay_sec > 0.0 && _overlay_reveal_timer != nullptr) {
                _overlay_graphic->visible = false;
                _overlay_reveal_timer->wait_time = phase->overlay_delay_sec;
                _overlay_reveal_timer->start();
            } else {
                _overlay_graphic->visible = true;
            }
        } else {
            _overlay_graphic->visible = false;
            _overlay_graphic->texture = nullptr;
        }
    }
    // Farbrotationszyklus des Overlays (siehe
    // OriginalIntroPhase.overlay_color_cycle_paths): 3 vorgerenderte Frames
    // im Timer-Takt durchgeschaltet, analog zur Wasser-/Lava-Animation.
    if (_overlay_cycle_timer != nullptr) {
        _overlay_cycle_timer->stop();
    }
    _overlay_cycle_frames = phase->overlay_color_cycle_paths;
    _overlay_cycle_index = 0;
    // Zweistufiger Logoaufbau (siehe OriginalIntroPhase.delayed_graphic_path):
    // Stufe 2 startet unsichtbar und wird erst nach delayed_graphic_delay_sec
    // eingeblendet. Ein laufender Timer aus der vorherigen Phase wird
    // gestoppt, damit ein schneller Sprung (z.B. via _advance() im Test)
    // keine verspaetete Grafik in einer bereits verlassenen Phase zeigt.
    if (_stage2_timer != nullptr) {
        _stage2_timer->stop();
    }
    if (_ring_timer != nullptr) {
        _ring_timer->stop();
    }
    if (_ring_logo != nullptr) {
        _ring_logo->visible = false;
    }
    if (_delayed_graphic != nullptr) {
        _delayed_graphic->visible = false;
        _delayed_graphic->texture = nullptr;
        bool has_delayed = !phase->delayed_graphic_path.is_empty();
        if (has_delayed && _stage2_timer != nullptr) {
            _stage2_timer->wait_time = maxf(phase->delayed_graphic_delay_sec, 0.001);
            _stage2_timer->start();
        }
    }
    if (_scroller != nullptr) {
        _scroller->visible = !phase->scroll_text.is_empty();
        // Font zuerst, dann Text: der Setter von font_atlas_path wirft den
        // geladenen Font weg, der Text setzt den Zeichenoffset zurueck.
        _scroller->set_font_atlas_path(phase->scroll_font_atlas_path);
        _scroller->set_font_json_path(phase->scroll_font_json_path);
        _scroller->glyph_horizontal_scale = phase->scroll_glyph_horizontal_scale;
        _scroller->glyph_spacing = phase->scroll_glyph_spacing;
        _scroller->lead_in_pixels = phase->scroll_lead_in_pixels;
        _scroller->color_cycle = phase->scroll_color_cycle;
        _scroller->base_color = phase->scroll_base_color;
        _scroller->set_text(phase->scroll_text);
        _scroller->position = Vector2(phase->scroll_position);
        _scroller->pixels_per_second = phase->scroll_pixels_per_second;
    }
    if (_twinkle_star != nullptr) {
        _twinkle_star->visible = false;
        _twinkle_star->stop();
    }
    // Aufblitzender Sprite-Stern der G64-Introengine (siehe
    // OriginalIntroSparkleStar) -- gleiche Behandlung, anderer Effekt und
    // andere Phase.
    if (_sparkle_star != nullptr) {
        _sparkle_star->visible = phase->g64_sparkle_star_enabled;
        if (phase->g64_sparkle_star_enabled) {
            _sparkle_star->start();
        } else {
            _sparkle_star->stop();
        }
    }
    if (!phase->music_audio_id.is_empty() && audio_controller != nullptr) {
        audio_controller->play_music(phase->music_audio_id);
    }
    // Fest terminierte Phase (siehe OriginalIntroPhase.auto_advance_delay_sec):
    // schaltet nach der hinterlegten Echtzeit selbststaendig weiter (oder
    // startet zuerst die Enthuellungssequenz, siehe unten), auch ohne
    // RETURN/SPACE. Ein laufender Timer aus der vorherigen Phase wird
    // zuerst gestoppt (gleiches Muster wie die anderen Phasen-Timer oben).
    if (_auto_advance_timer != nullptr) {
        _auto_advance_timer->stop();
        if (phase->auto_advance_delay_sec > 0.0) {
            _auto_advance_timer->wait_time = phase->auto_advance_delay_sec;
            _auto_advance_timer->start();
        }
    }
    // Textenthuellungssequenz (siehe OriginalIntroPhase.reveal_sequence_paths):
    // Frames werden nur vorbereitet, das eigentliche Abspielen startet erst
    // in _on_auto_advance_timer_timeout(). Ein laufender Sequenz-Timer aus
    // der vorherigen Phase wird zuerst gestoppt.
    if (_reveal_step_timer != nullptr) {
        _reveal_step_timer->stop();
    }
    _reveal_frames = phase->reveal_sequence_paths;
    _reveal_index = -1;
    if (_reveal_graphic != nullptr) {
        _reveal_graphic->visible = false;
        _reveal_graphic->texture = nullptr;
        _reveal_graphic->position = Vector2(phase->reveal_sequence_position);
    }
    if (phase->dissolve_in_seconds > 0.0 && _dissolve != nullptr && _background_graphic != nullptr) {
        _hide_moving_parts();
        _dissolve->start_in(
            _background_graphic, phase->dissolve_empty_color, OriginalTiming::G64_DISSOLVE_BLACK_SECONDS, phase->dissolve_in_seconds);
    } else if (_scroller != nullptr) {
        _scroller->set_process(phase->delayed_graphic_path.is_empty());
    }
}

void OriginalIntroController::_on_overlay_reveal_timer_timeout() {
    if (_overlay_graphic != nullptr && _overlay_graphic->texture != nullptr) {
        _overlay_graphic->visible = true;
    }
}

void OriginalIntroController::_on_stage2_timer_timeout() {
    Ref<OriginalIntroPhase> phase = get_current_phase();
    if (phase == nullptr || phase->delayed_graphic_path.is_empty() || _delayed_graphic == nullptr) {
        return;
    }
    _delayed_graphic->texture = cast<Texture2D>(load(phase->delayed_graphic_path));
    _delayed_graphic->visible = true;
    _start_logo_loop(phase);
}

// Der erste Durchlauf der Hauptschleife `$3C2D`: `$3C25` setzt alle Zaehler auf 1,
// jede Bewegung macht also ihren ersten Schritt sofort und dann im eigenen Takt.
void OriginalIntroController::_start_logo_loop(Ref<OriginalIntroPhase> phase) {
    start_box_reveal(phase);
    _step_box_reveal();
    if (phase->ring_logo_enabled && _ring_logo != nullptr && _ring_timer != nullptr) {
        _ring_logo->visible = true;
        _ring_logo->restart();
        _ring_logo->advance();
        _ring_timer->wait_time = phase->ring_logo_interval_sec;
        _ring_timer->start();
    }
    if (!_overlay_cycle_frames.is_empty() && _overlay_cycle_timer != nullptr) {
        _on_overlay_cycle_timer_timeout();
        _overlay_cycle_timer->wait_time = maxf(phase->overlay_color_cycle_interval_sec, 0.001);
        _overlay_cycle_timer->start();
    }
    if (phase->dynamic_star_enabled && _twinkle_star != nullptr) {
        _twinkle_star->visible = true;
        _twinkle_star->start();
    }
    if (_scroller != nullptr) {
        _scroller->set_process(true);
    }
}

// Der Farb-Reveal des Kastentextes (`ddd.dcod.prg` Routine `$3B89`).
//
// Das Original zeichnet den Kastentext von Anfang an ins Bildschirm-RAM,
// faerbt ihn aber schwarz -- unsichtbar. Erst `$3B89` schiebt Hellblau
// (Index 14, `POKE20576,14`) in die MITTE der drei Farb-RAM-Zeilen 9-11 und
// laesst es nach beiden Seiten wandern: Zellen 0-15 ruecken nach links,
// Zellen 16-31 nach rechts, und die frei werdende Mittelzelle bekommt den
// neuen Wert. Nach 16 Schritten ist die ganze Zeile hellblau.
//
// Der Nachbau ist deshalb eine **Blende**, kein Bildwechsel: der Kasten ist
// im Bild bereits vorhanden, zwei schwarze Rechtecke decken ihn ab und
// weichen von der Mitte nach aussen. Schwarz ist dabei nicht willkuerlich,
// sondern genau die Originalfarbe des unsichtbaren Zustands.
//
// `phase.box_reveal_steps <= 0` schaltet den Reveal ab -- alle anderen
// Phasen laufen unveraendert.
void OriginalIntroController::start_box_reveal(Ref<OriginalIntroPhase> phase) {
    _stop_box_reveal();
    if (phase == nullptr || phase->box_reveal_steps <= 0) {
        return;
    }
    if (phase->box_reveal_region.size.x <= 0 || phase->box_reveal_region.size.y <= 0) {
        return;
    }
    _ensure_box_covers();
    _box_reveal_step = 0;
    _apply_box_reveal(phase->box_reveal_region, phase->box_reveal_steps, _box_reveal_step);
    if (_box_reveal_timer != nullptr) {
        _box_reveal_timer->wait_time = maxf(phase->box_reveal_step_sec, 0.001);
        _box_reveal_timer->start();
    }
}

// Ein Schritt: die beiden Abdeckungen werden je um eine Zellenbreite
// schmaler. Beim letzten Schritt verschwinden sie ganz.
void OriginalIntroController::_step_box_reveal() {
    Ref<OriginalIntroPhase> phase = get_current_phase();
    if (phase == nullptr || _box_reveal_step < 0) {
        _stop_box_reveal();
        return;
    }
    _box_reveal_step += 1;
    _apply_box_reveal(phase->box_reveal_region, phase->box_reveal_steps, _box_reveal_step);
    if (_box_reveal_step >= phase->box_reveal_steps) {
        _stop_box_reveal();
    }
}

// Sichtbar ist nach `step` Schritten der mittlere Teil des Bereichs:
// `step` Zellen nach links und `step` nach rechts. Abgedeckt bleibt der
// Rest. Bei `step = 0` ist alles abgedeckt, bei `step = steps` nichts mehr.
void OriginalIntroController::_apply_box_reveal(Rect2i region, Int steps, Int step) {
    if (_box_cover_left == nullptr || _box_cover_right == nullptr || steps <= 0) {
        return;
    }
    double half = double(region.size.x) * 0.5;
    double revealed = half * (double(clampi(step, 0, steps)) / double(steps));
    double centre = double(region.position.x) + half;
    double left_width = maxf(half - revealed, 0.0);
    _box_cover_left->position = Vector2(double(region.position.x), double(region.position.y));
    _box_cover_left->set_size(Vector2(left_width, double(region.size.y)));
    _box_cover_right->position = Vector2(centre + revealed, double(region.position.y));
    _box_cover_right->set_size(Vector2(left_width, double(region.size.y)));
    bool visible_covers = left_width > 0.0;
    _box_cover_left->visible = visible_covers;
    _box_cover_right->visible = visible_covers;
}

void OriginalIntroController::_stop_box_reveal() {
    _box_reveal_step = -1;
    if (_box_reveal_timer != nullptr) {
        _box_reveal_timer->stop();
    }
    if (_box_cover_left != nullptr) {
        _box_cover_left->visible = false;
    }
    if (_box_cover_right != nullptr) {
        _box_cover_right->visible = false;
    }
}

// Erzeugt Abdeckungen und Schrittuhr bei der ersten Nutzung. Die
// Abdeckungen kommen als LETZTE Kinder dazu und liegen damit ueber der
// verzoegerten Grafik.
void OriginalIntroController::_ensure_box_covers() {
    if (_box_cover_left == nullptr) {
        _box_cover_left = make<ColorRect>();
        _box_cover_left->name = "BoxRevealCoverLeft"_s;
        _box_cover_left->color = Color::BLACK;
        _box_cover_left->mouse_filter = Control::MOUSE_FILTER_IGNORE;
        add_child(_box_cover_left);
    }
    if (_box_cover_right == nullptr) {
        _box_cover_right = make<ColorRect>();
        _box_cover_right->name = "BoxRevealCoverRight"_s;
        _box_cover_right->color = Color::BLACK;
        _box_cover_right->mouse_filter = Control::MOUSE_FILTER_IGNORE;
        add_child(_box_cover_right);
    }
    if (_box_reveal_timer == nullptr) {
        _box_reveal_timer = make<Timer>();
        _box_reveal_timer->name = "BoxRevealTimer"_s;
        _box_reveal_timer->one_shot = false;
        _box_reveal_timer->timeout.connect(method(this, &OriginalIntroController::_step_box_reveal, "_step_box_reveal"_s));
        add_child(_box_reveal_timer);
    }
}

// Nur fuer Tests: der aktuelle Schritt (-1 = kein Reveal aktiv).
Int OriginalIntroController::get_box_reveal_step() {
    return _box_reveal_step;
}

// Nur fuer Tests: die beiden Abdeckungen.
TypedArray<Ref<ColorRect>> OriginalIntroController::get_box_reveal_covers() {
    return array_of<Ref<ColorRect>>({_box_cover_left, _box_cover_right});
}

void OriginalIntroController::_on_overlay_cycle_timer_timeout() {
    if (_overlay_cycle_frames.is_empty() || _overlay_graphic == nullptr) {
        return;
    }
    _overlay_cycle_index = imod(_overlay_cycle_index + 1, _overlay_cycle_frames.size());
    _overlay_graphic->texture = cast<Texture2D>(load(_overlay_cycle_frames[_overlay_cycle_index]));
}

void OriginalIntroController::_on_auto_advance_timer_timeout() {
    if (finish_started) {
        return;
    }
    if (!_reveal_frames.is_empty() && _reveal_step_timer != nullptr) {
        Ref<OriginalIntroPhase> phase = get_current_phase();
        _reveal_index = 0;
        _show_reveal_frame(_reveal_index);
        _reveal_step_timer->wait_time = phase != nullptr ? maxf(phase->reveal_sequence_frame_interval_sec, 0.001) : 0.001;
        _reveal_step_timer->start();
        return;
    }
    _advance();
}

void OriginalIntroController::_show_reveal_frame(Int index) {
    if (_reveal_graphic == nullptr || index < 0 || index >= _reveal_frames.size()) {
        return;
    }
    _reveal_graphic->texture = cast<Texture2D>(load(_reveal_frames[index]));
    _reveal_graphic->set_size(_reveal_graphic->texture != nullptr ? _reveal_graphic->texture->get_size() : Vector2::ZERO);
    _reveal_graphic->visible = true;
}

// Die Enthuellungssequenz laeuft EINMAL durch alle Frames und stoppt auf
// dem letzten (kein Loop wie beim Ring-/Dreieck-Farbzyklus) -- danach
// erst wird die eigentliche Phase gewechselt.
void OriginalIntroController::_on_reveal_step_timer_timeout() {
    _reveal_index += 1;
    if (_reveal_index < _reveal_frames.size()) {
        _show_reveal_frame(_reveal_index);
        return;
    }
    _reveal_step_timer->stop();
    if (!finish_started) {
        _advance();
    }
}

// Zentraler Eingabegate (Stufe 18): jede konsumierte Eingabe bringt genau
// eine Phase weiter, niemals mehrere auf einmal (kein Key-Repeat-
// Ueberspringen, `echo`-Events werden verworfen).
void OriginalIntroController::_unhandled_input(Ref<InputEvent> event) {
    if (finish_started) {
        return;
    }
    if (!_is_skip_input(event)) {
        return;
    }
    Ref<OriginalIntroPhase> phase = get_current_phase();
    if (phase == nullptr || !phase->skippable) {
        return;
    }
    _consume_input();
    if (_scroller != nullptr && _scroller->frozen) {
        _key_waiting = true;
        return;
    }
    _leave_phase();
}

// Ein Tastendruck verlaesst das Bild. Die G64-Bilder loesen sich dabei auf, ohne
// Schrift, Stern und Musik (`ddd.dbas` Z. 20/40). Waehrend einer Blende nimmt das
// Original keine Taste an; der Port beendet sie dann sofort.
void OriginalIntroController::_leave_phase() {
    if (_dissolve != nullptr && _dissolve->is_running()) {
        _dissolve->complete();
        return;
    }
    Ref<OriginalIntroPhase> phase = get_current_phase();
    if (phase == nullptr || phase->dissolve_out_seconds <= 0.0 || _dissolve == nullptr) {
        _advance();
        return;
    }
    _leaving = true;
    _hide_moving_parts();
    if (audio_controller != nullptr) {
        audio_controller->stop_music();
    }
    _dissolve->start_out(_background_graphic, phase->dissolve_empty_color, phase->dissolve_out_seconds);
}

void OriginalIntroController::_on_dissolve_finished() {
    if (_leaving) {
        _leaving = false;
        _advance();
        return;
    }
    _show_moving_parts(get_current_phase());
}

void OriginalIntroController::_hide_moving_parts() {
    if (_scroller != nullptr) {
        _scroller->visible = false;
        _scroller->set_process(false);
    }
    if (_sparkle_star != nullptr) {
        _sparkle_star->visible = false;
        _sparkle_star->stop();
    }
}

// Laufschrift und Funkelstern beginnen erst, wenn das Bild steht (`SYS4892`).
void OriginalIntroController::_show_moving_parts(Ref<OriginalIntroPhase> phase) {
    if (phase == nullptr) {
        return;
    }
    if (_scroller != nullptr) {
        _scroller->visible = !phase->scroll_text.is_empty();
        _scroller->set_text(phase->scroll_text);
        _scroller->set_process(true);
    }
    if (_sparkle_star != nullptr && phase->g64_sparkle_star_enabled) {
        _sparkle_star->visible = true;
        _sparkle_star->start();
    }
}

const TypedArray<Int>& OriginalIntroController::KEYS_WITHOUT_CHARACTER() {
    static const TypedArray<Int> value = array_of<Int>(
        {KEY_SHIFT, KEY_CTRL, KEY_ALT, KEY_META, KEY_CAPSLOCK, KEY_NUMLOCK, KEY_SCROLLLOCK, KEY_PRINT, KEY_PAUSE,
         DisplayModeToggle::TOGGLE_KEY});
    return value;
}

bool OriginalIntroController::_is_skip_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    if (key_event->alt_pressed || key_event->meta_pressed) {
        return false;
    }
    return !KEYS_WITHOUT_CHARACTER().has(key_event->keycode) && !KEYS_WITHOUT_CHARACTER().has(key_event->physical_keycode);
}

void OriginalIntroController::_consume_input() {
    Ref<Viewport> viewport = get_viewport();
    if (viewport != nullptr) {
        viewport->set_input_as_handled();
    }
}

void OriginalIntroController::_advance() {
    Ref<OriginalIntroPhase> phase = get_current_phase();
    if (phase == nullptr) {
        return;
    }
    if (phase->is_final_phase) {
        finish_intro(RESULT_SKIPPED);
        return;
    }
    Int next_index = _index_of(phase->next_phase_id);
    if (next_index < 0) {
        finish_intro(RESULT_SKIPPED);
        return;
    }
    current_phase_index = next_index;
    _show_current_phase();
}

Int OriginalIntroController::_index_of(String phase_id) {
    for (Int i = 0, i_end = phases.size(); i < i_end; ++i) {
        if (phases[i]->phase_id == phase_id) {
            return i;
        }
    }
    return -1;
}

void OriginalIntroController::finish_intro(String reason) {
    if (finish_started) {
        return;
    }
    finish_started = true;
    finish_count += 1;
    finish_reason = reason;
    requested_target_scene_path = target_scene_path;
    state = OriginalIntroState::State::FINISHED;
    // Original-Befund (siehe docs/original_boot_intro_phase_inventory.md
    // Abschnitt 2): Introaudio ist an dieser Stelle bereits durch die
    // laufende Titelmusik belegt -- diese Klasse wechselt selbst nie die
    // Szene aus einer Audio-Methode heraus (Architekturregel), stoppt aber
    // die Musik hier zentral, damit sie nicht unkontrolliert in die
    // naechste Szene weiterlaeuft (siehe Stufe 19 fuer das Startmenue-
    // Verhalten, dort läuft dieselbe Musik ggf. weiter).
    if (audio_controller != nullptr) {
        audio_controller->stop_music();
    }
    intro_finished.emit(target_scene_path);
    if (change_scene_on_finish) {
        _change_to_target_scene();
    }
}

void OriginalIntroController::_change_to_target_scene() {
    if (is_inside_tree()) {
        get_tree()->change_scene_to_file(target_scene_path);
    }
}

static const ClassBinder<OriginalIntroController> binder_OriginalIntroController(
    "OriginalIntroController", "res://scripts/boot/original_intro_controller.gd", [](ClassInfo& c) {
        c.field("target_scene_path", &OriginalIntroController::target_scene_path);
        c.field("change_scene_on_finish", &OriginalIntroController::change_scene_on_finish);
        c.field("phases", &OriginalIntroController::phases);
        c.field("state", &OriginalIntroController::state);
    });

}  // namespace ddd
