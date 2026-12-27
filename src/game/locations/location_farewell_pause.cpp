#include "game/locations/location_farewell_pause.h"

namespace ddd {

// Wechselt nach der Pause die Szene, sofern `scene` dann noch die laufende
// Szene ist. In Tests ist sie nur ein Kindknoten, dort geschieht nichts.
Task<void> LocationFarewellPause::change_scene_after_pause(Ref<Node> scene, String scene_path) {
    Ref<SceneTree> tree = scene->is_inside_tree() ? scene->get_tree() : Ref<SceneTree>(nullptr);
    if (tree == nullptr || tree->current_scene != scene) {
        co_return;
    }
    co_await tree->create_timer(SECONDS)->timeout;
    if (is_instance_valid(scene) && tree->current_scene == scene) {
        tree->change_scene_to_file(scene_path);
    }
}

static const ClassBinder<LocationFarewellPause> binder_LocationFarewellPause(
    "LocationFarewellPause", "res://scripts/locations/location_farewell_pause.gd", [](ClassInfo&) {

    });

}  // namespace ddd
