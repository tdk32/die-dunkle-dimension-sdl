// Uebersetzt aus scripts/boot/original_intro_ring_logo.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Die drei Kugeln des GDG-Schirms (Abweichung Nr. 555). Sie stehen von Anfang an
// im Bild, aber schwarz auf schwarz. `$3B2E` gibt bei jedem Schritt der mittleren
// Zeile eine neue Farbe und schiebt die alten nach oben und unten weiter: das
// Logo waechst aus der Mitte und schimmert danach endlos.
class OriginalIntroRingLogo : public Control {
    DDD_CLASS(OriginalIntroRingLogo, Control)
public:
    static const Ref<Texture2D>& MASK();
    static constexpr Int ROWS = 9;
    static constexpr Int MIDDLE_ROW = 4;
    static constexpr Int ROW_HEIGHT = 8;
    // `$5030`-`$504F`, aus `ddd.dbas` Z. 201 ("LLLOOOAAACCNNFFFNNNCCCAAAOOLLKKK", je
    // Buchstabe sein Bildschirmcode als Farbe). `$3B77` liest sie von hinten nach vorn.
    static const TypedArray<Int>& COLOR_TABLE();

    Int _steps = 0;

    void _ready() override;
    void restart();
    void advance();
    Int color_index_at(Int row);
    void _draw() override;
};

}  // namespace ddd
