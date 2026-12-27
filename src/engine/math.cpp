#include "engine/math.h"

#include <cstdio>

#include "engine/string.h"

namespace ddd {

Vector3 Vector3::normalized() const {
    const double l = length();
    return l > 0.0 ? *this / l : Vector3();
}
Vector3 Vector3::lerp(Vector3 to, double t) const {
    return *this + (to - *this) * t;
}

String Color::to_html(bool with_alpha) const {
    char buffer[16];
    std::snprintf(buffer, sizeof buffer, "%02x%02x%02x%02x", unsigned(get_r8()), unsigned(get_g8()), unsigned(get_b8()), unsigned(get_a8()));
    return String(std::string_view(buffer, with_alpha ? 8 : 6));
}
Color Color::html(const String& code) {
    const String text = code.trim_prefix("#"_s);
    const Int step = text.length() < 6 ? 1 : 2;
    const auto part = [&](Int i) {
        const Int value = text.substr(i * step, step).hex_to_int();
        return double(step == 1 ? value * 17 : value) / 255.0;
    };
    return {part(0), part(1), part(2), text.length() > 3 * step ? part(3) : 1.0};
}

Quaternion Quaternion::slerp(const Quaternion& to, double t) const {
    double cosine = x * to.x + y * to.y + z * to.z + w * to.w;
    const double sign = cosine < 0.0 ? -1.0 : 1.0;
    cosine *= sign;
    double a = 1.0 - t, b = t;
    if (1.0 - cosine > CMP_EPSILON) {
        const double angle = std::acos(cosine), sine = std::sin(angle);
        a = std::sin((1.0 - t) * angle) / sine;
        b = std::sin(t * angle) / sine;
    }
    b *= sign;
    return {a * x + b * to.x, a * y + b * to.y, a * z + b * to.z, a * w + b * to.w};
}

Basis::Basis(const Quaternion& q)
    : x(1 - 2 * (q.y * q.y + q.z * q.z), 2 * (q.x * q.y + q.w * q.z), 2 * (q.x * q.z - q.w * q.y)),
      y(2 * (q.x * q.y - q.w * q.z), 1 - 2 * (q.x * q.x + q.z * q.z), 2 * (q.y * q.z + q.w * q.x)),
      z(2 * (q.x * q.z + q.w * q.y), 2 * (q.y * q.z - q.w * q.x), 1 - 2 * (q.x * q.x + q.y * q.y)) {}

Quaternion Basis::get_rotation_quaternion() const {
    const double trace = x.x + y.y + z.z;
    if (trace > 0.0) {
        const double s = std::sqrt(trace + 1.0);
        return {(y.z - z.y) * 0.5 / s, (z.x - x.z) * 0.5 / s, (x.y - y.x) * 0.5 / s, s * 0.5};
    }
    if (x.x >= y.y && x.x >= z.z) {
        const double s = std::sqrt(1.0 + x.x - y.y - z.z);
        return {s * 0.5, (x.y + y.x) * 0.5 / s, (z.x + x.z) * 0.5 / s, (y.z - z.y) * 0.5 / s};
    }
    if (y.y > z.z) {
        const double s = std::sqrt(1.0 + y.y - x.x - z.z);
        return {(x.y + y.x) * 0.5 / s, s * 0.5, (y.z + z.y) * 0.5 / s, (z.x - x.z) * 0.5 / s};
    }
    const double s = std::sqrt(1.0 + z.z - x.x - y.y);
    return {(z.x + x.z) * 0.5 / s, (y.z + z.y) * 0.5 / s, s * 0.5, (x.y - y.x) * 0.5 / s};
}
Basis Basis::looking_at(Vector3 target, Vector3 up, bool use_model_front) {
    const Vector3 back = use_model_front ? target.normalized() : -target.normalized();
    const Vector3 right = up.cross(back).normalized();
    return {right, back.cross(right), back};
}

} // namespace ddd
