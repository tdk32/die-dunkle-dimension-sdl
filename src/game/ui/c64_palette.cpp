#include "game/ui/c64_palette.h"

namespace ddd {

const TypedArray<Color>& C64Palette::COLORS() {
    static const TypedArray<Color> value = array_of<Color>(
        {Color8(0, 0, 0), Color8(255, 255, 255), Color8(104, 55, 43), Color8(112, 164, 178), Color8(111, 61, 134), Color8(88, 141, 67),
         Color8(53, 40, 121), Color8(184, 199, 111), Color8(111, 79, 37), Color8(67, 57, 0), Color8(154, 103, 89), Color8(68, 68, 68),
         Color8(108, 108, 108), Color8(154, 210, 132), Color8(108, 94, 181), Color8(149, 149, 149)});
    return value;
}

// Farbe zu einem Registerwert. Ausserhalb 0-15 wird Schwarz geliefert -- das
// Original maskiert dort ohnehin auf vier Bit, ein Ausreisser darf also nicht
// als Fehler durchschlagen.
Color C64Palette::color(Int index) {
    if (index < 0 || index >= COLORS().size()) {
        return COLORS()[0];
    }
    return COLORS()[index];
}

const Dictionary& C64Palette::PETSCII_COLOR_CODES() {
    static const Dictionary value = dict({
        {144, 0},  // {90} schwarz

        {5, 1},  // {05} weiss

        {28, 2},  // {1C} rot

        {159, 3},  // {9F} cyan

        {156, 4},  // {9C} violett

        {30, 5},  // {1E} gruen

        {31, 6},  // {1F} blau

        {158, 7},  // {9E} gelb

        {129, 8},  // {81} orange

        {149, 9},  // {95} braun

        {150, 10},  // {96} hellrot

        {151, 11},  // {97} dunkelgrau

        {152, 12},  // {98} mittelgrau

        {153, 13},  // {99} hellgruen

        {154, 14},  // {9A} hellblau

        {155, 15}  // {9B} hellgrau
    });
    return value;
}

// Registerwert zu einem PETSCII-Steuerbyte. `-1`, wenn das Byte gar keine
// Farbe ist -- ein Aufrufer soll daran erkennen koennen, dass er sich
// vertan hat, statt stillschweigend Schwarz zu bekommen.
Int C64Palette::color_index_for_petscii(Int code) {
    return to_int(PETSCII_COLOR_CODES().get(code, -1));
}

// Die Farbe zu einem PETSCII-Steuerbyte, direkt aus der Originalzeile:
//
//     2130 SYS5681:PRINT"{9F}DU HEBST DEN{13}"
//          -> C64Palette.petscii(0x9F)
//
// Ein Byte, das keine Farbe ist, liefert Weiss -- die Schriftfarbe, mit der
// das Original nach `{05}` weiterschreibt.
Color C64Palette::petscii(Int code) {
    Int index = color_index_for_petscii(code);
    return index < 0 ? COLORS()[1] : COLORS()[index];
}

static const ClassBinder<C64Palette> binder_C64Palette("C64Palette", "res://scripts/ui/c64_palette.gd", [](ClassInfo& c) {
    c.method("color", &C64Palette::color);
    c.method("petscii", &C64Palette::petscii);
});

}  // namespace ddd
