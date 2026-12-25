#pragma once
// Points, directions and turns as the game counts them: x is right, y is up, z is forward. Lengths are metres.

#include <cmath>
#include <numbers>

namespace camera {

inline constexpr float kPi = std::numbers::pi_v<float>;
inline constexpr float kRadians = kPi / 180.0f; ///< degrees x this = radians

struct Vec3 {
    float x = 0, y = 0, z = 0;

    friend Vec3 operator+(const Vec3& a, const Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
    friend Vec3 operator-(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
    friend Vec3 operator*(const Vec3& a, float f) { return {a.x * f, a.y * f, a.z * f}; }
};

inline constexpr Vec3 kUp{0, 1, 0};

inline float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float length(const Vec3& a) { return std::sqrt(dot(a, a)); }
inline Vec3 cross(const Vec3& a, const Vec3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline Vec3 mix(const Vec3& a, const Vec3& b, float share) { return a + (b - a) * share; }

/// Length 1; `otherwise` when there is no direction in it.
inline Vec3 normalized(const Vec3& a, const Vec3& otherwise)
{
    const float size = length(a);
    return size > 1e-6f ? a * (1.0f / size) : otherwise;
}

/// `point` turned around a direction of length 1. Around `kUp`, more is further to the right.
inline Vec3 turnedAround(const Vec3& point, const Vec3& axis, float angle)
{
    const float c = std::cos(angle), s = std::sin(angle);
    return point * c + cross(axis, point) * s + axis * (dot(axis, point) * (1 - c));
}

struct Quaternion {
    float x = 0, y = 0, z = 0, w = 1;
};

/// How something stands in the world: where its right side, its top and its front point. All of length 1.
struct Axes {
    Vec3 right{1, 0, 0}, up{0, 1, 0}, forward{0, 0, 1};

    Vec3 toWorld(const Vec3& local) const { return right * local.x + up * local.y + forward * local.z; }
    Vec3 toLocal(const Vec3& world) const { return {dot(world, right), dot(world, up), dot(world, forward)}; }

    /// Something that stands like `inner` within something that stands like this.
    Axes axesToWorld(const Axes& inner) const { return {toWorld(inner.right), toWorld(inner.up), toWorld(inner.forward)}; }
    Axes turnedAround(const Vec3& axis, float angle) const
    {
        return {camera::turnedAround(right, axis, angle), camera::turnedAround(up, axis, angle), camera::turnedAround(forward, axis, angle)};
    }
};

/// Looking to the right by `yaw` and up by `pitch`, in radians.
inline Axes looking(float yaw, float pitch)
{
    const Vec3 forward{std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
    const Vec3 right{std::cos(yaw), 0, -std::sin(yaw)};
    return {right, cross(forward, right), forward};
}

/// The way the game's cameras write down how they stand.
inline Axes axesOf(const Quaternion& q)
{
    return {{1 - 2 * (q.y * q.y + q.z * q.z), 2 * (q.x * q.y - q.w * q.z), 2 * (q.x * q.z + q.w * q.y)},
            {2 * (q.x * q.y + q.w * q.z), 1 - 2 * (q.x * q.x + q.z * q.z), 2 * (q.y * q.z - q.w * q.x)},
            {2 * (q.x * q.z - q.w * q.y), 2 * (q.y * q.z + q.w * q.x), 1 - 2 * (q.x * q.x + q.y * q.y)}};
}

inline Quaternion quaternionOf(const Axes& a)
{
    // The largest of the four comes from the diagonal, so that nothing is divided by a tiny number.
    const float all = a.right.x + a.up.y + a.forward.z;
    Quaternion q;
    if (all > 0) {
        const float s = std::sqrt(all + 1) * 2;
        q = {(a.forward.y - a.up.z) / s, (a.right.z - a.forward.x) / s, (a.up.x - a.right.y) / s, s / 4};
    }
    else if (a.right.x > a.up.y && a.right.x > a.forward.z) {
        const float s = std::sqrt(1 + a.right.x - a.up.y - a.forward.z) * 2;
        q = {s / 4, (a.right.y + a.up.x) / s, (a.right.z + a.forward.x) / s, (a.forward.y - a.up.z) / s};
    }
    else if (a.up.y > a.forward.z) {
        const float s = std::sqrt(1 + a.up.y - a.right.x - a.forward.z) * 2;
        q = {(a.right.y + a.up.x) / s, s / 4, (a.up.z + a.forward.y) / s, (a.right.z - a.forward.x) / s};
    }
    else {
        const float s = std::sqrt(1 + a.forward.z - a.right.x - a.up.y) * 2;
        q = {(a.right.z + a.forward.x) / s, (a.up.z + a.forward.y) / s, s / 4, (a.up.x - a.right.y) / s};
    }
    const float size = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return {q.x / size, q.y / size, q.z / size, q.w / size};
}

/// Between two ways to stand, the shorter way round.
inline Axes mix(const Axes& from, const Axes& to, float share)
{
    const Quaternion a = quaternionOf(from);
    Quaternion b = quaternionOf(to);
    if (a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0)
        b = {-b.x, -b.y, -b.z, -b.w};
    Quaternion q{a.x + (b.x - a.x) * share, a.y + (b.y - a.y) * share, a.z + (b.z - a.z) * share, a.w + (b.w - a.w) * share};
    const float size = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (size < 1e-6f)
        return to;
    return axesOf({q.x / size, q.y / size, q.z / size, q.w / size});
}

/// The same angle between -pi and +pi.
inline float wrapped(float angle) { return std::remainder(angle, 2 * kPi); }

/// How much of the way to its aim something has gone after `seconds`, when it takes about `softness` seconds for most of it.
inline float follow(float seconds, float softness) { return softness > 0 ? 1 - std::exp(-seconds / softness) : 1.0f; }

} // namespace camera
