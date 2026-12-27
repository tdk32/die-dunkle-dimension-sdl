#include "game/boot/original_intro_dissolve.h"

namespace ddd {

const Ref<Shader>& OriginalIntroDissolve::SHADER() {
    static const Ref<Shader> value = preload<Shader>("res://scripts/boot/original_intro_dissolve.gdshader"_s);
    return value;
}

Ref<Texture2D>& OriginalIntroDissolve::_order_in() {
    static Ref<Texture2D> value = nullptr;
    return value;
}

Ref<Texture2D>& OriginalIntroDissolve::_order_out() {
    static Ref<Texture2D> value = nullptr;
    return value;
}

// In welchem Schritt jedes Pixel gesetzt (`leaving` = geloescht) wird.
PackedInt32Array OriginalIntroDissolve::step_numbers(bool leaving) {
    PackedInt32Array steps;
    steps.resize(SIZE.x * SIZE.y);
    steps.fill(-1);
    for (Int step = 0; step < STEPS; ++step) {
        // Aufbau: Masken $03, $0C, $30, $C0, leer. Abbau: voll, dann dieselben.
        Int shift = imod(step, MASK_PERIOD) - (leaving ? 1 : 0);
        Int address = imod(step * BYTE_STRIDE, BITMAP_BYTES);
        if (shift < 0 || shift > 3 || address >= VISIBLE_BYTES) {
            continue;
        }
        Int cell = address / 8;
        Int y = cell / 40 * 8 + address % 8;
        Int index = y * SIZE.x + cell % 40 * 4 + 3 - shift;
        if (steps[index] < 0) {
            steps.set(index, step);
        }
    }
    return steps;
}

Ref<Texture2D> OriginalIntroDissolve::_order_texture(bool leaving) {
    PackedInt32Array numbers = step_numbers(leaving);
    PackedFloat32Array values;
    values.resize(numbers.size());
    for (Int index = 0, index_end = numbers.size(); index < index_end; ++index) {
        values.set(index, double(numbers[index]) / STEPS);
    }
    return ImageTexture::create_from_image(Image::create_from_data(SIZE.x, SIZE.y, false, Image::FORMAT_RF, values.to_byte_array()));
}

bool OriginalIntroDissolve::is_running() {
    return _running;
}

// Vor dem ersten Punkt bleibt der Schirm `lead` Sekunden schwarz: `$1207`
// kopiert die Farben bei abgeschaltetem Bild.
void OriginalIntroDissolve::start_in(Ref<CanvasItem> target, Color empty_color, double lead, double duration) {
    if (_order_in() == nullptr) {
        _order_in() = _order_texture(false);
    }
    _start(target, _order_in(), false, empty_color, lead, duration);
}

void OriginalIntroDissolve::start_out(Ref<CanvasItem> target, Color empty_color, double duration) {
    if (_order_out() == nullptr) {
        _order_out() = _order_texture(true);
    }
    _start(target, _order_out(), true, empty_color, 0.0, duration);
}

void OriginalIntroDissolve::_start(
    Ref<CanvasItem> target, Ref<Texture2D> order, bool leaving, Color empty_color, double lead, double duration) {
    stop();
    _target = target;
    _material = make<ShaderMaterial>();
    _material->shader = SHADER();
    _material->set_shader_parameter("step_order"_s, order);
    _material->set_shader_parameter("leaving"_s, leaving);
    _material->set_shader_parameter("empty_color"_s, empty_color);
    _target->material = _material;
    _elapsed = 0.0;
    _lead = lead;
    _duration = duration;
    _running = true;
    _apply();
}

void OriginalIntroDissolve::_process(double delta) {
    if (!_running) {
        return;
    }
    _elapsed += delta;
    if (_elapsed >= _lead + _duration) {
        complete();
        return;
    }
    _apply();
}

void OriginalIntroDissolve::_apply() {
    _material->set_shader_parameter("dark"_s, _elapsed < _lead);
    _material->set_shader_parameter("progress"_s, clampf((_elapsed - _lead) / _duration, 0.0, 1.0));
}

// Beendet die Blende sofort und meldet das Ende.
void OriginalIntroDissolve::complete() {
    if (!_running) {
        return;
    }
    stop();
    finished.emit();
}

void OriginalIntroDissolve::stop() {
    _running = false;
    if (_target != nullptr) {
        _target->material = nullptr;
    }
    _target = nullptr;
}

static const ClassBinder<OriginalIntroDissolve> binder_OriginalIntroDissolve(
    "OriginalIntroDissolve", "res://scripts/boot/original_intro_dissolve.gd",
    [](ClassInfo& c) { c.method("_start", &OriginalIntroDissolve::_start); });

}  // namespace ddd
