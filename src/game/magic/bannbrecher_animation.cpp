#include "game/magic/bannbrecher_animation.h"

#include "game/audio/original_audio_controller.h"
#include "game/ui/c64_palette.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

const TypedArray<Int>& BannbrecherAnimation::FADE_COLOR_INDICES() {
    static const TypedArray<Int> value = array_of<Int>({15, 12, 11, 0});
    return value;
}

// `lead_seconds`: so lange sucht das Original die Karte ab, bevor es blitzt.
// `tile_data`: Callable() -> TileData des Felses, bei jedem Schritt neu geholt.
// `step_seconds` <= 0 laesst alles ohne `await` durchlaufen. Rueckgabe
// `false`: der Ort wurde waehrenddessen verlassen.
Task<bool> BannbrecherAnimation::play(
    Ref<Node> owner, Ref<IngameScreen> screen, Callable tile_data, String sound_event_id, double lead_seconds, double step_seconds) {
    bool timed = step_seconds > 0.0;
    if (timed && !co_await _wait(owner, lead_seconds)) {
        co_return false;
    }
    OriginalAudioController::play_shared_event(sound_event_id);
    if (timed) {
        if (screen != nullptr) {
            screen->apply_screen_flash(C64Palette::BACKGROUND_REGISTER, FLASH_COLOR_INDEX);
        }
        if (!co_await _wait(owner, FLASH_SECONDS)) {
            co_return false;
        }
        if (screen != nullptr) {
            screen->reset_screen_flash();
        }
    }
    for (Int color_index : FADE_COLOR_INDICES()) {
        // Die Pause steht VOR der Farbe.
        if (timed && !co_await _wait(owner, step_seconds)) {
            co_return false;
        }
        Ref<TileData> tile = tile_data.call().to<TileData>();
        if (tile != nullptr) {
            tile->modulate = C64Palette::color(color_index);
        }
    }
    co_return true;
}

Task<bool> BannbrecherAnimation::_wait(Ref<Node> owner, double seconds) {
    if (!is_instance_valid(owner) || !owner->is_inside_tree()) {
        co_return false;
    }
    co_await owner->get_tree()->create_timer(seconds)->timeout;
    co_return is_instance_valid(owner) && owner->is_inside_tree();
}

static const ClassBinder<BannbrecherAnimation> binder_BannbrecherAnimation(
    "BannbrecherAnimation", "res://scripts/magic/bannbrecher_animation.gd", [](ClassInfo&) {

    });

}  // namespace ddd
