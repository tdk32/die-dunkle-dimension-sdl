#include "game/locations/skull_keep_archdemon_picture.h"

#include "game/audio/original_audio_controller.h"
#include "game/cities/city_map_renderer.h"
#include "game/locations/skull_keep_archdemon_service.h"
#include "game/locations/skull_keep_controller.h"
#include "game/ui/c64_palette.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

const TypedArray<Int>& SkullKeepArchdemonPicture::STAR_BLOCKS() {
    static const TypedArray<Int> value = array_of<Int>({15, 63});
    return value;
}

const TypedArray<Vector2i>& SkullKeepArchdemonPicture::EYE_CELLS() {
    static const TypedArray<Vector2i> value = array_of<Vector2i>({Vector2i(15, 2), Vector2i(18, 2)});
    return value;
}

void SkullKeepArchdemonPicture::_init() {
    name = "ArchdemonPicture"_s;
    z_index = 20;
    for (Vector2i eye : EYE_CELLS()) {
        Ref<Sprite2D> star = make<Sprite2D>();
        star->centered = false;
        star->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
        star->visible = false;
        add_child(star);
        _stars.append(star);
    }
}

void SkullKeepArchdemonPicture::_process(double delta) {
    _clock += delta;
}

// `tile_data`: Callable(Kachelart) -> TileData. `player_cell` ist das Feld
// der Figur im Ausschnitt, `viewport_origin` dessen linke obere Kartenzelle.
// Rueckgabe `false`: die Szene wurde waehrenddessen abgebaut.
Task<bool> SkullKeepArchdemonPicture::play(
    Ref<IngameScreen> screen, Ref<TileMapLayer> actor_layer, Callable tile_data, Vector2i marker_coords, Vector2i player_cell,
    Vector2i viewport_origin) {
    _clock = 0.0;
    if (!co_await _until(EYES_LIGHT_RED_AT)) {
        co_return false;
    }
    _color_eyes(tile_data, EYES_LIGHT_RED);
    if (!co_await _until(EYES_YELLOW_AT)) {
        co_return false;
    }
    _color_eyes(tile_data, EYES_YELLOW);
    if (!co_await _until(STARS_AT)) {
        co_return false;
    }
    _color_eyes(tile_data, EYES_REST);
    _place_stars(0, player_cell, viewport_origin);
    if (!co_await _until(ATTACK_SOUND_AT)) {
        co_return false;
    }
    OriginalAudioController::play_shared_event(SkullKeepArchdemonService::SOUND_ATTACKS);
    for (Int step = 0, step_end = FLIGHT_STEPS + 1; step < step_end; ++step) {
        if (!co_await _until(FLIGHT_AT + step * FLIGHT_STEP_SECONDS)) {
            co_return false;
        }
        _place_stars(step, player_cell, viewport_origin);
        for (Ref<Sprite2D> star : _stars) {
            star->texture = cast<Texture2D>(load(STAR_PATH % STAR_BLOCKS()[(step + 1) % 2]));
        }
    }
    if (!co_await _until(MARKER_AT)) {
        co_return false;
    }
    _show_marker(actor_layer, tile_data.call(MARKER_TILE).to<TileData>(), player_cell, marker_coords);
    if (!co_await _until(FLASH_AT)) {
        co_return false;
    }
    for (Ref<Sprite2D> star : _stars) {
        star->visible = false;
    }
    _set_paper(screen, FLASH_COLOR);
    if (!co_await _until(HIT_SOUND_AT)) {
        co_return false;
    }
    OriginalAudioController::play_shared_event(SkullKeepArchdemonService::SOUND_HITS);
    if (!co_await _until(FLASH_ENDS_AT)) {
        co_return false;
    }
    _set_paper(screen, 0);
    co_return true;
}

TypedArray<Ref<Sprite2D>> SkullKeepArchdemonPicture::get_stars() {
    return _stars;
}

Task<bool> SkullKeepArchdemonPicture::_until(double seconds) {
    while (_clock < seconds * delay_scale) {
        if (!is_inside_tree()) {
            co_return false;
        }
        co_await get_tree()->process_frame;
    }
    co_return delay_scale <= 0.0 || is_inside_tree();
}

void SkullKeepArchdemonPicture::_color_eyes(Callable tile_data, Int color_index) {
    for (Int tile_id : SkullKeepController::LANDSCAPE_TILE_IDS()) {
        Ref<TileData> data = cast<TileData>(tile_data.call(tile_id));
        if (data != nullptr) {
            data->modulate = C64Palette::color(color_index);
        }
    }
}

// Z. 310-312: `112-X(J)*I/16`, also vom Auge gleichmaessig zur Figur. `POKE`
// schneidet die Nachkommastellen ab.
void SkullKeepArchdemonPicture::_place_stars(Int step, Vector2i player_cell, Vector2i viewport_origin) {
    Vector2 target = Vector2(player_cell * CELL_PIXELS);
    for (Int index = 0, index_end = _stars.size(); index < index_end; ++index) {
        Vector2 eye = Vector2((EYE_CELLS()[index] - viewport_origin) * CELL_PIXELS);
        Ref<Sprite2D> star = _stars[index];
        star->position = eye.lerp(target, double(step) / FLIGHT_STEPS).floor();
        if (step == 0) {
            star->texture = cast<Texture2D>(load(STAR_PATH % STAR_BLOCKS()[index]));
        }
        star->visible = true;
    }
}

void SkullKeepArchdemonPicture::_show_marker(Ref<TileMapLayer> layer, Ref<TileData> data, Vector2i cell, Vector2i coords) {
    if (data != nullptr) {
        data->modulate = C64Palette::color(MARKER_COLOR);
    }
    if (layer != nullptr) {
        layer->set_cell(cell, CityMapRenderer::SOURCE_ID, coords);
    }
}

void SkullKeepArchdemonPicture::_set_paper(Ref<IngameScreen> screen, Int color_index) {
    if (screen != nullptr) {
        screen->set_background_color(C64Palette::color(color_index));
    }
}

static const ClassBinder<SkullKeepArchdemonPicture> binder_SkullKeepArchdemonPicture(
    "SkullKeepArchdemonPicture", "res://scripts/locations/skull_keep_archdemon_picture.gd", [](ClassInfo&) {

    });

}  // namespace ddd
