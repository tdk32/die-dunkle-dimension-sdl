#include "game/boot/original_intro_twinkle_star.h"

namespace ddd {

OriginalIntroTwinkleStar::OriginalIntroTwinkleStar() {
    _rng = make<RandomNumberGenerator>();
}

const TypedArray<String>& OriginalIntroTwinkleStar::FRAME_PATHS() {
    static const TypedArray<String> value = array_of<String>(
        {"res://assets/intro/images/gdg_logo_presents_twinkle_1.png"_s, "res://assets/intro/images/gdg_logo_presents_twinkle_2.png"_s,
         "res://assets/intro/images/gdg_logo_presents_twinkle_3.png"_s, "res://assets/intro/images/gdg_logo_presents_twinkle_4.png"_s});
    return value;
}

void OriginalIntroTwinkleStar::_ready() {
    texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    for (String path : FRAME_PATHS()) {
        _frames.append(cast<Texture2D>(load(path)));
    }
    _free_rows = load_free_rows();
    _timer = make<Timer>();
    _timer->wait_time = TICK_INTERVAL_SEC;
    _timer->one_shot = false;
    add_child(_timer);
    _timer->timeout.connect(method(this, &OriginalIntroTwinkleStar::_on_tick, "_on_tick"_s));
}

void OriginalIntroTwinkleStar::start() {
    _frame_index = 0;
    if (_timer != nullptr) {
        _timer->start();
    }
    _on_tick();
}

void OriginalIntroTwinkleStar::stop() {
    if (_timer != nullptr) {
        _timer->stop();
    }
    _frame_index = 0;
    queue_redraw();
}

void OriginalIntroTwinkleStar::_on_tick() {
    _frame_index += 1;
    if (_frame_index == 1 && !try_cell(_rng->randi_range(0, SCREEN_BYTES - 1))) {
        _frame_index = 0;
    } else if (_frame_index > _frames.size()) {
        _frame_index = 0;
    }
    queue_redraw();
}

// Setzt den Stern in die Zelle, wenn sie leer ist.
bool OriginalIntroTwinkleStar::try_cell(Int offset) {
    Vector2i cell = Vector2i(imod(offset, COLUMNS), idiv(offset, COLUMNS));
    if (cell.y >= _free_rows.size() || to_string(_free_rows[cell.y])[cell.x] != "."_s) {
        return false;
    }
    _cell = cell;
    return true;
}

Array OriginalIntroTwinkleStar::load_free_rows() {
    Variant root = JSON::parse_string(FileAccess::get_file_as_string(FREE_CELLS_JSON_PATH));
    return is<Dictionary>(root) ? root.to<Dictionary>().get("rows"_s, Array()).to<Array>() : Array();
}

void OriginalIntroTwinkleStar::_draw() {
    if (_frame_index <= 0 || _frame_index > _frames.size()) {
        return;
    }
    Ref<Texture2D> texture = _frames[_frame_index - 1];
    if (texture == nullptr) {
        return;
    }
    Vector2 dest_position = Vector2(_cell * CELL_SIZE);
    draw_texture_rect(texture, Rect2(dest_position, Vector2(double(CELL_SIZE), double(CELL_SIZE))), false);
}

static const ClassBinder<OriginalIntroTwinkleStar> binder_OriginalIntroTwinkleStar(
    "OriginalIntroTwinkleStar", "res://scripts/boot/original_intro_twinkle_star.gd", [](ClassInfo& c) {
        c.field("_rng", &OriginalIntroTwinkleStar::_rng);
        c.method("start", &OriginalIntroTwinkleStar::start);
    });

}  // namespace ddd
