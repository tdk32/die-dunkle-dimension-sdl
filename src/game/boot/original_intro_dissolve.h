// Uebersetzt aus scripts/boot/original_intro_dissolve.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Die Punktblende der G64-Introbilder (Abweichung Nr. 554). `$1263` streut das
// Bild Multicolorpixel fuer Multicolorpixel auf den leeren Schirm, `$12BF`
// loescht es im gleichen Muster.
//
// Beide Routinen gehen in Schritten von 57 Byte (`ADC #$39`) durch die 8192 Byte
// der Bitmap und schieben dabei eine Zweibitmaske weiter. Jeder fuenfte Schritt
// trifft nichts: beim Aufbau laeuft die Maske einmal leer, beim Abbau ist sie
// einmal voll. Die Zaehler `$5F/$5E` ergeben 168 + 167 x 256 Schritte.
class OriginalIntroDissolve : public Node {
    DDD_CLASS(OriginalIntroDissolve, Node)
public:
    static constexpr Int STEPS = 168 + Int(167) * 256;
    static constexpr Int BYTE_STRIDE = 0x39;
    static constexpr Int BITMAP_BYTES = 8192;
    static constexpr Int VISIBLE_BYTES = 8000;
    static constexpr Int MASK_PERIOD = 5;
    static constexpr Vector2i SIZE = Vector2i(160, 200);
    static const Ref<Shader>& SHADER();

    Signal finished{this, "finished"_s};

    static Ref<Texture2D>& _order_in();
    static Ref<Texture2D>& _order_out();
    Ref<CanvasItem> _target;
    Ref<ShaderMaterial> _material;
    double _elapsed = 0.0;
    double _lead = 0.0;
    double _duration = 0.0;
    bool _running = false;

    static PackedInt32Array step_numbers(bool leaving);
    static Ref<Texture2D> _order_texture(bool leaving);
    bool is_running();
    void start_in(Ref<CanvasItem> target, Color empty_color, double lead, double duration);
    void start_out(Ref<CanvasItem> target, Color empty_color, double duration);
    void _start(Ref<CanvasItem> target, Ref<Texture2D> order, bool leaving, Color empty_color, double lead, double duration);
    void _process(double delta) override;
    void _apply();
    void complete();
    void stop();
};

}  // namespace ddd
