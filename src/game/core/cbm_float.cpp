#include "game/core/cbm_float.h"

namespace ddd {

Ref<CbmFloat> CbmFloat::from_int(Int value) {
    return _normalized(value < 0, MANTISSA_BITS, absi(value));
}

// Zahl, wie sie im Programmtext steht: das ROM liest die Ziffern als ganze
// Zahl ein und teilt danach je Nachkommastelle einmal durch zehn.
Ref<CbmFloat> CbmFloat::from_decimal(double value) {
    double scaled = value;
    Int decimals = 0;
    while (decimals < MAX_DECIMALS && !is_equal_approx(scaled, roundf(scaled))) {
        scaled *= 10.0;
        decimals += 1;
    }
    Ref<CbmFloat> result = from_int(roundi(scaled));
    for (Int _i = 0, i_end = decimals; _i < i_end; ++_i) {
        result = result->divided_by(from_int(10));
    }
    return result;
}

Ref<CbmFloat> CbmFloat::plus(Ref<CbmFloat> other) {
    Ref<CbmFloat> left = _rounded();
    if (left->mantissa == 0) {
        return other;
    }
    if (other->mantissa == 0) {
        return left;
    }
    Int common = maxi(left->exponent, other->exponent);
    Int sum = left->_aligned(common) + other->_aligned(common);
    return _normalized(sum < 0, common, absi(sum));
}

Ref<CbmFloat> CbmFloat::minus(Ref<CbmFloat> other) {
    return plus(_normalized(!other->negative, other->exponent, other->mantissa));
}

// FMULT schiebt das Produkt bitweise herein und laesst dabei unten
// herausfallende Bits weg -- deshalb die Schleife statt eines `*`.
Ref<CbmFloat> CbmFloat::times(Ref<CbmFloat> other) {
    Ref<CbmFloat> left = _rounded();
    if (left->mantissa == 0 || other->mantissa == 0) {
        return make<CbmFloat>();
    }
    Int product = 0;
    for (Int index = 0; index < BYTE_COUNT; ++index) {
        Int multiplier = (other->mantissa >> (8 * index)) & 0xFF;
        if (multiplier == 0) {
            product >>= 8;
            continue;
        }
        for (Int bit = 0; bit < 8; ++bit) {
            if (((multiplier >> bit) & 1) != 0) {
                product += left->mantissa;
            }
            product >>= 1;
        }
    }
    return _normalized(left->negative != other->negative, left->exponent + other->exponent, product);
}

// 33 Nachkommabits des Quotienten. In zwei Schritten geteilt, weil der
// Zaehler sonst ueber 64 Bit hinausliefe.
Ref<CbmFloat> CbmFloat::divided_by(Ref<CbmFloat> other) {
    Ref<CbmFloat> left = _rounded();
    Ref<CbmFloat> right = other->_rounded();
    if (right->mantissa == 0) {
        push_error("CbmFloat: Division durch null."_s);
        return make<CbmFloat>();
    }
    if (left->mantissa == 0) {
        return left;
    }
    Int divisor = right->mantissa >> ROUNDING_BITS;
    Int numerator = left->mantissa >> ROUNDING_BITS << 30;
    Int high = idiv(numerator, divisor);
    Int low = idiv(imod(numerator, divisor) << 3, divisor);
    Int quotient = ((high << 3) | low) << 6;
    return _normalized(left->negative != right->negative, left->exponent - right->exponent + 1, quotient);
}

// BASIC-`INT`: rundet nach unten und beachtet das Rundungsbyte nicht.
Int CbmFloat::to_int() {
    Int bits = mantissa >> ROUNDING_BITS;
    Int shift = MANTISSA_BITS - ROUNDING_BITS - exponent;
    if (shift <= 0) {
        return negative ? -(bits << -shift) : bits << -shift;
    }
    if (shift >= MANTISSA_BITS) {
        return negative && bits != 0 ? -1 : 0;
    }
    Int whole = bits >> shift;
    if (!negative) {
        return whole;
    }
    return -whole - ((bits & ((Int(1) << shift) - 1)) != 0 ? 1 : 0);
}

Int CbmFloat::_aligned(Int common_exponent) {
    Int shift = common_exponent - exponent;
    Int value = shift < MANTISSA_BITS ? mantissa >> shift : 0;
    return negative ? -value : value;
}

Ref<CbmFloat> CbmFloat::_rounded() {
    Int bits = (mantissa >> ROUNDING_BITS) + ((mantissa >> (ROUNDING_BITS - 1)) & 1);
    return _normalized(negative, exponent, bits << ROUNDING_BITS);
}

Ref<CbmFloat> CbmFloat::_normalized(bool is_negative, Int start_exponent, Int value) {
    Ref<CbmFloat> result = make<CbmFloat>();
    if (value == 0) {
        return result;
    }
    result->negative = is_negative;
    result->exponent = start_exponent;
    result->mantissa = value;
    while (result->mantissa >= Int(1) << MANTISSA_BITS) {
        result->mantissa >>= 1;
        result->exponent += 1;
    }
    while (result->mantissa < Int(1) << (MANTISSA_BITS - 1)) {
        result->mantissa <<= 1;
        result->exponent -= 1;
    }
    return result;
}

static const ClassBinder<CbmFloat> binder_CbmFloat("CbmFloat", "res://scripts/core/cbm_float.gd", [](ClassInfo&) {

});

}  // namespace ddd
