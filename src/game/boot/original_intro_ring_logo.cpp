#include "game/boot/original_intro_ring_logo.h"

#include "game/ui/c64_palette.h"

namespace ddd {

const Ref<Texture2D>& OriginalIntroRingLogo::MASK() {
    static const Ref<Texture2D> value = preload<Texture2D>("res://assets/intro/images/gdg_logo_presents_rings_mask.png"_s);
    return value;
}

const TypedArray<Int>& OriginalIntroRingLogo::COLOR_TABLE() {
    static const TypedArray<Int> value =
        array_of<Int>({12, 12, 12, 15, 15, 15, 1, 1, 1, 3, 3, 14, 14, 6, 6, 6, 14, 14, 14, 3, 3, 3, 1, 1, 1, 15, 15, 12, 12, 11, 11, 11});
    return value;
}

void OriginalIntroRingLogo::_ready() {
    texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
}

void OriginalIntroRingLogo::restart() {
    _steps = 0;
    queue_redraw();
}

void OriginalIntroRingLogo::advance() {
    _steps += 1;
    queue_redraw();
}

// Farbindex einer Zeile, -1 = noch schwarz.
Int OriginalIntroRingLogo::color_index_at(Int row) {
    Int age = _steps - 1 - absi(row - MIDDLE_ROW);
    return age < 0 ? -1 : COLOR_TABLE()[COLOR_TABLE().size() - 1 - imod(age, COLOR_TABLE().size())];
}

void OriginalIntroRingLogo::_draw() {
    for (Int row = 0; row < ROWS; ++row) {
        Int index = color_index_at(row);
        if (index < 0) {
            continue;
        }
        Rect2 region = Rect2(0.0, double(row * ROW_HEIGHT), double(MASK()->get_width()), double(ROW_HEIGHT));
        draw_texture_rect_region(MASK(), region, region, C64Palette::COLORS()[index]);
    }
}

static const ClassBinder<OriginalIntroRingLogo> binder_OriginalIntroRingLogo(
    "OriginalIntroRingLogo", "res://scripts/boot/original_intro_ring_logo.gd", [](ClassInfo&) {

    });

}  // namespace ddd
