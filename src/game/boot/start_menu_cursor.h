// Uebersetzt aus scripts/boot/start_menu_cursor.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Animiert den Cursor nach "DEINE ENTSCHEIDUNG?" per vorgerenderten Frames
// (siehe docs/original_start_menu_analysis.md Abschnitt 3 und
// assets/boot/start_menu/start_menu_manifest.json). Original: Zeichensatz-
// Byte-Rotation alle 12 PAL-Raster-IRQs (~0.24s), identische Technik wie die
// Wasser-/Lava-Animation (docs/water_animation_original_analysis.md).
class StartMenuCursor : public TextureRect {
    DDD_CLASS(StartMenuCursor, TextureRect)
public:
    Ref<Texture2D> frame_texture;
    Int frame_count = 8;
    Vector2i frame_size = Vector2i(8, 8);
    double frame_duration_seconds = 0.0;
    Ref<AtlasTexture> _atlas;
    Int _frame_index = 0;
    double _elapsed = 0.0;

    StartMenuCursor();
    void set_frame_texture(Ref<Texture2D> value);
    void set_frame_count(Int value);
    void set_frame_size(Vector2i value);
    void _ready() override;
    void _process(double delta) override;
    Int get_frame_index();
    void advance_frame();
    void _rebuild_atlas();
    void _apply_frame();
};

}  // namespace ddd
