#include "game/vision/viewport_visibility.h"

namespace ddd {

bool ViewportVisibility::is_visible(Vector2i map_position) {
    return visible_positions.has(map_position);
}

Int ViewportVisibility::visible_count() {
    return visible_positions.size();
}

static const ClassBinder<ViewportVisibility> binder_ViewportVisibility(
    "ViewportVisibility", "res://scripts/vision/viewport_visibility.gd", [](ClassInfo&) {

    });

}  // namespace ddd
