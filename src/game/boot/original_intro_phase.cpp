#include "game/boot/original_intro_phase.h"

#include "game/core/original_timing.h"

namespace ddd {

OriginalIntroPhase::OriginalIntroPhase() {
    reveal_sequence_frame_interval_sec = 139.0 / 12.0 * OriginalTiming::JIFFY_SECONDS;
    overlay_color_cycle_interval_sec = 13.0 * OriginalTiming::INTRO_LOOP_SECONDS;
    ring_logo_interval_sec = 7.0 * OriginalTiming::INTRO_LOOP_SECONDS;
    scroll_pixels_per_second = 1.0 / OriginalTiming::INTRO_LOOP_SECONDS;
}

Ref<OriginalIntroPhase> OriginalIntroPhase::create(
    String p_phase_id, TypedArray<String> p_display_lines, String p_next_phase_id, String p_music_audio_id, bool p_is_final_phase) {
    Ref<OriginalIntroPhase> phase = make<OriginalIntroPhase>();
    phase->phase_id = p_phase_id;
    phase->display_lines = p_display_lines;
    phase->next_phase_id = p_next_phase_id;
    phase->music_audio_id = p_music_audio_id;
    phase->is_final_phase = p_is_final_phase;
    return phase;
}

static const ClassBinder<OriginalIntroPhase> binder_OriginalIntroPhase(
    "OriginalIntroPhase", "res://scripts/boot/original_intro_phase.gd", [](ClassInfo&) {

    });

}  // namespace ddd
