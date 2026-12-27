// Uebersetzt aus scripts/boot/original_intro_controller.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class DddBitmapLabel;
class OriginalAudioController;
class OriginalIntroDissolve;
class OriginalIntroPhase;
class OriginalIntroRingLogo;
class OriginalIntroScroller;
class OriginalIntroSparkleStar;
class OriginalIntroTwinkleStar;

// Originalgetreue Boot-/Introzustandsmaschine (siehe
// docs/original_boot_intro_phase_inventory.md,
// docs/boot_intro_existing_implementation_audit.md). Ersetzt den
// nachweislich Fanremake-basierten `IntroController`
// (scripts/intro/intro_controller.gd, siehe Auditdokument Abschnitt 1) --
// dieser bleibt als Datei bestehen (keine fremden Altdateien loeschen),
// wird aber ab dieser Aufgabe nicht mehr von BootController referenziert.
//
// Datengetrieben ueber OriginalIntroCatalog/OriginalIntroPhase (Stufe 15:
// "kein grosser match-Block mit ungeordneten Seiteneffekten") --
// _show_phase()/_advance() kennen keine phasenspezifischen Sonderfaelle,
// nur die generischen Felder von OriginalIntroPhase.
//
// Originalgetreue Reihenfolge (siehe docs/boot_state_order_correction.md):
// diese Szene laeuft VOR dem Startmenue, nicht danach. Nach Abschluss
// kehrt sie zu `boot.tscn` zurueck (nicht direkt zur Charaktererstellung)
// -- `GameStateData.has_shown_boot_intro` sorgt dort dafuer, dass sofort
// das Startmenue erscheint, ohne die Introszene erneut zu laden. "N" am
// Startmenue fuehrt danach direkt zur Charaktererstellung
// (`BootController._start_new_game()`).
class OriginalIntroController : public Control {
    DDD_CLASS(OriginalIntroController, Control)
public:
    inline static const String BOOT_SCENE_PATH = "res://scenes/boot/boot.tscn"_s;
    inline static const String RESULT_SKIPPED = "skipped"_s;
    inline static const String RESULT_NATURAL_END = "natural_end"_s;
    // Jede Taste, die im Original im Tastaturpuffer landet, geht weiter: beide
    // Introengines warten auf `$C6` (`$3C3F` bzw. `$1330`), das Drachenbild der
    // Golden Disk auf `GETU$` (`ddd.intr` Z. 200). Die Laufschrift sagt es selbst:
    // "ABBRUCH DURCH JEDE ANDERE TASTE" (Abweichung Nr. 553). Umschalttasten
    // fuellen den Puffer nicht, F11 gehoert dem Fenster.
    static const TypedArray<Int>& KEYS_WITHOUT_CHARACTER();

    Signal intro_finished{this, "intro_finished"_s};  // target_scene_path

    String target_scene_path;
    bool change_scene_on_finish = true;
    bool finish_started = false;
    Int finish_count = 0;
    String finish_reason;
    String requested_target_scene_path;
    String last_error;
    TypedArray<Ref<OriginalIntroPhase>> phases;
    Int current_phase_index = 0;
    Int state = 0;
    Ref<OriginalAudioController> audio_controller;
    Ref<DddBitmapLabel> _phase_label;
    Ref<ColorRect> _background;
    Ref<TextureRect> _background_graphic;
    Ref<TextureRect> _overlay_graphic;
    Ref<TextureRect> _delayed_graphic;
    Ref<OriginalIntroScroller> _scroller;
    Ref<Timer> _stage2_timer;
    Ref<Timer> _overlay_reveal_timer;
    Ref<Timer> _overlay_cycle_timer;
    Ref<OriginalIntroTwinkleStar> _twinkle_star;
    Ref<OriginalIntroSparkleStar> _sparkle_star;
    Ref<OriginalIntroRingLogo> _ring_logo;
    Ref<Timer> _ring_timer;
    Ref<Timer> _auto_advance_timer;
    Ref<TextureRect> _reveal_graphic;
    Ref<Timer> _reveal_step_timer;
    // Die Punktblende der G64-Bilder und ob sie gerade das Bild abbaut.
    Ref<OriginalIntroDissolve> _dissolve;
    bool _leaving = false;
    // Eine Taste, die waehrend des Anhaltens fiel. Sie wartet im Original im
    // Tastaturpuffer, bis SHIFT losgelassen ist (`$132E` springt vorher zurueck).
    bool _key_waiting = false;
    // Die beiden schwarzen Abdeckungen des Kasten-Reveals (Routine `$3B89`,
    // siehe `_step_box_reveal()`). Erst bei der ersten Nutzung erzeugt, wie das
    // Inventarmenue in `CombatFieldController` -- der Bildschirm braucht sie nur
    // in einer einzigen Phase.
    Ref<ColorRect> _box_cover_left;
    Ref<ColorRect> _box_cover_right;
    Ref<Timer> _box_reveal_timer;
    // Wie viele Schritte noch fehlen. -1 = kein Reveal aktiv.
    Int _box_reveal_step = -1;
    TypedArray<String> _reveal_frames;
    Int _reveal_index = -1;
    TypedArray<String> _overlay_cycle_frames;
    Int _overlay_cycle_index = 0;

    OriginalIntroController();
    void _onready() override;
    void _ready() override;
    void _process(double _delta) override;
    void hold_scroll_text(bool held);
    Ref<OriginalIntroPhase> get_current_phase();
    void _show_current_phase();
    void _on_overlay_reveal_timer_timeout();
    void _on_stage2_timer_timeout();
    void _start_logo_loop(Ref<OriginalIntroPhase> phase);
    void start_box_reveal(Ref<OriginalIntroPhase> phase);
    void _step_box_reveal();
    void _apply_box_reveal(Rect2i region, Int steps, Int step);
    void _stop_box_reveal();
    void _ensure_box_covers();
    Int get_box_reveal_step();
    TypedArray<Ref<ColorRect>> get_box_reveal_covers();
    void _on_overlay_cycle_timer_timeout();
    void _on_auto_advance_timer_timeout();
    void _show_reveal_frame(Int index);
    void _on_reveal_step_timer_timeout();
    void _unhandled_input(Ref<InputEvent> event) override;
    void _leave_phase();
    void _on_dissolve_finished();
    void _hide_moving_parts();
    void _show_moving_parts(Ref<OriginalIntroPhase> phase);
    bool _is_skip_input(Ref<InputEvent> event);
    void _consume_input();
    void _advance();
    Int _index_of(String phase_id);
    void finish_intro(String reason);
    void _change_to_target_scene();
};

}  // namespace ddd
