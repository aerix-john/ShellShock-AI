#pragma once

#include "shellshock/geometry/vec3.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace shellshock::geometry {

// Unit quaternion used for stable 3D orientation without Euler-angle gimbal lock.
struct Quaternion final {
    float w{1.0F};
    float x{0.0F};
    float y{0.0F};
    float z{0.0F};

    [[nodiscard]] constexpr Quaternion operator*(const Quaternion& rhs) const noexcept {
        return {
            w * rhs.w - x * rhs.x - y * rhs.y - z * rhs.z,
            w * rhs.x + x * rhs.w + y * rhs.z - z * rhs.y,
            w * rhs.y - x * rhs.z + y * rhs.w + z * rhs.x,
            w * rhs.z + x * rhs.y - y * rhs.x + z * rhs.w
        };
    }

    [[nodiscard]] constexpr Quaternion conjugate() const noexcept {
        return {w, -x, -y, -z};
    }

    [[nodiscard]] constexpr float length_squared() const noexcept {
        return w * w + x * x + y * y + z * z;
    }

    [[nodiscard]] constexpr float dot(const Quaternion& rhs) const noexcept {
        return w * rhs.w + x * rhs.x + y * rhs.y + z * rhs.z;
    }


    [[nodiscard]] float length() const noexcept {
        return std::sqrt(length_squared());
    }

    [[nodiscard]] Quaternion normalized() const {
        const float magnitude = length();
        if (!std::isfinite(magnitude) || magnitude <= 1.0e-7F) {
            throw std::domain_error("Cannot normalize a zero-length Quaternion");
        }
        const float inverse_magnitude = 1.0F / magnitude;
        return {
            w * inverse_magnitude,
            x * inverse_magnitude,
            y * inverse_magnitude,
            z * inverse_magnitude
        };
    }

    [[nodiscard]] Vec3 rotate(const Vec3& value) const noexcept {
        // Fast unit-quaternion vector rotation: v' = v + 2w(qv x v) + 2(qv x (qv x v)).
        const Vec3 imaginary{x, y, z};
        const Vec3 first = imaginary.cross(value) * 2.0F;
        return value + first * w + imaginary.cross(first);
    }

    [[nodiscard]] static Quaternion slerp(
        const Quaternion& start,
        const Quaternion& finish,
        float alpha) {
        if (!std::isfinite(alpha)) {
            throw std::invalid_argument("Quaternion interpolation alpha must be finite");
        }

        const float t = std::clamp(alpha, 0.0F, 1.0F);
        const Quaternion a = start.normalized();
        Quaternion b = finish.normalized();
        float cosine = a.dot(b);

        // q and -q represent the same orientation. Flip the endpoint so that
        // interpolation follows the shortest rotational path.
        if (cosine < 0.0F) {
            b = {-b.w, -b.x, -b.y, -b.z};
            cosine = -cosine;
        }
        cosine = std::clamp(cosine, -1.0F, 1.0F);

        if (cosine > 0.9995F) {
            return Quaternion{
                a.w + (b.w - a.w) * t,
                a.x + (b.x - a.x) * t,
                a.y + (b.y - a.y) * t,
                a.z + (b.z - a.z) * t
            }.normalized();
        }

        const float angle = std::acos(cosine);
        const float sine = std::sin(angle);
        const float start_weight = std::sin((1.0F - t) * angle) / sine;
        const float finish_weight = std::sin(t * angle) / sine;
        return Quaternion{
            a.w * start_weight + b.w * finish_weight,
            a.x * start_weight + b.x * finish_weight,
            a.y * start_weight + b.y * finish_weight,
            a.z * start_weight + b.z * finish_weight
        }.normalized();
    }

    [[nodiscard]] static Quaternion from_axis_angle(
        const Vec3& axis,
        float angle_radians) {
        if (!std::isfinite(angle_radians)) {
            throw std::invalid_argument("Quaternion angle must be finite");
        }
        const Vec3 unit_axis = axis.normalized();
        const float half_angle = angle_radians * 0.5F;
        const float sine = std::sin(half_angle);
        return {
            std::cos(half_angle),
            unit_axis.x * sine,
            unit_axis.y * sine,
            unit_axis.z * sine
        };
    }

    [[nodiscard]] constexpr bool operator==(const Quaternion&) const noexcept = default;
};

} // namespace shellshock::geometry
