#include "game/boot/original_intro_sparkle_star.h"

#include "game/core/original_timing.h"

namespace ddd {

OriginalIntroSparkleStar::OriginalIntroSparkleStar() {
    _rng = make<RandomNumberGenerator>();
}

const TypedArray<Int>& OriginalIntroSparkleStar::PHASE_FRAMES() {
    static const TypedArray<Int> value = array_of<Int>({4, 3, 2, 1, 0, 1, 2, 3, 4, -1});
    return value;
}

void OriginalIntroSparkleStar::_ready() {
    texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    clip_contents = true;
    _atlas = cast<Texture2D>(load(SPARKLE_ATLAS_PATH));
    _timer = make<Timer>();
    _timer->wait_time = OriginalTiming::G64_SPARKLE_PHASE_SECONDS;
    _timer->one_shot = false;
    add_child(_timer);
    _timer->timeout.connect(method(this, &OriginalIntroSparkleStar::_on_phase, "_on_phase"_s));
}

void OriginalIntroSparkleStar::_process(double delta) {
    if (!flickering || !visible) {
        return;
    }
    _flicker_elapsed += delta;
    if (_flicker_elapsed < FLICKER_STEP_SECONDS) {
        return;
    }
    _flicker_elapsed = fmodf(_flicker_elapsed, FLICKER_STEP_SECONDS);
    flicker_once();
}

void OriginalIntroSparkleStar::flicker_once() {
    _elapsed_seconds += FLICKER_STEP_SECONDS;
    _phase_index = _rng->randi_range(0, PHASE_FRAMES().size() - 1);
    _choose_position();
    queue_redraw();
}

void OriginalIntroSparkleStar::start() {
    _phase_index = 0;
    // Die Jiffy-Uhr steht beim Betreten des Bildschirms auf einem beliebigen
    // Wert -- der erste Stern erscheint im Original also nicht verlaesslich
    // bei Y = 0. Ein voller Uhrenumlauf sind 256 Ticks.
    _elapsed_seconds = _rng->randf() * (256.0 / JIFFY_HERTZ);
    _choose_position();
    if (_timer != nullptr) {
        _timer->start();
    }
    queue_redraw();
}

void OriginalIntroSparkleStar::stop() {
    if (_timer != nullptr) {
        _timer->stop();
    }
    _phase_index = PHASE_FRAMES().size() - 1;
    queue_redraw();
}

// Ein Phasenschritt -- im Original ein Ablauf des Vorteilers `$0EBF`.
void OriginalIntroSparkleStar::_on_phase() {
    _elapsed_seconds += OriginalTiming::G64_SPARKLE_PHASE_SECONDS;
    _phase_index += 1;
    if (_phase_index >= PHASE_FRAMES().size()) {
        _phase_index = 0;
        _choose_position();
    }
    queue_redraw();
}

// Die Positionsregeln des Originals (siehe Klassenkommentar).
void OriginalIntroSparkleStar::_choose_position() {
    Int raster = _rng->randi_range(0, PAL_RASTER_LINES - 1);
    Int x_low = raster & 0xFF;
    Int x = x_low + ((x_low & 0x01) != 0 ? 256 : 0);
    Int y = Int(_elapsed_seconds * JIFFY_HERTZ) & 0xFF;
    _position = Vector2i(x, y) - SPRITE_ORIGIN;
}

// Der aktuelle Atlasindex, -1 in der dunklen Phase. Oeffentlich, weil der
// Ablauf sonst nur ueber das gezeichnete Bild pruefbar waere.
Int OriginalIntroSparkleStar::current_frame() {
    if (_phase_index < 0 || _phase_index >= PHASE_FRAMES().size()) {
        return -1;
    }
    return PHASE_FRAMES()[_phase_index];
}

// Position der linken oberen Spriteecke im 320x200-Bild. Kann ausserhalb
// liegen -- dann zeigt das Original nichts, siehe Klassenkommentar.
Vector2i OriginalIntroSparkleStar::current_position() {
    return _position;
}

void OriginalIntroSparkleStar::_draw() {
    if (_atlas == nullptr) {
        return;
    }
    Int frame = current_frame();
    if (frame < 0) {
        return;
    }
    Rect2 source = Rect2(Vector2(double(frame * FRAME_WIDTH), 0.0), Vector2(double(FRAME_WIDTH), double(FRAME_HEIGHT)));
    Rect2 destination = Rect2(Vector2(_position), Vector2(double(FRAME_WIDTH), double(FRAME_HEIGHT)));
    draw_texture_rect_region(_atlas, destination, source);
}

static const ClassBinder<OriginalIntroSparkleStar> binder_OriginalIntroSparkleStar(
    "OriginalIntroSparkleStar", "res://scripts/boot/original_intro_sparkle_star.gd", [](ClassInfo& c) {
        c.field("_rng", &OriginalIntroSparkleStar::_rng);
        c.method("start", &OriginalIntroSparkleStar::start);
    });

}  // namespace ddd
