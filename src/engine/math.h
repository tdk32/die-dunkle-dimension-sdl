// Vektoren, Rechtecke, Farben und Rechenfunktionen. Kommazahlen in Vektoren sind wie in Godot 32 Bit breit.
#pragma once

#include "engine/core.h"

namespace ddd {

inline constexpr double CMP_EPSILON = 0.00001;

[[noreturn]] void division_by_zero();
constexpr Int idiv(Int a, Int b) {
    if (b == 0)
        division_by_zero();
    return a / b;
}
constexpr Int imod(Int a, Int b) {
    if (b == 0)
        division_by_zero();
    return a % b;
}
constexpr Int ipow(Int base, Int exponent) {
    Int result = 1;
    for (; exponent > 0; --exponent)
        result *= base;
    return result;
}

constexpr Int absi(Int x) { return x < 0 ? -x : x; }
constexpr double absf(double x) { return x < 0.0 ? -x : x; }
constexpr Int mini(Int a, Int b) { return a < b ? a : b; }
constexpr Int maxi(Int a, Int b) { return a > b ? a : b; }
constexpr double minf(double a, double b) { return a < b ? a : b; }
constexpr double maxf(double a, double b) { return a > b ? a : b; }
constexpr Int clampi(Int x, Int low, Int high) { return x < low ? low : x > high ? high : x; }
constexpr double clampf(double x, double low, double high) { return x < low ? low : x > high ? high : x; }
constexpr Int signi(Int x) { return x > 0 ? 1 : x < 0 ? -1 : 0; }
constexpr double signf(double x) { return x > 0.0 ? 1.0 : x < 0.0 ? -1.0 : 0.0; }
constexpr Int posmod(Int a, Int b) {
    const Int r = imod(a, b);
    return (r < 0 && b > 0) || (r > 0 && b < 0) ? r + b : r;
}
constexpr Int wrapi(Int x, Int low, Int high) { return high == low ? low : low + posmod(x - low, high - low); }
inline double floorf(double x) { return std::floor(x); }
inline double ceilf(double x) { return std::ceil(x); }
inline double roundf(double x) { return std::round(x); }
inline Int floori(double x) { return Int(std::floor(x)); }
inline Int ceili(double x) { return Int(std::ceil(x)); }
inline Int roundi(double x) { return Int(std::round(x)); }
inline double sqrtf(double x) { return std::sqrt(x); }
inline double sinf(double x) { return std::sin(x); }
inline double cosf(double x) { return std::cos(x); }
inline double expf(double x) { return std::exp(x); }
inline double logf(double x) { return std::log(x); }
inline double powf(double x, double y) { return std::pow(x, y); }
inline double fmodf(double x, double y) { return std::fmod(x, y); }
inline double lerpf(double a, double b, double t) { return a + (b - a) * t; }
inline double snappedf(double x, double step) { return step != 0.0 ? std::floor(x / step + 0.5) * step : x; }
inline double deg_to_rad(double x) { return x * PI / 180.0; }
inline double rad_to_deg(double x) { return x * 180.0 / PI; }
inline bool is_nan(double x) { return std::isnan(x); }
inline bool is_zero_approx(double x) { return absf(x) < CMP_EPSILON; }
inline bool is_equal_approx(double a, double b) { return a == b || absf(a - b) < maxf(CMP_EPSILON * absf(a), CMP_EPSILON); }

struct Vector2i {
    Int x = 0, y = 0;

    constexpr Vector2i() = default;
    constexpr Vector2i(Int x_, Int y_) : x(x_), y(y_) {}
    constexpr explicit Vector2i(struct Vector2 v);

    constexpr bool operator==(const Vector2i&) const = default;
    constexpr bool operator<(const Vector2i& o) const { return x == o.x ? y < o.y : x < o.x; }
    constexpr Vector2i operator-() const { return {-x, -y}; }
    constexpr Vector2i& operator+=(Vector2i o) { return *this = Vector2i(x + o.x, y + o.y); }
    constexpr Vector2i& operator-=(Vector2i o) { return *this = Vector2i(x - o.x, y - o.y); }
    constexpr Vector2i abs() const { return {absi(x), absi(y)}; }
    Int operator[](Int i) const { return i == 0 ? x : y; }

    static const Vector2i ZERO, ONE, UP, DOWN, LEFT, RIGHT;
};
constexpr Vector2i operator+(Vector2i a, Vector2i b) { return {a.x + b.x, a.y + b.y}; }
constexpr Vector2i operator-(Vector2i a, Vector2i b) { return {a.x - b.x, a.y - b.y}; }
constexpr Vector2i operator*(Vector2i a, Vector2i b) { return {a.x * b.x, a.y * b.y}; }
constexpr Vector2i operator*(Vector2i a, Int f) { return {a.x * f, a.y * f}; }
constexpr Vector2i operator*(Vector2i a, int f) { return a * Int(f); }
constexpr Vector2i operator*(Int f, Vector2i a) { return a * f; }
constexpr Vector2i operator/(Vector2i a, Int f) { return {idiv(a.x, f), idiv(a.y, f)}; }
constexpr Vector2i operator/(Vector2i a, Vector2i b) { return {idiv(a.x, b.x), idiv(a.y, b.y)}; }
inline constexpr Vector2i Vector2i::ZERO{0, 0};
inline constexpr Vector2i Vector2i::ONE{1, 1};
inline constexpr Vector2i Vector2i::UP{0, -1};
inline constexpr Vector2i Vector2i::DOWN{0, 1};
inline constexpr Vector2i Vector2i::LEFT{-1, 0};
inline constexpr Vector2i Vector2i::RIGHT{1, 0};

struct Vector2 {
    float x = 0, y = 0;

    constexpr Vector2() = default;
    constexpr Vector2(double x_, double y_) : x(float(x_)), y(float(y_)) {}
    constexpr explicit Vector2(Vector2i v) : x(float(v.x)), y(float(v.y)) {}

    constexpr bool operator==(const Vector2&) const = default;
    constexpr bool operator<(const Vector2& o) const { return x == o.x ? y < o.y : x < o.x; }
    constexpr Vector2 operator-() const { return {-x, -y}; }
    constexpr Vector2& operator+=(Vector2 o) { return *this = Vector2(x + o.x, y + o.y); }
    constexpr Vector2& operator-=(Vector2 o) { return *this = Vector2(x - o.x, y - o.y); }
    constexpr Vector2& operator*=(double f) { return *this = Vector2(x * float(f), y * float(f)); }
    Vector2 floor() const { return {std::floor(x), std::floor(y)}; }
    Vector2 round() const { return {std::round(x), std::round(y)}; }
    Vector2 lerp(Vector2 to, double t) const { return {x + (to.x - x) * float(t), y + (to.y - y) * float(t)}; }
    double length() const { return std::sqrt(x * x + y * y); }
    double operator[](Int i) const { return i == 0 ? x : y; }

    static const Vector2 ZERO, ONE, UP, DOWN, LEFT, RIGHT;
};
constexpr Vector2 operator+(Vector2 a, Vector2 b) { return {a.x + b.x, a.y + b.y}; }
constexpr Vector2 operator-(Vector2 a, Vector2 b) { return {a.x - b.x, a.y - b.y}; }
constexpr Vector2 operator*(Vector2 a, Vector2 b) { return {a.x * b.x, a.y * b.y}; }
constexpr Vector2 operator/(Vector2 a, Vector2 b) { return {a.x / b.x, a.y / b.y}; }
constexpr Vector2 operator*(Vector2 a, double f) { return {a.x * float(f), a.y * float(f)}; }
constexpr Vector2 operator*(double f, Vector2 a) { return a * f; }
constexpr Vector2 operator/(Vector2 a, double f) { return {a.x / float(f), a.y / float(f)}; }
constexpr Vector2 operator*(Vector2i a, double f) { return Vector2(a) * f; }
inline constexpr Vector2 Vector2::ZERO{0, 0};
inline constexpr Vector2 Vector2::ONE{1, 1};
inline constexpr Vector2 Vector2::UP{0, -1};
inline constexpr Vector2 Vector2::DOWN{0, 1};
inline constexpr Vector2 Vector2::LEFT{-1, 0};
inline constexpr Vector2 Vector2::RIGHT{1, 0};
constexpr Vector2i::Vector2i(Vector2 v) : x(Int(v.x)), y(Int(v.y)) {}

struct Vector3i {
    Int x = 0, y = 0, z = 0;
    constexpr Vector3i() = default;
    constexpr Vector3i(Int x_, Int y_, Int z_) : x(x_), y(y_), z(z_) {}
    constexpr bool operator==(const Vector3i&) const = default;
    constexpr bool operator<(const Vector3i& o) const { return x != o.x ? x < o.x : y != o.y ? y < o.y : z < o.z; }
};

struct Vector3 {
    float x = 0, y = 0, z = 0;
    constexpr Vector3() = default;
    constexpr Vector3(double x_, double y_, double z_) : x(float(x_)), y(float(y_)), z(float(z_)) {}
    constexpr bool operator==(const Vector3&) const = default;
    constexpr Vector3 operator-() const { return {-x, -y, -z}; }
    bool is_equal_approx(Vector3 o) const {
        return ddd::is_equal_approx(x, o.x) && ddd::is_equal_approx(y, o.y) && ddd::is_equal_approx(z, o.z);
    }
    double length() const { return std::sqrt(x * x + y * y + z * z); }
    Vector3 normalized() const;
    Vector3 cross(Vector3 o) const { return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x}; }
    double dot(Vector3 o) const { return x * o.x + y * o.y + z * o.z; }
    Vector3 lerp(Vector3 to, double t) const;
    static const Vector3 ZERO, ONE, UP, DOWN;
};
constexpr Vector3 operator+(Vector3 a, Vector3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
constexpr Vector3 operator-(Vector3 a, Vector3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
constexpr Vector3 operator*(Vector3 a, double f) { return {a.x * float(f), a.y * float(f), a.z * float(f)}; }
constexpr Vector3 operator*(double f, Vector3 a) { return a * f; }
constexpr Vector3 operator/(Vector3 a, double f) { return {a.x / float(f), a.y / float(f), a.z / float(f)}; }
inline constexpr Vector3 Vector3::ZERO{0, 0, 0};
inline constexpr Vector3 Vector3::ONE{1, 1, 1};
inline constexpr Vector3 Vector3::UP{0, 1, 0};
inline constexpr Vector3 Vector3::DOWN{0, -1, 0};

struct Rect2i {
    Vector2i position, size;
    constexpr Rect2i() = default;
    constexpr Rect2i(Vector2i p, Vector2i s) : position(p), size(s) {}
    constexpr Rect2i(Int x, Int y, Int w, Int h) : position(x, y), size(w, h) {}
    constexpr explicit Rect2i(const struct Rect2& r);
    constexpr bool operator==(const Rect2i&) const = default;
    constexpr Vector2i get_end() const { return position + size; }
    constexpr bool has_point(Vector2i p) const {
        return p.x >= position.x && p.y >= position.y && p.x < position.x + size.x && p.y < position.y + size.y;
    }
};

struct Rect2 {
    Vector2 position, size;
    constexpr Rect2() = default;
    constexpr Rect2(Vector2 p, Vector2 s) : position(p), size(s) {}
    constexpr Rect2(double x, double y, double w, double h) : position(x, y), size(w, h) {}
    constexpr explicit Rect2(const Rect2i& r) : position(r.position), size(r.size) {}
    constexpr bool operator==(const Rect2&) const = default;
    constexpr Vector2 get_end() const { return position + size; }
    constexpr bool intersects(const Rect2& o) const {
        return position.x < o.position.x + o.size.x && position.x + size.x > o.position.x && position.y < o.position.y + o.size.y
            && position.y + size.y > o.position.y;
    }
};
constexpr Rect2i::Rect2i(const Rect2& r) : position(r.position), size(r.size) {}

struct Color {
    float r = 0, g = 0, b = 0, a = 1;
    constexpr Color() = default;
    constexpr Color(double r_, double g_, double b_, double a_ = 1.0) : r(float(r_)), g(float(g_)), b(float(b_)), a(float(a_)) {}
    constexpr Color(const Color& c, double alpha) : r(c.r), g(c.g), b(c.b), a(float(alpha)) {}
    explicit Color(const String& code) : Color(html(code)) {}
    constexpr bool operator==(const Color&) const = default;
    constexpr bool operator<(const Color& o) const { return r != o.r ? r < o.r : g != o.g ? g < o.g : b != o.b ? b < o.b : a < o.a; }
    Int get_r8() const { return Int(std::round(clampf(r * 255.0, 0, 255))); }
    Int get_g8() const { return Int(std::round(clampf(g * 255.0, 0, 255))); }
    Int get_b8() const { return Int(std::round(clampf(b * 255.0, 0, 255))); }
    Int get_a8() const { return Int(std::round(clampf(a * 255.0, 0, 255))); }
    double get_v() const { return maxf(r, maxf(g, b)); }
    bool is_equal_approx(const Color& o) const {
        return ddd::is_equal_approx(r, o.r) && ddd::is_equal_approx(g, o.g) && ddd::is_equal_approx(b, o.b) && ddd::is_equal_approx(a, o.a);
    }
    Int to_rgba32() const { return get_r8() << 24 | get_g8() << 16 | get_b8() << 8 | get_a8(); }
    String to_html(bool with_alpha = true) const;
    Color lerp(const Color& to, double t) const { return {lerpf(r, to.r, t), lerpf(g, to.g, t), lerpf(b, to.b, t), lerpf(a, to.a, t)}; }
    static Color html(const String& code);
    static const Color WHITE, BLACK, RED, TRANSPARENT;
};
constexpr Color operator*(const Color& a, const Color& b) { return {a.r * b.r, a.g * b.g, a.b * b.b, a.a * b.a}; }
constexpr Color operator*(const Color& a, double f) { return {a.r * f, a.g * f, a.b * f, a.a * f}; }
inline constexpr Color Color::WHITE{1, 1, 1, 1};
inline constexpr Color Color::BLACK{0, 0, 0, 1};
inline constexpr Color Color::RED{1, 0, 0, 1};
inline constexpr Color Color::TRANSPARENT{1, 1, 1, 0};
constexpr Color Color8(Int r, Int g, Int b, Int a = 255) { return {r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f}; }

struct Quaternion {
    float x = 0, y = 0, z = 0, w = 1;
    constexpr Quaternion() = default;
    constexpr Quaternion(double x_, double y_, double z_, double w_) : x(float(x_)), y(float(y_)), z(float(z_)), w(float(w_)) {}
    constexpr bool operator==(const Quaternion&) const = default;
    Quaternion slerp(const Quaternion& to, double t) const;
    static const Quaternion IDENTITY;
};
inline constexpr Quaternion Quaternion::IDENTITY{0, 0, 0, 1};

// Drehmatrix; x, y, z sind die Achsen (Spalten).
struct Basis {
    Vector3 x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1};
    constexpr Basis() = default;
    constexpr Basis(Vector3 x_, Vector3 y_, Vector3 z_) : x(x_), y(y_), z(z_) {}
    explicit Basis(const Quaternion& q);
    constexpr bool operator==(const Basis&) const = default;
    Quaternion get_rotation_quaternion() const;
    static Basis looking_at(Vector3 target, Vector3 up = Vector3::UP, bool use_model_front = false);
};

struct Transform3D {
    Basis basis;
    Vector3 origin;
};

} // namespace ddd
