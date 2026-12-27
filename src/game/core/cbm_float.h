// Uebersetzt aus scripts/core/cbm_float.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Gleitkommazahl des C64-BASIC V2: 32 Bit Mantisse plus Rundungsbyte.
//
// Das Original rechnet Preise in BASIC, und dort sind 1.6 oder 1/25 nicht
// dieselben Zahlen wie in doppelter Genauigkeit: `INT(8/1.6)` ergibt im
// Original 4, nicht 5. Wer solche Formeln mit `float` nachrechnet, liegt
// an den Ganzzahlgrenzen um ein Goldstueck daneben (Abweichung Nr. 360).
//
// Wert = mantissa * 2^(exponent - MANTISSA_BITS), Vorzeichen getrennt.
// Nachgebildet sind FADD, FSUB, FMULT, FDIV, die Rundung beim Ablegen
// eines Zwischenergebnisses und INT; geprueft gegen 1764 Werte, die das
// Original selbst ausgerechnet hat (tests/test_cbm_float.gd).
class CbmFloat : public RefCounted {
    DDD_CLASS(CbmFloat, RefCounted)
public:
    static constexpr Int MANTISSA_BITS = 40;
    static constexpr Int ROUNDING_BITS = 8;
    static constexpr Int BYTE_COUNT = 5;
    static constexpr Int MAX_DECIMALS = 9;

    bool negative = false;
    Int exponent = 0;
    Int mantissa = 0;

    static Ref<CbmFloat> from_int(Int value);
    static Ref<CbmFloat> from_decimal(double value);
    Ref<CbmFloat> plus(Ref<CbmFloat> other);
    Ref<CbmFloat> minus(Ref<CbmFloat> other);
    Ref<CbmFloat> times(Ref<CbmFloat> other);
    Ref<CbmFloat> divided_by(Ref<CbmFloat> other);
    Int to_int();
    Int _aligned(Int common_exponent);
    Ref<CbmFloat> _rounded();
    static Ref<CbmFloat> _normalized(bool is_negative, Int start_exponent, Int value);
};

}  // namespace ddd
