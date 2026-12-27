// Uebersetzt aus scripts/boot/original_intro_sparkle_star.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Der Funkelstern der G64-Introengine -- Sprite 0 auf dem STERNENFELDBILD.
//
// Nicht zu verwechseln mit [OriginalIntroTwinkleStar], dem wandernden
// Zeichenstern der Golden Disk auf dem GDG-Logo-Bildschirm.
//
// Die Routine laeuft auf beiden G64-Bildern, zu sehen ist der Stern aber nur auf
// dem ersten: vor dem Drachenbild loescht `ddd.dbas` Z. 8 die Spritedaten
// (`FORI=3584TO3902:POKEI,.`). Bis Nr. 552 stand er im Port am falschen Bild,
// weil frueher nur die VIC-Register gemessen waren.
//
// Original-Routine `$119A` in `ddd.dcod`, aus derselben Hauptschleife
// aufgerufen wie der Scrollschritt der Laufschrift:
//
//     $11A0  LDA #$1C : STA $0EBF     Vorteiler = 28 Schleifendurchlaeufe
//            DEC $0EFF                Phasenzaehler
//            LDA $A2  : STA $D001     Y = Jiffy-Low
//            LDA $D012: STA $D000     X = Rasterzeile
//            AND #$01 -> $D010 = $C0 / $C1   X-MSB aus derselben Rasterzeile
//            LDA #$3C : STA $07F8     Zeiger auf den kleinsten Stern
//            LDA #$FF : STA $D015     Sprite 0 an
//            LDA #$0A : STA $0EFF     zehn Phasen
//     $11D6  Phase 9,8,7,6 -> DEC $07F8   ($3B, $3A, $39, $38: wachsen)
//            Phase 5,4,3,2 -> INC $07F8   ($39, $3A, $3B, $3C: schrumpfen)
//            Phase 1       -> $D015 = $FE (Sprite aus)
//
// Der Auftritt dauert damit zehn Phasen; die letzte ist dunkel, danach
// beginnt er an einer neuen Stelle. Takt siehe
// OriginalTiming.G64_SPARKLE_PHASE_SECONDS (0,213 s, gemessen).
//
// **Die Positionswahl ist nachgebildet, nicht bitgleich.** Beide Quellen des
// Originals sind Hardwarezustaende, die es in Godot nicht gibt. Nachgebildet
// sind ihre *Regeln*, und zwar so, wie die Live-Messung sie zeigt:
//
// - **Y = Jiffy-Uhr.** Mit `ddd.dsnd` laeuft sie doppelt so schnell wie das Bild:
//   106,2 Ticks je Sekunde. Zwischen zwei Auftritten rueckt sie um 227 Ticks vor
//   (29 Auftritte, 226 bis 229), die Sterne wandern also in Schritten von 29
//   Zeilen nach OBEN. Hier laeuft deshalb ein echter Uhrenzaehler mit, kein
//   Wuerfel.
// - **X = Rasterzeile.** Die schwankt am Original schon bei kleinsten
//   Timingunterschieden um hunderte Zeilen und ist praktisch zufaellig
//   (gemessene Abstaende: -261, -162, +188, +131, -211 …). Hier gewuerfelt,
//   aber ueber 0..311 statt 0..255: der VIC zaehlt 312 Rasterzeilen, in
//   `$D012` stehen nur deren untere acht Bit, weshalb die Werte 0..55
//   **doppelt so haeufig** vorkommen. Gemessen: 9 von 25 Auftritten (36 %)
//   lagen in diesem Bereich, erwartet 112/312 = 36 %.
// - Das X-MSB kommt aus Bit 0 derselben Rasterzeile. Ein ungerader Wert
//   schiebt den Stern also um 256 Pixel nach rechts -- meist aus dem Bild
//   heraus. Dass er oft gar nicht zu sehen ist, gehoert zum Original: in der
//   Messung lagen 11 von 25 Auftritten ausserhalb.
class OriginalIntroSparkleStar : public Control {
    DDD_CLASS(OriginalIntroSparkleStar, Control)
public:
    inline static const String SPARKLE_ATLAS_PATH = "res://assets/intro/images/g64_sparkle_star_dspr.png"_s;
    static constexpr Int FRAME_WIDTH = 24;
    static constexpr Int FRAME_HEIGHT = 21;
    static constexpr Int FRAME_COUNT = 5;
    // Atlasindex je Phase, aus der Zeigerfolge des Originals. Frame 0 ist der
    // groesste Stern (`$0E00`, Zeiger `$38`), Frame 4 der kleinste (`$0F00`,
    // `$3C`) -- die Routine beginnt klein, waechst und schrumpft wieder.
    // -1 ist die dunkle Phase am Ende.
    static const TypedArray<Int>& PHASE_FRAMES();
    // Bildschirmursprung der Spritekoordinaten: X = 24 und Y = 50 sind die
    // linke obere Ecke des sichtbaren Bereichs bei 40x25 Zeichen.
    static constexpr Vector2i SPRITE_ORIGIN = Vector2i(24, 50);
    // Die Rasterzeilen des VIC (PAL) -- Wertebereich des X-Wuerfels.
    static constexpr Int PAL_RASTER_LINES = 312;
    // Ticks der Jiffy-Uhr je Sekunde, waehrend `ddd.dsnd` spielt: 227 Ticks je
    // Auftritt von 2,134 s.
    static constexpr double JIFFY_HERTZ = 106.35;
    // Haelt der Spieler SHIFT, dreht die Schleife `$1328` ohne Scrollschritt frei:
    // gemessen 42 Auftritte in 20 Bildern. Je Bild steht der Stern also woanders.
    static constexpr double FLICKER_STEP_SECONDS = 1.0 / 50.0;

    bool flickering = false;
    double _flicker_elapsed = 0.0;
    Ref<Texture2D> _atlas;
    Ref<Timer> _timer;
    Int _phase_index = 0;
    Vector2i _position = Vector2i::ZERO;
    double _elapsed_seconds = 0.0;
    Ref<RandomNumberGenerator> _rng;

    OriginalIntroSparkleStar();
    void _ready() override;
    void _process(double delta) override;
    void flicker_once();
    void start();
    void stop();
    void _on_phase();
    void _choose_position();
    Int current_frame();
    Vector2i current_position();
    void _draw() override;
};

}  // namespace ddd
