#include "game/boot/start_menu_cursor.h"

#include "game/core/original_timing.h"

namespace ddd {

StartMenuCursor::StartMenuCursor() {
    frame_duration_seconds = OriginalTiming::ANIMATION_STEP_SECONDS;
}

void StartMenuCursor::set_frame_texture(Ref<Texture2D> value) {
    frame_texture = value;
    _rebuild_atlas();
}

void StartMenuCursor::set_frame_count(Int value) {
    frame_count = value;
    _rebuild_atlas();
}

void StartMenuCursor::set_frame_size(Vector2i value) {
    frame_size = value;
    _rebuild_atlas();
}

void StartMenuCursor::_ready() {
    texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    _rebuild_atlas();
}

void StartMenuCursor::_process(double delta) {
    if (frame_texture == nullptr || frame_count <= 1) {
        return;
    }
    _elapsed += delta;
    while (_elapsed >= frame_duration_seconds) {
        _elapsed -= frame_duration_seconds;
        advance_frame();
    }
}

Int StartMenuCursor::get_frame_index() {
    return _frame_index;
}

void StartMenuCursor::advance_frame() {
    _frame_index = imod(_frame_index + 1, maxi(frame_count, 1));
    _apply_frame();
}

void StartMenuCursor::_rebuild_atlas() {
    if (frame_texture == nullptr) {
        texture = nullptr;
        _atlas = nullptr;
        return;
    }
    _atlas = make<AtlasTexture>();
    _atlas->atlas = frame_texture;
    texture = _atlas;
    _apply_frame();
}

void StartMenuCursor::_apply_frame() {
    if (_atlas == nullptr) {
        return;
    }
    _atlas->region = Rect2(0.0, double(_frame_index * frame_size.y), double(frame_size.x), double(frame_size.y));
}

static const ClassBinder<StartMenuCursor> binder_StartMenuCursor(
    "StartMenuCursor", "res://scripts/boot/start_menu_cursor.gd", [](ClassInfo& c) {
        c.property(
            "frame_texture", [](Object* o) { return Variant(static_cast<StartMenuCursor*>(o)->frame_texture); },
            [](Object* o, const Variant& v) { static_cast<StartMenuCursor*>(o)->set_frame_texture(v.to<Texture2D>()); });
        c.property(
            "frame_count", [](Object* o) { return Variant(static_cast<StartMenuCursor*>(o)->frame_count); },
            [](Object* o, const Variant& v) { static_cast<StartMenuCursor*>(o)->set_frame_count(v.to<Int>()); });
        c.property(
            "frame_size", [](Object* o) { return Variant(static_cast<StartMenuCursor*>(o)->frame_size); },
            [](Object* o, const Variant& v) { static_cast<StartMenuCursor*>(o)->set_frame_size(v.to<Vector2i>()); });
        c.field("frame_duration_seconds", &StartMenuCursor::frame_duration_seconds);
    });

}  // namespace ddd
