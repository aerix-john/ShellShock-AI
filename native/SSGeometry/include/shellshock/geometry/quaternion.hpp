#pragma once

#include "shellshock/geometry/vec3.hpp"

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
