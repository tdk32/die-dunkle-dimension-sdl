#include "game/audio/sid_effect_render_result.h"

namespace ddd {

bool SidEffectRenderResult::is_audible() {
    return stream != nullptr && duration_seconds > 0.0;
}

bool SidEffectRenderResult::has_errors() {
    return errors.size() > 0;
}

static const ClassBinder<SidEffectRenderResult> binder_SidEffectRenderResult(
    "SidEffectRenderResult", "res://scripts/audio/sid_effect_render_result.gd", [](ClassInfo& c) {
        c.field("effect_id", &SidEffectRenderResult::effect_id);
        c.field("duration_seconds", &SidEffectRenderResult::duration_seconds);
        c.field("voices", &SidEffectRenderResult::voices);
    });

}  // namespace ddd
